#include "core/bwmode.h"

#include <QColor>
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

int viewGray(ColorView view, BwMode mode, InkKind ink, int g)
{
    g = std::clamp(g, 0, 255);
    if (view == ColorView::Color) return g;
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
    // (pure black and white: each point is black or white from the middle of the gray, as printing makes it)
    if (view == ColorView::BlackWhite) v = v < 128 ? 0 : 255;
    return v;
}

bool bwModeIsUniform(ColorView view, BwMode mode)
{
    for (int g : {0, 90, 200, 255}) {
        const int f = viewGray(view, mode, InkKind::Fill, g);
        for (int k = 1; k < kInkCount; ++k)
            if (viewGray(view, mode, InkKind(k), g) != f) return false;
    }
    return true;
}

QImage convertInkImage(const QImage &in, ColorView view, BwMode mode, InkKind ink)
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
    for (int y = 0; y < out.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        const uchar *gray = grays.constScanLine(y);
        for (int x = 0; x < out.width(); ++x) {
            const QRgb px = row[x];
            int a = qAlpha(px);
            if (a == 0 || none) { row[x] = 0; continue; }
            if (view == ColorView::BlackWhite) a = a < 128 ? 0 : 255;
            const int v = lut[gray[x]] * a / 255;
            row[x] = a ? qRgba(v, v, v, a) : 0;
        }
    }
    return out;
}

qint64 convertedInkImages() { return g_converted.load(); }

} // namespace jp
