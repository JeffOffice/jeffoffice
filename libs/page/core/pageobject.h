#pragma once
// The objects of other apps that a page keeps (libs/office/ole): a picture item that shows the object, and the object itself in the page's "charts" (an entry of kind "object", which the
// presentation file's reader and writer, and the page's copy and paste, already carry). For a window that edits the object on its page: the object of a picture, and the picture given new
// bytes and a new picture, its place and size staying. The same entries JeffDeck's addPageObject and setPageObject make; the object caps are those of a file, over every page and master.
#include "core/itemsfwd.h"
#include "core/export.h"
#include "ole/embedobj.h"

#include <QRectF>
#include <QString>

#include <optional>

namespace jp {

class Document;
struct PageBase;

namespace pageobject {

// Puts a new object of ours on the page as a picture that shows it, in `rect`, with its entry in the page's objects. Nothing (and nothing changed) when the object is not ours, has no picture, or the caps of a file do not take it in.
JO_COMMON_EXPORT ItemPtr add(Document &doc, PageBase &page, const office::ole::EmbeddedObject &object, const QRectF &rect);
// The object of the picture `itemId` of `page` (its package and the picture the item shows); nothing for a picture that is not an object's.
JO_COMMON_EXPORT std::optional<office::ole::EmbeddedObject> of(const Document &doc, const PageBase &page, const QString &itemId);
// Gives the object of the picture its new bytes and picture. False, with nothing changed, when the picture has no object of ours or the caps of a file do not take the new one in.
JO_COMMON_EXPORT bool set(Document &doc, PageBase &page, const QString &itemId, const office::ole::EmbeddedObject &object);

} // namespace pageobject
} // namespace jp
