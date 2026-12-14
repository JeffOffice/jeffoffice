#pragma once
// The picture on the clipboard, for Change Picture > From Clipboard in every program: whether there is one (the command is off when there is none), the picture itself as the other
// clipboard paths judge it (a picture too large or too complex to decode is none), and a way to hear when what the clipboard holds changes.

#include "core/export.h"

#include <QByteArray>
#include <QImage>

#include <functional>

class QObject;

namespace jp {

// Whether the clipboard holds a picture (as pictures, not as a file or as words).
JO_COMMON_EXPORT bool clipboardHoldsPicture();
// The picture, null when there is none or it is too large or too complex to use. `tooLarge` (when given) says which: true for a picture that is there and refused.
JO_COMMON_EXPORT QImage clipboardPicture(bool *tooLarge = nullptr);
// The same as the bytes of a PNG file (empty when there is none). With `mostBytes` above 0, a picture whose PNG is longer than that is refused as too large (`tooLarge`), the limit the
// program's own route for a picture from a file holds a picture to.
JO_COMMON_EXPORT QByteArray clipboardPicturePng(bool *tooLarge = nullptr, qint64 mostBytes = 0);
// Calls `changed` whenever the clipboard's contents change, for as long as `owner` lives.
JO_COMMON_EXPORT void watchClipboard(QObject *owner, const std::function<void()> &changed);

} // namespace jp
