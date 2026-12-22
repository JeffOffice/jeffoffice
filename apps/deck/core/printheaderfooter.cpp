#include "core/printheaderfooter.h"

#include <QJsonObject>
#include <QByteArray>
#include <QJsonArray>

namespace jp::deck {

namespace {
const QString kKey = QStringLiteral("printHeaderFooter"), kNotesTextsKey = QStringLiteral("notesMasterTexts");
QString keyOf(PrintedPages pages) { return pages == PrintedPages::Notes ? QStringLiteral("notes") : QStringLiteral("handouts"); }
} // namespace

bool hasPrintHeaderFooter(const Document &d, PrintedPages pages) { return d.appData.value(kKey).toObject().contains(keyOf(pages)); }

PrintHeaderFooter printHeaderFooter(const Document &d, PrintedPages pages)
{
    PrintHeaderFooter hf;
    if (!hasPrintHeaderFooter(d, pages)) {
        if (pages == PrintedPages::Handouts) {
            hf.date = true;
            hf.header = !d.props.title.isEmpty();
            hf.headerText = d.props.title;
        } else {
            const QJsonObject kept = d.appData.value(kNotesTextsKey).toObject();
            hf.headerText = kept.value(QStringLiteral("headerText")).toString();
            hf.footerText = kept.value(QStringLiteral("footerText")).toString();
            hf.dateText = kept.value(QStringLiteral("dateText")).toString();
        }
        return hf;
    }
    const QJsonObject o = d.appData.value(kKey).toObject().value(keyOf(pages)).toObject();
    hf.date = o.value(QStringLiteral("date")).toBool();
    hf.dateText = o.value(QStringLiteral("dateText")).toString();
    hf.header = o.value(QStringLiteral("header")).toBool();
    hf.headerText = o.value(QStringLiteral("headerText")).toString();
    hf.footer = o.value(QStringLiteral("footer")).toBool();
    hf.footerText = o.value(QStringLiteral("footerText")).toString();
    hf.pageNumber = o.value(QStringLiteral("pageNumber")).toBool(true);
    return hf;
}

void setPrintHeaderFooter(Document &d, PrintedPages pages, const PrintHeaderFooter &hf)
{
    QJsonObject all = d.appData.value(kKey).toObject();
    all[keyOf(pages)] = QJsonObject{{QStringLiteral("date"), hf.date},
                                    {QStringLiteral("dateText"), hf.dateText},
                                    {QStringLiteral("header"), hf.header},
                                    {QStringLiteral("headerText"), hf.headerText},
                                    {QStringLiteral("footer"), hf.footer},
                                    {QStringLiteral("footerText"), hf.footerText},
                                    {QStringLiteral("pageNumber"), hf.pageNumber}};
    d.appData[kKey] = all;
}

void keepNotesMasterTexts(Document &d, const PrintHeaderFooter &texts)
{
    d.appData[kNotesTextsKey] = QJsonObject{{QStringLiteral("headerText"), texts.headerText}, {QStringLiteral("footerText"), texts.footerText}, {QStringLiteral("dateText"), texts.dateText}};
}

namespace {
QJsonObject toJson(const PrintHeaderFooter &hf)
{
    return QJsonObject{{QStringLiteral("date"), hf.date},       {QStringLiteral("dateText"), hf.dateText},     {QStringLiteral("header"), hf.header},   {QStringLiteral("headerText"), hf.headerText},
                       {QStringLiteral("footer"), hf.footer},   {QStringLiteral("footerText"), hf.footerText}, {QStringLiteral("pageNumber"), hf.pageNumber}};
}
// The keys of what is kept of a master: notesMasterXml, handoutMasterXml, and so on.
QString masterKey(PrintedPages pages, const char *what) { return (pages == PrintedPages::Notes ? QStringLiteral("notesMaster") : QStringLiteral("handoutMaster")) + QLatin1String(what); }
// (the handout master's links and parts as presentations saved up to version 0.61 have them: each link with its part in it, and no links of the parts)
const QString kOldHandoutLinks = QStringLiteral("handoutMasterRels");
constexpr const char *kXml = "Xml", *kRead = "Read", *kParts = "Parts", *kLayout = "ReadLayout";
} // namespace

void keepMaster(Document &d, PrintedPages pages, const QByteArray &xml, const PrintHeaderFooter *read)
{
    d.appData[masterKey(pages, kXml)] = QString::fromLatin1(xml.toBase64());
    if (read) d.appData[masterKey(pages, kRead)] = toJson(*read);
    else d.appData.remove(masterKey(pages, kRead));
}

QByteArray keptMaster(const Document &d, PrintedPages pages) { return QByteArray::fromBase64(d.appData.value(masterKey(pages, kXml)).toString().toLatin1()); }

void keepMasterParts(Document &d, PrintedPages pages, const QJsonObject &linksAndParts)
{
    d.appData[masterKey(pages, kParts)] = linksAndParts;
    if (pages == PrintedPages::Handouts) d.appData.remove(kOldHandoutLinks);
}
QJsonObject keptMasterParts(const Document &d, PrintedPages pages)
{
    const QString key = masterKey(pages, kParts);
    if (pages == PrintedPages::Notes || d.appData.contains(key)) return d.appData.value(key).toObject();
    QJsonArray links;
    QJsonObject parts;
    for (const QJsonValue &v : d.appData.value(kOldHandoutLinks).toArray()) {
        QJsonObject link = v.toObject();
        const QJsonValue type = link.take(QStringLiteral("contentType")), data = link.take(QStringLiteral("data"));
        if (!link.value(QStringLiteral("external")).toBool()) parts.insert(link.value(QStringLiteral("target")).toString(), QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("data"), data}, {QStringLiteral("rels"), QJsonArray()}});
        links.append(link);
    }
    return links.isEmpty() ? QJsonObject() : QJsonObject{{QStringLiteral("links"), links}, {QStringLiteral("parts"), parts}};
}

void keepMasterLayout(Document &d, PrintedPages pages, QJsonObject layout, const QSizeF &page, const QSizeF &slide)
{
    layout[QStringLiteral("page")] = QJsonArray{page.width(), page.height()};
    layout[QStringLiteral("slide")] = QJsonArray{slide.width(), slide.height()};
    d.appData[masterKey(pages, kLayout)] = layout;
}
QJsonObject keptMasterLayout(const Document &d, PrintedPages pages) { return d.appData.value(masterKey(pages, kLayout)).toObject(); }

PrintHeaderFooter masterRead(const Document &d, PrintedPages pages)
{
    Document scratch;
    const QString key = masterKey(pages, kRead);
    // (a notes master with no choice in it still had its words)
    if (pages == PrintedPages::Notes && !d.appData.contains(key)) scratch.appData[kNotesTextsKey] = d.appData.value(kNotesTextsKey);
    else scratch.appData[kKey] = QJsonObject{{keyOf(pages), d.appData.value(key).toObject()}};
    return printHeaderFooter(scratch, pages);
}

bool masterEdited(const Document &d, PrintedPages pages)
{
    if (!hasPrintHeaderFooter(d, pages)) return false;
    if (!d.appData.contains(masterKey(pages, kRead))) return true;
    return !(printHeaderFooter(d, pages) == masterRead(d, pages));
}

void forgetMaster(Document &d, PrintedPages pages)
{
    for (const char *what : {kXml, kRead, kParts, kLayout}) d.appData.remove(masterKey(pages, what));
    if (pages == PrintedPages::Handouts) d.appData.remove(kOldHandoutLinks);
}

} // namespace jp::deck
