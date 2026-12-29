#pragma once
// Reading DrawingML, the drawing language of .pptx, .docx, and .xlsx files
// (ECMA-376 Part 1, chapter 20): shapes, pictures, connectors, and groups
// become placed objects (libs/draw), and text bodies become stories.
// Elements are matched by local name in either form of the namespace, so the
// same code reads a slide's p:sp and a document's wps:wsp.

#include "core/itemsfwd.h"
#include "core/fill.h"
#include "core/stylefwd.h"
#include "office/drawingml_color.h"

#include <QDomDocument>
#include <QDomElement>
#include <QHash>
#include <QTextListFormat>
#include <QVector>
#include <algorithm>
#include <functional>

namespace jp::office { class Package; }

class QTextDocument;

namespace jp::office {

// What the reader of a presentation takes of text, in one place so that the writer holds a save to the same numbers. The sample decks' largest hold 397 shapes with text, 790
// paragraphs, 666 runs, and 18,542 letters in all, and their fullest slides 49 shapes with text and 2,056 letters: the file's are 76, 380, 750, and 1,080 times as many, a page's
// (a slide, a layout, or a master) 20 and 49 times as many. A text body (one shape's) keeps at most kMostBodyParagraphs, kMostBodyRuns, and kMostBodyLetters.
constexpr qint64 kMostFileStories = 30000, kMostFileParagraphs = 300000, kMostFileRuns = 500000, kMostFileLetters = 20000000;
constexpr qint64 kMostPageStories = 1000, kMostPageParagraphs = 10000, kMostPageRuns = 20000, kMostPageLetters = 100000;
constexpr int kMostBodyParagraphs = 10000, kMostBodyRuns = 20000;
constexpr qsizetype kMostBodyLetters = 2000000;

// What a whole import may keep of each kind of thing, shared by every read of
// it (DrawingContext::budget), however the file spreads them over parts it
// lists, or lists again: a read takes what it keeps, and leaves out what is
// past it. `ranOut` says which kinds that happened to, for the importer's note.
struct DrawingBudget {
    enum Kind {
        Objects,      // shapes, pictures, connectors, groups, tables, and frames kept as written
        Stories,      // text bodies kept in a story of their own (a shape's or a text box's)
        Cells,        // table cells, each with a story of its own
        Paragraphs,   // paragraphs of all the text bodies
        Runs,         // runs, fields, and line breaks of all the text bodies
        Letters,      // letters of all the text bodies
        KindCount
    };
    qint64 left[KindCount] = {};
    bool ranOut[KindCount] = {};
    int barcodes = 0;        // barcodes honored as barcodes so far (office/barcodemarker.h: no more than kMostBarcodesHonored)
    qint64 keptBlipBytes = 0;   // bytes of the parts pictures keep for another program's extensions of their blips (kMaxKeptBlipBytes in all, not for each picture)
    qint64 keptTableBytes = 0;   // bytes of the effects and bevels tables keep to be written back (kMaxKeptTableBytes in all, and each table up to a part of it); shapes and pictures count their kept effects here too
    bool shapeMarkupLeftOut = false;   // the same for the effects of a shape or a picture
    bool tableMarkupLeftOut = false;   // an effect or a bevel of a table was too large, or named another part of the file, and was left out
    bool unknownDirection = false;   // a text direction the format does not list was read as across
    bool longBody = false;   // a text body was longer than one may be, however much is left, and was cut

