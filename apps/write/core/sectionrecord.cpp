#include "core/sectionrecord.h"

#include "core/editops.h"
#include "core/reviewops.h"
#include "wml/wml.h"

#include <algorithm>

namespace jp::write {

using office::wml::RawChild;
using office::wml::SectionProps;

namespace {

// (the element is found by its name, whatever prefix the file wrote it with)
bool isRecord(const RawChild &c) { return c.xml.startsWith("<") && c.xml.left(c.xml.indexOf(' ') < 0 ? 40 : c.xml.indexOf(' ')).contains("sectPrChange"); }

bool isReference(const RawChild &c) { return c.xml.left(40).contains("headerReference") || c.xml.left(40).contains("footerReference"); }

} // namespace

void recordSectionChange(WriteDoc &doc, const SectionProps &was, SectionProps *now)
{
    if (!now || !doc.trackChanges() || untrackedEditActive()) return;
    for (const RawChild &c : std::as_const(now->extra))
        if (isRecord(c)) return;
    SectionProps old = was;
    QVector<RawChild> kept;
    for (const RawChild &c : std::as_const(old.extra))
        if (!isRecord(c) && !isReference(c)) kept.push_back(c);
    old.extra = kept;
    const QByteArray record = revisionStartTag(doc, QStringLiteral("sectPrChange")) + office::wml::sectionPropsXml(old) + "</w:sectPrChange>";
    now->extra.push_back({office::wml::sectionChildRank("sectPrChange"), record});
    std::stable_sort(now->extra.begin(), now->extra.end(), [](const RawChild &a, const RawChild &b) { return a.rank < b.rank; });
}

void noteDocumentSettingChange(WriteDoc &doc)
{
    if (doc.trackChanges() && !untrackedEditActive()) doc.noteUntrackedChange();
}

} // namespace jp::write
