#pragma once
// Labels and envelopes for a mail merge: the sheets of labels and the envelopes the program offers (by their sizes alone), and documents made for them: a sheet of labels is a table of one
// cell for each label (and a narrow cell between labels where the sheet leaves a gap), and an envelope is a page of the envelope's size with the return address and the delivery address.

#include "core/writedoc.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>
#include <memory>
#include <optional>

#include <QHash>
#include <QSizeF>
#include <QTransform>

namespace jp::write::mail {

// A sheet of labels, in points: the paper, how many labels across and down, the size of one, the margin above the first row and left of the first column, and how far apart the labels' tops
// and lefts are (the pitch).
struct LabelSheet {
    QString name;
    double pageW = 612, pageH = 792;
    int columns = 3, rows = 10;
    double labelW = 189, labelH = 72, top = 36, left = 13.5, hPitch = 198, vPitch = 72;
    int perPage() const { return columns * rows; }
};
// The sheets of the list, by the size of the labels and how many are on a sheet ("30 per sheet, 1 x 2 5/8 in"), for letter paper and for A4 paper, and a sheet of one label.
QVector<LabelSheet> labelSheets();

struct EnvelopeSize {
    QString name;
    double w = 0, h = 0;   // points; the long side is the width (the envelope is laid on its long edge)
};
QVector<EnvelopeSize> envelopeSizes();

// How a run of text is put in a paragraph's XML: the text, with a line break in it as a break element.
QByteArray textRuns(const QString &text);
// A complex field (its code and the result it shows) as the runs a paragraph holds.
QByteArray fieldRuns(const QString &code, const QString &result);
// A paragraph of the runs, set with no space round it (for the cells of a sheet of labels).
QByteArray tightParagraph(const QByteArray &runs);

// A document of one sheet of labels: `cell(i)` is the XML of the paragraphs of the i-th label (0 for the first, across then down); an empty one leaves the label blank.
std::unique_ptr<WriteDoc> labelDocument(const LabelSheet &sheet, const std::function<QByteArray(int index)> &cell);

// How an envelope goes into the printer: which edge goes in first, where it sits in the tray, which side faces up, and (for the short edge first) which way the page is turned.
// The page is laid on its long edge; the printed page is turned to match (feedTurn). Where the envelope sits in the tray is for the picture and the file: the printer's own guides place it.
struct EnvelopeFeed {
    enum class Edge { Long, Short };
    enum class Place { Left, Center, Right };
    enum class Face { Up, Down };
    Edge edge = Edge::Long;
    Place place = Place::Center;
    Face face = Face::Up;
    bool clockwise = true;   // the short edge first: the page is turned clockwise, else counterclockwise (it has no say for the long edge first)
    bool operator==(const EnvelopeFeed &o) const { return edge == o.edge && place == o.place && face == o.face && (edge == Edge::Long || clockwise == o.clockwise); }
};
// How far the page is turned clockwise on its sheet: 0, 90, 180, or 270 degrees. Long edge first: 0 face up, 180 face down. Short edge first: 90 (clockwise) or 270, and 180 more face down.
int feedTurn(const EnvelopeFeed &feed);
// The sheet the printer is sent for a page of `page` points turned `turn` degrees: the same size, or its sides exchanged for 90 and 270.
QSizeF turnedPageSheet(const QSizeF &page, int turn);
// Where a point of the page goes on the sheet when the page is turned `turn` degrees clockwise (all in points, from the top left).
QTransform pageOnSheet(const QSizeF &page, int turn);
// The name of the hidden bookmark that keeps a feed in the document (at the start of the envelope's delivery address), and the feed a name says (nothing for a name that is not one).
QString feedBookmarkName(const EnvelopeFeed &feed);
std::optional<EnvelopeFeed> feedFromBookmarkName(const QString &name);
// The feed an envelope in the document keeps (the first of them), and the section its page is in.
struct FoundFeed {
    EnvelopeFeed feed;
    int section = 0;
};
std::optional<FoundFeed> envelopeFeedOf(WriteDoc &doc);
// How far each envelope section of the document is turned on its sheet (section number to degrees, left out when 0). A feed mark counts only for the section it is in, and only when that
// section is one the Envelopes box made: one page (`sectionOfPage` holds each page's section), laid on the long edge, of a size on the box's list. A mark anywhere else turns nothing.
QHash<int, int> envelopeTurns(WriteDoc &doc, const QVector<int> &sectionOfPage);

// An envelope document: a page of the envelope's size, laid on its long edge, with the return address (lines; may be empty) at the top left and the delivery address (the runs of its paragraph, see
// textRuns and fieldRuns) in the lower right part. With a `feed` the way it goes into the printer is kept in the document, as a hidden bookmark at the start of the delivery address.
std::unique_ptr<WriteDoc> envelopeDocument(const EnvelopeSize &size, const QString &returnAddress, const QByteArray &deliveryRuns, const std::optional<EnvelopeFeed> &feed = std::nullopt);

} // namespace jp::write::mail
