#pragma once
// Charts from another file: the part-keeping reader of a chart (the chart part and every part it relates to, kept as the file wrote them, for writing the chart back with its workbook), a short
// list of the charts a presentation, document, or workbook file holds, and the making of a chart object from one of them. The presentation importer, and the programs' Insert > Chart > From File,
// call these. The file is another party's: every count is bounded before anything is made, nothing is fetched, and a workbook or part that names another file or a web address is never followed.

#include "core/document.h"
#include "office/chart.h"
#include "office/package.h"

#include <QJsonObject>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <memory>

namespace jp {

// What a chart keeps of the parts it relates to: so many parts, down to this depth, of this many bytes in all.
struct ChartPartLimits {
    int parts = 32;
    int depth = 4;
    qint64 bytes = 64 << 20;
};
// Why a chain of parts was not kept.
enum class ChartKeepFault { None, TooMany, TooLarge, Missing };
// A part and what it relates to, down the chain of relationships, for writing back: by part name, its content type, its bytes (base64), and its links (id, type, and the part or address they go
// to). False if the chain is too long or big, or leads to a part the file does not have (`fault` says which). `seen` and `bytes` carry over when several parts of one thing are kept in turn. A part
// is asked for only when the size the file states for it fits what is left of the limit, and the package inflates no more than that size.
bool keepChartParts(const office::Package &pkg, const QString &part, QJsonObject *parts, QSet<QString> *seen, qint64 *bytes, int depth, const ChartPartLimits &limits, ChartKeepFault *fault = nullptr);

// The most charts a list shows (the rest are counted as "more"), the most slides and sheets looked through, and the most characters of a document's text looked through for charts.
constexpr int kMostChartsListed = 200;
constexpr int kMostSlidesListed = 10000, kMostSheetsListed = 1000;
constexpr qint64 kMostDocumentCharsListed = qint64(64) << 20;
// A part that says what a file holds (the presentation's list of slides, the workbook's list of sheets) is at most this large to be looked through.
constexpr qint64 kMostListPartBytes = qint64(8) << 20;

enum class ChartFileKind { None, Presentation, Document, Workbook };

struct ListedChart {
    QString part;    // the chart part's name in the file
    QString name;    // "Chart 3": its place in the list
    QString where;   // "Slide 3", "Sheet \"Q1\"", "Paragraph 14"
};

// A file opened to list its charts (the package is kept for taking one).
struct ChartFile {
    std::shared_ptr<office::Package> package;
    ChartFileKind kind = ChartFileKind::None;
    QVector<ListedChart> charts;
    bool more = false;          // the file holds more charts than are listed
    bool tooLarge = false;      // the file is too large to look through (a part that lists its slides or sheets, past the limit; more slides or sheets than are looked through; a text past its limit)
    QString problem;            // why nothing is listed (in words); empty when the file was read
    int partsRead = 0;          // the parts of the file inflated to make the list (a count for tests: a list reads the one part that says what the file holds, never the charts' own)
    bool ok() const { return problem.isEmpty(); }
};
// Opens the file at `path` and lists its charts: a presentation, document, or workbook (.pptx, .docx, .xlsx and their kin). Reads only the part that lists the slides, the text of the body, or the
// sheets; the charts themselves are read when one is taken.
ChartFile openChartFile(const QString &path);
// The same for bytes (`name` only says what to call the file in a refusal).
ChartFile openChartFileBytes(const QByteArray &bytes);

// What taking a chart makes: the picture (a chart object, not yet on a page), the kept parts as the page's "charts" entry holds them (empty when none are kept), and what the person is told.
struct ChartFromFile {
    std::shared_ptr<PictureItem> picture;
    QJsonObject entry;
    QString problem;      // why no chart was made, in a sentence
    QStringList told;     // what the person is told of the chart that was made (it came with numbers only, say)
};
// A chart taken from a file, before a program makes an object of it: what it reads as, its part (as the file wrote it, or written again from its numbers), the parts kept beside it as the page's
// "charts" entry holds them (empty when none are kept), and what the person is told.
struct ChartTaken {
    office::Chart chart;
    QByteArray xml;
    QJsonObject entry;
    QString problem;
    QStringList told;
};
// Takes chart `index` of the list: read, checked against what a chart object may be, and its parts kept when `keepParts` and the file keeps them (a chart of a workbook, or one whose parts are too
// many or too large, comes with the numbers it shows). `frameNumber` is the number the chart's frame takes in a presentation file. False, with `problem`, when the chart is a kind that is not drawn,
// can't be read, or is past the limits.
bool takeChartFromFile(const ChartFile &file, int index, const office::Theme &theme, qint64 frameNumber, bool keepParts, ChartTaken *out);

// Makes the chart object for chart `index` of the list, at `rect` (points). `frameNumber` is the number the chart's frame takes in a presentation file. False, with `problem`, when the chart is a kind
// that is not drawn, can't be read, or is past the limits.
bool chartFromFile(Document &doc, const ChartFile &file, int index, const QRectF &rect, qint64 frameNumber, ChartFromFile *out);

// What the person is told of a chart that went in whose numbers the grid can't change: that it is shown as it is, and why, in the grid's own words (what Edit Data says of it; the chart's
// workbook when it keeps one). Every program that takes a chart from a file tells it this way.
QString chartShownAsItIsText(const office::Chart &chart, const QByteArray &workbook);

// Counted for tests of cost: how many chart parts have been read to make charts since the program began.
qint64 chartPartsTakenForTest();

} // namespace jp
