#include "render/renderer.h"
#include "render/textbody.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "core/threadcheck.h"
#include <limits>

#include "render/metafile.h"
#include "render/pdfpage.h"
#include "render/pixelsnap.h"
#include "render/shapes.h"
#include "render/textart.h"
#include "core/drawnwords.h"
#include "core/fonts.h"
#include "core/svg.h"
#include "core/texteffects.h"
#include "core/wrapoutline.h"
#include "wml/wmlmathedit.h"
#include "wml/wmlmathpath.h"
#include "text/textprops.h"
#include "text/textengine.h"

#include <atomic>
#include <QCache>
#include <QColorSpace>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMutex>
#include <QCoreApplication>
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QPaintEngine>
#include <QPainter>
#include <QCryptographicHash>
#include <QSvgRenderer>
#include <list>
#include <QPainterPathStroker>
#include <QScopeGuard>
#include <QtEndian>
#include <QTextDocument>
#include <QtMath>
#include <cmath>

namespace jp {

// ---------- helpers ----------
void boxBlur(QImage &img, int radius)
{
    if (radius < 1 || img.isNull()) return;
    if (img.format() != QImage::Format_ARGB32_Premultiplied) img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = img.width(), h = img.height();
    QVector<int> buf(std::max(w, h) * 4);
    auto pass = [&](bool horizontal) {
        const int n = horizontal ? w : h, lines = horizontal ? h : w;
        for (int l = 0; l < lines; ++l) {
            auto px = [&](int i) -> QRgb & {
                return horizontal ? reinterpret_cast<QRgb *>(img.scanLine(l))[i] : reinterpret_cast<QRgb *>(img.scanLine(i))[l];
            };
            for (int i = 0; i < n; ++i) {
                const QRgb c = px(i);
                buf[i * 4] = qAlpha(c); buf[i * 4 + 1] = qRed(c); buf[i * 4 + 2] = qGreen(c); buf[i * 4 + 3] = qBlue(c);
            }
            int s[4] = {0, 0, 0, 0};
            const int win = radius * 2 + 1;
            for (int i = -radius; i <= radius; ++i) {
                const int k = std::clamp(i, 0, n - 1);
                for (int c = 0; c < 4; ++c) s[c] += buf[k * 4 + c];
            }
            for (int i = 0; i < n; ++i) {
                px(i) = qRgba(s[1] / win, s[2] / win, s[3] / win, s[0] / win);
                const int out = std::clamp(i - radius, 0, n - 1), in = std::clamp(i + radius + 1, 0, n - 1);
                for (int c = 0; c < 4; ++c) s[c] += buf[in * 4 + c] - buf[out * 4 + c];
            }
        }
    };
    for (int k = 0; k < 3; ++k) { pass(true); pass(false); }
}

static double deviceScale(const QPainter *p)
{
    const QTransform t = p->deviceTransform();
    return std::sqrt(std::abs(t.determinant()));
}

static ImageLookup lookupFor(const Document &doc)
{
    return [&doc](const QString &id) { return doc.image(id); };
}

// Whether a slide's edges are whole pixels: into pixels (a screen or a picture, not a PDF, paper, or output flattened for them), and not while the
// caller moves the object (a slide show's animation or a morph: its edges would breathe).
static bool wholePixelsFor(const PaintContext &ctx)
{
    return ctx.doc->slideText && !ctx.opt.noWholePixels && !ctx.opt.flattenTransparency && ctx.opt.textOutput == TextOutput::Picture;
}

// Whether a slide's drawing goes into pixels (a screen or a picture, not a PDF or paper), where its edges are whole pixels.
static bool drawsInk(const RenderOptions &o, InkKind k) { return (o.inkMask & inkBit(k)) != 0; }

// A fill's brush as the object's drawing in Black and White needs it: a gradient is one color, the average of its stops (each stop as long as the stretch it covers).
static QBrush viewBrush(const PaintContext &ctx, const QBrush &b)
{
    const QGradient *g = ctx.opt.flatFills ? b.gradient() : nullptr;
    if (!g || g->stops().isEmpty()) return b;
    const QGradientStops stops = g->stops();
    double r = 0, gr = 0, bl = 0, a = 0, total = 0;
    for (int i = 0; i < stops.size(); ++i) {
        const double from = i ? (stops[i - 1].first + stops[i].first) / 2 : 0, to = i + 1 < stops.size() ? (stops[i].first + stops[i + 1].first) / 2 : 1;
        const double w = std::max(0.0, to - from);
        r += w * stops[i].second.redF();
        gr += w * stops[i].second.greenF();
        bl += w * stops[i].second.blueF();
        a += w * stops[i].second.alphaF();
        total += w;
    }
    if (total <= 0) return b;
    return QBrush(QColor::fromRgbF(r / total, gr / total, bl / total, a / total));
}

static bool intoPixels(const QPainter *p) { return p->paintEngine() && p->paintEngine()->type() == QPaintEngine::Raster; }

// A path that is one axis-aligned rectangle (a closed run of four corners): its rectangle.
static bool pathIsRect(const QPainterPath &path, QRectF *out)
{
    const int n = path.elementCount();
    if (n < 4 || n > 5) return false;
    QPointF pt[5];
    for (int i = 0; i < n; ++i) {
        const QPainterPath::Element e = path.elementAt(i);
        if (e.type != (i == 0 ? QPainterPath::MoveToElement : QPainterPath::LineToElement)) return false;
        pt[i] = QPointF(e.x, e.y);
    }
    if (n == 5 && pt[4] != pt[0]) return false;
    const bool a = pt[0].y() == pt[1].y() && pt[1].x() == pt[2].x() && pt[2].y() == pt[3].y() && pt[3].x() == pt[0].x();
    const bool b = pt[0].x() == pt[1].x() && pt[1].y() == pt[2].y() && pt[2].x() == pt[3].x() && pt[3].y() == pt[0].y();
    if (!a && !b) return false;
    *out = QRectF(pt[0], pt[2]).normalized();
    return true;
}

// A slide's solid fill of a rectangle, in whole pixels where it goes into pixels.
static void fillSlideRect(QPainter *p, bool slide, const QRectF &r, const QBrush &brush)
{
    if (slide && brush.style() == Qt::SolidPattern && intoPixels(p) && fillWholePixelRect(p, r, brush)) return;
    p->fillRect(r, brush);
}

static void fillSlidePath(QPainter *p, bool slide, const QPainterPath &path, const QBrush &brush)
{
    QRectF r;
    if (slide && brush.style() == Qt::SolidPattern && intoPixels(p) && pathIsRect(path, &r) && fillWholePixelRect(p, r, brush)) return;
    p->fillPath(path, brush);
}

void Renderer::strokePath(QPainter *p, const QPainterPath &path, const Stroke &s, const ColorScheme &cs, Snap snap)
{
    if (s.isNone()) return;
    QPen pen = s.pen(cs);
    if (s.hasGradient()) pen.setBrush(s.gradient.brush(path.controlPointRect(), cs));
    // Inside a closed outline's edge: the outline twice as wide, clipped to
    // the shape, so its inner half shows (dashes keep their lengths).
    if (s.inset && s.compound == Stroke::Single && path.elementCount() > 2 &&
        QLineF(QPointF(path.elementAt(0)), path.currentPosition()).length() < 0.01) {
        QPen wide = pen;
        wide.setWidthF(pen.widthF() * 2);
        if (wide.style() == Qt::CustomDashLine) {
            QList<qreal> d = wide.dashPattern();
            for (qreal &x : d) x /= 2;
            wide.setDashPattern(d);
        }
        p->save();
        p->setClipPath(path, Qt::IntersectClip);
        p->strokePath(path, wide);
        p->restore();
        return;
    }
    // A slide's solid rule or rectangle outline into pixels is whole pixels (a rotated, dashed, or gradient one is drawn as it was).
    if (snap != Snap::Off && s.compound == Stroke::Single && !s.hasGradient() && pen.style() == Qt::SolidLine && intoPixels(p) && pen.capStyle() == Qt::FlatCap) {
        QRectF rect;
        if (path.elementCount() == 2 && path.elementAt(0).type == QPainterPath::MoveToElement && path.elementAt(1).type == QPainterPath::LineToElement) {
            const QPointF a(path.elementAt(0).x, path.elementAt(0).y), b(path.elementAt(1).x, path.elementAt(1).y);
            if (snap == Snap::TableRule ? fillWholePixelTableRule(p, a, b, pen.widthF(), pen.color()) : fillWholePixelRule(p, a, b, pen.widthF(), pen.color())) return;
        } else if (pathIsRect(path, &rect) && pen.joinStyle() == Qt::MiterJoin) {
            if (strokeWholePixelRect(p, rect, pen.widthF(), pen.color())) return;
        }
    }
    if (s.compound == Stroke::Single) {
        // Into pixels no line is thinner than one, as Publisher draws it (a
        // 0.25 point rule shows as a whole pixel there, not a faint third).
        QPen shown = pen;
        if (pen.style() == Qt::SolidLine && p->paintEngine() && p->paintEngine()->type() == QPaintEngine::Raster) {
            const double ds = deviceScale(p);
            if (ds > 0 && pen.widthF() * ds < 1) shown.setWidthF(1 / ds);
        }
        p->strokePath(path, shown);
        return;
    }
    // The bands of a compound line, as fractions of its weight from the outer edge in: a double line is three equal parts (line, gap, line),
    // a thick-thin line six parts (thick 4, gap 1, thin 1), a thin-thick one the reverse, a triple line one sixth, one sixth, a third, one sixth, one sixth.
    struct Band { double from, to; };
    static const Band kDouble[] = {{0, 1 / 3.0}, {2 / 3.0, 1}};
    static const Band kThickThin[] = {{0, 2 / 3.0}, {5 / 6.0, 1}};
    static const Band kThinThick[] = {{0, 1 / 6.0}, {2 / 6.0, 1}};
    static const Band kTriple[] = {{0, 1 / 6.0}, {2 / 6.0, 4 / 6.0}, {5 / 6.0, 1}};
    const Band *bands = kDouble;
    int nBands = 2;
    switch (s.compound) {
    case Stroke::ThickThin: bands = kThickThin; break;
    case Stroke::ThinThick: bands = kThinThick; break;
    case Stroke::Triple: bands = kTriple; nBands = 3; break;
    default: break;
    }
    const double w = std::max(1.5, s.width);
    // Where the outer edge lies, from the path: centered on it, or (an inset line) all of it inside.
    const double outer = s.inset ? 0 : w / 2;
    const bool closed = path.elementCount() > 2 && QLineF(QPointF(path.elementAt(0)), path.currentPosition()).length() < 0.01;
    if (path.elementCount() == 2 && path.elementAt(1).type == QPainterPath::LineToElement) {
        // A straight line: each band is a line of its own, side by side.
        const QPointF a(path.elementAt(0)), b(path.elementAt(1));
        const QLineF ln(a, b);
        if (ln.length() <= 0) return;
        const QPointF n(ln.dy() / ln.length(), -ln.dx() / ln.length());
        QPen bp = pen;
        for (int i = 0; i < nBands; ++i) {
            const double c = outer - (bands[i].from + bands[i].to) / 2 * w;
            bp.setWidthF((bands[i].to - bands[i].from) * w);
            p->setPen(bp);
            p->drawLine(a + n * c, b + n * c);
        }
        return;
    }
    QPainterPathStroker st;
    st.setJoinStyle(pen.joinStyle());
    st.setCapStyle(pen.capStyle());
    if (pen.style() == Qt::CustomDashLine) st.setDashPattern(pen.dashPattern());
    auto ring = [&](double half) { st.setWidth(2 * half); return st.createStroke(path); };
    QPainterPath region;
    if (!closed) {
        // Any other open outline: the bands lie on both sides of it alike.
        region = ring(w / 2);
        QPainterPath gaps;
        for (int i = 0; i + 1 < nBands; ++i) gaps = gaps.united(ring(w / 2 * (1 - bands[i].to)).subtracted(ring(w / 2 * (1 - bands[i + 1].from))));
        region = region.subtracted(gaps);
    } else {
        QPainterPath inside = path;
        inside.setFillRule(Qt::WindingFill);
        // The part of a band outside the outline's edge (u above 0) and inside it (u below 0), u being the distance from the path.
        auto out = [&](double r) { return r > 0 ? ring(r).subtracted(inside) : QPainterPath(); };
        auto in = [&](double r) { return r > 0 ? ring(r).intersected(inside) : QPainterPath(); };
        for (int i = 0; i < nBands; ++i) {
            const double hi = outer - bands[i].from * w, lo = outer - bands[i].to * w;
            if (hi > 0) region = region.united(out(hi).subtracted(out(std::max(lo, 0.0))));
            if (lo < 0) region = region.united(in(-lo).subtracted(in(-std::min(hi, 0.0))));
        }
    }
    p->fillPath(region, pen.brush());
}

// ---------- layout cache ----------
namespace {
std::atomic<qint64> g_wrapWork{0};
}
qint64 Renderer::wrapRoomsMadeForTest() { return WrapRoom::madeForTest(); }
qint64 Renderer::wrapWorkForTest() { return g_wrapWork.load(); }

LayoutCache::Pass::Pass(LayoutCache *c) : m_c(c)
{
    if (m_c && m_c->m_pass++ == 0) m_c->m_wrapBudget = WrapBudget::forPage();
}
LayoutCache::Pass::~Pass()
{
    if (m_c && --m_c->m_pass == 0) {
        m_c->m_passFrames.clear();
        m_c->m_passWrapRooms.clear();
    }
}

// A side's wrap distance as a number: one that is not a number is 0 (as the layers hold a distance from a file).
static double wrapSide(double v) { return std::isfinite(v) ? v : (v > 0 ? kMostWrapDistance : 0.0); }
// The widest of an object's four distances, held to the most.
static double wrapDistanceOf(const Wrap &w) { return boundedWrapDistance(std::max({wrapSide(w.left), wrapSide(w.right), wrapSide(w.top), wrapSide(w.bottom)})); }

// Where an object's outline can be, on the page, from what is cheap to know (a stored polygon's points; a traced or drawn path's own bounds, which a path keeps; else the frame with its
// own size round it): made before any outline is, so that an object that cannot reach a box costs nothing.
static QRectF wrapReachOf(const Item &o, const Wrap &w, const QTransform &tr)
{
    QRectF local(QPointF(0, 0), o.rect.size());
    if (!w.points.isEmpty()) local = w.points.boundingRect();
    else if (o.type() == ItemType::Shape && !static_cast<const ShapeItem &>(o).customPath.isEmpty()) local = static_cast<const ShapeItem &>(o).customPath.controlPointRect();
    else if (o.type() == ItemType::Text && !static_cast<const TextItem &>(o).customPath.isEmpty()) local = static_cast<const TextItem &>(o).customPath.controlPointRect();
    else if (o.type() == ItemType::Line) {
        const auto &l = static_cast<const LineItem &>(o);
        const double half = std::max(2.0, l.stroke.width) + 1;
        local = l.path().controlPointRect().translated(-l.rect.topLeft()).adjusted(-half, -half, half, half);
    } else local = local.adjusted(-local.width(), -local.height(), local.width(), local.height());
    if (!std::isfinite(local.left()) || !std::isfinite(local.top()) || !std::isfinite(local.right()) || !std::isfinite(local.bottom())) return QRectF(-1e7, -1e7, 2e7, 2e7);
    return tr.mapRect(local);
}

// The room round an object's outline (a stored polygon, a line, or its silhouette), placed on the page; null when the budget has not enough left for it.
static std::shared_ptr<const WrapRoom> wrapRoomOf(const Document &doc, const Item &o, const Wrap &w, const QTransform &tr, double d, WrapBudget &budget)
{
    if (!w.points.isEmpty()) return WrapRoom::around(QList<QPolygonF>{tr.map(w.points)}, d, budget);
    // (A path of more than kMostWrapPathElements elements is its rectangle: not mapped, not read.)
    auto rectOf = [&](const QPainterPath &path, double extra) -> std::shared_ptr<const WrapRoom> {
        if (budget.shapes <= 0) return nullptr;
        --budget.shapes;
        return WrapRoom::ofRect(tr.mapRect(path.controlPointRect()).adjusted(-(d + extra), -(d + extra), d + extra, d + extra));
    };
    if (o.type() == ItemType::Line) {
        // (A line's outline is its own path, as thick as its stroke: no stroker is run on what a file holds.)
        const auto &l = static_cast<const LineItem &>(o);
        const QPainterPath lp = l.path().translated(-l.rect.topLeft());
        const double half = std::max(2.0, l.stroke.width) / 2;
        if (lp.elementCount() > kMostWrapPathElements) return rectOf(lp, half);
        if (budget.work < wrapFlattenWork(lp)) return nullptr;
        budget.work -= wrapFlattenWork(lp);
        return WrapRoom::around(tr.map(lp).toSubpathPolygons(), d, budget, true, half);
    }
    const QPainterPath local = Renderer::silhouette(doc, o);
    if (local.elementCount() > kMostWrapPathElements) return rectOf(local, 0);
    return WrapRoom::around(tr.map(local), d, budget);
}

QVector<WrapObstacle> Renderer::wrapObstacles(const Document &doc, const TextItem &frame, bool *covered, LayoutCache *cache)
{
    QVector<WrapObstacle> out;
    WrapBudget callBudget = WrapBudget::forCall();   // (outside a pass: the work of this call is held too)
    WrapBudget &budget = cache && cache->inPass() ? cache->wrapBudget() : callBudget;
    const auto loc = doc.find(frame.id);
    if (!loc.item) return out;
    const ItemList *list = nullptr;
    if (loc.page >= 0) list = &doc.pages[loc.page]->items;
    else if (!loc.masterId.isEmpty()) { if (auto *m = doc.master(loc.masterId)) list = &m->items; }
    else list = &doc.scratch;
    if (!list) return out;
    // Index of the top-level item that holds this frame.
    int idx = -1;
    for (int i = 0; i < int(list->size()); ++i) {
        bool hit = (*list)[i]->id == frame.id;
        if (!hit && (*list)[i]->type() == ItemType::Group)
            walkItems(static_cast<GroupItem *>((*list)[i].get())->children, [&](const ItemPtr &c) { hit |= c->id == frame.id; });
        if (hit) { idx = i; break; }
    }
    if (idx < 0) return out;
    const QTransform inv = frame.textTransform().inverted();
    const QRectF fb = frame.bounds();
    // A box's text is set around at most kMaxWrapObstacles objects in front of it, found among the next kMaxWrapCandidates: more would be a
    // page where every box wraps around every other, which costs the square of the page's objects for each box.
    int candidates = 0;
    std::function<void(const ItemPtr &)> consider = [&](const ItemPtr &o) {
        if (o->type() == ItemType::Group) {
            for (const auto &c : static_cast<GroupItem *>(o.get())->children) consider(c);
            return;
        }
        if (out.size() >= kMaxWrapObstacles || candidates >= kMaxWrapCandidates) return;
        ++candidates;
        ++g_wrapWork;
        if (o->id == frame.id || o->wrap.mode == Wrap::None) return;
        // A text box pushes this box's text aside only if its own frame
        // reaches into the text area; then the wrap distance widens the gap.
        // Publisher's designs butt boxes together, their distances (2.88 pt)
        // reaching past their insets (2.85): a name in a 12.7-pt-high box
        // lost its only line to a box beside it. A frame 0.5 pt into the text
        // area pushed nothing in Publisher's pictures, one 0.6 pt in did.
        if (o->type() == ItemType::Text && !o->bounds().adjusted(0.55, 0.55, -0.55, -0.55).intersects(fb.marginsRemoved(frame.insets))) return;
        const Wrap &w = o->wrap;
        ++g_wrapWork;
        QPainterPath pagePath;
        std::shared_ptr<const WrapRoom> room;
        QRectF pb;
        bool covers = false, rectPath = false;
        if (w.mode == Wrap::Square || w.mode == Wrap::TopBottom) {
            rectPath = true;
            QRectF b = o->bounds().adjusted(-w.left, -w.top, w.right, w.bottom);
            covers = b.contains(fb);
            if (w.mode == Wrap::TopBottom) { b.setLeft(-1e5); b.setRight(1e5); }
            pagePath.addRect(b);
            pb = pagePath.boundingRect();
        } else {
            // (The room round an object is made once in a pass, for all the boxes that the object is in front of, and only when one of them can reach it: what is known of it, how far it
            // reaches and its room or that it is a rectangle, is kept for the pass. Nothing is made by the path clipper: the room is segments, and the text asks it for spans.)
            const double d = wrapDistanceOf(w);
            const QTransform tr = o->transform();
            QString roomKey;
            if (cache && cache->inPass())
                roomKey = QStringLiteral("%1|%2,%3,%4,%5,%6,%7|%8").arg(o->id).arg(tr.m11()).arg(tr.m12()).arg(tr.m21()).arg(tr.m22()).arg(tr.dx()).arg(tr.dy()).arg(d);
            LayoutCache::WrapEntry entry = roomKey.isEmpty() ? LayoutCache::WrapEntry() : cache->passWrapRooms().value(roomKey);
            if (!entry.known) {
                entry.known = true;
                entry.reach = wrapReachOf(*o, w, tr);
            }
            bool reaches = entry.reach.adjusted(-(d + 1), -(d + 1), d + 1, d + 1).intersects(fb);
            if (reaches && !entry.rect && !entry.room) {
                entry.room = wrapRoomOf(doc, *o, w, tr, d, budget);
                entry.rect = !entry.room;   // (the budget has not enough left: a rectangle stands in for the outline)
                ++g_wrapWork;
            }
            if (!roomKey.isEmpty()) cache->passWrapRooms().insert(roomKey, entry);
            if (!reaches) return;
            if (entry.rect) {
                const QRectF b = o->bounds().adjusted(-wrapSide(w.left), -wrapSide(w.top), wrapSide(w.right), wrapSide(w.bottom));
                covers = b.contains(fb);
                pagePath.addRect(b);
                pb = b;
                rectPath = true;
            } else {
                room = entry.room;
                if (room->isEmpty()) return;
                pb = room->bounds();
                covers = room->covers(fb);
            }
        }
        if (!pb.intersects(fb)) return;
        // An object over the whole box never pushes its text aside, whatever
        // its wrap or fill (as Publisher draws a box under rectangles with
        // each wrap): designs frame text boxes with empty rectangles. The
        // box's text then sits at its top, whatever its vertical alignment.
        if (covers) {
            if (covered) *covered = true;
            return;
        }
        // (A rectangle's wall is the one rectangle, as the paginator's is: jp::wrapSideWall.)
        if (rectPath && w.side != Wrap::Both && w.mode != Wrap::TopBottom) {
            out << inv.map(QPolygonF(wrapSideWall(pb, fb, w.side == Wrap::LeftOnly, w.side == Wrap::Largest)));
            return;
        }
        // The side the text is kept to is a wall from the room's edge out to the page's: a rectangle with the room (the one obstacle).
        QRectF wall;
        if (w.side == Wrap::LeftOnly) wall = QRectF(pb.left(), pb.top(), 1e5, pb.height());
        else if (w.side == Wrap::RightOnly) wall = QRectF(-1e5, pb.top(), pb.right() + 1e5, pb.height());
        else if (w.side == Wrap::Largest) {
            const double leftSpace = pb.left() - fb.left(), rightSpace = fb.right() - pb.right();
            wall = leftSpace >= rightSpace ? QRectF(pb.left(), pb.top(), 1e5, pb.height()) : QRectF(-1e5, pb.top(), pb.right() + 1e5, pb.height());
        }
        if (room) {
            // (A frame that is not turned has the room moved, not copied: the rooms of a pass are shared by all its boxes.)
            const bool moved = inv.type() <= QTransform::TxTranslate;
            WrapObstacle ob(moved ? room : room->mapped(inv), wall.isValid() ? inv.map(QPolygonF(wall)) : QPolygonF());
            if (moved) ob.shift = QPointF(inv.dx(), inv.dy());
            out << ob;
        }
        else {
            out << inv.map(pagePath.toFillPolygon());
            if (rectPath && w.mode == Wrap::Square && o->type() == ItemType::Text) out.last().body = inv.map(QPolygonF(o->bounds())).boundingRect();
        }
    };
    for (int i = idx + 1; i < int(list->size()) && out.size() < kMaxWrapObstacles && candidates < kMaxWrapCandidates; ++i) consider((*list)[i]);
    return out;
}

LayoutEnv Renderer::layoutEnv(const Document &doc)
{
    LayoutEnv env;
    env.colors = doc.colors;
    env.fonts = doc.fonts;
    env.defaultTab = doc.defaultTabStop;
    env.slideLines = doc.slideText;
    env.symbolPictures = !doc.slideText;
    env.wordLines = doc.wordText;
    env.wordNoHang = doc.wordNoHang;
    env.wordSpaceSums = doc.wordSpaceSums;
    env.wordNoHangStop = doc.wordNoHangStop;
    env.wordNoNumberIndentStop = doc.wordNoNumberIndentStop;
    env.wordWholePointLines = doc.wordWholePointLines;
    env.wordNoLeading = doc.wordNoLeading;
    env.wordSpaceShrink = doc.wordSpaceShrink;
    env.revisionView = doc.revisionView;
    env.collapseEpoch = doc.collapseEpoch;
    env.wordWrapTrailSpaces = doc.wordWrapTrailSpaces;
    env.standIns = doc.wordStandIns;
    env.familyAliases = doc.fontAliases;
    // A slide's text has no ligatures (the presentation program applies none), wherever it is set: on the screen, on paper, and in a PDF, whose text
    // then names each letter and whose lines break where the screen's do.
    env.noLigatures = doc.slideText;
    return env;
}

// The outline of a box that is a shape with words in it (none for a plain box): its edited points up to a cap (past it the frame), else the library's shape.
static const int kMostBoxShapePoints = 2000;
static bool boxIsShape(const TextItem &t) { return !t.shape.isEmpty() || !t.customPath.isEmpty(); }
static QPainterPath boxOutline(const TextItem &t)
{
    const QSizeF size = t.rect.size();
    if (!t.customPath.isEmpty()) {
        QPainterPath frame;
        frame.addRect(QRectF(QPointF(0, 0), size));
        return t.customPath.elementCount() > kMostBoxShapePoints ? frame : t.customPath;
    }
    return shapePath(t.shape, size, t.adj);
}

// How far the outline's text area is inside the box's frame, on each side as the text is laid out (a box whose text is turned is laid out on its side).
static QMarginsF boxTextArea(const TextItem &t)
{
    const QMarginsF m = t.textAreaMargins();
    const double l = m.left(), top = m.top(), r = m.right(), b = m.bottom();
    if (!t.vertical) return QMarginsF(l, top, r, b);
    return t.turnedBack ? QMarginsF(b, l, top, r) : QMarginsF(top, r, b, l);
}

TextBody Renderer::bodyOf(const Document &doc, const TextItem &t)
{
    TextBody b;
    b.size = t.vertical ? QSizeF(t.rect.height(), t.rect.width()) : t.rect.size();
    b.vertical = t.vertical;
    b.turnedBack = t.turnedBack;
    b.insets = t.insets;
    b.insets += boxTextArea(t);
    // (A word processor's box has its text inside its insets alone: its line is drawn over the edge and takes no room from the text.)
    if (const double d = t.stroke.textShift(); d > 0 && !doc.wordText) b.insets += QMarginsF(d, d, d, d);
    b.columns = std::max(1, t.columns);
    b.gap = t.columnGap;
    b.valign = t.valign;
    b.hyphenate = t.hyphenate;
    b.hyphenZone = t.hyphenZone;
    b.runsOver = doc.slideText;
    b.noWrap = t.noWrap;
    b.centerBlock = t.centerBlock;
    return b;
}

TextBody Renderer::bodyOf(const Document &doc, const ShapeItem &s, QPointF *origin)
{
    // A slide's shape shows all its text, running out of the shape that is too small for it, and is not hyphenated; elsewhere the document's policy says whether a shape's
    // words are hyphenated and whether its Shrink is drawn (by the search a text box's are fitted by).
    BodyKind kind;
    kind.wordText = doc.wordText;
    kind.slideText = doc.slideText;
    kind.hyphenates = doc.shapesHyphenate();
    kind.shrinkDrawn = doc.shapesShrinkWords();
    return shapeBody(s, kind, origin);
}

FrameSpec Renderer::frameSpec(const Document &doc, const TextItem &t, int pageNumber, const RenderOptions &opt, LayoutCache *cache)
{
    FrameSpec s = bodyOf(doc, t).spec();
    s.outdentLimit = doc.setup.size.width();
    if (t.columns <= 1 && !t.vertical) s.rightRoom = t.rightRoom;
    s.noWrap = t.noWrap;
    s.centerBlock = t.centerBlock;
    // Baseline guides of the page's master (for "align text to baseline guides").
    const auto at = doc.find(t.id);
    const MasterPage *mp = at.page >= 0 ? doc.masterFor(*doc.pages[at.page]) : (!at.masterId.isEmpty() ? doc.master(at.masterId) : nullptr);
    if (mp && mp->grid.baseline > 1 && !t.vertical && std::abs(t.rotation) < 0.01) {
        s.baselineGrid = mp->grid.baseline;
        s.baselineOrigin = doc.setup.margins.top() + mp->grid.baselineOffset - t.rect.top();
    }
    // A slide's text doesn't wrap around objects: the presentation program lets them overlap.
    if (!t.vertical && !doc.slideText) {
        bool covered = false;
        s.obstacles = wrapObstacles(doc, t, &covered, cache);
        if (covered) s.valign = VAlign::Top;
    }
    const auto loc = doc.find(t.id);
    s.ctx.doc = &doc;
    s.ctx.pageNumber = loc.page >= 0 ? loc.page + 1 : pageNumber;
    s.ctx.pageCount = doc.pages.size();
    s.ctx.mergeRecord = opt.mergeRecord;
    if (opt.now.isValid()) s.ctx.now = opt.now;
    // For "next page" and "previous page" numbers: the linked boxes' pages.
    if (!t.nextId.isEmpty()) {
        const auto nl = doc.find(t.nextId);
        if (nl.page >= 0) s.ctx.nextPage = nl.page + 1;
    }
    if (TextItem *pf = doc.prevFrame(t.id)) {
        const auto pl = doc.find(pf->id);
        if (pl.page >= 0) s.ctx.prevPage = pl.page + 1;
    }
    if (t.continuedOn && !t.nextId.isEmpty()) {
        const auto nl = doc.find(t.nextId);
        s.ctx.continuedOnPage = nl.page + 1;
        s.insets.setBottom(s.insets.bottom() + 13);
    }
    if (t.continuedFrom) {
        if (TextItem *pf = doc.prevFrame(t.id)) s.ctx.continuedFromPage = doc.find(pf->id).page + 1;
        s.insets.setTop(s.insets.top() + 13);
    }
    return s;
}

static QString specSig(const FrameSpec &s, bool withClock)
{
    QString k = QStringLiteral("%1x%2|%3,%4,%5,%6|%7|%8|%9|%10;").arg(s.size.width()).arg(s.size.height()).arg(s.insets.left()).arg(s.insets.top())
                    .arg(s.insets.right()).arg(s.insets.bottom()).arg(s.columns).arg(s.gap).arg(int(s.valign)).arg(s.ctx.key(withClock));
    k += QStringLiteral("h%1,%2|b%3,%4;").arg(int(s.hyphenate)).arg(s.hyphenZone).arg(s.baselineGrid).arg(s.baselineOrigin);
    if (s.fitToShape) k += QLatin1Char('s');
    if (s.runsOver) k += QLatin1Char('r');
    if (s.noWrap) k += QLatin1Char('w');
    if (s.centerBlock) k += QLatin1Char('c');
    for (const auto &o : s.obstacles) {
        const QRectF b = o.boundingRect();
        // The points' sum too, so moving a point inside the same bounds re-wraps.
        k += QStringLiteral("o%1,%2,%3,%4,%5,%6").arg(b.x(), 0, 'f', 1).arg(b.y(), 0, 'f', 1).arg(b.width(), 0, 'f', 1).arg(b.height(), 0, 'f', 1).arg(o.room ? o.room->segments() : o.poly.size()).arg(o.signature(), 0, 'f', 1);
    }
    return k;
}

QString LayoutCache::fieldsKey(const Document &doc, const Story &story, const FieldContext &ctx)
{
    FieldNote &n = m_fields[story.serial];
    const int revision = story.doc->revision();
    if (n.revision != revision || n.notes != notesKey(n.fields.notes, &doc)) {
        n.fields = storyFields(story.doc.get(), &doc);
        n.revision = revision;
        n.notes = notesKey(n.fields.notes, &doc);
    }
    return fieldValuesKey(n.fields, ctx) + QString::number(n.notes);
}

namespace {
thread_local qint64 g_layoutsMade = 0;
}

qint64 LayoutCache::layoutsMadeForTest() { return g_layoutsMade; }

LayoutCache::FrameLayout LayoutCache::textFrame(const Document &doc, const TextItem &frame, int pageNumber, const RenderOptions &opt)
{
    FrameLayout out;
    const bool frameOnPage = doc.find(frame.id).page >= 0;
    const QString passKey = m_pass > 0 ? frame.id + (frameOnPage ? QString() : QStringLiteral("@") + QString::number(pageNumber)) : QString();
    if (m_pass > 0) {
        const auto seen = m_passFrames.constFind(passKey);
        if (seen != m_passFrames.constEnd()) return *seen;
    }
    QVector<TextItem *> chain = doc.chainOf(frame.id);
    // A text box set in text is on no page: it's a chain of its own.
    if (chain.isEmpty()) chain << const_cast<TextItem *>(&frame);
    const TextItem *head = chain.first();
    Story *story = doc.story(head->storyId);
    if (!story) return out;
    QVector<FrameSpec> specs;
    QString sig = QStringLiteral("%1/%2/").arg(story->serial).arg(story->doc->revision());
    for (int i = 0; i < chain.size(); ++i) {
        if (chain[i]->id == frame.id) out.frame = i;
        specs << Renderer::frameSpec(doc, *chain[i], pageNumber, opt, this);
        sig += specSig(specs.last(), false);
    }
    sig += fieldsKey(doc, *story, specs.first().ctx);
    LayoutEnv env = Renderer::layoutEnv(doc);
    sig += env.key();
    // A slide's text the presentation program shrank keeps the size it was given (its file says it) until it is edited here.
    const bool asStored = doc.slideText && chain.size() == 1 && head->autofit == TextItem::ShrinkOnOverflow && head->fitAsStored;
    const bool autofit = !asStored && chain.size() == 1 && (head->autofit == TextItem::BestFit || head->autofit == TextItem::ShrinkOnOverflow);
    if (autofit) sig += QStringLiteral("|fit%1%2").arg(int(head->autofit)).arg(head->fitAsStored ? "s" : "");
    if (asStored) sig += QStringLiteral("|stored%1,%2").arg(head->fitScale).arg(head->fitLineCut);
    // What is done about words that do not fit: text fits when none is left over and the box holds its lines (see framesOverflow).
    FitRule rule;
    if (asStored) {
        rule.kind = FitRule::AsStored;
        rule.scale = std::clamp(head->fitScale, 0.01, 1.0);
        rule.cut = std::clamp(head->fitLineCut, 0.0, 99.0);
    } else if (autofit) {
        if (doc.slideText && head->autofit == TextItem::ShrinkOnOverflow) {
            rule.kind = FitRule::Steps;
        } else {
            rule.kind = FitRule::Search;
            rule.upTo = head->autofit == TextItem::BestFit && !head->fitAsStored ? 8.0 : 1.0;
        }
    }
    const QString key = head->id + QStringLiteral("@") + (doc.find(head->id).page < 0 ? QString::number(pageNumber) : QString());
    Entry &e = m_entries[key];
    if (e.sig != sig || !e.layout) {
        ++g_layoutsMade;
        auto lay = std::make_shared<StoryLayout>();
        double scale = 1.0, cut = 0;
        buildFitted(*lay, story->doc.get(), specs, env, rule, &scale, &cut);
        if (rule.kind == FitRule::None) {
            // A box whose every line the objects in front pushed out is set as if there were none: Publisher's pictures show the text of such a box
            // (a word taller than the room above a frame set over the box's foot) where wrap alone would leave the box empty.
            if (!doc.wordText && chain.size() == 1 && !specs[0].obstacles.isEmpty() && lay->lineInfo(0).isEmpty() && !story->doc->toPlainText().trimmed().isEmpty()) {
                specs[0].obstacles.clear();
                if (specs[0].valign == VAlign::Bottom) specs[0].valign = VAlign::Top;   // (the pictures set a bottom-aligned box's text at its top; a centered box keeps its centering)
                lay->build(story->doc.get(), specs, env);
            }
        }
        e.sig = sig;
        e.layout = lay;
        e.fitScale = scale;
        e.fitCut = cut;
    }
    out.layout = e.layout.get();
    out.fitScale = e.fitScale;
    out.fitCut = e.fitCut;
    if (m_pass > 0) {
        // The chain's other boxes share this layout; a chain on pages is the same whatever page number is asked.
        if (doc.find(head->id).page >= 0)
            for (int i = 0; i < chain.size(); ++i)
                if (doc.find(chain[i]->id).page >= 0) {
                    FrameLayout one = out;
                    one.frame = i;
                    m_passFrames.insert(chain[i]->id, one);
                }
        m_passFrames.insert(passKey, out);
    }
    return out;
}

const StoryLayout *LayoutCache::bodyBox(const Document &doc, const QString &storyId, const FrameSpec &spec, const QString &key, const FitRule &rule, double *fitScale, double *fitCut)
{
    Story *story = doc.story(storyId);
    if (!story) return nullptr;
    LayoutEnv env = Renderer::layoutEnv(doc);
    FitRule use = rule;
    // (A rule that stores no fit is the words at their size, not at a scale an earlier rule left in the environment.)
    if (use.kind == FitRule::None) use.kind = FitRule::AsStored, use.scale = 1.0, use.cut = 0;
    if (use.kind == FitRule::AsStored) {
        env.fontScale = use.scale;
        env.lineCut = use.cut;
    }
    const QString sig = QStringLiteral("%1/%2/").arg(story->serial).arg(story->doc->revision()) + (use.kind == FitRule::Steps ? QStringLiteral("fit/") : use.kind == FitRule::Search ? QStringLiteral("search%1/").arg(use.upTo) : QString()) + specSig(spec, false)
                        + fieldsKey(doc, *story, spec.ctx) + env.key();
    Entry &e = m_entries[key + QStringLiteral("#") + storyId];
    if (e.sig != sig || !e.layout) {
        e.layout = std::make_shared<StoryLayout>();
        e.fitScale = 1.0;
        e.fitCut = 0;
        buildFitted(*e.layout, story->doc.get(), {spec}, env, use, &e.fitScale, &e.fitCut);
        e.sig = sig;
    }
    if (fitScale) *fitScale = e.fitScale;
    if (fitCut) *fitCut = e.fitCut;
    return e.layout.get();
}

const StoryLayout *LayoutCache::storyBox(const Document &doc, const QString &storyId, const FrameSpec &spec, const QString &key, double fitScale, double lineCut)
{
    FitRule rule;
    rule.kind = FitRule::AsStored;
    rule.scale = fitScale;
    rule.cut = lineCut;
    return bodyBox(doc, storyId, spec, key, rule);
}

const StoryLayout *LayoutCache::storyBoxFit(const Document &doc, const QString &storyId, const FrameSpec &spec, const QString &key, double *fitScale, double *fitCut)
{
    FitRule rule;
    rule.kind = FitRule::Steps;
    return bodyBox(doc, storyId, spec, key, rule, fitScale, fitCut);
}

// ---------- silhouettes ----------
namespace {
// Douglas-Peucker: drop points closer than tol to the line between neighbors.
void simplifyRun(const QPolygonF &in, int a, int b, double tol, QVector<bool> &keep)
{
    if (b <= a + 1) return;
    const QPointF p = in[a], q = in[b];
    const QPointF d = q - p;
    const double len = std::hypot(d.x(), d.y());
    double best = -1;
    int bi = -1;
    for (int i = a + 1; i < b; ++i) {
        const QPointF r = in[i] - p;
        const double dist = len < 1e-9 ? std::hypot(r.x(), r.y()) : std::abs(d.x() * r.y() - d.y() * r.x()) / len;
        if (dist > best) { best = dist; bi = i; }
    }
    if (best > tol) {
        keep[bi] = true;
        simplifyRun(in, a, bi, tol, keep);
        simplifyRun(in, bi, b, tol, keep);
    }
}

QPolygonF convexHull(QPolygonF pts)
{
    std::sort(pts.begin(), pts.end(), [](const QPointF &a, const QPointF &b) { return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y()); });
    if (pts.size() < 3) return pts;
    auto cross = [](const QPointF &o, const QPointF &a, const QPointF &b) { return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x()); };
    QPolygonF h(2 * pts.size());
    int k = 0;
    for (int i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    for (int i = pts.size() - 2, t = k + 1; i >= 0; --i) {
        while (k >= t && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    h.resize(k - 1);
    return h;
}
} // namespace

QPolygonF Renderer::defaultWrapPolygon(const Document &doc, const Item &it)
{
    const QPainterPath path = silhouette(doc, it);
    const QList<QPolygonF> polys = path.toFillPolygons();
    QPolygonF poly;
    if (polys.size() == 1) {
        poly = polys.first();
    } else {
        // Several pieces (Text Art letters, groups): wrap around all of them.
        QPolygonF all;
        for (const QPolygonF &p : polys) all += p;
        poly = convexHull(all);
    }
    if (poly.size() > 1 && poly.first() == poly.last()) poly.removeLast();
    if (poly.size() < 3) return QPolygonF(QRectF(QPointF(0, 0), it.rect.size()));
    // Simplify until a handful of points remain, so each is easy to grab.
    const double diag = std::hypot(it.rect.width(), it.rect.height());
    for (double tol = diag * 0.012; ; tol *= 1.5) {
        QPolygonF closed = poly;
        closed << poly.first();
        QVector<bool> keep(closed.size(), false);
        keep.first() = keep.last() = true;
        simplifyRun(closed, 0, closed.size() - 1, tol, keep);
        QPolygonF out;
        for (int i = 0; i < closed.size() - 1; ++i)
            if (keep[i]) out << closed[i];
        if (out.size() <= 24 || tol > diag) return out.size() >= 3 ? out : poly;
    }
}

// What makes a Text Art's outline: its text, font, and transform, and its size.
static QString textArtKey(const TextArtItem &w)
{
    QJsonObject o = w.toJson();
    o.remove("id"); o.remove("rect"); o.remove("fill"); o.remove("stroke"); o.remove("fx"); o.remove("wrap"); o.remove("rot");
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)) + QStringLiteral("%1x%2").arg(w.rect.width()).arg(w.rect.height());
}

