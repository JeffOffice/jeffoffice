#include "core/similarops.h"

#include "core/editops.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textprops.h"

#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <algorithm>

namespace jp::write {

namespace {

QString paragraphStyleOf(const QTextBlock &b)
{
    const QTextBlockFormat bf = b.blockFormat();
    return bf.hasProperty(prop::EndnoteBlock) ? bf.stringProperty(prop::EndnoteStyle) : bf.stringProperty(tp::StyleName);
}

// What a run says itself: its character style and its direct properties (the pieces kept as XML are not part of the look).
office::wml::RunProps lookOf(const WriteDoc &doc, const QTextCharFormat &format, const QString &paragraphStyle)
{
    office::wml::RunProps said = doc.writtenRunProps(format, paragraphStyle);
    said.extra.clear();
    return said;
}

// The look of each kind of run is worked out once: runs that share a format (the usual case) are answered from the last few.
struct Judge {
    const WriteDoc &doc;
    QString style;
    office::wml::RunProps look;
    struct Known {
        QTextCharFormat format;
        QString style;
        bool same;
    };
    QVector<Known> known;
    bool matches(const QTextCharFormat &format, const QString &paragraphStyle)
    {
        if (paragraphStyle != style) return false;
        for (const Known &k : std::as_const(known))
            if (k.style == paragraphStyle && k.format == format) return k.same;
        const bool same = lookOf(doc, format, paragraphStyle) == look;
        if (known.size() >= 64) known.removeFirst();
        known.push_back({format, paragraphStyle, same});
        return same;
    }
};

} // namespace

SimilarText similarFormatting(const WriteDoc &doc, const QTextCursor &sample)
{
    SimilarText out;
    QTextDocument *story = doc.story();
    if (!story || sample.document() != story) return out;
    const int end = editableEnd(story);

    // The sample: the first run of text in the selection that is not a piece kept as XML.
    QTextCharFormat reference;
    QString referenceStyle;
    bool found = false;
    if (sample.hasSelection()) {
        const int from = sample.selectionStart(), to = std::min(sample.selectionEnd(), end);
        for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() < to && !found; b = b.next()) {
            if (isLocked(b)) continue;
            for (QTextBlock::iterator it = b.begin(); !it.atEnd() && !found; ++it) {
                const QTextFragment f = it.fragment();
                if (f.position() + f.length() <= from || f.position() >= to || isAtom(f.charFormat())) continue;
                reference = f.charFormat();
                referenceStyle = paragraphStyleOf(b);
                found = true;
            }
        }
    } else {
        const QTextBlock b = sample.block();
        if (b.isValid() && !isLocked(b) && b.length() > 1) {
            QTextCursor at(sample);
            if (sample.atBlockStart()) at.setPosition(sample.position() + 1);
            reference = at.charFormat();
            referenceStyle = paragraphStyleOf(b);
            found = !isAtom(reference);
        }
    }
    if (!found) return out;

    Judge judge{doc, referenceStyle, lookOf(doc, reference, referenceStyle), {}};
    int scanned = 0;
    for (QTextBlock b = story->begin(); b.isValid() && b.position() < end; b = b.next()) {
        if (isLocked(b)) continue;
        const QString style = paragraphStyleOf(b);
        bool open = false;   // the last stretch reaches the run before (nothing that is not text of this look lies between)
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat format = f.charFormat();
            if (isInvisibleAtom(format)) continue;   // (a bookmark inside a word does not cut it)
            if (++scanned > kMostSimilarRunsScanned) {
                out.tooLong = true;
                return out;
            }
            const int from = f.position(), to = std::min(from + f.length(), end);
            if (to <= from || isAtom(format) || !judge.matches(format, style)) {
                open = false;
                continue;
            }
            if (open) {
                out.ranges.last().second = to;
                continue;
            }
            if (out.ranges.size() >= kMostSelectedRanges) {
                out.tooMany = true;
                return out;
            }
            out.ranges.push_back({from, to});
            open = true;
        }
    }
    return out;
}

} // namespace jp::write
