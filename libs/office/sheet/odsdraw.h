#pragma once
// The drawing objects of a sheet in an OpenDocument spreadsheet: pictures, shapes, text boxes, Text Art (as the fontwork shape the standard has), groups, and lines. They are kept in the
// workbook as the XML form keeps them (the anchors of a drawing part, sheet/drawing.h, each object an element the shared drawing code of office/drawingml.h reads and writes), so this
// converts between that and the standard's elements: a frame or custom shape in the sheet's `table:shapes` (or in a cell), with its place (the cell it is anchored to and how far into it, or a
// place of the sheet), size, turn, order, name, alternative text (svg:title and svg:desc), fill, outline, text, and picture bytes with the crop.
//
// Both ways the objects come from a stranger's file or a model that may be damaged: the objects are at most kMaxDrawingAnchors to a sheet and kMaxWorkbookObjects to a workbook, a picture
// at most kMaxPictureBytes and all of them kMaxPictureTotal, the text of an object at most kMaxTextChars, and the nesting of groups and of the elements read are bounded. What is past
// a limit, and what is of a kind that is not read, is left out and named.
//
// Charts are the frames that hold an embedded chart object: the frame is made here, and the chart in it is read and written by odschart.h.

#include "sheet/drawing.h"
#include "sheet/cellref.h"
#include "sheet/drawingadd.h"
#include "sheet/sheetmodel.h"

#include "ole/odfobject.h"

#include <QByteArray>
#include <QHash>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>

class QXmlStreamReader;

namespace jp::office {
class Package;
struct Theme;
}