static thread_local qint64 g_outlinesMade = 0, g_picturesMade = 0;
qint64 Renderer::textArtOutlinesMadeForTest() { return g_outlinesMade; }
qint64 Renderer::textArtPicturesMadeForTest() { return g_picturesMade; }

QPainterPath Renderer::textArtOutline(const TextArtItem &w)
{
    // (Kept by what they cost, in elements of the path: a few long texts, or many short ones.)
    jp::threadcheck::guiOnlyCache();
    static QCache<QString, QPainterPath> cache(40000);
    const QString key = textArtKey(w);
    if (QPainterPath *p = cache.object(key)) return *p;
    ++g_outlinesMade;
    QPainterPath path = textArtPath(w, w.rect.size());
    cache.insert(key, new QPainterPath(path), 1 + int(path.elementCount() / 8));
    return path;
}

// An equation shown Linear: the line it is typed in (UnicodeMath), as one run of normal text; the markup itself when it has no such line.
static QByteArray linearFormMarkupMade(const QByteArray &markup)
{
    const QString text = office::wml::equationToUnicodeMath(markup);
    if (text.isEmpty()) return markup;
    return "<m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:r><m:rPr><m:nor/></m:rPr><m:t xml:space=\"preserve\">" + text.toHtmlEscaped().toUtf8() + "</m:t></m:r></m:oMath>";
}

