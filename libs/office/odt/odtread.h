#pragma once
// The reader of an OpenDocument text: turns the package's parts into the parts of a .docx package (see odt.h). Internal to libs/office/odt.

#include "odt/odt.h"
#include "odt/odtcommon.h"
#include "office/odfthread.h"
#include "office/package.h"
#include "ole/odfobject.h"
#include "wml/xmltree.h"

#include <QHash>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <memory>
#include <vector>

namespace jp::office::odt {

// The properties of a style, by the kind of properties they came from and the attribute's name in the standard's own prefixes ("para:fo:margin-left", "text:fo:font-weight",
// "cell:fo:border-top", "tbl:style:width", "col:style:column-width", "row:style:row-height", "sect:fo:column-count", "page:fo:page-width", "hdr:fo:min-height").
using Props = QHash<QString, QString>;

struct StyleDef {
    QString family, name, parent, display, next, listStyle, masterPage;
    Props props;
    QByteArray tabsXml;        // the style's tab stops, as <w:tabs>
    bool automatic = false;
    bool noList = false;       // style:list-style-name="" : no numbering, whatever the parent says
    int outlineLevel = 0;      // style:default-outline-level
};

struct ListLevel {
    bool defined = false, bullet = false;
    QString numFmt;            // the standard's: "1", "a", "A", "i", "I", or another
    QString exactFmt;          // jo:num-fmt: the w:numFmt name this program wrote beside it
    QString prefix, suffix, bulletChar, textStyle;
    int display = 1, start = 1;
    double left = 0, hanging = 0;      // twips: where the text and the label begin
    bool hasIndent = false;
    Props numberProps;                 // style:text-properties of the level: the look of its numbers or bullets
};

struct ListStyleDef {
    QString name, display;
    bool named = false;        // a list style of the document's styles (not one a list makes for itself): in the file a numbering style
    ListLevel level[10];
};

struct PageLayoutDef {
    Props props;               // page:, hdr:, and ftr: keys
    QByteArray colsXml;
    bool header = false, footer = false;
};

struct MasterPageDef {
    QString name, layout, next;
    int header = -1, headerLeft = -1, headerFirst = -1, footer = -1, footerLeft = -1, footerFirst = -1;   // nodes of the styles tree
    bool headerFirstOff = false;
};

// What a section of the body is (a master page, and columns).
struct SectionState {
    QString master;            // the master page the section is set on
    int columns = 1;
    qint64 columnGap = 720;
    bool separator = false;
    bool continuous = false;   // starts on the same page as the one before
    bool colBad = false;       // widths of columns that can't be used (the columns are equal)
    QString colSpec;           // columns of unequal widths: "relative width,start indent,end indent" in twips, each ended by a semicolon (empty: equal ones)
    QByteArray extra;          // the header and footer references and the page's own properties, as <w:sectPr> children
};

// The names the readers share (odtread.cpp).
const char *docxNamespaces();
extern const char kXmlHeader[];
extern const char kW14[], kW15[];
QByteArray commentParaId(int id);
extern const char kRelBase[];
extern const char kWml[];
// Whether a style of the family with this name as the person sees it is one the .docx format names (and that name).
bool builtInStyleName(const QString &family, const QString &display, QString *name);

constexpr qint64 kMaxSpacesPerParagraph = 1 << 20;
constexpr qint64 kMaxSpacesPerDocument = qint64(32) << 20;
// The most bytes of output the copies of repeated cells and rows may come to, together.
constexpr qint64 kMaxRepeatedBytes = qint64(256) << 20;

class Reader {
public:
    Reader() = default;
    // The package parts; false, with a message, when the file isn't a text document that can be read.
    bool read(const QByteArray &file, QString *error, QStringList *notes);
    QByteArray docx() const { return m_docx; }
    // The paragraph and run looks worked out from their properties so far in this process (to test that a look is made once for each style, not for each paragraph).
    static qint64 looksMadeForTest();
    // The fill pictures looked up in a file's parts so far in this process (to test that a picture named by many shapes is looked up once).
    static qint64 fillImagesLoadedForTest();

private:
    // ---- the parts and what the styles say
    bool openParts(const QByteArray &file, QString *error);
    void collectFonts(const Odf &o, int root);
    QByteArray layoutSettings() const;
    void collectStyles(const Odf &o, int root, bool automatic);
    void collectDefaults(const Odf &o, int styleNode);
    void collectStyle(const Odf &o, int node, bool automatic);
    void collectListStyle(const Odf &o, int node, bool named = false);
    void collectOutline(const Odf &o, int node);
    void collectPageLayout(const Odf &o, int node);
    void collectLineNumbers(const Odf &o, int node);
    void collectMasterPage(const Odf &o, int node);
    void collectProps(const Odf &o, int propsNode, const QString &kind, Props *into);
    QByteArray tabStopsXml(const Odf &o, int tabsNode) const;
    const StyleDef *style(const QString &family, const QString &name) const;
    // The properties a named style has of its own and from the automatic styles it follows, down to the first style that is named; `named` gets that one's name.
    const Props &ownProps(const QString &family, const QString &name, QString *named, QByteArray *tabs = nullptr, QString *listStyle = nullptr, QString *masterPage = nullptr) const;
    const Props &resolved(const QString &family, const QString &name) const;   // all of it, parents under
    Props resolvedUncached(const QString &family, const QString &name, int depth) const;
    struct Own {
        Props props;
        QString named, listStyle, masterPage;
        QByteArray tabs;
    };
    mutable QHash<QString, std::shared_ptr<Own>> m_ownCache;         // (styles are all read before the body: nothing here is ever out of date)
    mutable QHash<QString, std::shared_ptr<Props>> m_resolvedCache;
    QHash<QByteArray, QByteArray> m_rPrCache;
    QHash<QByteArray, QByteArray> m_pPrCache;   // the markup of a paragraph's properties, for each style and each of the other things it is made from (at most kMostParagraphLooks)
    // ---- the parts of the package that are made
    QString styleId(const QString &family, const QString &name);
    QString displayOf(const QString &family, const QString &name) const;
    QByteArray stylesXml();
    QByteArray rPrXml(const Props &p, const QString &rStyle, bool inStyle = false) const;
    QByteArray pPrXml(const Props &p, const QByteArray &tabs, const QByteArray &pStyle, const QByteArray &numPr, int outline, bool pageBreakBefore) const;
    QString fontsXmlValue(const Props &p, const QString &kind, const char *which) const;
    QByteArray tabsOfDefault() const;
    const MasterPageDef *masterNamed(const QString &name) const;
    QByteArray bordersXml(const Props &p, const QString &kind, const char *tag, bool cell) const;
    // The page's borders (w:pgBorders) from a page layout's properties, with the margins (twips: top, left, bottom, right) made the whole distance out to the text.
    QByteArray pageBordersXml(const Props &p, qint64 margins[4], qint64 pageW, qint64 pageH) const;
    QByteArray shadingXml(const QString &color) const;
    QByteArray fontsXml(const Props &p, const QString &kind) const;
    QString fontFamily(const QString &name) const;
    // lists
    int numberOf(const QString &listStyle, bool fresh);
    QByteArray numberingXml() const;
    // pages
    QByteArray sectPrXml(const SectionState &s);
    QString headerPart(int node, bool header);
    // ---- the body
    struct Block {
        bool para = false;
        QByteArray pPr, content;   // a paragraph: its properties (without sectPr) and the runs
        QByteArray xml;            // anything else, whole
        QByteArray sect;           // for a paragraph that ends a section: its <w:sectPr>
        bool joined = false;       // a table that follows a table with no paragraph between (as the file's writer says it was)
    };
    struct RunFmt {
        QString rStyle;
        Props direct;
        QByteArray key() const;
    };
    struct ParaCtx;
    void convertBody(const Odf &o, int body);
    void convertBlocks(const Odf &o, int parent, QVector<Block> *out, int depth, int listLevel = -1, const QString &listStyle = QString(), int listNum = 0);
    void convertBlock(const Odf &o, int n, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum);
    // The paragraph's drop cap (style:drop-cap): the first letters of its runs are taken out as the paragraph of their own that a file of ours holds a drop cap as (`capPPr` and `capRuns`).
    // False, and nothing changed, when the paragraph has none, the values are not usable, or the text does not begin with plain letters that leave some of it.
    bool splitDropCap(const Props &pp, const QString &namedStyle, const QByteArray &pStyle, QByteArray *runs, QByteArray *capPPr, QByteArray *capRuns);
    void convertParagraph(const Odf &o, int n, QVector<Block> *out, int listLevel, const QString &listStyle, int listNum, bool numbered, int depth);
    void convertList(const Odf &o, int n, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum);
    void convertTable(const Odf &o, int n, QVector<Block> *out, int depth);
    void convertIndex(const Odf &o, int n, QVector<Block> *out, int depth);
    void convertSection(const Odf &o, int n, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum);
    void inlineContent(const Odf &o, int parent, ParaCtx *pc, const RunFmt &fmt, int depth);
    void inlineElement(const Odf &o, int n, ParaCtx *pc, const RunFmt &fmt, int depth);
    void addText(ParaCtx *pc, const QString &text, const RunFmt &fmt);
    void addSpaces(ParaCtx *pc, const QString &raw, const RunFmt &fmt);
    void addRun(ParaCtx *pc, const QByteArray &content, const RunFmt &fmt);
    void addField(ParaCtx *pc, const QString &instr, const QString &result, const RunFmt &fmt);
    QByteArray drawing(const Odf &o, int frame, ParaCtx *pc, bool *inlineOk);
    QByteArray pictureDrawing(const Odf &o, int frame, int image, int docPrId, bool anchored, const QString &styleName);
    QByteArray textBoxDrawing(const Odf &o, int frame, int box, ParaCtx *pc, bool anchored, const QString &styleName);
    // The relationship of an image: a picture the file holds is a part of the new file; one it links to (an address) is a relationship that leaves the file, `*linked` says which (the address is never opened).
    QString imageRelationship(const Odf &o, int image, bool *linked = nullptr);
    // A shape's bitmap fill (its style's graphic properties) as the file format's picture fill, the picture made a part of the new package as any other picture is (with the same limits); empty when the fill
    // names no picture, or the picture can't be taken in, and the shape is then left without it.
    QByteArray pictureFillXml(const Props &graphicProps);
    // The chart an embedded object holds, as a chart part of the new package (its relationship Id); empty when it holds none that is read.
    QString chartRelationship(const Odf &o, int object);
    // The equation a frame holds as a formula object (its MathML document read as math markup), or empty (a frame of another kind, an object that is refused, or one past the limits).
    QByteArray formulaMarkup(const Odf &o, int frame);
    // Whether the object's document (a part of the package) is a formula, seen once from its first bytes.
    bool isFormulaPart(const QString &part);
    // The run content of a frame that holds an embedded object of a kind other than a formula or a chart, its package kept as a part of the document and its fallback picture shown; empty for any other frame.
    QByteArray objectRun(const Odf &o, int frame, qint64 cx, qint64 cy, int image);
    QByteArray anchorXml(const Odf &o, int frame, const QString &styleName, qint64 cx, qint64 cy, const QByteArray &graphic, int docPrId);
    QByteArray noteReference(const Odf &o, int note, ParaCtx *pc, const RunFmt &fmt);
    QByteArray commentXml(const Odf &o, int annotation, ParaCtx *pc);
    void collectChanges(const Odf &o);
    void sayChangeMarksLeftOut();
    void closeInsertion(ParaCtx *pc);
    void closeFormatChange(ParaCtx *pc);
    QByteArray earlierLookXml(const QString &styleName, const ParaCtx *pc);
    QByteArray deletionXml(const Odf &o, const QString &id, ParaCtx *pc);
    QByteArray bodyBlocksXml(const QVector<Block> &blocks, bool lastMustBeParagraph) const;
    QByteArray blockXml(const Block &b) const;
    void endSection(QVector<Block> *out, const SectionState &next);
    int nextDocPrId() { return ++m_docPrId; }
    void left(const QString &what);
    // Counts one element read; false (and the end of the text left out, said once) when the document is past kMaxElements.
    bool budget();
    int m_lastSpan = 1, m_lastRowSpan = 1;

