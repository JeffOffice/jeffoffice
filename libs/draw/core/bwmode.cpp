#include "core/bwmode.h"

#include <QBrush>
#include <QColor>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QTextLayout>
#include <algorithm>
#include <array>
#include <atomic>

namespace jp {

namespace {
const char *const kNames[kBwModeCount] = {"auto", "clr", "gray", "ltGray", "invGray", "grayWhite", "blackGray", "blackWhite", "black", "white", "hidden"};
std::atomic<qint64> g_converted{0};
}

QString bwModeName(BwMode m) { return QLatin1String(kNames[int(m)]); }

BwMode bwModeFromName(const QString &name)
{
    for (int i = 0; i < kBwModeCount; ++i)
        if (name == QLatin1String(kNames[i])) return BwMode(i);
    return BwMode::Auto;
}

int blackWhiteTone(BwMode mode, InkKind ink, int g, int behind, int own)
{
    g = std::clamp(g, 0, 255);
    if (mode == BwMode::Hidden) return -1;
    const bool mark = ink == InkKind::Line || ink == InkKind::Text;
    if (!mark) {
        switch (mode) {
        case BwMode::InverseGray: return 255 - g < 128 ? 0 : 255;
        case BwMode::GrayWhite:
        case BwMode::BlackGray:
        case BwMode::BlackWhite: return ink == InkKind::Fill ? 255 : (g < 128 ? 0 : 255);
        case BwMode::Black: return 0;
        case BwMode::White: return 255;
        default: return g < 128 ? 0 : 255;
        }
    }
    int ownTone;
    switch (mode) {
    case BwMode::GrayWhite:
    case BwMode::BlackGray:
    case BwMode::BlackWhite:
    case BwMode::Black: ownTone = 0; break;
    case BwMode::White: ownTone = 255; break;
    default: return 255 - behind;
    }
    return own >= 0 && own == ownTone ? 255 - ownTone : ownTone;
}

int viewGray(ColorView view, BwMode mode, InkKind ink, int g)
{
    g = std::clamp(g, 0, 255);
    if (view == ColorView::Color) return g;
    if (view == ColorView::BlackWhite) return blackWhiteTone(mode, ink, g, 255, -1);
    const bool shape = ink == InkKind::Fill, mark = ink == InkKind::Line || ink == InkKind::Text;
    int v = g;
    switch (mode) {
    case BwMode::Auto:
    case BwMode::Color:
    case BwMode::Gray: break;
    case BwMode::LightGray: v = 255 - (255 - g) / 2; break;
    case BwMode::InverseGray: v = 255 - g; break;
    case BwMode::GrayWhite: if (shape) v = 255; break;
    case BwMode::BlackGray: if (mark) v = 0; break;
    case BwMode::BlackWhite: v = shape ? 255 : mark ? 0 : (g < 128 ? 0 : 255); break;
    case BwMode::Black: v = 0; break;
    case BwMode::White: v = 255; break;
    case BwMode::Hidden: return -1;
    }
    return v;
}

bool bwModeIsUniform(ColorView view, BwMode mode)
{
    // (in Black and White view a line or text depends on what is behind it, so each kind of ink is made on its own)
    if (view == ColorView::BlackWhite) return mode == BwMode::Hidden;
    for (int g : {0, 90, 200, 255}) {
        const int f = viewGray(view, mode, InkKind::Fill, g);
        for (int k = 1; k < kInkCount; ++k)
            if (viewGray(view, mode, InkKind(k), g) != f) return false;
    }
    return true;
}

QImage convertInkImage(const QImage &in, ColorView view, BwMode mode, InkKind ink, const InkUnder *under, bool patterned)
{
    g_converted.fetch_add(1, std::memory_order_relaxed);
    std::array<uchar, 256> lut;
    for (int g = 0; g < 256; ++g) lut[size_t(g)] = uchar(std::max(0, viewGray(view, mode, ink, g)));
    const bool none = viewGray(view, mode, ink, 0) < 0;
    QImage out = in.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // (the gray of each color as it is without its see-through, by the conversion of Qt that printing in gray has always used, so the page comes out as it did)
    QImage colors(out.size(), QImage::Format_RGB32);
    for (int y = 0; y < out.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(out.constScanLine(y));
        QRgb *to = reinterpret_cast<QRgb *>(colors.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const QRgb px = row[x];
            const int a = qAlpha(px);
            to[x] = a ? qRgb(std::min(255, qRed(px) * 255 / a), std::min(255, qGreen(px) * 255 / a), std::min(255, qBlue(px) * 255 / a)) : qRgb(0, 0, 0);
        }
    }
    const QImage grays = colors.convertToFormat(QImage::Format_Grayscale8);
    static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const bool mark = ink == InkKind::Line || ink == InkKind::Text;
    for (int y = 0; y < out.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        const uchar *gray = grays.constScanLine(y);
        for (int x = 0; x < out.width(); ++x) {
            const QRgb px = row[x];
            int a = qAlpha(px);
            if (a == 0 || none) { row[x] = 0; continue; }
            if (view == ColorView::BlackWhite) {
                // (whole or none, and only black or white)
                if (a < 128) { row[x] = 0; continue; }
                int v;
                if (patterned && ink == InkKind::Picture && mode != BwMode::Black && mode != BwMode::White) {
                    const int g = mode == BwMode::InverseGray ? 255 - gray[x] : gray[x];
                    v = g < (bayer[y & 3][x & 3] * 16 + 8) ? 0 : 255;
                } else {
                    int behind = 255, own = -1;
                    if (mark && under) {
                        if (under->behind) {
                            const QPoint at(x + under->at.x(), y + under->at.y());
                            if (under->behind->rect().contains(at)) behind = under->behind->constScanLine(at.y())[at.x()];
                        }
                        if (under->own && qAlpha(under->own->pixel(x, y))) own = qRed(under->own->pixel(x, y));
                    }
                    v = blackWhiteTone(mode, ink, gray[x], behind, own);
                }
                row[x] = v < 0 ? 0 : qRgba(v, v, v, 255);
                continue;
            }
            const int v = lut[gray[x]] * a / 255;
            row[x] = a ? qRgba(v, v, v, a) : 0;
        }
    }
    return out;
}

qint64 convertedInkImages() { return g_converted.load(); }

QColor convertInkColor(const QColor &c, ColorView view, BwMode mode, InkKind ink)
{
    const int g = (c.red() * 11 + c.green() * 16 + c.blue() * 5) / 32;   // (Qt's own gray of a color)
    const int v = viewGray(view, mode, ink, g);
    return v < 0 ? QColor(0, 0, 0, 0) : QColor(v, v, v, c.alpha());
}

QImage InkImageCache::get(const QImage &in, ColorView view, BwMode mode, InkKind ink)
{
    const quint64 key = quint64(in.cacheKey()) * 1000003u + quint64(int(view)) * 1009u + quint64(int(mode)) * 31u + quint64(int(ink));
    const auto found = m_images.constFind(key);
    if (found != m_images.constEnd()) return *found;
    const QImage out = convertInkImage(in, view, mode, ink);
    if (m_bytes > (256ll << 20)) { m_images.clear(); m_bytes = 0; }
    m_images.insert(key, out);
    m_bytes += out.sizeInBytes();
    return out;
}

namespace {

// The engine of InkMapDevice: keeps the state of its own painter on the target's, with the colors converted, and passes each drawing on.
class InkMapEngine : public QPaintEngine {
public:
    InkMapEngine(QPainter *target, ColorView view, BwMode mode, InkKind ink, InkImageCache *cache)
        : QPaintEngine(QPaintEngine::AllFeatures), m_t(target), m_view(view), m_mode(mode), m_ink(ink), m_cache(cache ? cache : &m_own), m_hadClip(target->hasClipping())
    {
        if (m_hadClip) m_baseClip = target->worldTransform().map(target->clipPath());   // (in device coordinates)
    }
    bool begin(QPaintDevice *) override { setActive(true); return true; }
    bool end() override { setActive(false); return true; }
    Type type() const override { return QPaintEngine::User; }

