#pragma once
// Reading presentation files (.pptx, and the .potx template and .ppsx show
// forms of it: PresentationML in an OPC package) into JeffDeck's model
// (core/deck.h). Slide masters and slide layouts become master pages (props
// "kind" and "type", a layout's baseId its master), each slide a page over
// its layout, each placeholder a text box whose role says what it is and
// whose position, shape, and text formatting come from the layout and master
// it stands on.
//
// What the model has no place for is kept to be written back: the theme part
// (appData "themeXml", base64), a slide's transition and timing (page props
// "transitionXml" and "timingXml", the XML as written), and the frames that
// can't be read yet, such as charts and diagrams (page props "unread", an
// array of {"xml", "x", "y", "w", "h"} with the frame's place in points); the
// XML kept holds the namespace declarations it needs. A frame that holds a
// table becomes a table (TableItem).

#include "core/document.h"
#include "office/drawingml.h"
#include "office/drawingml_table.h"
#include "office/package.h"

#include <QByteArray>
#include <QSet>
#include <QString>
#include <memory>

namespace jp::office {
class Package;
}

namespace jp::deck {

// A presentation file as a JeffDeck presentation. Null, with the reason in
// `error`, if it can't be read at all (not a package, no presentation in it).
// Otherwise the presentation, and in `error`, one note a line for each slide,
// layout, or master that was left out because it couldn't be read; empty when
// all of it was.
std::unique_ptr<Document> importPresentation(const QByteArray &bytes, QString *error = nullptr);
std::unique_ptr<Document> importPresentationFile(const QString &path, QString *error = nullptr);
// The same from a package already read (a lazy one inflates only what is read; a test asks it how much).
std::unique_ptr<Document> importPresentationPackage(const office::Package &pkg, QString *error = nullptr);
// Whether every link that a part names (r:id, r:embed, and so on) is one of `ids`; false for one that is not XML.
bool partLinksAreThere(const QByteArray &xml, const QSet<QString> &ids);

// Counted since the program began on this thread, for tests of cost: the placeholders of layouts and masters looked at to match the placeholders of slides to them (each once
// to be indexed, and a few lookups for each placeholder asked about; a list gone through for each would count its length each time).
// What a file of the open presentation format is read to, and what a save of one is held to (so that a file the program writes is read again whole): the objects and
// table cells and text of the whole file and of one slide, and the parts of a package. A test lowers them (setPptxLimits) and puts them back (resetPptxLimits).
struct PptxLimits {
    qint64 objects = 200000, cells = 50000, pageObjects = 20000, pageCells = office::kMostTableCells + office::kTableCellsCost;
    int parts = office::kMostPartsRead;
    // The text of the whole file and of one slide: shapes with text, paragraphs, runs (pieces of text with a look of their own, line breaks, and fields), and letters (office/drawingml.h).
    qint64 stories = office::kMostFileStories, paragraphs = office::kMostFileParagraphs, runs = office::kMostFileRuns, letters = office::kMostFileLetters;
    qint64 pageStories = office::kMostPageStories, pageParagraphs = office::kMostPageParagraphs, pageRuns = office::kMostPageRuns, pageLetters = office::kMostPageLetters;
};
PptxLimits pptxLimits();
void setPptxLimits(const PptxLimits &limits);
void resetPptxLimits();

// The most shapes of a notes master or handout master that are looked at for its places.
constexpr int kMaxMasterShapes = 64;
struct PptxImportWork {
    qint64 placeholdersExamined = 0;
    qint64 masterShapesRead = 0;   // the most shapes of one notes master or handout master looked at for its places (never more than kMaxMasterShapes)
    qint64 chartPartsParsed = 0;   // the chart parts read and parsed (a part that frames name again at many sizes is parsed once)
};
PptxImportWork pptxImportWorkForTest();

} // namespace jp::deck
