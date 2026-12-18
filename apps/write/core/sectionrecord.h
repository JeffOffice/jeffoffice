#pragma once
// The record of a change a person makes to a section's properties (the page size, the margins, the columns, and the rest a section sets) with Track Changes on: the section keeps the
// old properties in the same record a file written elsewhere carries (w:sectPrChange), so listing, accepting, rejecting, and saving need nothing of their own.

#include "core/writedoc.h"

namespace jp::write {

// Puts the record of the change from `was` to `*now` into `*now`, when Track Changes is on and the edit is a person's. A section that already has a record keeps it (the first change is the
// one the old properties are kept for, so two changes before settling make one record). The headers and footers a section names are not part of the old properties.
void recordSectionChange(WriteDoc &doc, const office::wml::SectionProps &was, office::wml::SectionProps *now);

// Says, with Track Changes on and a person's edit, that a setting of the whole document (mirror margins, different odd and even pages) was just changed: those are not recorded, so the
// window tells the person so, as it does for any change that is not recorded.
void noteDocumentSettingChange(WriteDoc &doc);

} // namespace jp::write