    void updateState(const QPaintEngineState &s) override
    {
        const DirtyFlags f = s.state();
        if (f & DirtyTransform) m_t->setWorldTransform(s.transform());
        if (f & DirtyPen) {
            QPen pen = s.pen();
            pen.setBrush(map(pen.brush()));
            m_t->setPen(pen);
        }
        if (f & DirtyBrush) m_t->setBrush(map(s.brush()));
        if (f & DirtyBrushOrigin) m_t->setBrushOrigin(s.brushOrigin());
        if (f & DirtyBackground) m_t->setBackground(map(s.backgroundBrush()));
        if (f & DirtyBackgroundMode) m_t->setBackgroundMode(s.backgroundMode());
        if (f & DirtyFont) m_t->setFont(s.font());
        if (f & DirtyHints) {
            m_t->setRenderHints(QPainter::RenderHints(0xff), false);
            m_t->setRenderHints(s.renderHints(), true);
        }
        if (f & DirtyCompositionMode) m_t->setCompositionMode(s.compositionMode());
        if (f & DirtyOpacity) m_t->setOpacity(s.opacity());
        if (f & (DirtyClipPath | DirtyClipRegion | DirtyClipEnabled)) {
            // (a clip comes in the painter's own coordinates, as it is set under the transform in effect; the clip the target had to begin with is what a replaced clip falls back to)
            const QTransform now = m_t->worldTransform();
            auto base = [&] {
                if (m_hadClip) m_t->setClipPath(now.inverted().map(m_baseClip), Qt::ReplaceClip);
                else m_t->setClipping(false);
            };
            const Qt::ClipOperation op = s.clipOperation();
            if (!s.isClipEnabled() || op == Qt::NoClip) {
                base();
            } else {
                if (op == Qt::ReplaceClip) base();
                const Qt::ClipOperation then = op == Qt::ReplaceClip ? Qt::IntersectClip : op;
                if (f & DirtyClipPath) m_t->setClipPath(s.clipPath(), then);
                else if (f & DirtyClipRegion) m_t->setClipRegion(s.clipRegion(), then);
                else m_t->setClipping(true);
            }
        }
    }