static std::atomic<qint64> g_linearFormsMade{0};
qint64 Renderer::linearFormsMadeForTest() { return g_linearFormsMade.load(); }

static QByteArray linearFormMarkup(const QByteArray &markup)
{
    // (Read and printed once for each markup: painting, hit tests, and export ask again and again. The markup is the key; a few hundred are kept.)
    static QMutex lock;
    static QCache<QByteArray, QByteArray> cache(256);
    {
        QMutexLocker hold(&lock);
        if (const QByteArray *kept = cache.object(markup)) return *kept;
    }
    ++g_linearFormsMade;
    const QByteArray made = linearFormMarkupMade(markup);
    QMutexLocker hold(&lock);
    cache.insert(markup, new QByteArray(made), 1);
    return made;
}

QPainterPath Renderer::equationOutline(const EquationItem &w, QSizeF *natural)
{
    const auto laid = office::wml::equationShapeCached(w.linearForm ? linearFormMarkup(w.markup) : w.markup, w.size);
    if (natural) *natural = laid ? laid->box.size() : QSizeF();
    if (!laid || w.rect.isEmpty()) return QPainterPath();
    // The equation keeps its proportions in a frame of any shape: as large as fits, in the middle.
    const double k = std::min(w.rect.width() / laid->box.width(), w.rect.height() / laid->box.height());
    QTransform t;
    t.translate((w.rect.width() - laid->box.width() * k) / 2, (w.rect.height() - laid->box.height() * k) / 2);
    t.scale(k, k);
    return t.map(laid->path);
}

QPainterPath Renderer::silhouette(const Document &doc, const Item &it)
{
    const QSizeF sz = it.rect.size();
    QPainterPath p;
    switch (it.type()) {
    case ItemType::Shape: {
        const auto &s = static_cast<const ShapeItem &>(it);
        p = s.customPath.isEmpty() ? shapePath(s.shape, sz, s.adj) : s.customPath;
        break;
    }
    case ItemType::Picture: {
        const auto &pic = static_cast<const PictureItem &>(it);
        p = shapePath(pic.maskShape, sz);
        break;
    }
    case ItemType::TextArt: p = textArtOutline(static_cast<const TextArtItem &>(it)); break;
    case ItemType::Text:
        if (boxIsShape(static_cast<const TextItem &>(it))) p = boxOutline(static_cast<const TextItem &>(it));
        else p.addRect(QRectF(QPointF(0, 0), sz));
        break;
    case ItemType::Line: {
        const auto &l = static_cast<const LineItem &>(it);
        const QPainterPath lp = l.path().translated(-l.rect.topLeft());
        // (A path of more than kMostWrapPathElements elements is its rectangle: the stroker is not run on what a file holds without a limit.)
        if (lp.elementCount() > kMostWrapPathElements) {
            const double half = std::max(2.0, l.stroke.width) / 2;
            p.addRect(lp.controlPointRect().adjusted(-half, -half, half, half));
            break;
        }
        QPainterPathStroker st;
        st.setWidth(std::max(2.0, l.stroke.width));
        p = st.createStroke(lp);
        break;
    }
    default: p.addRect(QRectF(QPointF(0, 0), sz)); break;
    }
    Q_UNUSED(doc);
    return p;
}

// ---------- pictures ----------
// A picture's recoloring of one color (0-255 a channel), as the picture
// settings dialog offers it.
static void recolorRgb(PictureItem::Recolor kind, const QColor &tint, double &r, double &g, double &b, double whiteFrom = 0.5)
{
    const double lum = 0.299 * r + 0.587 * g + 0.114 * b;
    switch (kind) {
    case PictureItem::Grayscale: r = g = b = lum; break;
    case PictureItem::Sepia: { const double tr = 0.393 * r + 0.769 * g + 0.189 * b, tg = 0.349 * r + 0.686 * g + 0.168 * b, tb = 0.272 * r + 0.534 * g + 0.131 * b; r = tr; g = tg; b = tb; break; }
    case PictureItem::Washout: r = 255 - (255 - r) * 0.25 + 30; g = 255 - (255 - g) * 0.25 + 30; b = 255 - (255 - b) * 0.25 + 30; break;
    case PictureItem::BlackWhite: r = g = b = lum >= whiteFrom * 256 ? 255 : 0; break;
    case PictureItem::ColorTint: {
        const double k = 1 - std::clamp(lum, 0.0, 255.0) / 255.0;
        r = 255 + (tint.red() - 255) * k; g = 255 + (tint.green() - 255) * k; b = 255 + (tint.blue() - 255) * k;
        break;
    }
    default: break;
    }
}

// Whether a PNG file has an ICC profile (an iCCP chunk before its pixels).
static bool pngHasProfile(const QByteArray &png)
{
    qsizetype pos = 8;
    while (pos + 12 <= png.size()) {
        const quint32 length = qFromBigEndian<quint32>(png.constData() + pos);
        const QByteArray type = png.mid(pos + 4, 4);
        if (type == "iCCP") return true;
        if (type == "IDAT" || type == "IEND") return false;
        pos += 12 + qsizetype(length);
    }
    return false;
}

// (256 MB: 64 megapixels at 4 bytes a pixel.)
static QCache<QString, QImage> &scaledCopies()
{
    constexpr int kMostScaledCopyKb = 256 * 1024;
    static QCache<QString, QImage> cache(kMostScaledCopyKb);   // KB
    return cache;
}

void Renderer::clearScaledCopiesForTest()
{
    jp::threadcheck::guiOnlyCache();
    scaledCopies().clear();
}

