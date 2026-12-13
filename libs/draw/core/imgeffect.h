#pragma once
// The artistic effects another program lists on a picture (a14:imgProps in an extension of the picture's blip, on each effect an element named artisticBlur,
// artisticPencilGrayscale, and so on, with its settings as attributes). The blip holds the finished picture, drawn with them; the extension (and the layer part it
// names, which holds the picture as it was) is kept as the file had it (PictureItem::keptBlip), and this reads from it what the effect is and how it is set, so that
// the apps can say what a picture carries. The settings are kept as the file wrote them, whether or not this table knows the kind.

#include "core/blipeffect.h"

#include <QImage>
#include <QPair>
#include <QString>
#include <QVector>
#include <atomic>

namespace jp {

struct FilterCount;

// What one picture may list (a file lists one), how many settings an effect keeps, and how long a name or a value.
constexpr int kMaxImgEffects = 8;
constexpr int kMaxImgEffectSettings = 8;
constexpr int kMaxImgEffectText = 48;
// The largest value a setting of an effect we draw is given (the format's own range for a radius or a pencil size is 0 to 100), so a hostile value works as 100 does.
constexpr int kMaxImgEffectSetting = 100;

struct ImgEffect {
    QString kind;   // the element's name without its prefix ("artisticBlur")
    QVector<QPair<QString, QString>> settings;   // attribute names and values, as written
    QString setting(const QString &name) const;
    bool operator==(const ImgEffect &o) const { return kind == o.kind && settings == o.settings; }
};

// Whether the name is one of the artistic effects the format lists (the table in imgeffect.cpp; a name that starts with "artistic" is taken for one too, so a newer effect is kept and counted).
bool isArtisticImgEffect(const QString &kind);
// The artistic effects in `xml` (an extension of a blip, or the text around it) in order, to kMaxImgEffects. Text that is not well formed gives those read before the fault.
QVector<ImgEffect> artisticImgEffectsIn(const QString &xml);
// The picture filter that draws the effect (core/picturefx.h) and how strong, from the effect's settings (a setting that is missing is the format's default, one over the range is the top
// of it); false for an effect this program does not draw.
bool imgEffectFilter(const ImgEffect &effect, BlipEffect *out);
// `image` with the effect drawn on a copy of at most kPictureFxWorkPixels (the picture as it is for an effect not drawn); `count` as in applyBlipFilter.
QImage drawImgEffect(const QImage &image, const ImgEffect &effect, const std::atomic<bool> *stop = nullptr, FilterCount *count = nullptr);

} // namespace jp
