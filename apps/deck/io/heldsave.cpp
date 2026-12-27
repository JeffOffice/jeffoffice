#include "io/heldsave.h"

#include "core/sections.h"
#include "core/showsettings.h"
#include "core/syslocale.h"

#include <QCoreApplication>
#include <QHash>

namespace jp::deck {

QString countText(qint64 n) { return jp::systemLocale().toString(n); }

std::unique_ptr<Document> heldCopyOf(const Document &doc)
{
    std::unique_ptr<Document> copy = Document::fromSnapshot(doc.snapshot());
    copy->fieldFilePath = doc.fieldFilePath;
    return copy;
}

// The custom shows and the show's slide range, as a cut that left slides off the end changed them: shows that lost every slide are not saved at all, and a show that lost some
// is saved shorter (a show set to play one that is gone plays every slide, and a range goes past the last saved slide).
QStringList showsTold(const Document &whole, const Document &cut)
{
    QStringList told;
    const QVector<CustomShow> before = customShowsOf(whole), after = customShowsOf(cut);
    QHash<qint64, int> left;
    for (const CustomShow &s : after) left.insert(s.id, int(s.slides.size()));
    int gone = 0, shorter = 0;
    for (const CustomShow &s : before) {
        const auto it = left.constFind(s.id);
        if (it == left.constEnd()) ++gone;
        else if (it.value() < s.slides.size()) ++shorter;
    }
    if (gone > 0)
        told << QCoreApplication::translate("PptxExport", "Custom shows left out, as all of their slides were left out: %1.").arg(countText(gone));
    if (shorter > 0)
        told << QCoreApplication::translate("PptxExport", "Custom shows saved with fewer slides, as some of their slides were left out: %1.").arg(countText(shorter));
    const ShowSettings s = showSettingsOf(whole);
    if (s.slides == ShowSettings::Slides::Custom && customShowById(before, s.customShow) && !customShowById(after, s.customShow))
        told << QCoreApplication::translate("PptxExport", "The presentation was set to play a custom show that is left out, so it plays every slide.");
    const int saved = int(cut.pages.size());
    const int last = std::max(s.from, s.to);
    if (s.slides == ShowSettings::Slides::Range && last > saved) {
        // (the numbers of slides are written plainly; only counts are grouped)
        if (s.from > saved && s.from == last)
            told << QCoreApplication::translate("PptxExport", "The show was set to play slide %1, which is left out, so it plays every slide.").arg(s.from);
        else if (s.from > saved)
            told << QCoreApplication::translate("PptxExport", "The show was set to play slides %1 to %2, which are left out, so it plays every slide.").arg(s.from).arg(last);
        else if (s.from == last)
            told << QCoreApplication::translate("PptxExport", "The show was set to play slide %1, and the slides after slide %2 are left out.").arg(s.from).arg(saved);
        else
            told << QCoreApplication::translate("PptxExport", "The show was set to play slides %1 to %2, and the slides after slide %3 are left out.").arg(s.from).arg(last).arg(saved);
    }
    // (a section that lost all of its slides is saved with none)
    int emptied = 0;
    const QVector<Section> sectionsBefore = sectionsOf(whole), sectionsAfter = sectionsOf(cut);
    for (int i = 0; i < sectionsBefore.size() && i < sectionsAfter.size(); ++i) emptied += sectionsBefore[i].count > 0 && sectionsAfter[i].count == 0;
    if (emptied > 0)
        told << QCoreApplication::translate("PptxExport", "Sections saved with no slides, as all of their slides were left out: %1.").arg(countText(emptied));
    return told;
}

} // namespace jp::deck