    void drawRects(const QRectF *r, int n) override { m_t->drawRects(r, n); }
    void drawRects(const QRect *r, int n) override { m_t->drawRects(r, n); }
    void drawLines(const QLineF *l, int n) override { m_t->drawLines(l, n); }
    void drawLines(const QLine *l, int n) override { m_t->drawLines(l, n); }
    void drawEllipse(const QRectF &r) override { m_t->drawEllipse(r); }
    void drawEllipse(const QRect &r) override { m_t->drawEllipse(r); }
    void drawPath(const QPainterPath &p) override { m_t->drawPath(p); }
    void drawPoints(const QPointF *p, int n) override { m_t->drawPoints(p, n); }
    void drawPoints(const QPoint *p, int n) override { m_t->drawPoints(p, n); }
    void drawPolygon(const QPointF *p, int n, PolygonDrawMode mode) override
    {
        if (mode == PolylineMode) m_t->drawPolyline(p, n);
        else if (mode == ConvexMode) m_t->drawConvexPolygon(p, n);
        else m_t->drawPolygon(p, n, mode == WindingMode ? Qt::WindingFill : Qt::OddEvenFill);
    }
    void drawPolygon(const QPoint *p, int n, PolygonDrawMode mode) override
    {
        if (mode == PolylineMode) m_t->drawPolyline(p, n);
        else if (mode == ConvexMode) m_t->drawConvexPolygon(p, n);
        else m_t->drawPolygon(p, n, mode == WindingMode ? Qt::WindingFill : Qt::OddEvenFill);
    }
    void drawPixmap(const QRectF &r, const QPixmap &pm, const QRectF &sr) override { m_t->drawPixmap(r, QPixmap::fromImage(m_cache->get(pm.toImage(), m_view, m_mode, m_ink)), sr); }
    void drawTiledPixmap(const QRectF &r, const QPixmap &pm, const QPointF &p) override { m_t->drawTiledPixmap(r, QPixmap::fromImage(m_cache->get(pm.toImage(), m_view, m_mode, m_ink)), p); }
    void drawImage(const QRectF &r, const QImage &img, const QRectF &sr, Qt::ImageConversionFlags flags) override { m_t->drawImage(r, m_cache->get(img, m_view, m_mode, m_ink), sr, flags); }
    void drawTextItem(const QPointF &p, const QTextItem &ti) override { m_t->drawTextItem(p, ti); }

private:
    QBrush map(const QBrush &b)
    {
        QBrush out = b;
        switch (b.style()) {
        case Qt::NoBrush: return b;
        case Qt::LinearGradientPattern:
        case Qt::RadialGradientPattern:
        case Qt::ConicalGradientPattern: {
            QGradient g = *b.gradient();
            QGradientStops stops = g.stops();
            for (auto &s : stops) s.second = convertInkColor(s.second, m_view, m_mode, m_ink);
            g.setStops(stops);
            out = QBrush(g);
            out.setTransform(b.transform());
            return out;
        }
        case Qt::TexturePattern:
            out = QBrush(m_cache->get(b.textureImage(), m_view, m_mode, m_ink));
            out.setTransform(b.transform());
            return out;
        default: out.setColor(convertInkColor(b.color(), m_view, m_mode, m_ink)); return out;
        }
    }

    QPainter *m_t;
    ColorView m_view;
    BwMode m_mode;
    InkKind m_ink;
    InkImageCache m_own;
    InkImageCache *m_cache;
    bool m_hadClip;
    QPainterPath m_baseClip;
};

} // namespace

InkMapDevice::InkMapDevice(QPainter *target, ColorView view, BwMode mode, InkKind ink, InkImageCache *cache) : m_engine(new InkMapEngine(target, view, mode, ink, cache)), m_target(target) {}
InkMapDevice::~InkMapDevice() = default;
QPaintEngine *InkMapDevice::paintEngine() const { return m_engine.get(); }

int InkMapDevice::metric(PaintDeviceMetric m) const
{
    const QPaintDevice *d = m_target->device();
    switch (m) {
    case PdmWidth: return d->width();
    case PdmHeight: return d->height();
    case PdmWidthMM: return d->widthMM();
    case PdmHeightMM: return d->heightMM();
    case PdmNumColors: return d->colorCount();
    case PdmDepth: return d->depth();
    case PdmDpiX: return d->logicalDpiX();
    case PdmDpiY: return d->logicalDpiY();
    case PdmPhysicalDpiX: return d->physicalDpiX();
    case PdmPhysicalDpiY: return d->physicalDpiY();
    case PdmDevicePixelRatio: return 1;
    case PdmDevicePixelRatioScaled: return int(devicePixelRatioFScale());
    default: return 0;
    }
}


} // namespace jp