    // The parts
    QByteArray m_docx;
    QByteArray m_contentXml, m_stylesXml, m_metaXml;
    wml::XmlTree m_content, m_styles;
    bool m_metaTooLarge = false;   // the properties are past the bound: they are left out
    bool m_flat = false, m_sameTree = false;
    std::unique_ptr<Odf> m_oc, m_os;
    Package m_pkg;
    QStringList *m_notes = nullptr;
    QSet<QString> m_leftKeys;
    qint64 m_elements = 0;
    bool m_cutShort = false;

    QHash<QString, QString> m_fonts;
    QMap<QString, QPair<QString, QString>> m_fontKinds;   // font name -> its generic family and pitch, for the .docx font table
    QHash<QString, StyleDef> m_styleDefs;
    QHash<QString, Props> m_defaults;                 // by family
    QHash<QString, QString> m_idOfStyle;              // family\nname -> the style's id in the .docx
    QSet<QString> m_idsTaken;
    QHash<QString, ListStyleDef> m_listStyles;
    ListStyleDef m_outline;
    bool m_hasOutline = false;
    QHash<QString, PageLayoutDef> m_layouts;
    QVector<MasterPageDef> m_masters;
    QString m_defaultTabs;
    // the numbering made
    struct NumUse {
        QString listStyle;
        int abstractId = 0;
        bool restart = false;     // the count begins again at every level
        int level = -1, start = 1;   // or at one level, at a number
    };
    QVector<NumUse> m_nums;
    QHash<QString, int> m_firstNumOf;                 // list style -> the number of its first use
    QHash<QString, int> m_lastNumOf;
    QVector<QString> m_abstractOrder;                 // list styles that have an abstractNum, by id
    QHash<QString, int> m_abstractOf;
    QVector<QString> m_namedLists;                    // the named list styles (at most kMostListStyles), in the order of the file
    QHash<QString, QString> m_listStyleIds;           // a named list style -> the id of its numbering style, once the styles are written
    // package builder state
    PackageWriter m_out;
    QHash<QString, QString> m_fillImageRel;                 // a fill image's name -> its relationship Id, or empty when it can't be taken in
    bool m_fillImagesPast = false;                          // the notice of fill images past the most was given
    QHash<QString, QPair<const Odf *, int>> m_fillImages;   // the named fill images of the styles: the document and the node of each
    QHash<QString, QString> m_imageRel;               // the picture's path in the package -> its relationship Id
    QHash<QString, QString> m_linkRel;                // address -> relationship Id
    qint64 m_chartBytes = 0, m_chartPoints = 0;       // what the charts made so far come to (a budget for the whole document)
    int m_linkedImages = 0, m_shapesRead = 0;       // the addresses pictures link to (at most kMostLinkedImages), and the drawn shapes read (at most kMaxMadeParts)
    int m_chartCount = 0;                             // the chart parts made (at most kMostCharts)
    qint64 m_formulaBytes = 0;                        // the formula objects read so far: their documents' bytes (a budget for the whole file) and their number
    int m_formulaCount = 0;
    QHash<QString, bool> m_formulaPart;               // the objects found to be formulas or not
    QHash<QString, QByteArray> m_formulaOfPart;       // the markup of each formula object read (empty for one that is refused), so that frames that name it again do not read it again
    std::unique_ptr<ole::OdfObjectReader> m_objects;  // the embedded objects of other kinds (their sub-documents and binary parts), read once each
    ole::ObjectBudget m_objectBudget;                 // what they come to, against the object core's caps
    QHash<QString, QString> m_objectRel;              // an object's part in the package -> the relationship Id of the part made for it
    int m_objectCount = 0;                            // the parts made for objects
    bool m_objectsPastLimit = false;
    int m_imageCount = 0, m_docPrId = 0, m_bookmarkId = 0, m_footnoteCount = 0, m_endnoteCount = 0, m_commentCount = 0;
    QByteArray m_footnotesBody, m_endnotesBody, m_commentsBody;
    bool m_commentThreads = false;                  // some comment of the file is a reply or is resolved (the comments then carry the ids the extended comments name)
    std::vector<jp::office::odfthread::Link> m_commentLinks;   // the place of each comment (by its number) in a conversation
    QHash<QString, QString> m_headerParts;            // "tree:node" -> relationship Id
    int m_headerCount = 0;
    bool m_evenOdd = false;
    // The background color of the page the text starts on (six hex digits), empty for none; and whether a page's has been read, and whether a later page has another.
    QString m_pageColor;
    bool m_pageColorRead = false, m_pageColorsDiffer = false;
    void readPageColor(const QString &layoutName);
    struct LineNumbers {
        bool on = false, restartPage = false;
        int countBy = 1;
        qint64 distance = 0;
    } m_lineNumbers;           // the document's line numbering
    bool m_mirrorMargins = false, m_gutterAtTop = false;   // a page layout says its margins are mirrored, or its gutter is at the top (the settings say so)
    QHash<QString, int> m_bookmarkIds;
    QSet<QString> m_commentNames;
    // the section being made
    SectionState m_sect;
    bool m_pendingPageBreak = false;
    // The frames that hold one table set at a place, read as that table (by the tree and the node), the number of frames tried (at most kMostFloatingTables), and the table's place as the
    // .docx file has it (w:tblpPr and w:tblOverlap) while the table inside one is read.
    QSet<QPair<const Odf *, int>> m_tableFrames;   // (a header's or footer's text is another tree, with node numbers of its own)
    int m_floatingTables = 0;
    bool m_floatingTablesSaid = false;
    QByteArray m_tablePlaceXml;
    qint64 m_tableFrameWidth = 0;   // the width of the frame of the table being read, in twips (0: none)
    void floatingTablesOf(const Odf &o, int paragraph, QVector<Block> *out, int depth);
    QByteArray placeOfTableFrame(const Odf &o, int frame, int *table);
    bool m_trailingBreakMade = false;   // the paragraph just read ended with the page break its file says the next one carries
    QString m_firstMaster;
    const Odf *m_styleO = nullptr;
    QString m_owner;                                  // the part whose relationships a picture or link made now belongs to
    double m_pageTextWidth = 9360;
    QSet<QString> m_bookmarkOpen, m_bookmarkDone, m_annotationEnds, m_galleryOpen;
    QHash<QString, int> m_commentOpen;
    struct Change {
        bool insertion = false, deletion = false, format = false;
        QString styleName;      // a format change's earlier look: the automatic text style the extension attribute names (loext:style-name)
        QString author, date;
        int node = -1;          // the changed region
    };
    QHash<QString, Change> m_changes;
    int m_formatChangeMarks = 0, m_blockChangeMarks = 0;   // the tracked marks that are not kept, each counted to kMostSkippedChangeMarks
    // The formatting changes: regions listed, region Ids that a start was met for, starts that were kept open, regions kept, starts left out at once, and the bytes of the records made.
    int m_formatChangesKept = 0, m_formatOpened = 0, m_formatStartLeftOut = 0;
    QSet<QString> m_formatStarted;
    qint64 m_formatRecordBytes = 0;
    QString m_openInsertion;                          // the id of an insertion that goes on past the end of a paragraph
    int m_revisionId = 0;
    qint64 m_spaces = 0, m_repeatedBytes = 0;
    QHash<QString, int> m_listById;                   // a list's xml:id -> its number
    bool m_inNote = false, m_sectionsOn = false, m_sectionStarted = false;
    QByteArray m_body, m_finalSect;
    QStringList m_styleOrder;
};

} // namespace jp::office::odt
