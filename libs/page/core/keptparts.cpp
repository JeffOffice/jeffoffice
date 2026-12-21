#include "core/keptparts.h"
#include "core/items.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>

namespace jp {

namespace {

// The bytes that base64 text stands for, from its length alone.
qint64 base64Bytes(const QString &text)
{
    qsizetype n = text.size();
    if (n < 4) return 0;
    qint64 bytes = qint64(n / 4) * 3;
    if (text.endsWith(QLatin1String("=="))) bytes -= 2;
    else if (text.endsWith(QLatin1Char('='))) bytes -= 1;
    return bytes;
}

} // namespace

QVector<office::KeptPartInfo> keptPartsOf(const Document &doc)
{
    QVector<office::KeptPartInfo> out;
    for (const QJsonValue &v : doc.appData.value(QStringLiteral("macros")).toObject().value(QStringLiteral("parts")).toArray()) {
        const QJsonObject o = v.toObject();
        out.push_back({o.value(QStringLiteral("name")).toString(), o.value(QStringLiteral("type")).toString(), base64Bytes(o.value(QStringLiteral("data")).toString()), QString()});
    }
    // (pictures and shapes of a notes page: the parts they link to)
    const QString notes = QCoreApplication::translate("jp::KeptParts", "Part kept for a notes page");
    for (const auto &page : doc.pages) {
        const QJsonObject parts = page->props.value(QStringLiteral("notesKept")).toObject().value(QStringLiteral("parts")).toObject();
        for (auto it = parts.begin(); it != parts.end(); ++it) {
            const QJsonObject o = it.value().toObject();
            out.push_back({it.key(), o.value(QStringLiteral("type")).toString(), base64Bytes(o.value(QStringLiteral("data")).toString()), notes});
        }
    }
    const QString records = QCoreApplication::translate("jp::KeptParts", "Picture data from another program");
    int number = 0;
    doc.forEachItem([&](Item *it, int, const QString &) {
        const auto *pic = dynamic_cast<const PictureItem *>(it);
        if (!pic) return;
        ++number;
        for (const PictureItem::KeptBlipExtension &k : pic->keptBlip)
            for (const PictureItem::KeptBlipExtension::Part &part : k.parts)
                out.push_back({QCoreApplication::translate("jp::KeptParts", "Picture %1: %2").arg(number).arg(part.extension), part.contentType, part.bytes.size(), records});
    });
    return out;
}

} // namespace jp
