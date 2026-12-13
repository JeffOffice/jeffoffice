#pragma once
// The artistic effects another program lists on a picture (a14:imgProps in an extension of the picture's blip, on each effect an element named artisticBlur,
// artisticPencilGrayscale, and so on, with its settings as attributes). The blip holds the finished picture, drawn with them; the extension (and the layer part it
// names, which holds the picture as it was) is kept as the file had it (PictureItem::keptBlip), and this reads from it what the effect is and how it is set, so that
// the apps can say what a picture carries. The settings are kept as the file wrote them, whether or not this table knows the kind.

#include <QPair>
#include <QString>
#include <QVector>

namespace jp {

// What one picture may list (a file lists one), how many settings an effect keeps, and how long a name or a value.
constexpr int kMaxImgEffects = 8;
constexpr int kMaxImgEffectSettings = 8;
constexpr int kMaxImgEffectText = 48;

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

} // namespace jp
