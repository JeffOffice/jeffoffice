#include "core/pageobject.h"

#include "core/document.h"
#include "core/items.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>

#include <cmath>

namespace jp::pageobject {

namespace {

const QString kRelBase = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");

bool isObjectEntry(const QJsonObject &e) { return e.value(QStringLiteral("kind")).toString() == QLatin1String("object"); }

qint64 objectBytesOf(const QJsonObject &e) { return e.value(QStringLiteral("data")).toString().size() / 4 * 3; }

// The entry of the page's "charts" for an object, by the picture's id: its place in the list, or -1.
int objectEntryOf(const PageBase &page, const QString &itemId)
{
    const QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    for (int i = 0; i < charts.size(); ++i) {
        const QJsonObject e = charts[i].toObject();
        if (e.value(QStringLiteral("item")).toString() == itemId && isObjectEntry(e)) return i;
    }
    return -1;
}

ItemPtr itemOfPage(const PageBase &page, const QString &itemId)
{
    ItemPtr found;
    walkItems(page.items, [&](const ItemPtr &it) {
        if (!found && it->id == itemId) found = it;
    });
    return found;
}

// The size of the picture an item shows, by the item's id, for the pictures of `items`.
QHash<QString, qint64> pictureBytesOf(const Document &d, const ItemList &items)
{
    QHash<QString, qint64> out;
    walkItems(items, [&](const ItemPtr &it) {
        if (it->type() != ItemType::Picture) return;
        const auto image = d.images.constFind(static_cast<const PictureItem &>(*it).imageId);
        out.insert(it->id, image == d.images.cend() ? 0 : image->bytes.size());
    });
    return out;
}

// What the objects of the pages and masters come to, as a budget; `leave` is the picture whose object the new one takes the place of. False if they are over the caps already.
bool budgetOf(const Document &d, const QString &leave, office::ole::ObjectBudget *budget)
{
    auto page = [&](const PageBase &p) {
        const QJsonArray charts = p.props.value(QStringLiteral("charts")).toArray();
        if (charts.isEmpty()) return true;
        const QHash<QString, qint64> pictures = pictureBytesOf(d, p.items);
        for (const QJsonValue &v : charts) {
            const QJsonObject e = v.toObject();
            const QString item = e.value(QStringLiteral("item")).toString();
            if (!isObjectEntry(e) || item == leave) continue;
            if (!budget->admit(objectBytesOf(e), pictures.value(item))) return false;
        }
        return true;
    };
    for (const auto &p : d.pages)
        if (!page(*p)) return false;
    for (const auto &m : d.masters)
        if (!page(*m)) return false;
    return true;
}

// The entry for an object of ours put on a page: all of its fields are the object's.
QJsonObject newObjectEntry(const QString &itemId, const office::ole::EmbeddedObject &object)
{
    const QString type = object.kind() == office::ole::Kind::Sheet ? QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet") : QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document");
    return QJsonObject{{"item", itemId}, {"kind", "object"}, {"progId", object.progId}, {"ext", office::ole::extensionOf(object.kind())}, {"type", type},
                       {"relType", kRelBase + QStringLiteral("package")}, {"data", QString::fromLatin1(object.partBytes.toBase64())}};
}

} // namespace

ItemPtr add(Document &doc, PageBase &page, const office::ole::EmbeddedObject &object, const QRectF &rect)
{
    if (!object.isOurs || object.previewPng.isEmpty() || object.partBytes.isEmpty() || rect.isEmpty()) return nullptr;
    office::ole::ObjectBudget budget;
    if (!budgetOf(doc, QString(), &budget) || !budget.admit(object.partBytes.size(), object.previewPng.size())) return nullptr;
    const QString image = doc.addImage(object.previewPng, QStringLiteral("png"));
    if (image.isEmpty()) return nullptr;
    auto pic = std::make_shared<PictureItem>();
    pic->rect = rect;
    pic->imgRect = QRectF(QPointF(0, 0), rect.size());
    pic->wrap.mode = Wrap::None;
    pic->imageId = image;
    page.items.push_back(pic);
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    charts.append(newObjectEntry(pic->id, object));
    page.props[QStringLiteral("charts")] = charts;
    return pic;
}

std::optional<office::ole::EmbeddedObject> of(const Document &doc, const PageBase &page, const QString &itemId)
{
    const int at = objectEntryOf(page, itemId);
    const ItemPtr item = itemOfPage(page, itemId);
    if (at < 0 || !item || item->type() != ItemType::Picture) return std::nullopt;
    const QJsonObject e = page.props.value(QStringLiteral("charts")).toArray()[at].toObject();
    const auto image = doc.images.constFind(static_cast<const PictureItem &>(*item).imageId);
    office::ole::ObjectBudget budget;
    return office::ole::keepObject(e.value(QStringLiteral("progId")).toString(), QByteArray::fromBase64(e.value(QStringLiteral("data")).toString().toLatin1()),
                                   image != doc.images.cend() && image->format == QLatin1String("png") ? image->bytes : QByteArray(),
                                   std::llround(item->rect.width() * office::ole::kEmuPerPoint), std::llround(item->rect.height() * office::ole::kEmuPerPoint), budget,
                                   e.value(QStringLiteral("part")).toString());
}

bool set(Document &doc, PageBase &page, const QString &itemId, const office::ole::EmbeddedObject &object)
{
    const int at = objectEntryOf(page, itemId);
    const ItemPtr item = itemOfPage(page, itemId);
    if (at < 0 || !item || item->type() != ItemType::Picture || !object.isOurs || object.previewPng.isEmpty() || object.partBytes.isEmpty()) return false;
    // (Only an object of ours is changed: another program's is kept as it is.)
    if (const auto now = of(doc, page, itemId); !now || !now->isOurs) return false;
    office::ole::ObjectBudget budget;
    if (!budgetOf(doc, itemId, &budget) || !budget.admit(object.partBytes.size(), object.previewPng.size())) return false;
    const QString image = doc.addImage(object.previewPng, QStringLiteral("png"));
    if (image.isEmpty()) return false;
    static_cast<PictureItem &>(*item).imageId = image;
    // (The entry is the new object's in every field: its program, kind of package, and name in the file are not the old one's.)
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    charts[at] = newObjectEntry(itemId, object);
    page.props[QStringLiteral("charts")] = charts;
    return true;
}

} // namespace jp::pageobject
