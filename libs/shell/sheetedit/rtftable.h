#pragma once
// A table (or the paragraphs) that another program puts on the clipboard as Rich Text Format, read into what a paste in a sheet needs: the text of each cell, the look each cell carries that a
// sheet cell can hold, and the merged cells. The reading itself is JeffWrite's (libs/office/rtf), so there is one Rich Text Format reader; this only walks the first table of what it read.
//
// What a program puts on the clipboard is not believed: the bytes are held to kMostPastedRtf before anything is read, the reader holds the nesting, the cells, and the rows to its own limits (a table
// past them is kept whole by it and is not seen as a table here), the text is held to kMaxRtfChars in all and to what a cell holds each, and nothing the text names is followed: no file is read,
// no address is fetched, and no object or picture is made into anything.

#include "sheet/calculation.h"
#include "sheet/styles.h"
#include "sheetedit/clipdata.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

#include <memory>
#include <vector>

class QMimeData;

namespace jp::crunch {

// The most bytes of Rich Text Format that are read from the clipboard (JeffWrite's own limit; a table of a thousand rows is about a tenth of a megabyte).
constexpr qint64 kMostPastedRtf = qint64(16) << 20;
// The most paragraphs (the ends of paragraphs and cells counted in the bytes, before anything is read) of a copy that is read: the reader holds about 3 KB for each, so what it would hold is bounded by this and not
// by its own limit (450,000: about 1.5 GB). A table of 50,000 cells, the most the reader keeps, is a third of it; real copies are under 15,000. A copy past it is told, and its text pasted as rows when it is on the clipboard.
constexpr qint64 kMostPastedParagraphs = 150000;
// The most characters of text, in all the cells (and the paragraphs of a paste that has no table) that are kept; a table of twenty thousand cells of twenty characters is a tenth of it.
constexpr qint64 kMaxRtfChars = 4000000;

// What was read: the texts of the cells by row (a row has as many as the table's columns it reaches), the look of each (an index of `looks`, -1 for none), and the merged ranges (from the
// first cell, `valid` set). What a sheet cell cannot take is flagged, for the paste to say.
struct RichTable {
    QVector<QStringList> rows;
    QVector<QVector<qint32>> lookAt;
    std::vector<std::shared_ptr<const jp::office::sheet::FormatChange>> looks;
    std::vector<jp::office::sheet::CellRange> merges;
    bool fromTable = false;          // the rows are the cells of a table (else one paragraph a row)
    bool pictures = false;           // a picture, or an object, was left out
    bool nestedTables = false;       // a table in a cell was left out (its words too)
    bool fields = false;             // a field or a link: it came in as the words it shows
    bool otherTables = false;        // a second table, and the rest of the text, was left out
    bool otherThings = false;        // a note, a text box, or anything else that a cell cannot hold was left out
    bool tooMuch = false;            // text past kMaxRtfChars was left out
    bool looksLeftOut = false;       // more looks than kMaxClipLooks: the cells past them have none
    bool cellsCut = false;           // a cell's text was cut to what a cell holds (kMaxCellChars)
    bool refused = false;            // the reader's limits (or its refusal) left the table out whole: nothing of it is rows here
    QStringList limitNotes;          // what the reader said of its own limits (a table, the text, the paragraphs, the nesting) that it left part of the copy out
    bool leftOutAny() const { return cellsCut || refused || !limitNotes.isEmpty() || pictures || nestedTables || fields || otherTables || otherThings || tooMuch || looksLeftOut; }
};

// The bytes of Rich Text Format a mime object holds (the formats other programs name it by), empty when it holds none or more than kMostPastedRtf.
QByteArray rtfOfClipboard(const QMimeData *mime);
// Whether it holds one of those formats with more than kMostPastedRtf bytes (so rtfOfClipboard gave nothing for that reason, and a paste tells it).
bool rtfTooLarge(const QMimeData *mime);
// Whether it names one (without reading it).
bool hasRtfFormat(const QMimeData *mime);

// Reads the bytes. False when they are not Rich Text Format or hold neither a table nor any text (`refused` is set, with the reader's notes, when its limits or its refusal are why). A table, if the text has one (the first; the rest is left out and flagged), else the paragraphs.
bool parseRtfTable(const QByteArray &rtf, RichTable *out);

}   // namespace jp::crunch
