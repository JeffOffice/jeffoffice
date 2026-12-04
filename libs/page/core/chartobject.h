#pragma once
// A chart on a page or a slide: a picture (drawn by the shared chart drawing, as SVG, so it is vector in a PDF and on paper) that also holds the chart part it was drawn from
// (PictureItem::chartXml), so the chart can be changed (its kind, titles, legend, axes, style, and data) and saved as a chart. Making one, changing one, and drawing it again when its
// frame has been sized anew are here; the presentation and publishing programs call them, and the window's controls are the editor's (app/chartedit.h).

#include "core/document.h"
#include "core/itemsfwd.h"
#include "office/chart.h"
#include "office/theme.h"
#include "sheet/chartops.h"

#include <QByteArray>
#include <QJsonObject>
#include <QRectF>
#include <QSet>
#include <QSizeF>
#include <functional>

namespace jp {

// The most series and points a chart is kept as a chart with (more is kept as the picture it was drawn as): the limits of the charts a file is read with.
constexpr int kMostChartObjectSeries = 255;
constexpr qint64 kMostChartObjectPoints = 400000;

// The theme a chart is colored by in this document: the document's colors in the slots they stand for.
office::Theme chartThemeOf(const Document &doc);
// The look a chart read from a file is read with (PictureItem::chartLook): the theme's colors and fonts and the color map of the master it is on.
QJsonObject chartLookOf(const office::Theme &theme, const office::ColorMap &colors);
// The theme a picture's chart is read and made with: its own look when a file gave one, else the document's colors.
office::Theme chartThemeOfPicture(const Document &doc, const PictureItem &pic);
// Whether the chart is within what a chart object is kept as (series and points).
bool chartIsWithinLimits(const office::Chart &chart);
// The chart a picture holds; false for a picture that is no chart or whose part can't be read or is past the limits.
bool readChartOf(const Document &doc, const PictureItem &pic, office::Chart *chart);
// Draws the chart at `size` as the picture's image (its frame and cropping are set to it), and keeps its part. False, the picture as it was, if it can't be drawn.
bool setChartOf(Document &doc, PictureItem &pic, const office::Chart &chart, const QSizeF &size);
// A new chart object of the kind at `rect` (points), with the data; null if the data can't be a chart.
std::shared_ptr<PictureItem> makeChartObject(Document &doc, office::sheet::ChartForm form, const office::sheet::ChartData &data, const QRectF &rect);
// What the chart of a picture says of itself (not valid for no chart).
office::sheet::ChartInfo chartInfoOfPicture(const Document &doc, const PictureItem &pic);
// How many times a chart was read to say what it is (not found among the ones already said), on this thread since the program began: a count for tests of cost.
qint64 chartInfosMadeForTest();
// Whether the chart of the picture is one that is written back whole (changed in what the model holds without losing a part of the file's).
bool chartIsChangeable(const Document &doc, const PictureItem &pic);
// Forgets what the charts said of themselves (as a program just started has nothing said): for tests of cost.
void forgetWhatChartsSaidForTest();
// What they said, held: the bytes it counts and how many, and the most bytes for a test to lower (0 puts it back).
qint64 chartsSaidBytesForTest();
int chartsSaidForTest();
void setChartsSaidBytesLimitForTest(qint64 bytes = 0);
// Whether the picture's chart reads a workbook made here (sheet/chartbook.h): it is edited as a chart that holds its own numbers, and its workbook is made again after each change.
bool chartHasOwnWorkbook(const Document &doc, const PictureItem &pic);
// Whether the chart was made here: its workbook is the one made for it, or one a sheet's edit changed that still has the mark and the block layout (chartReadsBlock), so that Select Data, Swap Rows and Columns,
// and the other changes of its numbers stay for it. The formulas of such a workbook stay through any change that leaves the numbers as they are.
bool chartIsMadeHere(const Document &doc, const PictureItem &pic);
// The chart of the picture as the editing commands see it: a chart with a workbook made here is read as one that holds its own numbers (no references, no workbook named).
bool readChartAsOwnOf(const Document &doc, const PictureItem &pic, office::Chart *chart);
// Sets the chart of the picture (setChartOf) and keeps a workbook behind it: made from the chart and kept with it on its page, the series naming its cells. A chart that can't be laid out in one, or
// that the document has no room for, is set as a chart that holds its numbers (and loses a workbook of ours it had). `noRoom`, when given, is set when the chart could be laid out and the document
// has no room for its workbook (a limit of kept workbooks or bytes), so that the caller can say so.
bool setChartKeepingBook(Document &doc, PictureItem &pic, const office::Chart &chart, const QSizeF &size, bool *noRoom = nullptr);
// Gives a chart that holds its numbers itself (one just made, or one an older file had) a workbook; false (nothing changed) for one that has a workbook or can't be given one. An edit gives one too.
// `noRoom` is set as setChartKeepingBook sets it.
bool giveChartItsBook(Document &doc, PictureItem &pic, bool *noRoom = nullptr);
// The workbook a chart keeps beside it (the part its c:externalData names), from the parts a file's chart was read with (the page's "charts" kept for the picture); empty for a chart with none.
QByteArray chartWorkbookOf(const Document &doc, const PictureItem &pic);
// Changes the numbers of a chart that reads cells of its workbook (sheet/chartembed.h): the cells of the workbook and the values the chart stores, from the grid, as one change; false when nothing
// changed, or the chart can't be followed (chartDataProblem says why).
bool changeChartDataOf(Document &doc, PictureItem &pic, const office::sheet::ChartData &data);
// The chart as its part names its cells (externalDataId and references kept: not the chart a made chart is edited as) and the workbook behind it, for a chart whose references the sheet can show
// (ChartInfo::dataInSheet); false for any other.
bool chartSheetSourceOf(const Document &doc, const PictureItem &pic, office::Chart *chart, QByteArray *workbook, bool *ours = nullptr);
// The workbook kept with the chart made as `book` (a sheet's own bytes: its formulas stay in it) and the chart's stored values put by `putValues`, in the page's one change; false, nothing changed, when
// there is no such workbook, `putValues` says it can't, or the chart can't be written.
bool changeChartWorkbookOf(Document &doc, PictureItem &pic, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues);
// Changes the chart of the picture: `edit` changes the model and says whether it did; the picture is drawn again and keeps the new part. False if nothing changed. `workbookLost`, when given, is
// set when the chart had a workbook of ours and the change left it without one for want of room (a limit of kept workbooks or bytes): the caller says so.
bool changeChartOf(Document &doc, PictureItem &pic, const std::function<bool(office::Chart &)> &edit, bool *workbookLost = nullptr);
// Draws again the charts (on every page, master, and the scratch area) whose frames are another size than they were drawn at. True if any was.
bool redrawResizedCharts(Document &doc);
// Takes the chart part off every picture past what a file holds (the picture stays): the most charts, and the most bytes of one and of all. For a document just read.
// Returns how many were taken off.
int limitChartsRead(Document &doc);
// How many pictures of the document hold a chart.
int chartObjectsIn(const Document &doc);

// The kept parts of charts (the page's "charts" entries of a chart, not of an object): one workbook is at most sheet::kMostEmbeddedWorkbookBytes (16 MB), and a document keeps at most
// this many workbooks, and this many bytes of ALL the parts of ALL its charts (workbooks, and the drawing, style, and color parts beside them). A real document holds a chart or two on a page:
// a presentation of 100 slides with a chart each has about 100 workbooks of 10 to 30 KB, so 3 MB, and a workbook a chart made here has is about 3,650 bytes (300 of them, the most charts a file holds,
// come to about 1.1 MB); these are far above that and far below what a file may hold otherwise. A chart past them keeps
// its numbers (the values it stores) and is not given its kept parts; only entries of charts the document holds count (an entry of a deleted chart is not counted and not saved).
constexpr int kMostKeptWorkbooksInDocument = 300;   // (as many as the most charts a file holds: sheet::kMostChartsInFile)
constexpr qint64 kMostKeptWorkbookBytesInDocument = qint64(64) << 20;
// The parts one chart keeps (its workbook, a drawing laid over it...), at most (at open as well as at paste).
constexpr int kMostKeptChartParts = 32;
// What a copy carries of them at most (half of what a document keeps, so a copy of whatever a document has stays under what a paste or a saved building block takes: 64 MB for the structure).
constexpr qint64 kMostCopiedKeptBytes = kMostKeptWorkbookBytesInDocument / 2;
// The limits in force: the constants above, unless a test lowered them (`copied` is half of `bytes`; `workbook` is the most one workbook may be).
struct KeptChartLimits {
    int workbooks = 0;
    qint64 bytes = 0;
    int parts = 0;
    qint64 workbook = 0;
    qint64 copied = 0;
};
KeptChartLimits keptChartLimits();
// For tests: lowers the limits so that no test builds megabytes (0 for a limit leaves it at its constant; all 0 puts them all back).
void setKeptChartLimitsForTest(int workbooks = 0, qint64 bytes = 0, int parts = 0, qint64 workbook = 0);
// How many characters of kept parts were turned to text to find out their sizes since the program began: a count for tests of cost (a part carries its size once it is taken in).
qint64 keptBytesConvertedForTest();
// The kept parts of the charts among the pictures with `ids` on the page (for a copy to carry: a pasted chart is edited as the one it was copied from).
QJsonArray keptChartEntriesOf(const PageBase &page, const QSet<QString> &ids);
// Puts the kept parts of copied charts (from a clipboard or a saved block: nothing in them is trusted) on `page` for their copies (`copies`: the old picture's id to the new one's), as long as the
// document stays within the limits above. Each entry is cleaned (a part with no usable name is taken out, and the links to it), sized from its bytes, and its workbook checked to be a package the reader
// takes (its directory is read, nothing unpacked). A copy that names a workbook it is not given has the name taken out of its chart, so no chart names a part that is not there.
// Returns how many copies were left without the workbook (or the parts) they had.
int putKeptChartEntries(Document &doc, PageBase &page, const QJsonArray &entries, const QHash<QString, QString> &copies);
// The same for objects copied inside the document: `originals` and `clones` are the lists made by Document::cloneItems (the clone of each is at its place, groups inside groups too); the entries
// are taken from `from` and put on `to`. Returns how many copies were left without the workbook.
int copyKeptCharts(Document &doc, const PageBase &from, PageBase &to, const ItemList &originals, const ItemList &clones);
// For a document just read: keeps the kept parts only as far as the limits above allow, and only those of charts the document holds; a chart past them has its workbook taken off its kept parts and its
// name out of its chart, and so has one whose workbook has no usable name or is no package. Returns how many charts lost their workbook or their parts.
int limitKeptWorkbooks(Document &doc);
// The same for one page not yet in the document (a copied slide): its entries against what the document holds. Returns how many it lost.
int limitKeptWorkbooksOn(const Document &doc, PageBase &page);
// Takes the name of a workbook out of the charts among the objects (for objects put where no workbook is kept). Returns how many charts had one.
int dropChartWorkbookNames(const ItemList &items);
// How many workbooks the document keeps, and the bytes of all the kept parts of its charts. Only charts the document holds count.
struct KeptWorkbookTotals {
    int workbooks = 0;
    qint64 bytes = 0;
};
KeptWorkbookTotals keptWorkbooksIn(const Document &doc);
// The ids of the pictures of the document that hold a chart (on pages, masters, the scratch area, and Extra Content).
QSet<QString> chartIdsIn(const Document &doc);
// The page's props as a save writes them: without the chart entries of no chart in `live` (a chart deleted, its entry waits for Undo in the history, not in the file).
QJsonObject propsKeptForSave(const QJsonObject &props, const QSet<QString> &live);
// Takes the entries of charts the document no longer holds out of its pages' props (after a change is over: Undo goes back to a saved step, which has them). Returns how many.
int dropOrphanChartEntries(Document &doc);

} // namespace jp
