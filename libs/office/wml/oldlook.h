// The earlier look of text that a tracked formatting change records, when the file did not keep it.
//
// A change of a run's look is kept as w:rPrChange, which holds the run's earlier properties in a w:rPr (the format requires it). A file that says text was reformatted but holds no earlier
// look (an OpenDocument "format-change" region with no style naming one) is kept as the same record whose earlier properties are a copy of the run's own, with the attribute jol:unknown on
// the record. The attribute is in a namespace of this project that the file declares ignorable (markup compatibility), so another program sees an ordinary change whose old look is the new one.
// Reject leaves the look as it is when the attribute is there and the earlier properties still equal the run's: a later change to the run makes them differ, and then the record is as any other.

#pragma once

#include "wml/wml.h"

#include <QByteArray>

namespace jp::office::wml {

inline constexpr char kOldLookNamespace[] = "https://www.jeffoffice.com/ns/old-look";
inline constexpr char kOldLookPrefix[] = "jol";
inline constexpr char kOldLookUnknownAttribute[] = "jol:unknown";

// Whether the start of a record of a change (w:rPrChange, as bytes) carries the attribute that says the earlier look was not kept.
inline bool recordSaysOldLookUnknown(const QByteArray &record)
{
    const qsizetype gt = record.indexOf('>');
    return gt > 0 && record.left(gt).contains(" jol:unknown=");
}

// The properties of two runs without the records of changes in them, compared.
inline bool sameRunLook(RunProps a, RunProps b)
{
    for (RunProps *p : {&a, &b})
        for (qsizetype i = p->extra.size() - 1; i >= 0; --i)
            if (p->extra[i].xml.startsWith("<w:rPrChange")) p->extra.removeAt(i);
    return a == b;
}

// Whether the earlier properties of a record (the node w:rPrChange of a tree) are the properties of the run (its parent w:rPr) as they stand.
template <class Tree>
bool recordedLookIsCurrent(const Tree &t, int record)
{
    auto bytes = [&](int rPr, bool leaveRecord) {
        QByteArray b = "<w:rPr>";
        if (rPr >= 0)
            for (int c = t.firstChild(rPr); c >= 0; c = t.next(c))
                if (!(leaveRecord && t.localName(c) == "rPrChange")) b += t.raw(c);
        return b + "</w:rPr>";
    };
    return sameRunLook(readRunPropsXml(bytes(t.child(record, "rPr"), false)), readRunPropsXml(bytes(t.parent(record), true)));
}

} // namespace jp::office::wml