namespace jp::office::sheet::odsdraw {

constexpr qint64 kMaxPictureBytes = qint64(32) << 20;
constexpr qint64 kMaxPictureTotal = kMaxAddedBytes;
constexpr int kMaxTextChars = 100000;
constexpr int kMaxParagraphs = 5000;
constexpr int kMaxGroupDepth = 16;
constexpr double kMaxSizePoints = 20000;     // the most a column's width or a row's height may be, in points (a larger one is kept to it)
constexpr int kMaxNodes = 400000;            // the elements one sheet's shapes may be made of
constexpr qint64 kMaxNodeChars = 90000000;   // and the characters in them (the text of the objects, and a picture given inside the document as base64)

// What one workbook's reading has taken so far (the sheets are read apart, by any thread).
struct Budget {
    std::atomic<qint64> objects{0}, pictureBytes{0}, charts{0}, formulas{0}, formulaBytes{0}, oleObjects{0}, oleBytes{0}, oleBinary{0};   // (oleBinary: those of the oleObjects that were binary parts, to be counted against the draw:object-ole elements the document has)
    // One more object, or `n` more bytes of pictures, if that stays within the limit (taken and counted in one step, so that sheets read on several threads can't pass it together).
    bool takeObject(qint64 limit);
    bool takeChart(qint64 limit);
    // One more formula object (an equation) of a document `n` bytes long, if the file stays within office/mathobject.h's limits on their number and their bytes.
    bool takeFormula(qint64 n);
    // Whether one more formula object of a document `n` bytes long would be taken now (the number and the bytes of those taken, nothing changed).
    bool roomForFormula(qint64 n) const;
    // One more embedded object of another kind of `n` bytes, if the file stays within the object core's limits on their number and their bytes (office/ole/embedobj.h); and whether it would be.
    bool takeOle(qint64 n);
    bool roomForOle(qint64 n) const;
    bool takeBytes(qint64 n, qint64 limit);
};

// What tests count: pictures read from the package, pictures hashed to be named, drawings sent through a package of their own, sheets of an .ods read; and the most characters the elements of
// a sheet's shapes may hold (kMaxNodeChars unless a test makes it less).
struct TestHooks {
    std::atomic<qint64> pictureReads{0}, pictureHashes{0}, sheetReads{0};
    std::atomic<qint64> nodeCharLimit{kMaxNodeChars};
};
TestHooks &testHooks();

// ---- the grid: where cells are, in EMU from the sheet's top left
class Grid {
public:
    // A stretch of columns (or rows) and the size of each, in points (0 for hidden); those that are not listed have the default size.
    struct Run {
        quint32 first = 0, last = 0;
        double points = 0;
    };
    Grid(const QVector<Run> &columns, double defaultColPt, const QVector<Run> &rows, double defaultRowPt);
    qint64 columnStart(quint32 col) const { return m_cols.start(col); }   // EMU
    qint64 rowStart(quint32 row) const { return m_rows.start(row); }
    // The cell a distance falls in, and how far into it (EMU).
    void columnAt(qint64 x, quint32 *col, qint64 *offset) const { m_cols.at(x, kMaxColumns, col, offset); }
    void rowAt(qint64 y, quint32 *row, qint64 *offset) const { m_rows.at(y, kMaxRows, row, offset); }
    // An anchor's box, from the sheet's top left.
    void boxOf(const DrawingAnchor &a, qint64 *x, qint64 *y, qint64 *cx, qint64 *cy) const;

private:
    struct Axis {
        QVector<Run> runs;            // sorted, not overlapping
        QVector<qint64> sizeBefore;   // how much more than the default size all the cells before each run have in all
        qint64 defaultEmu = 0;
        void build(QVector<Run> list, double defaultPt);
        qint64 start(quint32 index) const;
        void at(qint64 distance, quint32 count, quint32 *index, qint64 *offset) const;
    };
    Axis m_cols, m_rows;
};

// ---- reading
// An element of the document and what is in it, kept whole so that it is read once the styles are known. Names are the standard's own prefixes ("draw:frame", "text:p", "svg:title");
// an attribute of the xlink space is "xlink:href".
struct Node {
    QString name;
    QHash<QString, QString> attrs;
    QVector<std::shared_ptr<Node>> children;
    // The characters that come before each child, and after the last (`texts.size() == children.size() + 1`).
    QStringList texts;
    bool cut = false;   // something of it (its text, an attribute) was past the limits and is not here
};
using NodePtr = std::shared_ptr<Node>;

struct Counters {
    int nodes = 0;
    qint64 chars = 0;
    int maxNodes = kMaxNodes;   // the most elements it keeps (a chart's table has a cell for each point)
    bool over = false;   // more was in the element than the limits let be kept
};

// Reads the element `xml` has just begun (its start is the current token) to its end, with the elements in it. False if the XML is damaged or nests deeper than `depthLeft`. What is past the
// limits of `counters` is read and not kept (`over`).
bool readNode(QXmlStreamReader &xml, int depthLeft, Counters *counters, NodePtr *out);

// A shape of the document, and where it was.
struct SheetShape {
    NodePtr node;
    bool inCell = false;
    quint32 row = 0, col = 0;   // the cell it is in
};

// The properties of a graphic or text or paragraph style by name, keyed as the styles are ("graphic:draw:fill", "text:fo:font-weight", "para:fo:text-align").
using StyleLookup = std::function<QHash<QString, QString>(const QString &family, const QString &name)>;

// Makes a chart part (c:chartSpace) from the bytes of an OpenDocument chart's document (odschart.h); false, with a message, if it can't be. `notes` gets what was left out.
using ChartMaker = std::function<bool(const QByteArray &content, QByteArray *chartPart, QString *error, QStringList *notes)>;

// The first bytes of a part of the package (a few KB, inflated no further) and how many bytes it holds in all (-1 and empty for one that is not there), to see what an object is before it is read.
using PartPeek = std::function<QByteArray(const QString &name, qint64 *size)>;

// Makes the drawing of the sheet from its shapes. `parts` gives the bytes of a part of the package by its name ("Pictures/a.png"; empty for one that is not there). The drawing is empty,
// and `notRead` says what was left out, if nothing can be made.
void shapesToDrawing(const QVector<SheetShape> &shapes, const Counters &counters, const Grid &grid, const StyleLookup &styles, const std::function<QByteArray(const QString &)> &parts,
                     const ChartMaker &charts, Budget *budget, ImportedDrawing *out, const PartPeek &peek = PartPeek(), ole::OdfObjectReader *objects = nullptr);

// An embedded object of another kind (a picture is its fallback) is named by its picture's anchor: the element xdr:cNvPr of the anchor holds an a:extLst with an a:ext of the uri kObjectUri whose
// child (jo:object, in kObjectNs) has r:id, the relationship (of the drawing, of a type ending in /oleObject) to the package, and progId.
constexpr char kObjectUri[] = "{7E4A1C0D-5B3F-4E8A-9C61-2D0F8B7A3E15}";
constexpr char kObjectNs[] = "urn:jeffoffice:names:extension:1.0";

// ---- writing
// What a sheet's drawing is as the standard's elements.
struct Written {
    QString shapes;                                  // the elements of table:shapes
    QString styles;                                  // the automatic styles they use (for content.xml)
    QString commonStyles;                            // the styles they use that go in styles.xml (dashes)
    QVector<QPair<QString, QByteArray>> pictures;    // the file's name in the package ("Pictures/a.png") and its bytes
    QVector<QPair<QString, QByteArray>> objects;     // the documents of the charts ("Object 1/content.xml") and their bytes
    QVector<ole::OdfOutPart> parts;                  // the parts of the embedded objects of other kinds (folders listed by their paths, with a slash at the end)
    int count = 0;
    quint32 lastRow = 0;                             // the last row any object reaches (the rows down to it are written, so that a reader finds their height)
    QStringList notWritten;                          // what was left out, in words
};
// `package` holds the workbook whose sheet has the drawing part `drawingPart`; `sheetNumber` makes the names of the styles different from those of other sheets; `pictureBytes` is what the
// workbook's earlier sheets have taken of the room for pictures.
// `sheetRef` is the sheet's name as an address in the file writes it (quoted if it needs); `objects` counts the objects the workbook's earlier sheets have written.
// `formulas` and `formulaBytes` count the equations (formula objects) and the bytes of their documents the workbook's earlier sheets have written (office/mathobject.h has the limits); without
// them an equation is written as its picture.
// `theme` is the workbook's theme as it is now (Workbook::theme()); without it the theme part of `package` is the one used, which is the earlier one when the theme was changed since the package was saved.
void drawingToShapes(const Package &package, const QString &mainPart, const QString &drawingPart, const Grid &grid, const QString &sheetRef, int sheetNumber, Written *out, qint64 *pictureBytes,
                     qint64 *objects, int *chartNumber, qint64 *formulas = nullptr, qint64 *formulaBytes = nullptr, ole::ObjectBudget *objectBudget = nullptr, const Theme *theme = nullptr);

// The same for the embedded objects a sheet names in its own XML (`oleObjects`, read by readSheetOleObjects): each is a frame with its picture, and its package is written beside it. The objects
// count against `objects` and `objectBudget` as the others do.
void oleObjectsToShapes(const Package &package, const QString &mainPart, const std::vector<SheetOleObject> &objects, const Grid &grid, const QString &sheetRef, int sheetNumber, Written *out,
                        qint64 *pictureBytes, qint64 *objectCount, int *chartNumber, ole::ObjectBudget *objectBudget);

// Lengths: a length in EMU as the standard writes it ("1.2345678in"), and one read (false if it is none); a number that is too large is kept to the most a position may be.
QString lengthText(qint64 emu);
bool lengthEmu(const QString &text, qint64 *emu);

} // namespace jp::office::sheet::odsdraw