    // `n` of a kind, if that much is left; else nothing is taken, and the kind is marked as run out.
    bool take(Kind kind, qint64 n = 1)
    {
        if (n > left[kind]) {
            ranOut[kind] = true;
            return false;
        }
        left[kind] -= n;
        return true;
    }
    // As much of `n` as is left, taken: below `n` when the kind runs out.
    qint64 takeUpTo(Kind kind, qint64 n)
    {
        const qint64 got = std::max<qint64>(0, std::min(n, left[kind]));
        if (got < n) ranOut[kind] = true;
        left[kind] -= got;
        return got;
    }
};

// What reading a drawing needs from around it.
struct DrawingContext {
    const Package *package = nullptr;
    // A shape the file marks hidden is read as a hidden object (Item::hidden) instead of being left out.
    bool keepHidden = false;
    // A shape whose text is math (a14:m: an equation) is read as an equation item (ItemType::Equation) when its math can be laid out, and as the text box it also is when not.
    bool equations = false;
    QString part;                 // the part the drawing is in: its relationships name the pictures
    // The theme's part: the pictures of its fill styles (a background
    // referring to a picture style) are named by its relationships.
    QString themePart;
    // The parts of the XML documents a shape inherits from (a slide
    // placeholder's layout and master), by document: a picture fill it
    // inherits is named by that part's relationships.
    QVector<QPair<QDomDocument, QString>> inheritedParts;
    // The page's background as it shows (its own, else its layout's or
    // master's), for a shape filled with it (p:sp useBgFill).
    Fill background;
    Theme theme;
    ColorMap colors;
    // The theme's a:fmtScheme, for style references (p:style's lnRef,
    // fillRef, effectRef: an index into its line, fill, and effect lists).
    QDomElement formats;
    // Keeps a picture's bytes ("png", "jpeg", "gif", "bmp", "tiff", "emf",
    // "wmf", "svg"); returns its id for PictureItem::imageId or a picture fill.
    std::function<QString(const QByteArray &bytes, const QString &format)> addImage;
    // The pictures kept so far, by part and relationship, and
    // the movies and sounds by the part they are in. Kept by the caller across
    // every read of one file, so that a picture its shapes use again, on the
    // page or the next, is handed to addImage once. Unset, each read keeps its own.
    QHash<QString, QString> *images = nullptr;
    // What the whole import may keep (above); unset, each read has only its own limits.
    DrawingBudget *budget = nullptr;
    // Keeps the movie or sound a picture plays, with its content type and
    // file extension; returns its id for PictureItem::mediaId. Unset, a
    // picture that plays one keeps only an address it links to outside.
    std::function<QString(const QByteArray &bytes, const QString &contentType, const QString &extension)> addMedia;
    // A new empty story's id, and a story's document by id.
    std::function<QString()> newStory;
    std::function<QTextDocument *(const QString &id)> storyDoc;
    // The number (from 1) of the slide in a part, for a link to a slide; 0 when it is none.
    std::function<int(const QString &part)> slideNumberOf;
    // Keeps the sound a click action plays, given the part it is in; returns its id among the media (Item::clickSoundMedia), or empty when it can't be kept (missing, not a sound,
    // too large). Unset, the sound of a click is not read.
    std::function<QString(const QString &part)> clickSound;
};

// The list styles a text body inherits, lowest priority first. Each is an
// element whose children are a:defPPr and a:lvl1pPr ... a:lvl9pPr (a:lstStyle,
// p:titleStyle, p:bodyStyle, p:otherStyle, p:defaultTextStyle); a paragraph
// at level n takes each property from the highest one that sets it in
// a:lvl<n+1>pPr (and its a:defRPr for runs), then its own a:pPr and a:rPr.
using TextStyleStack = QVector<QDomElement>;

// A shape tree's element: p:sp (a shape or text box), p:pic (a picture),
// p:cxnSp (a connector), p:grpSp (a group); null for what isn't read yet
// (p:graphicFrame's tables and charts, content parts), which the caller keeps
// to write back. `inheritsFrom` lists, highest priority first, the elements a
// placeholder takes what it leaves out from (its layout's p:sp, then its slide
// master's): position and size (a:xfrm), geometry, fill, line, and the text
// body's a:bodyPr. The placeholder's role ("ph:<type>[:<idx>]") is the
// caller's to set.
// The math markup (an m:oMathPara or m:oMath, declaring its namespace) of the first equation in a shape's text (a14:m in a paragraph of its txBody), or empty for a shape with none, markup
// that is too large, or math that can't be laid out (wml/wmlmathpath.h). `linear`, if given, is the line the markup was made from where one makes it (wml/wmlmathedit.h), else empty.
QByteArray shapeMath(const QDomElement &shape, QString *linear = nullptr);

ItemPtr readShape(const QDomElement &e, const DrawingContext &ctx, const TextStyleStack &styles = {},
                  const QVector<QDomElement> &inheritsFrom = {});
// Every shape in a shape tree (p:spTree, or a group's children), in drawing
// order, without placeholder inheritance.
ItemList readShapeTree(const QDomElement &tree, const DrawingContext &ctx, const TextStyleStack &styles = {});
// For shapes read one at a time (readShape): attaches the connectors among `items` to what the file says they join, once all the shapes are in the list.
void joinConnectors(const ItemList &items);

// A text body (p:txBody, a:txBody, wps:txbx's content) into `doc`, replacing
// its text: paragraphs (alignment, indents, spacing, bullets and numbering,
// level), runs (font, size, bold, italic, underline, strike, color, baseline,
// letter spacing), line breaks, and fields (slide number, date). `styles` as
// above. The text box's a:bodyPr (insets, anchoring, a:normAutofit's
// shrinking) is the shape's, read by readShape.
void readTextBody(const QDomElement &txBody, QTextDocument *doc, const DrawingContext &ctx, const TextStyleStack &styles = {});
// The list a numbering scheme of the standard (buAutoNum's type, "arabicPeriod") and its first number give: how a run of numbered paragraphs counts and what it prints round the number.
QTextListFormat numberedListFormat(const QString &scheme, int start);
// How many elements of runs' effect lists have been read on this thread since the program began: a count for tests of cost (a list is read as far as its first sixteen).
qint64 textEffectElementsReadForTest();

// A shape's fill and outline from its properties (a:spPr), with its style
// (p:style) for what spPr leaves out.
Fill readFill(const QDomElement &spPr, const QDomElement &style, const DrawingContext &ctx);
Stroke readLine(const QDomElement &spPr, const QDomElement &style, const DrawingContext &ctx);
// The effects an a:effectLst in `spPr` (or the run properties of Text Art) names: a shadow, a glow, soft edges.
Effects readEffects(const QDomElement &spPr, const QDomElement &style, const DrawingContext &ctx);
// A background (p:bg: its p:bgPr fill, or a p:bgRef into the theme's
// background fills) as a fill.
Fill readBackground(const QDomElement &bg, const DrawingContext &ctx);

// The shape id the shape library draws (render/shapes) for a preset
// geometry name ("rect", "roundRect", "rightArrow"...); "" when it has none.
QString shapeForPreset(const QString &prst);

} // namespace jp::office
