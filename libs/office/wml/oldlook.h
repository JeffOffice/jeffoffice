// The earlier look of text that a tracked formatting change records, when the file did not keep it.
//
// A change of a run's look is kept as w:rPrChange, which holds the run's earlier properties in a w:rPr (the format requires it). A file that says text was reformatted but holds no earlier
// look (an OpenDocument "format-change" region with no style naming one) is kept as the same record, with this one mark in place of the properties: the earlier language "x-jo-old-look-unknown",
// which no real language is. Reject keeps the look as it is when it finds the mark, and writing the record out as .docx or .odt again keeps it, so it is found again when the file is reopened.

#pragma once

#include <QByteArray>

namespace jp::office::wml {

inline constexpr char kUnknownOldLookLanguage[] = "x-jo-old-look-unknown";

// The earlier properties of a record whose earlier look is not known.
inline QByteArray unknownOldLookProps()
{
    return QByteArray("<w:rPr><w:lang w:val=\"") + kUnknownOldLookLanguage + "\"/></w:rPr>";
}

// Whether the bytes of a record of a change (w:rPrChange) say that the earlier look is not known.
inline bool recordsUnknownOldLook(const QByteArray &record)
{
    return record.contains(kUnknownOldLookLanguage);
}

} // namespace jp::office::wml
