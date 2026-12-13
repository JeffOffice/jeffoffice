#include "core/imgeffect.h"

#include "core/picturefx.h"

#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <algorithm>

namespace jp {

namespace {

const char kA14Namespace[] = "http://schemas.microsoft.com/office/drawing/2010/main";

// The artistic effects of the format (the extension's own specification is not among the ones held here: the names are from memory, three of them seen in files),
// so a name not in the list is kept as it is read. Each has one setting besides its transparency.
const QSet<QString> &knownKinds()
{
    static const QSet<QString> kinds = {
        QStringLiteral("artisticBlur"), QStringLiteral("artisticCement"), QStringLiteral("artisticChalkSketch"), QStringLiteral("artisticCrisscrossEtching"),
        QStringLiteral("artisticCutout"), QStringLiteral("artisticFilmGrain"), QStringLiteral("artisticGlass"), QStringLiteral("artisticGlowDiffused"),
        QStringLiteral("artisticGlowEdges"), QStringLiteral("artisticLightScreen"), QStringLiteral("artisticLineDrawing"), QStringLiteral("artisticMarker"),
        QStringLiteral("artisticMosiaicBubbles"), QStringLiteral("artisticPaintBrush"), QStringLiteral("artisticPaintStrokes"), QStringLiteral("artisticPastelsSmooth"),
        QStringLiteral("artisticPencilGrayscale"), QStringLiteral("artisticPencilSketch"), QStringLiteral("artisticPhotocopy"), QStringLiteral("artisticPlasticWrap"),
        QStringLiteral("artisticTexturizer"), QStringLiteral("artisticWatercolorSponge")};
    return kinds;
}

// A whole number from a setting's text, or `standard` when it is not one; kept inside 0 to kMaxImgEffectSetting.
int settingOf(const ImgEffect &e, const QString &name, int standard)
{
    const QString text = e.setting(name);
    bool ok = false;
    const qlonglong v = text.toLongLong(&ok);
    return ok ? int(std::clamp<qlonglong>(v, 0, kMaxImgEffectSetting)) : standard;
}

} // namespace

QString ImgEffect::setting(const QString &name) const
{
    for (const auto &s : settings)
        if (s.first == name) return s.second;
    return QString();
}

bool isArtisticImgEffect(const QString &kind) { return knownKinds().contains(kind) || (kind.startsWith(QLatin1String("artistic")) && kind.size() <= kMaxImgEffectText); }

QVector<ImgEffect> artisticImgEffectsIn(const QString &xml)
{
    QVector<ImgEffect> out;
    if (!xml.contains(QLatin1String("artistic"))) return out;
    QXmlStreamReader r(xml);
    while (!r.atEnd() && out.size() < kMaxImgEffects) {
        if (r.readNext() != QXmlStreamReader::StartElement) continue;
        if (r.namespaceUri() != QLatin1String(kA14Namespace) || !isArtisticImgEffect(r.name().toString())) continue;
        ImgEffect e;
        e.kind = r.name().toString();
        for (const QXmlStreamAttribute &a : r.attributes()) {
            if (e.settings.size() >= kMaxImgEffectSettings) break;
            e.settings.append({a.name().toString().left(kMaxImgEffectText), a.value().toString().left(kMaxImgEffectText)});
        }
        out.append(e);
    }
    // (Text cut out of a file whose root declares the prefix is not well formed alone: its names are read by their look, with no settings.)
    if (out.isEmpty() && r.hasError()) {
        static const QRegularExpression named(QStringLiteral("<\\w+:(artistic\\w{1,40})[\\s/>]"));
        QRegularExpressionMatchIterator it = named.globalMatch(xml);
        while (it.hasNext() && out.size() < kMaxImgEffects) out.append(ImgEffect{it.next().captured(1), {}});
    }
    return out;
}

bool imgEffectFilter(const ImgEffect &effect, BlipEffect *out)
{
    BlipEffect f;
    f.kind = BlipEffect::Artistic;
    if (effect.kind == QLatin1String("artisticBlur")) {
        f.style = int(ArtisticStyle::Blur);
        f.amount = settingOf(effect, QStringLiteral("radius"), 10) / double(kMaxImgEffectSetting);
    } else if (effect.kind == QLatin1String("artisticPencilGrayscale")) {
        f.style = int(ArtisticStyle::PencilGrayscale);
        f.amount = settingOf(effect, QStringLiteral("pencilSize"), 10) / double(kMaxImgEffectSetting);
    } else {
        return false;
    }
    if (out) *out = f;
    return true;
}

QImage drawImgEffect(const QImage &image, const ImgEffect &effect, const std::atomic<bool> *stop, FilterCount *count)
{
    BlipEffect f;
    if (image.isNull() || !imgEffectFilter(effect, &f)) return image;
    return applyBlipFilter(pictureFxWorkCopy(image, stop), f, stop, count);
}

} // namespace jp