QImage Renderer::processedImage(const Document &doc, const PictureItem &pic, const QSizeF &deviceSize, const QSizeF &exactSize, const QColor &removalTint, bool waitForFilters)
{
    jp::threadcheck::guiOnlyCache();
    // The scaled and adjusted copies of pictures, kept up to kMostScaledCopyKb in all (256 MB: 64 megapixels at 4 bytes a pixel), the one used longest ago going first. A copy is named by the
    // picture's bytes, not by its id in a document (a page of a long text document is a document of its own, made again each time), and by the size it was made for (zoom, level, and print each get theirs).
    QCache<QString, QImage> &cache = scaledCopies();
    const auto stored = doc.images.constFind(pic.imageId);
    const QString ident = stored != doc.images.cend() && !stored->bytes.isEmpty() ? QString::fromLatin1(stored->contentKey().toHex()) : pic.imageId;
    const QSize knownSize = stored != doc.images.cend() && stored->pixelSize.isValid() ? stored->pixelSize : QSize();
    // (The picture's size is known from its header, so a copy made before is found without decoding the picture again.)
    const auto keyFor = [&](const QColor &tintFor, bool removedFor, int levelOf, const QSize &shownOf) {
        return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9x%10").arg(ident).arg(pic.brightness).arg(pic.contrast).arg(int(pic.recolor))
                   .arg(pic.recolorColor.resolve(doc.colors).name()).arg(pic.hasTransparentColor ? pic.transparentColor.name() : QString())
                   .arg(levelOf).arg(doc.colors.c[0].name()).arg(shownOf.width()).arg(shownOf.height()) +
               (removedFor ? QLatin1Char('|') + pic.removal.key() + (tintFor.isValid() ? tintFor.name(QColor::HexArgb) : QString()) : QString());
    };
    const auto levelFor = [&](const QSizeF &levelSize, int width) {
        int found = 0;
        if (levelSize.isValid() && levelSize.width() > 0) {
            double w = width;
            while (w / 2 >= levelSize.width() * 1.5 && w / 2 >= 64) { w /= 2; ++found; }
        }
        return found;
    };
    const auto shownFor = [&](int width, int height, int levelOf) {
        QSize out;
        if (exactSize.isValid() && exactSize.width() > 0 && exactSize.height() > 0) {
            out = QSize(std::max(1, qRound(exactSize.width())), std::max(1, qRound(exactSize.height())));
            if (out.width() * 1.05 >= (width >> levelOf) || out.height() * 1.05 >= (height >> levelOf) || qint64(out.width()) * out.height() > 16'000'000) out = QSize();
        }
        return out;
    };
    // (A slide's picture is changed in other ways than a publication's, whatever its effects: the same bytes in one and in the other are two copies.)
    const auto effectsKeyFor = [&](bool slideFor, const QVector<BlipEffect> &fx) { return (slideFor ? QStringLiteral("s") : QStringLiteral("p")) + (fx.isEmpty() ? QString() : blipEffectsKey(fx)); };
    const bool slideKnown = doc.slidePictures && (pic.recolor == PictureItem::NoRecolor || pic.recolor == PictureItem::Grayscale || pic.recolor == PictureItem::BlackWhite);
    if (knownSize.isValid()) {
        const QVector<BlipEffect> fx = slideKnown ? pic.colorEffects() : pic.blipEffects;
        const bool removedKnown = pic.removal.isValid() && pic.removal.source == knownSize;
        const bool tintedKnown = removedKnown && removalTint.isValid();
        const QSizeF levelSizeKnown = deviceSize.isValid() && deviceSize.width() > 0 ? deviceSize : exactSize;
        const int levelKnown = levelFor(levelSizeKnown, knownSize.width());
        const QString early = keyFor(tintedKnown ? removalTint : QColor(), removedKnown, levelKnown, shownFor(knownSize.width(), knownSize.height(), levelKnown)) + QLatin1Char('|') + effectsKeyFor(slideKnown, fx);
        if (QImage *c = cache.object(early)) return *c;
    }
    QImage src = doc.image(pic.imageId);
    if (src.isNull()) return src;
    // (A removal made for a picture of another size is not used.)
    const bool removed = pic.removal.isValid() && pic.removal.source == src.size();
    const bool tinted = removed && removalTint.isValid();
    // A slide's picture is changed as the presentation program changes it (PictureItem::colorEffects), all at once and in the pixels of the
    // picture itself, before it is made smaller (a color picked out is picked out where it is exact), and once for the picture and its changes,
    // however many sizes it is shown at. A publication's, and the Sepia, Washout,
    // and tint recolors only it has, are changed as Publisher changes them, below.
    const bool slide = doc.slidePictures && (pic.recolor == PictureItem::NoRecolor || pic.recolor == PictureItem::Grayscale || pic.recolor == PictureItem::BlackWhite);
    const QVector<BlipEffect> effects = slide ? pic.colorEffects() : pic.blipEffects;
    // Pick a resolution level: never more than ~1.5x what is shown (screen only).
    int level = levelFor(deviceSize.isValid() && deviceSize.width() > 0 ? deviceSize : exactSize, src.width());
    // Shrinking by up to three times, drawing a pixel from a few of those it
    // covers dropped thin strokes: the picture is made the size shown, as
    // Publisher shows it (not for one that would be huge).
    const QSize shown = shownFor(src.width(), src.height(), level);
    const QString key = keyFor(tinted ? removalTint : QColor(), removed, level, shown);
    const QString effectsKey = effectsKeyFor(slide, effects);
    if (QImage *c = cache.object(key + QLatin1Char('|') + effectsKey)) return *c;
    // What the filters come to is kept under the picture's own name (its id and size, and what is done to it before them: a removal, a profile), not under the pixels they are given, which
    // a removal or a profile makes again each time the picture is drawn.
    // The picture's own name is its file's bytes and size (as an edit that worked the filters out first names it: blipSourceKey), so that what the edit made is what the next draw finds.
    const QByteArray fileBytes = doc.images.value(pic.imageId).bytes;
    const QString filterSource = (fileBytes.isEmpty() ? QStringLiteral("%1|%2x%3|%4").arg(pic.imageId).arg(src.width()).arg(src.height()).arg(QString::number(src.cacheKey()))
                                                      : blipSourceKey(fileBytes, src.size(), slide)) + (removed && !tinted ? QLatin1Char('|') + pic.removal.key() : QString());
    bool filtersPending = false;
    const auto filtered = [&](const QImage &im) {
        const QVector<BlipEffect> filters = blipFilters(effects);
        if (waitForFilters) return blipAdjusted(im, filters, nullptr, filterSource);
        bool pending = false;
        const QImage out = blipAdjustedLater(im, filters, filterSource, &pending);
        filtersPending = filtersPending || pending;
        // What hides a picture is never drawn as the picture it hides: a flat patch of its color stands in until the work is done.
        if (pending && blipFiltersHide(filters)) return pictureFxFlatPatch(im);
        return out;
    };
    // The background taken off the picture is clear before anything else changes the picture.
    if (removed && !tinted && !slide) src = applyBackgroundRemoval(src, pic.removal);
    // The picture filters (sharpen, temperature, artistic effects) work on the picture itself, not on the size it is drawn at, so that it looks the same at every zoom and in print; the
    // copy they work on is made smaller when the picture is large, and it is not made smaller again to the level above.
    const QSize beforeFilters = src.size();
    if (!slide && !blipFilters(effects).isEmpty()) src = filtered(src);
    if (slide) {
        // A PNG file's profile of its own (a screen's, most often) makes its numbers colors of that profile, which the presentation program
        // draws as screen colors. (A profile worked out from the gamma and primaries a file names is not one: the program leaves those out.)
        const QColorSpace profile = src.colorSpace();
        const ImageData data = doc.images.value(pic.imageId);
        if (profile.isValid() && profile != QColorSpace(QColorSpace::SRgb) && data.format == QLatin1String("png") && pngHasProfile(data.bytes))
            src = src.convertedToColorSpace(QColorSpace(QColorSpace::SRgb));
        if (removed && !tinted) src = applyBackgroundRemoval(src, pic.removal);
        src = blipFilters(effects).isEmpty() ? src : filtered(src);
        src = blipAdjusted(src, blipColorEffects(effects));
    }
    if (src.size() != beforeFilters) level = 0;
    QImage img = level ? src.scaledToWidth(std::max(1, src.width() >> level), Qt::SmoothTransformation) : src;
    if (!shown.isEmpty()) img = img.scaled(shown, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const bool adjust = !slide && (pic.brightness || pic.contrast || pic.recolor || pic.hasTransparentColor);
    // A picture of more than sixteen million pixels is made smaller before each of its pixels is changed (a color keyed out, a recolor): that took seconds and hundreds of megabytes of a
    // picture a page draws at a few hundred pixels across, where it is drawn with no size to go by (a PDF).
    constexpr qint64 kMostAdjusted = 16'000'000;
    if (adjust && qint64(img.width()) * img.height() > kMostAdjusted) {
        const double k = std::sqrt(double(kMostAdjusted) / (double(img.width()) * img.height()));
        img = img.scaled(std::max(1, int(img.width() * k)), std::max(1, int(img.height() * k)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    if (adjust) {
        img = img.convertToFormat(QImage::Format_ARGB32);
        const double bright = pic.brightness * 2.55;
        const double cf = (100.0 + pic.contrast) / 100.0;
        const QColor tint = pic.recolorColor.resolve(doc.colors);
        const QRgb tc = pic.transparentColor.rgb();
        for (int y = 0; y < img.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                QRgb c = line[x];
                int a = qAlpha(c);
                if (pic.hasTransparentColor && std::abs(qRed(c) - qRed(tc)) < 10 && std::abs(qGreen(c) - qGreen(tc)) < 10 && std::abs(qBlue(c) - qBlue(tc)) < 10) a = 0;
                double r = qRed(c), g = qGreen(c), b = qBlue(c);
                r = (r - 128) * cf * cf + 128 + bright;
                g = (g - 128) * cf * cf + 128 + bright;
                b = (b - 128) * cf * cf + 128 + bright;
                recolorRgb(pic.recolor, tint, r, g, b);
                line[x] = qRgba(std::clamp(int(r), 0, 255), std::clamp(int(g), 0, 255), std::clamp(int(b), 0, 255), a);
            }
        }
    }
    if (!slide && !effects.isEmpty()) img = applyBlipEffects(img, blipColorEffects(effects));
    if (tinted) img = tintBackgroundRemoval(img, pic.removal, removalTint);
    // (a picture drawn while its filters are being worked out is drawn as it is for now, and not kept)
    if (!filtersPending) cache.insert(key + QLatin1Char('|') + effectsKey, new QImage(img), std::max<qsizetype>(1, img.sizeInBytes() / 1024));
    return img;
}

static void drawPlaceholderIcon(QPainter *p, const QRectF &r)
{
    const double s = std::min(r.width(), r.height()) * 0.28;
    if (s < 6) return;
    const QRectF ic(r.center().x() - s / 2, r.center().y() - s * 0.4, s, s * 0.8);
    p->setPen(QPen(QColor(150, 150, 150), std::max(0.75, s / 20)));
    p->setBrush(Qt::NoBrush);
    p->drawRoundedRect(ic, s * 0.06, s * 0.06);
    QPainterPath m;
    m.moveTo(ic.left() + s * 0.1, ic.bottom() - s * 0.1);
    m.lineTo(ic.left() + s * 0.38, ic.top() + s * 0.38);
    m.lineTo(ic.left() + s * 0.58, ic.top() + s * 0.58);
    m.lineTo(ic.left() + s * 0.72, ic.top() + s * 0.46);
    m.lineTo(ic.right() - s * 0.1, ic.bottom() - s * 0.1);
    p->drawPath(m);
    p->drawEllipse(QPointF(ic.right() - s * 0.25, ic.top() + s * 0.22), s * 0.07, s * 0.07);
}

// The words under the placeholder of a drawing that takes more than a drawing may to draw (the picture is kept in the publication as it is).
bool tooComplexNoteFits(const QRectF &frame, const QFontMetricsF &fm, double perUnit, const QString &text, QRectF *where)
{
    const double s = std::min(frame.width(), frame.height()) * 0.28;
    QRectF box(frame.left() + 3, frame.center().y() + s * 0.5, std::max(1.0, frame.width() - 6), std::max(1.0, frame.height() * 0.4));
    box.setBottom(std::max(box.top() + 1, std::min(box.bottom(), frame.bottom())));   // (never below the frame)
    if (where) *where = box;
    if (s < 6 || perUnit <= 0) return false;
    // (the words wrap at the spaces, and a word wider than the box is not broken: they fit when they all lie in the box, which is cut to the frame)
    const QRectF need = fm.boundingRect(QRectF(0, 0, box.width() * perUnit, 1e6), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text);
    return need.width() <= box.width() * perUnit + 0.5 && need.height() <= box.height() * perUnit;
}

static void drawTooComplexNote(QPainter *p, const QRectF &r)
{
    const double s = std::min(r.width(), r.height()) * 0.28;
    if (s < 6) return;
    QFont f = p->font();
    f.setPointSizeF(std::clamp(s * 0.3, 3.0, 14.0));
    const QString text = QCoreApplication::translate("Renderer", "This picture is too complex to draw.");
    // (in the units the picture is drawn in: the metrics are the device's)
    const double perUnit = std::sqrt(std::fabs(p->transform().determinant()));
    QRectF box;
    // Words that do not fit are left out whole: a small frame shows its mark alone, not letters cut off at its edge.
    if (!tooComplexNoteFits(r, QFontMetricsF(f, p->device()), perUnit, text, &box)) return;
    p->save();
    p->setFont(f);
    p->setPen(QColor(110, 110, 110));
    p->drawText(box, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text);
    p->restore();
}

// The placeholder in a picture's place: its frame in gray, the picture mark, and (for one too complex to draw) the words.
static void drawTooComplexPlaceholder(QPainter *p, const QRectF &r, const QPainterPath &mask)
{
    p->fillPath(mask, QColor(236, 236, 236));
    drawPlaceholderIcon(p, r);
    drawTooComplexNote(p, r);
}

// ---------- arrows ----------
static QPainterPath arrowHead(Arrow type, const QPointF &tip, const QPointF &from, double lineW, int size, double *inset)
{
    QPainterPath p;
    *inset = 0;
    if (type == Arrow::None) return p;
    const double len = std::max(4.0, lineW * (2.5 + size * 1.25)), wid = len * 0.8;
    const QPointF d = tip - from;
    const double L = std::hypot(d.x(), d.y());
    if (L < 0.01) return p;
    const QPointF u = d / L, n(-u.y(), u.x());
    const QPointF base = tip - u * len;
    switch (type) {
    case Arrow::Triangle: p.addPolygon(QPolygonF({tip, base + n * wid / 2, base - n * wid / 2, tip})); *inset = len * 0.9; break;
    case Arrow::Open: p.moveTo(base + n * wid / 2); p.lineTo(tip); p.lineTo(base - n * wid / 2); *inset = 0; break;
    case Arrow::Stealth: p.addPolygon(QPolygonF({tip, base + n * wid / 2, tip - u * len * 0.6, base - n * wid / 2, tip})); *inset = len * 0.55; break;
    case Arrow::Diamond: p.addPolygon(QPolygonF({tip + u * len * 0.0, tip - u * len / 2 + n * wid / 2, tip - u * len, tip - u * len / 2 - n * wid / 2, tip})); *inset = len * 0.5; break;
    case Arrow::Oval: p.addEllipse(tip - u * len / 2, len / 2, wid / 2); *inset = len * 0.5; break;
    default: break;
    }
    return p;
}

static void paintLine(QPainter *p, const PaintContext &ctx, const LineItem &l)
{
    const ColorScheme &cs = ctx.doc->colors;
    // Each arrowhead points along the route's end: from the nearest other
    // point of the route (a corner, or a curve's control point).
    QVector<QPointF> pts = l.routePoints();
    auto toward = [&](int from, int step) {
        for (int i = from + step; i >= 0 && i < pts.size(); i += step)
            if (QLineF(pts[from], pts[i]).length() > 0.01) return pts[i];
        return pts[from];
    };
    const QPointF a = pts.first(), b = pts.last();
    const QPointF fromA = toward(0, 1), fromB = toward(int(pts.size()) - 1, -1);
    double inA = 0, inB = 0;
    const QPainterPath ha = arrowHead(l.stroke.startArrow, a, fromA, l.stroke.width, l.stroke.startSize, &inA);
    const QPainterPath hb = arrowHead(l.stroke.endArrow, b, fromB, l.stroke.width, l.stroke.endSize, &inB);
    // The line stops short where a filled arrowhead covers its end.
    auto pull = [](QPointF &end, const QPointF &next, double by) {
        const QPointF d = next - end;
        const double L = std::hypot(d.x(), d.y());
        if (L > 0.01) end += d / L * std::min(by, L / 2);
    };
    pull(pts.first(), fromA, inA);
    pull(pts.last(), fromB, inB);
    QPainterPath path(pts.first());
    if (l.route == LineItem::Curved && pts.size() == 4) path.cubicTo(pts[1], pts[2], pts[3]);
    else for (int i = 1; i < pts.size(); ++i) path.lineTo(pts[i]);
    Renderer::strokePath(p, path, l.stroke, cs, wholePixelsFor(ctx) ? Renderer::Snap::Edges : Renderer::Snap::Off);
    QPen pen = l.stroke.pen(cs);
    pen.setStyle(Qt::SolidLine);
    pen.setJoinStyle(Qt::MiterJoin);
    for (const auto *h : {&ha, &hb}) {
        if (h->isEmpty()) continue;
        if (h == &ha ? l.stroke.startArrow == Arrow::Open : l.stroke.endArrow == Arrow::Open) p->strokePath(*h, pen);
        else p->fillPath(*h, pen.brush());
    }
}

// ---------- item content ----------
// Objects set in a story's text, where its layout put them in this frame
// (in the same coordinates as the text).
static void paintInlineObjects(QPainter *p, const PaintContext &ctx, const StoryLayout &lay, int frame)
{
    // A text box in text can hold objects too, but a damaged file can set a
    // box in its own story: a few levels, then no deeper.
    static thread_local int depth = 0;
    if (depth >= 3) return;
    ++depth;
    for (const auto &ob : lay.inlineObjects()) {
        if (ob.frame != frame) continue;
        const ItemPtr it = Item::fromJsonAny(QJsonDocument::fromJson(ob.json.toUtf8()).object());
        // The layout keeps sizes sane; an object it had to change isn't drawn.
        if (!it || std::abs(it->rect.width() - ob.rect.width()) > 0.01 || std::abs(it->rect.height() - ob.rect.height()) > 0.01) continue;
        it->moveBy(ob.rect.left() - it->rect.left(), ob.rect.top() - it->rect.top());
        const bool marked = ctx.markInline && depth == 1;
        if (marked) ctx.markInline(p, *it, true);
        Renderer::paintItem(p, ctx, *it);
        if (marked) ctx.markInline(p, *it, false);
    }
    --depth;
}

static void paintText(QPainter *p, const PaintContext &ctx, const TextItem &t)
{
    const QRectF r(QPointF(0, 0), t.rect.size());
    const ColorScheme &cs = ctx.doc->colors;
    const bool shaped = boxIsShape(t);
    const QPainterPath outline = shaped ? boxOutline(t) : QPainterPath();
    if (!t.fill.isNone() && drawsInk(ctx.opt, InkKind::Fill)) {
        if (!shaped) fillSlideRect(p, wholePixelsFor(ctx), r, viewBrush(ctx, t.fill.brush(r, cs, lookupFor(*ctx.doc))));
        else if (const ShapeDef *def = shapeDef(t.shape); !(def && def->open && t.customPath.isEmpty())) p->fillPath(outline, viewBrush(ctx, t.fill.brush(outline.boundingRect(), cs, lookupFor(*ctx.doc))));
    }
    const LayoutCache::FrameLayout fl = ctx.cache->textFrame(*ctx.doc, t, ctx.pageNumber, ctx.opt);
    if (fl.layout && fl.frame >= 0 && drawsInk(ctx.opt, InkKind::Text)) {
        PaintOptions po;
        po.shadeFields = ctx.opt.shadeFields;
        po.showSpecial = ctx.opt.showSpecial;
        po.specialKinds = ctx.opt.specialKinds;
        po.output = ctx.opt.textOutput;
        po.plainLinesOnly = ctx.opt.plainLinesOnly;
        const QVector<TextItem *> chain = ctx.doc->chainOf(t.id);
        const QString sid = chain.isEmpty() ? t.storyId : chain.first()->storyId;
        if (ctx.opt.editStory == sid) { po.selFrom = ctx.opt.selFrom; po.selTo = ctx.opt.selTo; po.selMore = ctx.opt.selMore; }
        if (ctx.markBlock) po.markBlock = [&](QPainter *pp, int position, double top, bool opens) { ctx.markBlock(pp, t, position, top, opens); };
        if (ctx.opt.misspelled.contains(sid)) { po.showSpelling = true; po.misspelled = ctx.opt.misspelled.value(sid); }
        if (ctx.opt.grammar.contains(sid)) po.grammar = ctx.opt.grammar.value(sid);
        if (ctx.opt.found.contains(sid)) po.found = ctx.opt.found.value(sid);
        p->save();
        double upX = 1, upY = 1;
        if (t.wordsTakeBack(&upX, &upY)) {
            // (The box is mirrored but its words are not, or only turned half way round: they are set back about the middle of their room, so that they sit in the room the flip puts the outline's text area in.)
            const QPointF c = t.textRoom().center();
            p->translate(c);
            p->scale(upX, upY);
            p->translate(-c);
        }
        if (t.vertical) {
            if (t.turnedBack) {
                p->translate(0, r.height());
                p->rotate(-90);
            } else {
                p->translate(r.width(), 0);
                p->rotate(90);
            }
        }
        if (ctx.aroundText) ctx.aroundText(p, t, *fl.layout, fl.frame, [&](QPainter *pp) { fl.layout->paint(pp, fl.frame, po); });
        else fl.layout->paint(p, fl.frame, po);
        paintInlineObjects(p, ctx, *fl.layout, fl.frame);
        p->restore();
        // Continued notices.
        const FrameSpec spec = Renderer::frameSpec(*ctx.doc, t, ctx.pageNumber, ctx.opt, ctx.cache);
        QFont nf(ctx.doc->fonts.body);
        nf.setPointSizeF(8 * fontPointFactor());
        nf.setItalic(true);
        const QFontMetricsF nfm(nf);
        p->setPen(cs.slot(Main));
        if (spec.ctx.continuedOnPage > 0) {
            const QString s = spec.ctx.resolve("conton");
            drawPlainText(p, QPointF(r.width() - t.insets.right() - nfm.horizontalAdvance(s), r.height() - t.insets.bottom() - 6 + (nfm.ascent() - nfm.descent()) / 2), nf, s);
        }
        if (spec.ctx.continuedFromPage > 0)
            drawPlainText(p, QPointF(t.insets.left(), t.insets.top() + 6 + (nfm.ascent() - nfm.descent()) / 2), nf, spec.ctx.resolve("contfrom"));
    }
    if (t.overflowing && !ctx.opt.output) {
        // (A box whose words go on past it: a little red box with a plus at its lower right corner.)
        const QRectF mark(r.right() - 12, r.bottom() - 12, 11, 11);
        p->save();
        p->setPen(QPen(QColor(200, 30, 30), 1));
        p->setBrush(QColor(255, 255, 255));
        p->drawRect(mark);
        p->drawLine(QPointF(mark.left() + 3, mark.center().y()), QPointF(mark.right() - 3, mark.center().y()));
        p->drawLine(QPointF(mark.center().x(), mark.top() + 3), QPointF(mark.center().x(), mark.bottom() - 3));
        p->restore();
    }
    if (drawsInk(ctx.opt, InkKind::Line)) Renderer::strokePath(p, shaped ? outline : [&] { QPainterPath pp; pp.addRect(r); return pp; }(), t.stroke, cs, wholePixelsFor(ctx) ? Renderer::Snap::Edges : Renderer::Snap::Off);
}

// A picture field's picture for one record of the mail merge list: the file
// its column names, beside the list. A publication that came from a file
// reads only the files in its own folder or below. Kept, a miss too, and not
// looked at again for a few seconds, so painting doesn't go to the disk.
static QImage mergePicture(const Document &d, const QString &field, int record)
{
    const QString file = d.merge.value(record, field);
    if (file.isEmpty()) return QImage();
    const QString path = QDir::cleanPath(QDir(QFileInfo(d.merge.path).absolutePath()).absoluteFilePath(file));
    struct Entry {
        QImage image;
        QDateTime time;
        qint64 size = -1;
        QElapsedTimer checked;
    };
    static QMutex lock;
    jp::threadcheck::guiOnlyCache();
    static QCache<QString, Entry> cache(256 * 1024 * 1024);   // bytes
    // (What the user allowed is part of the key: choosing the list again must show the pictures at once.)
    const QString key = QString::number(d.fromFile) + QLatin1Char('|') + d.folder + QLatin1Char('|') + d.allowedFolders.join(QLatin1Char('|')) + QLatin1Char('|') + path;
    QMutexLocker locked(&lock);
    Entry *entry = cache.object(key);
    if (entry && entry->checked.isValid() && entry->checked.elapsed() < 3000) return entry->image;
    auto *fresh = new Entry;
    if (d.mayFollow(path)) {
        const QFileInfo fi(path);
        fresh->time = fi.lastModified();
        fresh->size = fi.size();
        if (entry && entry->time == fresh->time && entry->size == fresh->size) fresh->image = entry->image;   // unchanged
        else fresh->image = decodePictureWithinLimits(readPictureBytes(path));
    }
    fresh->checked.start();
    const QImage image = fresh->image;
    cache.insert(key, fresh, std::max<qsizetype>(1, image.sizeInBytes()));
    return image;
}

// The words a picture's pixels hold (the text of a Macintosh picture, kept with it as the PNG's own text), said with no ink where they were drawn,
// the picture shown in `where`: a PDF then has them as text that can be found and copied. Those outside `visible` are left out. (Not said where a PDF
// allows no transparency, PDF/A-1b and PDF/X-1a, as no ink is a pen with no color, which there is drawn black; the words of an SVG are the same.)
static void paintDrawnWords(QPainter *p, const QImage &img, const QRectF &where, const QRectF &visible)
{
    if (img.isNull() || where.width() <= 0 || where.height() <= 0) return;
    const QString kept = img.text(QString::fromLatin1(kDrawnWordsKey));
    if (kept.isEmpty()) return;
    for (const DrawnWord &w : drawnWordsFromText(kept))
        drawUnseenText(p, w.family, w.size * where.height(), w.bold, w.italic, QPointF(where.left() + w.at.x() * where.width(), where.top() + w.at.y() * where.height()), w.text, 0, visible);
}

// A picture that is an SVG is read once, not at every paint: the parsed pictures the thread painted last (at most 64, and 64 MB of their bytes in all), by the hash of the bytes. The
// parsed picture is the same one that a read at each paint made, so what is painted is the same.
namespace {
struct SvgKept {
    QByteArray key;
    std::shared_ptr<QSvgRenderer> renderer;
    qint64 cost = 0;
};
struct SvgCache {
    std::list<SvgKept> list;   // most recently used first
    qint64 cost = 0;
    SvgCacheStats stats;
};
SvgCache &svgCache()
{
    thread_local SvgCache cache;
    return cache;
}
std::shared_ptr<QSvgRenderer> cachedSvg(const QByteArray &bytes)
{
    SvgCache &c = svgCache();
    const QByteArray key = QCryptographicHash::hash(bytes, QCryptographicHash::Sha1);
    for (auto it = c.list.begin(); it != c.list.end(); ++it)
        if (it->key == key) {
            c.list.splice(c.list.begin(), c.list, it);
            ++c.stats.hits;
            return it->renderer;
        }
    std::shared_ptr<QSvgRenderer> made = svg::openRenderer(bytes);
    if (!made || !made->isValid()) return nullptr;
    ++c.stats.parses;
    c.list.push_front({key, made, bytes.size()});
    c.cost += bytes.size();
    while (c.list.size() > 64 || (c.list.size() > 1 && c.cost > (qint64(64) << 20))) {
        c.cost -= c.list.back().cost;
        c.list.pop_back();
    }
    return made;
}
} // namespace

SvgCacheStats svgCacheStats() { return svgCache().stats; }
void clearSvgCache()
{
    svgCache() = SvgCache();
}

static void paintPicture(QPainter *p, const PaintContext &ctx, const PictureItem &pic)
{
    if (ctx.opt.skipPictures) return;
    const QRectF r(QPointF(0, 0), pic.rect.size());
    const ColorScheme &cs = ctx.doc->colors;
    const QPainterPath mask = shapePath(pic.maskShape, r.size());
    if (!pic.fill.isNone()) p->fillPath(mask, viewBrush(ctx, pic.fill.brush(r, cs, lookupFor(*ctx.doc))));
    // A picture field showing a record (preview, printing, PDF, email): that
    // record's picture, filling the frame as merged copies do.
    if (pic.name.startsWith(QLatin1String("merge:")) && ctx.opt.mergeRecord >= 0) {
        const QImage img = mergePicture(*ctx.doc, pic.name.mid(6), ctx.opt.mergeRecord);
        if (!img.isNull()) {
            QSizeF sz = img.size();
            sz.scale(r.size(), Qt::KeepAspectRatioByExpanding);
            p->save();
            p->setClipPath(mask, Qt::IntersectClip);
            p->setRenderHint(QPainter::SmoothPixmapTransform);
            p->drawImage(QRectF(QPointF((r.width() - sz.width()) / 2, (r.height() - sz.height()) / 2), sz), img);
            p->restore();
            return;
        }
    }
    const QImage src = pic.imageId.isEmpty() ? QImage() : ctx.doc->image(pic.imageId);
    if (src.isNull()) {
        // (A picture too complex to draw has its placeholder in what is printed and saved too: it is in the publication, and left out of the page it is on.)
        const bool tooComplex = !pic.imageId.isEmpty() && ctx.doc->pictureTooComplex(pic.imageId);
        if (tooComplex) {
            drawTooComplexPlaceholder(p, r, mask);
        } else if (!ctx.opt.output) {
            // A slide's empty picture placeholder shows its fill (a layout's sample picture) under the icon.
            if (!ctx.doc->slideText || pic.fill.isNone()) p->fillPath(mask, QColor(236, 236, 236));
            drawPlaceholderIcon(p, r);
        }
    } else {
        const double ds = deviceScale(p);
        QSizeF dev = ctx.opt.output ? QSizeF() : QSizeF(pic.imgRect.width() * ds, pic.imgRect.height() * ds);
        QSizeF exact;
        if (ctx.opt.output && ctx.opt.maxImageDpi > 0) {
            dev = QSizeF(pic.imgRect.width(), pic.imgRect.height()) * (ctx.opt.maxImageDpi / 72.0 / 1.5);
            if (ctx.opt.exactImageDpi) dev = exact = QSizeF(pic.imgRect.width(), pic.imgRect.height()) * (ctx.opt.maxImageDpi / 72.0);
        }
        p->save();
        // A slide's picture into pixels has whole-pixel edges (its place and its clip, a rectangle's).
        QRectF maskRect;
        const bool wholeEdges = wholePixelsFor(ctx) && intoPixels(p) && paintsAxisAligned(p) && pathIsRect(mask, &maskRect);
        // (The clip is a quarter pixel wider here than the pixels it keeps: the picture itself is drawn in device pixels below, exactly.)
        if (wholeEdges) {
            const double q = 0.25 / std::max(ds, 1e-9);
            p->setClipRect(wholePixelRectF(p, maskRect).adjusted(-q, -q, q, q), Qt::IntersectClip);
        } else p->setClipPath(mask, Qt::IntersectClip);
        p->setRenderHint(QPainter::SmoothPixmapTransform);
        if (pic.transparency > 0) p->setOpacity(p->opacity() * (1 - pic.transparency));
        // Vector clip art and PDF pages print as vectors when they need no
        // color adjustment.
        const ImageData data = ctx.doc->images.value(pic.imageId);
        const bool plain = !pic.brightness && !pic.contrast && !pic.recolor && !pic.hasTransparentColor && pic.blipEffects.isEmpty();
        Metafile mf;
        std::shared_ptr<QSvgRenderer> parsed;
        // Recolored clip art (border art's tinted pieces among it) plays as
        // vectors too, every color changed as the picture's pixels would be:
        // made into a small picture first, its hairlines were lost.
        const bool onlyRecolored = pic.recolor && !pic.brightness && !pic.contrast && !pic.hasTransparentColor && pic.blipEffects.isEmpty();
        const bool metafile = data.format == QLatin1String("wmf") || data.format == QLatin1String("emf");
        if (metafile && onlyRecolored && mf.load(data.bytes)) {
            const QColor tint = pic.recolorColor.resolve(cs);
            mf.play(p, pic.imgRect, [kind = pic.recolor, tint, whiteFrom = pic.blackWhiteLevel](const QColor &c) {
                double r = c.red(), g = c.green(), b = c.blue();
                recolorRgb(kind, tint, r, g, b, whiteFrom);
                return QColor(std::clamp(int(r), 0, 255), std::clamp(int(g), 0, 255), std::clamp(int(b), 0, 255), c.alpha());
            });
        } else if (ctx.opt.output && plain && metafile && mf.load(data.bytes)) {
            mf.play(p, pic.imgRect);
        } else if ((ctx.opt.output || data.graphic) && plain && data.format == QLatin1String("svg") && (parsed = cachedSvg(data.bytes))) {
            QSvgRenderer &svg = *parsed;
            const bool drawn = data.graphic ? svg::paintFitted(svg, data.bytes, p, pic.imgRect, svg::kMostClipRuns) : svg::paint(svg, data.bytes, p, pic.imgRect);
            if (!drawn) drawTooComplexPlaceholder(p, r, mask);
            else if (ctx.opt.textOutput == TextOutput::Pdf && !ctx.opt.flattenTransparency) svg::paintText(data.bytes, p, pic.imgRect, r);
        } else if (ctx.opt.output && plain && data.format == QLatin1String("pdf") && PdfDocument::shared(data.bytes)->isValid()) {
            if (!PdfDocument::shared(data.bytes)->play(p, 0, pic.imgRect)) drawTooComplexPlaceholder(p, r, mask);
        } else {
            // Into pixels (a screen or an image, not a PDF, which keeps the picture whole): the size it covers.
            const bool pixels = p->paintEngine() && p->paintEngine()->type() == QPaintEngine::Raster;
            // (the part that goes is tinted for the window's drawing of the picture being marked, and for nothing that is output)
            const QColor goneTint = !ctx.opt.output && !ctx.opt.removalTintItem.isEmpty() && ctx.opt.removalTintItem == pic.id ? ctx.opt.removalTint : QColor();
            const auto place = wholeEdges ? wholePixelRectBox(p, pic.imgRect) : std::nullopt;
            const auto visible = wholeEdges ? wholePixelRectBox(p, maskRect) : std::nullopt;
            if (place && visible) {
                // In device pixels, so that its edge pixels are exactly the picture's.
                const QTransform toDevice = p->transform().inverted() * p->deviceTransform();
                p->save();
                p->setWorldTransform(toDevice.inverted());
                p->setClipRect(*visible, Qt::IntersectClip);
                p->drawImage(*place, Renderer::processedImage(*ctx.doc, pic, dev, pixels ? QSizeF(place->size()) : exact, goneTint, ctx.opt.output || !ctx.opt.filtersLater));
                p->restore();
            } else p->drawImage(pic.imgRect, Renderer::processedImage(*ctx.doc, pic, dev, pixels ? QSizeF(pic.imgRect.width() * ds, pic.imgRect.height() * ds) : exact, goneTint, ctx.opt.output || !ctx.opt.filtersLater));
            if (ctx.opt.textOutput == TextOutput::Pdf && !ctx.opt.flattenTransparency) paintDrawnWords(p, src, pic.imgRect, r);
        }
        p->restore();
    }
    Renderer::strokePath(p, mask, pic.stroke, cs, wholePixelsFor(ctx) ? Renderer::Snap::Edges : Renderer::Snap::Off);
}

static void paintShape(QPainter *p, const PaintContext &ctx, const ShapeItem &s)
{
    const QRectF r(QPointF(0, 0), s.rect.size());
    const ColorScheme &cs = ctx.doc->colors;
    const ShapeDef *def = shapeDef(s.shape);
    if (def && !def->preset.isEmpty() && s.customPath.isEmpty()) {
        // A shape of the standard's: each of its paths is filled or not, shaded or not, and stroked or not, as its definition says.
        const QVector<GeometryPath> parts = shapeParts(s.shape, r.size(), s.adj);
        const QRectF bounds = shapePath(s.shape, r.size(), s.adj).boundingRect();
        for (const GeometryPath &part : parts) {
            if (s.fill.isNone() || part.fill == GeometryPath::None || !drawsInk(ctx.opt, InkKind::Fill)) continue;
            fillSlidePath(p, wholePixelsFor(ctx), part.path, viewBrush(ctx, s.fill.brush(bounds, cs, lookupFor(*ctx.doc))));
            if (part.fill == GeometryPath::Lighten || part.fill == GeometryPath::LightenLess) p->fillPath(part.path, QColor(255, 255, 255, part.fill == GeometryPath::Lighten ? 120 : 60));
            if (part.fill == GeometryPath::Darken || part.fill == GeometryPath::DarkenLess) p->fillPath(part.path, QColor(0, 0, 0, part.fill == GeometryPath::Darken ? 90 : 45));
        }
        for (const GeometryPath &part : parts)
            if (part.stroke && drawsInk(ctx.opt, InkKind::Line)) Renderer::strokePath(p, part.path, s.stroke, cs, wholePixelsFor(ctx) ? Renderer::Snap::Edges : Renderer::Snap::Off);
    } else {
        const QPainterPath path = s.customPath.isEmpty() ? shapePath(s.shape, r.size(), s.adj) : s.customPath;
        if (!(def && def->open) && !s.fill.isNone() && drawsInk(ctx.opt, InkKind::Fill)) fillSlidePath(p, wholePixelsFor(ctx), path, viewBrush(ctx, s.fill.brush(path.boundingRect(), cs, lookupFor(*ctx.doc))));
        if (drawsInk(ctx.opt, InkKind::Line)) Renderer::strokePath(p, path, s.stroke, cs, wholePixelsFor(ctx) ? Renderer::Snap::Edges : Renderer::Snap::Off);
    }
    if (!s.storyId.isEmpty() && drawsInk(ctx.opt, InkKind::Text)) {
        QPointF origin;
        const StoryLayout *lay = Renderer::shapeTextLayout(ctx, s, &origin);
        if (lay) {
            PaintOptions po;
            po.shadeFields = ctx.opt.shadeFields;
            po.showSpecial = ctx.opt.showSpecial;
        po.specialKinds = ctx.opt.specialKinds;
            po.output = ctx.opt.textOutput;
            if (ctx.opt.editStory == s.storyId) { po.selFrom = ctx.opt.selFrom; po.selTo = ctx.opt.selTo; po.selMore = ctx.opt.selMore; }
            if (ctx.opt.found.contains(s.storyId)) po.found = ctx.opt.found.value(s.storyId);
            p->save();
            // (The shape is mirrored, but its words follow the document's policy: see shapeWordsMap. Where a flip top to bottom turns them, as a workbook's file formats say: a flip left to right
            // leaves them readable, a flip top to bottom turns them 180 degrees, both turn them 180 degrees. Elsewhere they stay readable under every flip.)
            p->setTransform(shapeWordsMap(*ctx.doc, s), true);   // (its text area's corner, and turned a quarter where the words run turned)
            if (ctx.aroundText) ctx.aroundText(p, s, *lay, 0, [&](QPainter *pp) { lay->paint(pp, 0, po); });
            else lay->paint(p, 0, po);
            paintInlineObjects(p, ctx, *lay, 0);
            p->restore();
        }
    }
}

const StoryLayout *Renderer::shapeTextLayout(const PaintContext &ctx, const ShapeItem &s, QPointF *origin, double *fitScale, double *fitCut)
{
    const TextBody body = bodyOf(*ctx.doc, s, origin);
    FrameSpec spec = body.spec();
    spec.ctx.doc = ctx.doc;
    spec.ctx.pageNumber = ctx.pageNumber;
    spec.ctx.pageCount = ctx.pageCount;
    spec.ctx.work = ctx.fieldWork;
    spec.ctx.mergeRecord = ctx.opt.mergeRecord;
    return ctx.cache->bodyBox(*ctx.doc, s.storyId, spec, s.id + QString::number(ctx.pageNumber), body.fit, fitScale, fitCut);
}

double Renderer::bodyNeed(const PaintContext &ctx, const Item &it)
{
    if (it.type() == ItemType::Text) {
        const auto &t = static_cast<const TextItem &>(it);
        // The words are set in a copy of the room as tall as can be, at the top: what they use is what the box needs along its height (turned words: its width).
        FrameSpec spec = frameSpec(*ctx.doc, t, ctx.pageNumber, ctx.opt);
        spec.size.setHeight(1e5);
        spec.valign = VAlign::Top;
        Story *story = ctx.doc->story(t.storyId);
        if (!story) return -1;
        StoryLayout lay;
        LayoutEnv env = layoutEnv(*ctx.doc);
        lay.build(story->doc.get(), {spec}, env);
        return std::max(18.0, lay.usedHeight(0));
    }
    if (it.type() == ItemType::Shape) {
        const auto &s = static_cast<const ShapeItem &>(it);
        if (s.storyId.isEmpty()) return -1;
        // The shape is as tall as its words and what it keeps around its text rectangle.
        const QRectF r(QPointF(0, 0), s.rect.size());
        const QRectF tr = s.customPath.isEmpty() ? shapeTextRect(s.shape, r.size(), s.adj) : r;
        ItemPtr copy = s.clone();
        auto *c = static_cast<ShapeItem *>(copy.get());
        c->id = s.id + QStringLiteral("#grow");
        // (Turned words run along the shape's height: what they need is its width.)
        if (s.vertical) c->rect.setWidth(1e5);
        else c->rect.setHeight(1e5);
        c->valign = VAlign::Top;
        const StoryLayout *lay = shapeTextLayout(ctx, *c, nullptr);
        if (!lay) return -1;
        return std::max(18.0, lay->usedHeight(0) + (s.vertical ? r.width() - tr.width() : r.height() - tr.height()));
    }
    return -1;
}

const StoryLayout *Renderer::cellLayout(const PaintContext &ctx, const TableItem &t, int row, int col, QPointF *origin, int half)
{
    const TableCell &c = t.cell(row, col);
    const QRectF cr = t.cellRect(row, col);
    const QString story = c.halfStory(half && c.divided());
    if (story.isEmpty()) return nullptr;
    FrameSpec spec;
    spec.size = c.vertical ? QSizeF(cr.height(), cr.width()) : cr.size();   // text turned 90 degrees: laid out on its side
    spec.insets = c.margins;
    spec.valign = c.valign;
    spec.hyphenate = c.hyphenate;
    spec.hyphenZone = c.hyphenZone;
    spec.ctx.doc = ctx.doc;
    spec.ctx.pageNumber = ctx.pageNumber;
    spec.ctx.pageCount = ctx.pageCount;
    spec.ctx.work = ctx.fieldWork;
    spec.ctx.mergeRecord = ctx.opt.mergeRecord;
    // A half of a divided cell wraps its text around the other half. Turned text is laid out on its side.
    if (c.divided()) {
        QPolygonF other = c.halfShape(1 - (half ? 1 : 0), cr.size());
        if (c.vertical) {
            QPolygonF turned;
            for (const QPointF &p : other) turned << QPointF(p.y(), cr.width() - p.x());
            other = turned;
        }
        spec.obstacles = {other};
        spec.fitToShape = true;
    }
    if (origin) *origin = cr.topLeft();
    return ctx.cache->storyBox(*ctx.doc, story, spec, t.id + QStringLiteral("/%1/%2/%3%4").arg(row).arg(col).arg(ctx.pageNumber).arg(half && c.divided() ? QStringLiteral("/h2") : QString()));
}

static void paintTable(QPainter *p, const PaintContext &ctx, const TableItem &t)
{
    const ColorScheme &cs = ctx.doc->colors;
    const QRectF r(QPointF(0, 0), t.rect.size());
    const bool fills = drawsInk(ctx.opt, InkKind::Fill), texts = drawsInk(ctx.opt, InkKind::Text), lines = drawsInk(ctx.opt, InkKind::Line);
    if (fills && !t.fill.isNone()) fillSlideRect(p, wholePixelsFor(ctx), r, viewBrush(ctx, t.fill.brush(r, cs, lookupFor(*ctx.doc))));
    for (int row = 0; row < t.rows && fills; ++row)
        for (int col = 0; col < t.cols; ++col) {
            const TableCell &c = t.cell(row, col);
            if (c.covered) continue;
            const QRectF cr = t.cellRect(row, col);
            if (!c.fill.isNone()) fillSlideRect(p, wholePixelsFor(ctx), cr, viewBrush(ctx, c.fill.brush(cr, cs, lookupFor(*ctx.doc))));
        }
    if (lines && !ctx.opt.output && ctx.opt.tableGridlines) {
        // Dashed, on the edges of the cells that have no line of their own.
        QPen g(QColor(160, 160, 160), 0);
        g.setStyle(Qt::DashLine);
        p->setPen(g);
        p->setBrush(Qt::NoBrush);
        for (int row = 0; row < t.rows; ++row)
            for (int col = 0; col < t.cols; ++col) {
                const TableCell &c = t.cell(row, col);
                if (c.covered) continue;
                const QRectF cr = t.cellRect(row, col);
                if (c.border.top.isNone()) p->drawLine(cr.topLeft(), cr.topRight());
                if (c.border.bottom.isNone()) p->drawLine(cr.bottomLeft(), cr.bottomRight());
                if (c.border.left.isNone()) p->drawLine(cr.topLeft(), cr.bottomLeft());
                if (c.border.right.isNone()) p->drawLine(cr.topRight(), cr.bottomRight());
            }
    }
    for (int row = 0; row < t.rows && texts; ++row)
        for (int col = 0; col < t.cols; ++col) {
            const TableCell &c = t.cell(row, col);
            if (c.covered) continue;
            const QRectF cr = t.cellRect(row, col);
            for (int half = 0; half < (c.divided() ? 2 : 1); ++half) {
                QPointF origin;
                const StoryLayout *lay = Renderer::cellLayout(ctx, t, row, col, &origin, half);
                if (!lay) continue;
                PaintOptions po;
                po.shadeFields = ctx.opt.shadeFields;
                po.showSpecial = ctx.opt.showSpecial;
        po.specialKinds = ctx.opt.specialKinds;
                po.output = ctx.opt.textOutput;
                if (ctx.opt.editStory == c.halfStory(half)) { po.selFrom = ctx.opt.selFrom; po.selTo = ctx.opt.selTo; po.selMore = ctx.opt.selMore; }
                if (ctx.opt.found.contains(c.halfStory(half))) po.found = ctx.opt.found.value(c.halfStory(half));
                if (ctx.markCell) ctx.markCell(p, t, row, col, true);
                p->save();
                p->translate(cr.topLeft());
                p->setClipRect(QRectF(QPointF(0, 0), cr.size()), Qt::IntersectClip);
                if (c.vertical) {
                    p->translate(cr.width(), 0);
                    p->rotate(90);
                }
                lay->paint(p, 0, po);
                paintInlineObjects(p, ctx, *lay, 0);
                p->restore();
                if (ctx.markCell) ctx.markCell(p, t, row, col, false);
            }
        }
    // Borders and diagonals on top.
    for (int row = 0; row < t.rows && lines; ++row)
        for (int col = 0; col < t.cols; ++col) {
            const TableCell &c = t.cell(row, col);
            if (c.covered) continue;
            const QRectF cr = t.cellRect(row, col);
            auto edge = [&](const Stroke &s, QPointF a, QPointF b) {
                if (s.isNone()) return;
                QPainterPath pp;
                pp.moveTo(a);
                pp.lineTo(b);
                Renderer::strokePath(p, pp, s, cs, wholePixelsFor(ctx) ? Renderer::Snap::TableRule : Renderer::Snap::Off);
            };
            edge(c.border.top, cr.topLeft(), cr.topRight());
            edge(c.border.bottom, cr.bottomLeft(), cr.bottomRight());
            edge(c.border.left, cr.topLeft(), cr.bottomLeft());
            edge(c.border.right, cr.topRight(), cr.bottomRight());
            if (c.diagonal == 1) edge(c.diagonalLine, cr.topLeft(), cr.bottomRight());
            if (c.diagonal == 2) edge(c.diagonalLine, cr.bottomLeft(), cr.topRight());
        }
    if (lines) Renderer::strokePath(p, [&] { QPainterPath pp; pp.addRect(r); return pp; }(), t.stroke, cs, wholePixelsFor(ctx) ? Renderer::Snap::Edges : Renderer::Snap::Off);
}

// Draws a long Text Art from a picture of it at the size it is drawn at, made when none is kept: into pixels (not a PDF), with the page's scale and place only (no turn), a solid
// fill and a plain line. False (nothing drawn) when it is not so.
static bool paintTextArtKept(QPainter *p, const PaintContext &ctx, const TextArtItem &w, const QPainterPath &path, const Stroke &s)
{
    if (!p->paintEngine() || p->paintEngine()->type() != QPaintEngine::Raster || !qFuzzyCompare(p->device()->devicePixelRatioF(), 1.0)) return false;
    const ColorScheme &cs = ctx.doc->colors;
    if ((!w.fill.isNone() && w.fill.type != Fill::Solid) || (!s.isNone() && (s.compound != Stroke::Single || s.inset || s.hasGradient() || s.pen(cs).style() != Qt::SolidLine))) return false;
    const QTransform t = p->transform();
    if (t.type() > QTransform::TxScale || t.m11() <= 0 || t.m22() <= 0) return false;
    const double pad = s.isNone() ? 1.0 : s.width + 1.0;
    const QRectF dev = t.mapRect(path.boundingRect().adjusted(-pad, -pad, pad, pad));
    const QPoint origin(int(std::floor(dev.left())), int(std::floor(dev.top())));
    const QSize size(int(std::ceil(dev.right())) - origin.x(), int(std::ceil(dev.bottom())) - origin.y());
    if (size.width() <= 0 || size.height() <= 0 || qint64(size.width()) * size.height() > 16'000'000) return false;
    // (What the picture is of: the outline, the colors, and the scale and the part of a pixel it is placed at.)
    const QString key = textArtKey(w) + QStringLiteral("|%1|%2|%3|%4|%5|%6|%7")
                                            .arg(t.m11(), 0, 'g', 8).arg(t.m22(), 0, 'g', 8).arg(qRound((dev.left() - origin.x()) * 8)).arg(qRound((dev.top() - origin.y()) * 8))
                                            .arg(w.fill.isNone() ? QString() : w.fill.color.resolve(cs).name(QColor::HexArgb), s.isNone() ? QString() : s.pen(cs).color().name(QColor::HexArgb)).arg(s.isNone() ? 0.0 : s.width);
    jp::threadcheck::guiOnlyCache();
    static QCache<QString, QImage> kept(128 * 1024);   // (kilobytes)
    QImage *picture = kept.object(key);
    if (!picture) {
        ++g_picturesMade;
        QImage made(size, QImage::Format_ARGB32_Premultiplied);
        made.fill(Qt::transparent);
        QPainter ip(&made);
        ip.setRenderHints(p->renderHints());
        ip.setTransform(QTransform(t.m11(), 0, 0, t.m22(), t.dx() - origin.x(), t.dy() - origin.y()));
        if (!w.fill.isNone()) ip.fillPath(path, w.fill.brush(QRectF(QPointF(0, 0), w.rect.size()), cs, lookupFor(*ctx.doc)));
        Renderer::strokePath(&ip, path, s, cs);
        ip.end();
        kept.insert(key, new QImage(made), int(made.sizeInBytes() / 1024) + 1);
        picture = kept.object(key);
        if (!picture) return false;   // (too large to keep)
    }
    p->save();
    p->resetTransform();
    p->drawImage(origin, *picture);
    p->restore();
    return true;
}

static void paintTextArt(QPainter *p, const PaintContext &ctx, const TextArtItem &w)
{
    const ColorScheme &cs = ctx.doc->colors;
    const QPainterPath path = Renderer::textArtOutline(w);
    Stroke s = w.stroke;
    s.join = Qt::RoundJoin;
    // A long text is drawn into pixels once, at the size and place it is drawn at, and the picture is kept: filling and stroking four hundred letters took more than a second
    // each time the page was drawn.
    if (path.elementCount() > 4000 && paintTextArtKept(p, ctx, w, path, s)) return;
    if (!w.fill.isNone()) p->fillPath(path, w.fill.brush(QRectF(QPointF(0, 0), w.rect.size()), cs, lookupFor(*ctx.doc)));
    Renderer::strokePath(p, path, s, cs);
}

static void paintEquation(QPainter *p, const PaintContext &ctx, const EquationItem &w)
{
    const ColorScheme &cs = ctx.doc->colors;
    const QPainterPath path = Renderer::equationOutline(w);
    if (!w.fill.isNone()) p->fillPath(path, w.fill.brush(QRectF(QPointF(0, 0), w.rect.size()), cs, lookupFor(*ctx.doc)));
    Renderer::strokePath(p, path, w.stroke, cs);
}

static void paintContent(QPainter *p, const PaintContext &ctx, const Item &it)
{
    switch (it.type()) {
    case ItemType::Text: paintText(p, ctx, static_cast<const TextItem &>(it)); break;
    case ItemType::Picture: if (drawsInk(ctx.opt, InkKind::Picture)) paintPicture(p, ctx, static_cast<const PictureItem &>(it)); break;
    case ItemType::Shape: paintShape(p, ctx, static_cast<const ShapeItem &>(it)); break;
    case ItemType::Table: paintTable(p, ctx, static_cast<const TableItem &>(it)); break;
    case ItemType::TextArt: if (drawsInk(ctx.opt, InkKind::Text)) paintTextArt(p, ctx, static_cast<const TextArtItem &>(it)); break;
    case ItemType::Equation: if (drawsInk(ctx.opt, InkKind::Text)) paintEquation(p, ctx, static_cast<const EquationItem &>(it)); break;
    default: break;
    }
}

// Renders an item (local coordinates, no effects) into an image with padding.
// What an effect buffer may cost: the room round the object it holds (in points, and no more than a few times the object's own size) and its area in pixels. An effect
// that wants more is drawn reduced (a file may ask for a blur of hundreds of points, at 400% zoom).
namespace {
constexpr double kMostEffectPad = 300;
constexpr qint64 kMostEffectPixels = 4000000;
// A table with more cells than this casts its shadow as one rectangle, not from its cells and words (they would be drawn again each time the shadow is made); real tables
// have a few dozen cells, the most a table may have is 65,536.
constexpr qint64 kMostCellsOfShadowedTable = 4000;
std::atomic<qint64> g_largestEffectBuffer{0};
}

qint64 Renderer::largestEffectBufferForTest() { return g_largestEffectBuffer.load(); }

// `effective` is the scale the buffer really has (it is smaller than `sc` when the area is held down).
// With `outline`, the picture is the object's frame in black, not what it holds (the shadow of a table with very many cells is cast by that).
static QImage itemImage(const PaintContext &ctx, const Item &it, double sc, double pad, QRectF *localRect, double *effective = nullptr, bool outline = false)
{
    const QRectF lr = QRectF(QPointF(0, 0), it.rect.size()).adjusted(-pad, -pad, pad, pad);
    *localRect = lr;
    QSizeF want = lr.size() * sc;
    const double area = want.width() * want.height();
    if (area > double(kMostEffectPixels)) want *= std::sqrt(double(kMostEffectPixels) / area);
    const QSize px = want.toSize().expandedTo(QSize(1, 1)).boundedTo(QSize(6000, 6000));
    for (qint64 seen = g_largestEffectBuffer.load(), now = qint64(px.width()) * px.height(); now > seen && !g_largestEffectBuffer.compare_exchange_weak(seen, now);) {}
    if (effective) *effective = px.width() / std::max(1e-9, lr.width());
    QImage img(px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter ip(&img);
    ip.setRenderHint(QPainter::Antialiasing);
    ip.setRenderHint(QPainter::SmoothPixmapTransform);
    ip.scale(px.width() / lr.width(), px.height() / lr.height());
    ip.translate(-lr.topLeft());
    if (outline)
        ip.fillRect(QRectF(QPointF(0, 0), it.rect.size()), Qt::black);
    else
        paintContent(&ip, ctx, it);
    ip.end();
    return img;
}

static QImage colorize(QImage img, const QColor &c)
{
    QPainter cp(&img);
    cp.setCompositionMode(QPainter::CompositionMode_SourceIn);
    cp.fillRect(img.rect(), c);
    cp.end();
    return img;
}

// A bevel: a light edge at the top left and a dark one at the bottom right, inside the outline.
static void drawBevel(QPainter *p, const QPainterPath &sil, const Effects &fx)
{
    p->save();
    p->setClipPath(sil, Qt::IntersectClip);
    const QRectF b = sil.boundingRect();
    QLinearGradient lg(b.topLeft(), b.bottomRight());
    lg.setColorAt(0, QColor(255, 255, 255, 170));
    lg.setColorAt(0.5, QColor(255, 255, 255, 0));
    lg.setColorAt(0.5001, QColor(0, 0, 0, 0));
    lg.setColorAt(1, QColor(0, 0, 0, 120));
    QPen pen(QBrush(lg), std::clamp(fx.bevel.width, 0.0, 100.0) * 2);
    pen.setJoinStyle(Qt::RoundJoin);
    p->strokePath(sil, pen);
    p->restore();
}

namespace {

// The images an object's effects are made of, in the object's own coordinates (`lr` is where each is drawn).
struct EffectLayers {
    QImage glow, shadow, reflection, body;
    QRectF lr;
    qint64 pixels = 0;
};

std::atomic<qint64> g_layersMade{0};
std::atomic<bool> g_keepLayers{true};

std::shared_ptr<const EffectLayers> makeEffectLayers(const PaintContext &ctx, const Item &it, double sc)
{
    const Effects &fx = it.fx;
    const ColorScheme &cs = ctx.doc->colors;
    const bool raster = fx.softEdge > 0 || fx.rot3d.x || fx.rot3d.y;
    const bool glowOn = fx.glow.on && fx.glow.size > 0;
    const double size = std::max(it.rect.width(), it.rect.height());
    const double most = std::min(kMostEffectPad, std::max(24.0, size * 2));
    const double pad = std::min(std::max({fx.shadow.blur * 2 + fx.shadow.distance, fx.glow.size * 2, 4.0}), most);
    ++g_layersMade;
    auto out = std::make_shared<EffectLayers>();
    double eff = sc;
    // The shadow of a table of very many cells is cast by its outline; what else it has (a glow, a reflection, a soft edge, a turn) is made from what it draws, as for any object.
    const bool outline = fx.shadow.on && it.type() == ItemType::Table && qint64(static_cast<const TableItem &>(it).rows) * static_cast<const TableItem &>(it).cols > kMostCellsOfShadowedTable;
    QImage img;
    if (!outline || glowOn || fx.reflection.on || raster) img = itemImage(ctx, it, sc, pad, &out->lr, &eff);
    QImage shadowSource = img;
    if (outline) shadowSource = itemImage(ctx, it, sc, pad, &out->lr, &eff, true);
    out->pixels = qint64(shadowSource.width()) * shadowSource.height() + (outline && !img.isNull() ? qint64(img.width()) * img.height() : 0);
    if (glowOn) {
        QImage g = img;
        boxBlur(g, std::max(1, int(std::min(fx.glow.size, pad / 2) * eff / 2)));
        // Boost alpha so the glow spreads.
        g = g.convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < g.height(); ++y) {
            QRgb *l = reinterpret_cast<QRgb *>(g.scanLine(y));
            for (int x = 0; x < g.width(); ++x) l[x] = qRgba(0, 0, 0, std::min(255, qAlpha(l[x]) * 3));
        }
        QColor gc = fx.glow.color.resolve(cs);
        gc.setAlphaF(float(1 - fx.glow.transparency));
        out->glow = colorize(g.convertToFormat(QImage::Format_ARGB32_Premultiplied), gc);
    }
    if (fx.shadow.on) {
        QImage s = shadowSource;
        const double blur = std::min(fx.shadow.blur, pad);
        if (ctx.doc->slideText) {
            // As the presentation program blurs it: the radius is the width of a box over the edge, a Gaussian of a third of it.
            QImage a = s.convertToFormat(QImage::Format_Alpha8);
            blurAlpha(a, blurSigma(blur) * eff);
            s = a.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        } else {
            boxBlur(s, std::max(0, int(blur * eff / 2)));
        }
        QColor c = fx.shadow.color.resolve(cs);
        c.setAlphaF(float(1 - fx.shadow.transparency));
        out->shadow = colorize(s, c);
    }
    if (fx.reflection.on) {
        QImage rimg = img.flipped(Qt::Vertical);
        if (fx.reflection.blur > 0) boxBlur(rimg, int(std::min(fx.reflection.blur, pad) * eff));
        QImage mask(rimg.size(), QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::transparent);
        {
            QPainter mp(&mask);
            QLinearGradient lg(0, 0, 0, rimg.height() * fx.reflection.size);
            lg.setColorAt(0, QColor(0, 0, 0, int(255 * (1 - fx.reflection.transparency))));
            lg.setColorAt(1, QColor(0, 0, 0, 0));
            mp.fillRect(mask.rect(), lg);
        }
        QPainter rp(&rimg);
        rp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        rp.drawImage(0, 0, mask);
        rp.end();
        out->reflection = rimg;
    }
    if (raster) {
        QImage body = img;
        if (fx.softEdge > 0) {
            QImage m = img;
            boxBlur(m, std::max(1, int(std::min(fx.softEdge, pad) * eff / 2)));
            m = m.convertToFormat(QImage::Format_ARGB32);
            body = body.convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < body.height(); ++y) {
                QRgb *b = reinterpret_cast<QRgb *>(body.scanLine(y));
                const QRgb *mm = reinterpret_cast<const QRgb *>(m.constScanLine(y));
                for (int x = 0; x < body.width(); ++x) {
                    const int ma = std::clamp((qAlpha(mm[x]) - 128) * 2, 0, 255);
                    b[x] = qRgba(qRed(b[x]), qGreen(b[x]), qBlue(b[x]), qAlpha(b[x]) * ma / 255);
                }
            }
        }
        if (fx.bevel.type) {
            // The bevel goes on the picture before it is turned in space.
            if (body.format() != QImage::Format_ARGB32_Premultiplied) body = body.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QPainter bp(&body);
            bp.setRenderHint(QPainter::Antialiasing);
            bp.scale(body.width() / out->lr.width(), body.height() / out->lr.height());
            bp.translate(-out->lr.topLeft());
            drawBevel(&bp, Renderer::silhouette(*ctx.doc, it), fx);
        }
        out->body = body;
        out->pixels += qint64(body.width()) * body.height();
    }
    return out;
}

// The layers of a picture are kept by what makes them (its look, its size, the scale, and the colors), so that a page of them scrolled does not blur each again at every step; the
// cache holds a few and no more than a bounded number of pixels. Other objects (whose words or children are not in their look) are made each time.
std::shared_ptr<const EffectLayers> effectLayers(const PaintContext &ctx, const Item &it, double sc)
{
    static QMutex lock;
    static QList<QPair<QByteArray, std::shared_ptr<const EffectLayers>>> kept;
    static qint64 keptPixels = 0;
    const auto *pic = it.type() == ItemType::Picture ? static_cast<const PictureItem *>(&it) : nullptr;
    if (!g_keepLayers || !pic || !pic->chartXml.isEmpty() || !pic->mediaKind.isEmpty()) return makeEffectLayers(ctx, it, sc);
    QByteArray key = QJsonDocument(it.toJson()).toJson(QJsonDocument::Compact) + '|' + QByteArray::number(sc, 'g', 6) + (ctx.doc->slideText ? "|s" : "|p");
    for (const QColor &c : ctx.doc->colors.c) key += c.name(QColor::HexRgb).toLatin1();
    {
        QMutexLocker locker(&lock);
        for (int i = 0; i < kept.size(); ++i)
            if (kept[i].first == key) {
                kept.move(i, 0);
                return kept[0].second;
            }
    }
    const auto made = makeEffectLayers(ctx, it, sc);
    QMutexLocker locker(&lock);
    kept.prepend({key, made});
    keptPixels += made->pixels;
    while (kept.size() > 24 || (keptPixels > 40000000 && kept.size() > 1)) {
        keptPixels -= kept.last().second->pixels;
        kept.removeLast();
    }
    return made;
}

} // namespace

void Renderer::keepEffectLayersForTest(bool on) { g_keepLayers = on; }

qint64 Renderer::effectLayersMadeForTest() { return g_layersMade; }

// The tones of the page so far in Black and White (device pixels), 255 where nothing is drawn.
static std::shared_ptr<QImage> makeTones(const QPainter *p)
{
    const QPaintDevice *d = p->device();
    const double k = std::max(1.0, d->devicePixelRatioF());
    const qint64 w = qint64(std::ceil(d->width() * k)), h = qint64(std::ceil(d->height() * k));
    if (w <= 0 || h <= 0 || w * h > 64000000) return nullptr;
    auto t = std::make_shared<QImage>(int(w), int(h), QImage::Format_Grayscale8);
    t->fill(255);
    return t;
}

// What was drawn into `px` (device pixels) is kept in the tones too.
static void keepTones(const PaintContext &ctx, const QPoint &at, const QImage &out)
{
    if (!ctx.tones) return;
    QPainter tp(ctx.tones.get());
    tp.drawImage(at, out);
}

// An object in the Grayscale or Black and White view: each kind of ink it draws is drawn in color, on its own, into an image of the pixels it covers, and made what the view and the
// object's mode say (one image when the mode treats every kind alike or the object has effects). False when the object is too large to draw so (it is then drawn as it is).
// Printing in grays to a PDF (`viewVector`) draws each kind of ink as vectors instead, with the colors made what the mode says; a picture is converted once.
static bool paintItemInView(QPainter *p, const PaintContext &ctx, const Item &it, BwMode mode)
{
    QVector<InkKind> kinds;   // (in the order the object draws them)
    switch (it.type()) {
    case ItemType::Picture: kinds = {InkKind::Picture}; break;
    case ItemType::Line: kinds = {InkKind::Line}; break;
    case ItemType::TextArt:
    case ItemType::Equation: kinds = {InkKind::Text}; break;
    case ItemType::Shape: kinds = {InkKind::Fill, InkKind::Line, InkKind::Text}; break;
    case ItemType::Text:
    case ItemType::Table: kinds = {InkKind::Fill, InkKind::Text, InkKind::Line}; break;
    default: return false;
    }
    const Effects &fx = it.fx;
    const bool effects = fx.shadow.on || (fx.glow.on && fx.glow.size > 0) || fx.reflection.on || fx.softEdge > 0 || fx.rot3d.x || fx.rot3d.y || fx.bevel.type;
    const ColorView view = ctx.opt.colorView;
    // (Gray view, Black or White: text and the outline of an object with a fill take the opposite tone where they would match it, as in Black and White view)
    const bool flip = view == ColorView::Gray && (mode == BwMode::Black || mode == BwMode::White);
    const bool one = effects || kinds.size() == 1 || (!flip && bwModeIsUniform(view, mode));
    if (ctx.opt.viewVector && view == ColorView::Gray) {
        // (a mode that leaves the grays as they are needs nothing: the PDF makes them gray itself)
        if (mode == BwMode::Auto || mode == BwMode::Color || mode == BwMode::Gray) return false;
        std::shared_ptr<InkImageCache> own = ctx.opt.inkCache ? ctx.opt.inkCache : std::make_shared<InkImageCache>();
        auto vector = [&](unsigned mask, InkKind ink, BwMode inkMode) {
            p->save();
            {
                InkMapDevice dev(p, view, inkMode, ink, own.get());
                QPainter ip(&dev);
                ip.setWorldTransform(p->worldTransform());
                PaintContext c = ctx;
                c.opt.colorView = ColorView::Color;
                c.opt.inkMask = mask;
                c.aroundText = nullptr;
                c.around = nullptr;
                c.mark = nullptr;
                c.markCell = nullptr;
                c.markBlock = nullptr;
                c.markInline = nullptr;
                c.markArtifact = nullptr;
                Renderer::paintItem(&ip, c, it);
            }
            p->restore();
        };
        if (one) vector(kAllInk, kinds.first(), mode);
        else for (InkKind k : kinds) {
            const bool mark = k == InkKind::Text;   // (printing to a PDF flips the text only: the outline cannot be split into its parts over the fill and over the page)
            const bool filled = (it.type() == ItemType::Shape || it.type() == ItemType::Text) && !it.fill.isNone();
            vector(inkBit(k), k, flip && mark && filled ? (mode == BwMode::Black ? BwMode::White : BwMode::Black) : mode);
        }
        return true;
    }
    const double pad = 4 + 6 * it.stroke.width + (effects ? 120 : 0);
    const QTransform dev = p->deviceTransform();
    // (what the painter can reach: its clip, else its whole device)
    const QRect reach = p->hasClipping() ? dev.mapRect(p->clipBoundingRect()).toAlignedRect() : QRect(0, 0, p->device()->width(), p->device()->height());
    const QRect px = dev.mapRect(it.bounds().adjusted(-pad, -pad, pad, pad)).toAlignedRect().intersected(reach);
    if (px.isEmpty()) return true;
    if (qint64(px.width()) * px.height() > 64000000) return false;
    const QTransform into = dev * QTransform::fromTranslate(-px.x(), -px.y());
    const bool chart = it.type() == ItemType::Picture && !static_cast<const PictureItem &>(it).chartXml.isEmpty();
    QImage ownFill;   // (Black and White: this object's own fill as it came out, which its lines and text are made to stand out from)
    auto layer = [&](unsigned mask, InkKind ink) {
        QImage img(px.size(), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter ip(&img);
        ip.setTransform(into);
        PaintContext c = ctx;
        c.opt.colorView = ColorView::Color;
        c.opt.inkMask = mask;
        c.opt.flatFills = view == ColorView::BlackWhite;
        c.aroundText = nullptr;
        Renderer::paintItem(&ip, c, it);
        ip.end();
        InkUnder under{ctx.tones.get(), px.topLeft(), ownFill.isNull() ? nullptr : &ownFill};
        QImage out = convertInkImage(img, view, mode, ink, view == ColorView::BlackWhite ? &under : nullptr, chart);
        if (flip && !one && (ink == InkKind::Line || ink == InkKind::Text) && !ownFill.isNull()) {
            // (Gray view: where the object's own fill lies under it, the tone is the opposite of the fill's)
            for (int y = 0; y < out.height(); ++y) {
                QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
                const QRgb *fillRow = reinterpret_cast<const QRgb *>(ownFill.constScanLine(y));
                for (int x = 0; x < out.width(); ++x) {
                    const int a = qAlpha(row[x]);
                    if (a && qAlpha(fillRow[x])) { const int v = qRed(row[x]) * 2 < a ? a : 0; row[x] = qRgba(v, v, v, a); }
                }
            }
        }
        if ((view == ColorView::BlackWhite || (flip && !one)) && ink == InkKind::Fill) ownFill = out;
        p->save();
        p->setWorldTransform(dev.inverted() * p->worldTransform());
        p->drawImage(px.topLeft(), out);
        p->restore();
        if (view == ColorView::BlackWhite) keepTones(ctx, px.topLeft(), out);
    };
    if (one) {
        layer(kAllInk, kinds.first());
    } else {
        for (InkKind k : kinds) layer(inkBit(k), k);
    }
    return true;
}

void Renderer::paintItem(QPainter *p, const PaintContext &ctx, const Item &it)
{
    if (it.hidden || ctx.opt.hidden.contains(it.id)) return;
    if (ctx.opt.colorView != ColorView::Color) {
        // (an object with no mode of its own is shown as the group around it is)
        const BwMode mode = it.bwMode != BwMode::Auto ? it.bwMode : ctx.opt.groupBwMode;
        if (mode == BwMode::Hidden) return;
        if (it.type() == ItemType::Group) {
            PaintContext inner = ctx;
            inner.opt.groupBwMode = mode;
            for (const auto &c : static_cast<const GroupItem &>(it).children) paintItem(p, inner, *c);
            return;
        }
        if (mode != BwMode::Color && paintItemInView(p, ctx, it, mode)) return;
    }
    if (it.type() == ItemType::Group) {
        for (const auto &c : static_cast<const GroupItem &>(it).children) paintItem(p, ctx, *c);
        return;
    }
    if (it.type() == ItemType::Line) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (it.fx.shadow.on) {
            p->save();
            p->translate(it.fx.shadow.offset());
            LineItem sh = static_cast<const LineItem &>(it);
            QColor sc = it.fx.shadow.color.resolve(ctx.doc->colors);
            sc.setAlphaF(float(1 - it.fx.shadow.transparency));
            sh.stroke.color = ColorRef::rgb(sc);
            paintLine(p, ctx, sh);
            p->restore();
        }
        paintLine(p, ctx, static_cast<const LineItem &>(it));
        p->restore();
        return;
    }
    const ColorScheme &cs = ctx.doc->colors;
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::TextAntialiasing);
    p->setTransform(it.transform(), true);
    const Effects &fx = it.fx;
    const bool raster = fx.softEdge > 0 || fx.rot3d.x || fx.rot3d.y;
    const bool glowOn = fx.glow.on && fx.glow.size > 0;
    if (fx.shadow.on || glowOn || fx.reflection.on || raster) {
        const double sc = std::clamp(deviceScale(p), 0.5, 4.0);
        const std::shared_ptr<const EffectLayers> layers = effectLayers(ctx, it, sc);
        const QRectF lr = layers->lr;
        if (!layers->glow.isNull()) p->drawImage(lr, layers->glow);
        if (!layers->shadow.isNull()) {
            // Keep the shadow direction fixed on the page regardless of rotation/flip.
            QTransform inv;
            inv.scale(it.flipH ? -1 : 1, it.flipV ? -1 : 1);
            inv.rotate(-it.rotation);
            const QPointF off = inv.map(fx.shadow.offset());
            if (fx.shadow.size != 100 && fx.shadow.size > 0) {
                // Larger or smaller than the object, about its middle, and then moved off.
                const QPointF mid(it.rect.width() / 2, it.rect.height() / 2);
                p->save();
                p->translate(mid + off);
                p->scale(fx.shadow.size / 100, fx.shadow.size / 100);
                p->translate(-mid);
                p->drawImage(lr, layers->shadow);
                p->restore();
            } else {
                p->drawImage(lr.translated(off), layers->shadow);
            }
        }
        if (!layers->reflection.isNull()) {
            const QRectF rr(lr.left(), it.rect.height() + fx.reflection.distance - (lr.bottom() - it.rect.height()), lr.width(), lr.height());
            p->drawImage(rr, layers->reflection);
        }
        if (raster) {
            const QImage &body = layers->body;
            if (fx.rot3d.x || fx.rot3d.y) {
                const double ay = qDegreesToRadians(fx.rot3d.y), ax = qDegreesToRadians(fx.rot3d.x);
                const double persp = 0.25 + fx.rot3d.perspective / 200.0;
                const double cw = std::cos(ay), ch = std::cos(ax);
                const double sy = std::sin(ay) * persp, sx = std::sin(ax) * persp;
                const QPointF c = lr.center();
                const double hw = lr.width() / 2 * cw, hh = lr.height() / 2 * ch;
                QPolygonF dst;
                dst << c + QPointF(-hw * (1 + sx), -hh * (1 + sy)) << c + QPointF(hw * (1 + sx), -hh * (1 - sy))
                    << c + QPointF(hw * (1 - sx), hh * (1 - sy)) << c + QPointF(-hw * (1 - sx), hh * (1 + sy));
                QTransform q;
                if (QTransform::quadToQuad(QPolygonF(QRectF(0, 0, body.width(), body.height())), dst, q)) {
                    p->save();
                    p->setTransform(q, true);
                    p->drawImage(QPointF(0, 0), body);
                    p->restore();
                }
            } else {
                p->drawImage(lr, body);
            }
        }
    }
    if (!raster) paintContent(p, ctx, it);
    if (fx.bevel.type && !raster) drawBevel(p, silhouette(*ctx.doc, it), fx);
    p->restore();
}

void Renderer::paintItems(QPainter *p, const PaintContext &ctx, const ItemList &items)
{
    for (const auto &it : items) paintItem(p, ctx, *it);
}

void Renderer::paintBackground(QPainter *p, const PaintContext &ctx, const Fill &bg, const QRectF &r, BwMode mode)
{
    if (bg.type == Fill::NoFill) return;
    const QBrush brush = bg.brush(r, ctx.doc->colors, lookupFor(*ctx.doc));
    if (ctx.opt.colorView != ColorView::Color) {
        // (in the Grayscale and Black and White views the background is drawn in color, on its own, and made what the view says, as a fill is; the standard's White for a background
        // is a white page in Black and White, and nothing in the grays)
        const ColorView view = ctx.opt.colorView;
        if (view == ColorView::Gray && mode == BwMode::White) mode = BwMode::Auto;
        if (mode == BwMode::Hidden) return;
        if (ctx.opt.viewVector && view == ColorView::Gray) {
            if (mode == BwMode::Auto || mode == BwMode::Color || mode == BwMode::Gray) { p->fillRect(r, brush); return; }
            p->save();
            {
                InkMapDevice dev(p, view, mode, InkKind::Fill, ctx.opt.inkCache.get());
                QPainter ip(&dev);
                ip.setWorldTransform(p->worldTransform());
                ip.fillRect(r, brush);
            }
            p->restore();
            return;
        }
        const QTransform dev = p->deviceTransform();
        const QRect reach = p->hasClipping() ? dev.mapRect(p->clipBoundingRect()).toAlignedRect() : QRect(0, 0, p->device()->width(), p->device()->height());
        const QRect px = dev.mapRect(r).toAlignedRect().intersected(reach);
        if (px.isEmpty()) return;
        if (qint64(px.width()) * px.height() <= 64000000) {
            QImage img(px.size(), QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            QPainter ip(&img);
            ip.setTransform(dev * QTransform::fromTranslate(-px.x(), -px.y()));
            PaintContext flat = ctx;
            flat.opt.flatFills = view == ColorView::BlackWhite;
            ip.fillRect(r, viewBrush(flat, brush));
            ip.end();
            const QImage out = convertInkImage(img, view, mode, InkKind::Fill);
            p->save();
            p->setWorldTransform(dev.inverted() * p->worldTransform());
            p->drawImage(px.topLeft(), out);
            p->restore();
            if (view == ColorView::BlackWhite) keepTones(ctx, px.topLeft(), out);
            return;
        }
    }
    p->fillRect(r, brush);
}

void Renderer::paintMaster(QPainter *p, const PaintContext &ctx, const MasterPage &m, double xOffset)
{
    p->save();
    // (a slide's master and layout art that is drawn past the slide's edge, as a design that bleeds, is cut at the edge wherever the slide is shown: it never lies on the area round it)
    if (m.twoPage || ctx.doc->slideText) p->setClipRect(QRectF(QPointF(0, 0), ctx.doc->pageSize()), Qt::IntersectClip);
    p->translate(xOffset, 0);
    paintItems(p, ctx, m.items);
    p->restore();
}

// The objects of the master pages under a page, bottom first: each master's
// own, without its placeholder prompts, down as far as the masters let the
// ones beneath show.
static void paintMastersUnder(QPainter *p, const PaintContext &c, const PageBase &pg, const QVector<MasterPage *> &chain, double xOffset)
{
    if (!pg.showMasterItems || chain.isEmpty()) return;
    int lowest = int(chain.size()) - 1;
    while (lowest > 0 && chain[lowest]->showMasterItems) --lowest;
    for (int i = lowest; i < chain.size(); ++i) {
        const MasterPage &m = *chain[i];
        ItemList shown;
        for (const auto &it : m.items)
            if (!it->role.startsWith(QLatin1String("ph:"))) shown.push_back(it);
        MasterPage drawn;
        drawn.twoPage = m.twoPage;
        drawn.items = std::move(shown);
        Renderer::paintMaster(p, c, drawn, xOffset);
    }
}

// A page's background: its own, else its master's, else that one's base's.
static Fill backgroundOf(const PageBase &pg, const QVector<MasterPage *> &chain)
{
    if (pg.background.type != Fill::NoFill) return pg.background;
    for (int i = int(chain.size()) - 1; i >= 0; --i)
        if (chain[i]->background.type != Fill::NoFill) return chain[i]->background;
    return Fill();
}

// How the background that backgroundOf() gives is shown in the Grayscale and Black and White views: the mode of the page that has it.
static BwMode backgroundModeOf(const PageBase &pg, const QVector<MasterPage *> &chain)
{
    if (pg.background.type != Fill::NoFill) return pg.bgBwMode;
    for (int i = int(chain.size()) - 1; i >= 0; --i)
        if (chain[i]->background.type != Fill::NoFill) return chain[i]->bgBwMode;
    return BwMode::White;
}

void Renderer::paintMasterView(QPainter *p, const PaintContext &ctx, const MasterPage &m, const QRectF &r)
{
    QVector<MasterPage *> chain = ctx.doc->masterChain(&m);
    paintBackground(p, ctx, backgroundOf(m, chain), r, backgroundModeOf(m, chain));
    if (!chain.isEmpty() && chain.last()->id == m.id) chain.removeLast();
    paintMastersUnder(p, ctx, m, chain, 0);
    p->save();
    if (ctx.doc->slideText) p->setClipRect(QRectF(QPointF(0, 0), ctx.doc->pageSize()), Qt::IntersectClip);
    paintItems(p, ctx, m.items);
    p->restore();
}

// Catalog merge: the catalog area's other cells repeat the objects in its
// first cell, each with the next record; while designing on screen they show
// faded, with the field names.
static void paintCatalogCells(QPainter *p, const PaintContext &c, const Page &pg)
{
    const Document &doc = *c.doc;
    const CatalogArea &cat = doc.catalog;
    if (!cat.isActive() || pg.id != cat.pageId) return;
    ItemList tmpl;
    for (const auto &it : pg.items)
        if (cat.inTemplate(it->bounds())) tmpl.push_back(it);
    if (tmpl.empty()) return;
    const QVector<int> rows = doc.merge.includedRows();
    const bool preview = c.opt.mergeRecord >= 0 && !rows.isEmpty();
    if (!preview && c.opt.output) return;
    const int start = preview ? std::max(0, int(rows.indexOf(c.opt.mergeRecord))) : 0;
    for (int k = 1; k < cat.perPage(); ++k) {
        PaintContext ck = c;
        ck.opt.editStory.clear();
        if (preview) {
            if (start + k >= rows.size()) break;
            ck.opt.mergeRecord = rows[start + k];
        }
        const QPointF d = cat.cell(k).topLeft() - cat.cell(0).topLeft();
        p->save();
        if (!preview) p->setOpacity(0.35);
        p->translate(d);
        Renderer::paintItems(p, ck, tmpl);
        p->restore();
    }
}

// A story whose letters are drawn see-through or with an effect list (a shadow, a glow, a reflection: made as soft pictures).
static bool storyUsesTransparency(const Document &doc, const QString &id)
{
    if (id.isEmpty()) return false;
    const Story *st = doc.story(id);
    if (!st || !st->doc) return false;
    for (const QTextFormat &f : st->doc->allFormats()) {
        if (!f.isCharFormat()) continue;
        if (!f.stringProperty(tp::TextFx).isEmpty()) return true;
        if (f.hasProperty(QTextFormat::ForegroundBrush) && f.foreground().color().alpha() < 255) return true;
    }
    return false;
}

static bool fillUsesTransparency(const Fill &f)
{
    if (f.transparency > 0 || blipEffectsClear(f.blipEffects)) return true;
    for (const GradientStop &st : f.stops)
        if (st.transparency > 0) return true;
    return false;
}

// Flattened output (PDF/A allows no transparency): each see-through object becomes an opaque picture of its own area, holding what lies beneath it with the object blended on top.
// Everything else stays as it is, as vector and text, in the order it is stacked: the page's color, the master pages' objects, and the page's objects.
namespace {

struct FlatLayer {
    const Item *item = nullptr;
    double xOffset = 0;      // a master's, on the right page of a two-page spread
    bool clipToPage = false;
    bool master = false;
};

enum class FlatKind { Plain, Whole, Lines };

} // namespace

static void paintFlatLayer(QPainter *p, const PaintContext &c, const FlatLayer &l, const QRectF &pr)
{
    p->save();
    if (l.clipToPage) p->setClipRect(pr, Qt::IntersectClip);
    p->translate(l.xOffset, 0);
    Renderer::paintItem(p, c, *l.item);
    p->restore();
}

static PaintContext withoutMarks(const PaintContext &c)
{
    PaintContext x = c;
    x.opt.noWholePixels = x.opt.noWholePixels || x.opt.flattenTransparency;
    x.opt.flattenTransparency = false;
    x.opt.plainLinesOnly = false;
    x.around = nullptr;
    x.aroundText = nullptr;
    x.mark = nullptr;
    x.markCell = nullptr;
    x.markBlock = nullptr;
    x.markInline = nullptr;
    x.markArtifact = nullptr;
    return x;
}

// The opaque picture of `area` (whole pixels at `scale`): the page's color, the layers beneath `upTo` that reach it, and the layer itself.
static QImage flatPatch(const PaintContext &c, const Fill &bg, const QRectF &pr, const std::vector<FlatLayer> &layers, size_t upTo, const QRectF &area, double scale)
{
    QImage patch(QSize(int(std::lround(area.width() * scale)), int(std::lround(area.height() * scale))).expandedTo(QSize(1, 1)), QImage::Format_RGB32);
    patch.fill(Qt::white);
    QPainter pp(&patch);
    pp.setRenderHint(QPainter::Antialiasing);
    pp.setRenderHint(QPainter::TextAntialiasing);
    pp.setRenderHint(QPainter::SmoothPixmapTransform);
    pp.scale(patch.width() / area.width(), patch.height() / area.height());
    pp.translate(-area.topLeft());
    const PaintContext under = withoutMarks(c);
    Renderer::paintBackground(&pp, under, bg, pr);
    for (size_t j = 0; j <= upTo; ++j) {
        const QRectF b = layers[j].item->bounds().translated(layers[j].xOffset, 0).adjusted(-40, -40, 40, 40);
        if (j < upTo && !b.intersects(area)) continue;
        paintFlatLayer(&pp, under, layers[j], pr);
    }
    return patch;
}

// A picture's area made whole points (and not whole pixels of the picture): a reader showing the page at a whole number of pixels to the point (72 dpi on a screen) then puts the edge of the
// picture on an edge of its pixels, where the page's own vector shapes have theirs, and no seam shows along it.
static QRectF snapped(const QRectF &r)
{
    return QRectF(QPointF(std::floor(r.left()), std::floor(r.top())), QPointF(std::ceil(r.right()), std::ceil(r.bottom())));
}

QImage LayoutCache::sharedPatch(const QImage &patch)
{
    // (the same picture on page after page, a master's, is one picture in the PDF: the writer keeps each picture it is given once)
    for (const QImage &known : std::as_const(m_flatPatches))
        if (known.size() == patch.size() && known == patch) return known;
    m_flatPatches.prepend(patch);
    while (m_flatPatches.size() > 8) m_flatPatches.removeLast();
    return patch;
}

static void paintPageFlat(QPainter *p, const PaintContext &ctx, const PaintContext &c, const Page &pg, MasterPage *m, const QVector<MasterPage *> &chain, const Fill &bg, int pageIndex)
{
    const Document &doc = *ctx.doc;
    const QRectF pr(QPointF(0, 0), doc.pageSize());
    const double scale = ctx.opt.flattenDpi / 72.0;
    // The page's color: a see-through solid one is made solid here (laid on white); another (a picture, a gradient) is one picture of itself.
    if (ctx.markArtifact) ctx.markArtifact(p, true);
    if (fillUsesTransparency(bg)) {
        const QBrush brush = bg.brush(pr, doc.colors, lookupFor(doc));
        if (brush.style() == Qt::SolidPattern) {
            const QColor k = brush.color();
            const double a = k.alphaF();
            p->fillRect(pr, QColor::fromRgbF(k.redF() * a + (1 - a), k.greenF() * a + (1 - a), k.blueF() * a + (1 - a)));
        } else {
            QImage under(QSize(int(std::lround(pr.width() * scale)), int(std::lround(pr.height() * scale))).expandedTo(QSize(1, 1)), QImage::Format_RGB32);
            under.fill(Qt::white);
            QPainter pp(&under);
            pp.setRenderHint(QPainter::Antialiasing);
            pp.scale(under.width() / pr.width(), under.height() / pr.height());
            Renderer::paintBackground(&pp, withoutMarks(c), bg, pr);
            pp.end();
            p->drawImage(pr, under);
        }
    } else {
        Renderer::paintBackground(p, c, bg, pr);
    }
    if (ctx.markArtifact) ctx.markArtifact(p, false);
    // The layers, bottom first.
    std::vector<FlatLayer> layers;
    if (m && !ctx.opt.noMaster && pg.showMasterItems && !chain.isEmpty()) {
        const double xOffset = m->twoPage && (pageIndex + 1) % 2 == 1 ? -doc.pageSize().width() : 0;
        int lowest = int(chain.size()) - 1;
        while (lowest > 0 && chain[lowest]->showMasterItems) --lowest;
        for (int i = lowest; i < chain.size(); ++i)
            for (const auto &it : chain[i]->items)
                if (!it->role.startsWith(QLatin1String("ph:")) && !it->hidden && !ctx.opt.hidden.contains(it->id))
                    layers.push_back({it.get(), xOffset, chain[i]->twoPage || doc.slideText, true});
    }
    const size_t masters = layers.size();
    for (const auto &it : pg.items)
        if (!it->hidden && !ctx.opt.hidden.contains(it->id)) layers.push_back({it.get(), 0, false, false});
    for (size_t k = 0; k < layers.size(); ++k) {
        const FlatLayer &l = layers[k];
        const Item &it = *l.item;
        const bool master = k < masters;
        if (master) {
            if (ctx.markArtifact) ctx.markArtifact(p, true);
        } else if (ctx.mark) {
            ctx.mark(p, it, true);
        }
        const auto closed = qScopeGuard([&] {
            if (master) {
                if (ctx.markArtifact) ctx.markArtifact(p, false);
            } else if (ctx.mark) {
                ctx.mark(p, it, false);
            }
        });
        FlatKind kind = FlatKind::Plain;
        QVector<QRectF> bands;
        if (Renderer::usesTransparency(doc, it)) {
            kind = FlatKind::Whole;
            // A text box whose see-through letters (or effects) are in some of its lines: only those lines are pictures.
            if (it.type() == ItemType::Text && !Renderer::itemUsesTransparency(doc, it, false) && !static_cast<const TextItem &>(it).vertical) {
                const LayoutCache::FrameLayout fl = ctx.cache->textFrame(doc, static_cast<const TextItem &>(it), c.pageNumber, c.opt);
                if (fl.layout && fl.frame >= 0) {
                    const QTransform t = it.transform();
                    for (const QRectF &band : fl.layout->seeThroughLines(fl.frame)) bands << t.mapRect(band).translated(l.xOffset, 0);
                    kind = bands.isEmpty() ? FlatKind::Plain : FlatKind::Lines;
                }
            }
        }
        if (kind == FlatKind::Plain) {
            paintFlatLayer(p, c, l, pr);
            continue;
        }
        QVector<QRectF> areas;
        if (kind == FlatKind::Whole) {
            const double margin = it.fx.any() ? 40 : 4;
            areas << it.bounds().translated(l.xOffset, 0).adjusted(-margin, -margin, margin, margin);
        } else {
            // The text as text, but for the lines drawn as pictures; each of these (those that touch each other are one) is a picture of its own area.
            PaintContext plain = c;
            plain.opt.plainLinesOnly = true;
            paintFlatLayer(p, plain, l, pr);
            std::sort(bands.begin(), bands.end(), [](const QRectF &a, const QRectF &b) { return a.top() < b.top(); });
            for (const QRectF &band : std::as_const(bands)) {
                const QRectF grown = band.adjusted(-24, -24, 24, 24);
                if (!areas.isEmpty() && areas.last().intersects(grown)) areas.last() = areas.last().united(grown);
                else areas << grown;
            }
            // (a text of very many such lines is one picture: each picture costs a pass over what lies beneath it)
            if (areas.size() > 24) {
                QRectF all = areas.first();
                for (const QRectF &a : std::as_const(areas)) all = all.united(a);
                areas = {all};
            }
        }
        for (const QRectF &want : std::as_const(areas)) {
            const QRectF br = snapped(want.intersected(pr));
            if (br.isEmpty()) continue;
            const QImage patch = ctx.cache->sharedPatch(flatPatch(c, bg, pr, layers, k, br, scale));
            p->drawImage(br, patch);
        }
    }
}

void Renderer::paintPage(QPainter *p, const PaintContext &ctx, int pageIndex)
{
    const Document &doc = *ctx.doc;
    if (pageIndex < 0 || pageIndex >= doc.pages.size()) return;
    // The pictures of the page's text effects, all together, are held to one budget.
    EffectBudget effectPixels(p);
    const Page &pg = *doc.pages[pageIndex];
    LayoutCache::Pass pass(ctx.cache);
    PaintContext c = ctx;
    c.pageNumber = pageIndex + 1;
    c.pageCount = doc.pages.size();
    c.fieldWork = std::make_shared<FieldWork>();
    if (ctx.opt.colorView == ColorView::BlackWhite && !c.tones) c.tones = makeTones(p);
    const QRectF pr(QPointF(0, 0), doc.pageSize());
    MasterPage *m = doc.masterFor(pg);
    const QVector<MasterPage *> chain = doc.masterChain(m);
    const Fill bg = backgroundOf(pg, chain);
    if (ctx.opt.flattenTransparency) {
        c.opt.noWholePixels = true;
        paintPageFlat(p, ctx, c, pg, m, chain, bg, pageIndex);
        return;
    }
    if (ctx.markArtifact) ctx.markArtifact(p, true);
    paintBackground(p, c, bg, pr, backgroundModeOf(pg, chain));
    if (m && !ctx.opt.noMaster) {
        const bool right = (pageIndex + 1) % 2 == 1;
        paintMastersUnder(p, c, pg, chain, m->twoPage && right ? -doc.pageSize().width() : 0);
    }
    if (ctx.markArtifact) ctx.markArtifact(p, false);
    if (ctx.around || ctx.mark) {
        for (const auto &it : pg.items) {
            const bool marked = ctx.mark && !it->hidden && !ctx.opt.hidden.contains(it->id);
            if (marked) ctx.mark(p, *it, true);
            if (ctx.around) ctx.around(p, *it, [&](QPainter *pp) { paintItem(pp, c, *it); });
            else paintItem(p, c, *it);
            if (marked) ctx.mark(p, *it, false);
        }
    } else {
        paintItems(p, c, pg.items);
    }
    if (ctx.markArtifact) ctx.markArtifact(p, true);
    paintCatalogCells(p, c, pg);
    if (ctx.markArtifact) ctx.markArtifact(p, false);
}

bool Renderer::usesTransparency(const Document &doc, const Item &it)
{
    return itemUsesTransparency(doc, it, true);
}

bool Renderer::itemUsesTransparency(const Document &doc, const Item &it, bool withText)
{
    if (it.fx.any()) return true;
    if (it.fill.transparency > 0 || it.stroke.transparency > 0 || blipEffectsClear(it.fill.blipEffects)) return true;
    for (const GradientStop &st : it.fill.stops)
        if (st.transparency > 0) return true;
    switch (it.type()) {
    case ItemType::Text:
        return withText && storyUsesTransparency(doc, static_cast<const TextItem &>(it).storyId);
    case ItemType::Shape:
        return withText && storyUsesTransparency(doc, static_cast<const ShapeItem &>(it).storyId);
    case ItemType::Group:
        for (const auto &ch : static_cast<const GroupItem &>(it).children)
            if (usesTransparency(doc, *ch)) return true;
        return false;
    case ItemType::Picture: {
        const auto &pic = static_cast<const PictureItem &>(it);
        if (pic.transparency > 0 || pic.hasTransparentColor || blipEffectsClear(pic.blipEffects)) return true;
        if (pic.imageId.isEmpty()) return false;
        // Cache per picture whether any pixel is see-through.
        jp::threadcheck::guiOnlyCache();
        static QHash<QString, bool> seeThrough;
        const QString key = pic.imageId + QString::number(doc.images.value(pic.imageId).bytes.size());
        auto f = seeThrough.constFind(key);
        if (f != seeThrough.constEnd()) return *f;
        const QImage img = doc.image(pic.imageId);
        bool any = false;
        if (img.hasAlphaChannel()) {
            const QImage a = img.convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < a.height() && !any; ++y) {
                const QRgb *line = reinterpret_cast<const QRgb *>(a.constScanLine(y));
                for (int x = 0; x < a.width(); ++x)
                    if (qAlpha(line[x]) < 255) { any = true; break; }
            }
        }
        seeThrough.insert(key, any);
        return any;
    }
    default:
        return false;
    }
}

QImage Renderer::renderToImage(const PaintContext &ctx, int pageIndex, double scale, bool transparent)
{
    const QSizeF ps = ctx.doc->pageSize();
    QImage img((ps * scale).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    img.fill(transparent ? Qt::transparent : Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.scale(scale, scale);
    paintPage(&p, ctx, pageIndex);
    p.end();
    return img;
}

QImage Renderer::renderItemsToImage(const PaintContext &ctx, const ItemList &items, double scale, double pad)
{
    const QRectF b = unionBounds(items).adjusted(-pad, -pad, pad, pad);
    QImage img((b.size() * scale).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(scale, scale);
    p.translate(-b.topLeft());
    paintItems(&p, ctx, items);
    p.end();
    return img;
}

} // namespace jp
