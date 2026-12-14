#include "app/clipboardpicture.h"

#include "render/pictureguard.h"

#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>

namespace jp {

bool clipboardHoldsPicture()
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    return mime && mime->hasImage();
}

QImage clipboardPicture(bool *tooLarge)
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    const QImage image = pictureFromMimeWithinLimits(mime);
    if (tooLarge) *tooLarge = image.isNull() && mime && mime->hasImage();
    return image;
}

QByteArray clipboardPicturePng(bool *tooLarge, qint64 mostBytes)
{
    const QImage image = clipboardPicture(tooLarge);
    QByteArray png;
    if (image.isNull()) return png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG")) png.clear();
    if (mostBytes > 0 && png.size() > mostBytes) {
        png.clear();
        if (tooLarge) *tooLarge = true;
    }
    return png;
}

void watchClipboard(QObject *owner, const std::function<void()> &changed)
{
    QObject::connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, owner, [changed] { changed(); });
}

} // namespace jp
