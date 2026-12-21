#pragma once
// The parts of a file that a program keeps without using, so that saving does not lose them (embedded objects it cannot show, macro projects, printer settings, markup it does not read), told
// in plain words for Inspect: what each is, where it is in the file, and how many bytes it holds. A person who shares a file should be able to see that they are there, because they can carry
// information that no page shows.
//
// The apps hand in what their documents keep (name, content type, size: nothing of a part's contents is read here), and one function says which of them count and how they are listed. The parts
// the apps use and show (the text, styles, pictures, charts, and the like) do not count, and neither do the parts that have a row of their own in Inspect (custom XML data, links to other files, and in JeffDeck the parts kept for notes pages, which its Speaker notes row counts and removes).

#include <QString>
#include <QVector>

namespace jp::office {

// One part a document keeps. `name` is the part's name in the package (a folder-like path), or a short name where the document keeps something that came from no part of its own.
struct KeptPartInfo {
    QString name;
    QString contentType;   // as the package says; may be empty
    qint64 size = 0;       // bytes; -1 or less when not known
    QString kind;          // when the document knows what the part is better than its name and type say (a part kept for a picture): the words for it; else empty
};

// What Inspect shows of one part.
struct KeptPartRow {
    QString kind;   // "Macro project", "Embedded object", ...
    QString name;   // the part's name, cut to kMostKeptPartNameLength
    qint64 size = 0;
};

// The most rows of the list that are written out (a file can hold thousands of parts: the count and the total always cover all of them), and the most letters of a part's name that are shown.
// Real files hold a few parts of these kinds; this is more than ten times the most seen.
constexpr int kMostKeptPartRows = 25;
constexpr int kMostKeptPartNameLength = 120;

struct KeptPartsList {
    int count = 0;           // every kept part that counts, not only those in `rows`
    qint64 bytes = 0;        // the sizes of all of them that are known
    QVector<KeptPartRow> rows;   // the first kMostKeptPartRows, in the order given
    int more = 0;            // how many are not in `rows`
};

// What kind of part this is, in plain words; empty when the part does not count (the apps use it, or Inspect has a row of its own for it).
QString keptPartKind(const QString &name, const QString &contentType);

// The parts that count, with their number and total size, and the first `mostRows` of them as rows.
KeptPartsList listKeptParts(const QVector<KeptPartInfo> &parts, int mostRows = kMostKeptPartRows);

// The list as the text under Inspect's row: the total size, a line for each row, and "And N more." when rows are left out. Empty for an empty list.
QString keptPartsText(const KeptPartsList &list);

} // namespace jp::office
