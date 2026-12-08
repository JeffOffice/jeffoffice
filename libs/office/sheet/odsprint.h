#pragma once
// What an OpenDocument spreadsheet says about printing and about the saved filter and sort of a range: the page layouts and master pages of styles.xml (paper, margins, scale, and the
// headers and footers), the sheets' print ranges, and the database ranges (`table:database-range`: the filter buttons, the conditions of a filter, and a sort). The reader's first pass
// collects them (OdsPageReader); they are turned into the model's own page setup (PageSetup) and filter (AutoFilter), the ones the .xlsx reader fills. What the model cannot hold is
// reported by flags, for the notice of what was left out. Everything is bounded: the number of styles, ranges, and conditions, and the length of every text.

#include "sheet/cellref.h"
#include "sheet/pagesetup.h"
#include "sheet/sheetmodel.h"

#include <QHash>
#include <QString>
#include <QVector>
#include <QXmlStreamAttributes>

#include <vector>

namespace jp::office::sheet {

// The most page layouts, and the most master pages, a document is read with (a real file has one for each distinct page setup of its sheets: a handful).
constexpr int kMaxOdsPageStyles = 1000;
// The most database ranges a document is read with (the most the common program writes is one for each sheet and each named range), and the most nodes of one range's filter.
constexpr int kMaxOdsDbRanges = 4000;
constexpr int kMaxOdsFilterNodes = 1024;
// The most characters of a length, a value, or a name the page styles and database ranges keep.
constexpr int kMaxOdsPageText = 256;
// The most rows and columns repeated on every page that a copy writes (real files repeat one to three).
constexpr quint32 kMaxOdsTitleRows = 256;

// A page layout (style:page-layout): the attributes of its properties, as the file wrote them.
struct OdsPageLayout {
    QString width, height, orientation, marginTop, marginBottom, marginLeft, marginRight, scaleTo, scaleX, scaleY, scalePages, centering, print, order, firstNumber;
    QString headerHeight, headerGap, footerHeight, footerGap;   // the header's own height and the space between it and the cells (the same for the footer)
};

// A master page (style:master-page): its layout, and the six texts of headers and footers as the .xlsx form writes them ("&Lleft&Cmiddle&Rright"). The places: the header and footer
// of every page (0, 1), of the even pages (2, 3), and of the first page (4, 5). `shown` is whether the file has the element and does not hide it.
struct OdsMasterPage {
    QString layout;
    QString text[6];
    bool shown[6] = {false, false, false, false, false, false};
    bool formatted = false;   // a header or footer of it had fonts, sizes, colors, a picture, or a field the model has no word for
};

// A condition of a filter (table:filter-condition), and where it is in the filter's and/or tree.
struct OdsDbNode {
    enum Kind : quint8 { And, Or, Condition } kind = Condition;
    int parent = -1;   // the place of the node it is in (-1: it is the filter's own)
    qint64 field = 0;
    QString op, value, dataType;
    bool caseSensitive = false;
};

struct OdsDbSortKey {
    qint64 field = 0;
    bool descending = false;
    bool userList = false;   // a data type that is not a number or a text (a custom order)
};

struct OdsDbRange {
    QString name, target;   // target: the range's address as the file wrote it
    bool buttons = false;    // display-filter-buttons
    bool header = true;      // contains-header
    bool byRows = false;     // orientation "row": the range is sorted and filtered by columns, which this program has no word for
    bool hasFilter = false, hasSort = false;
    bool filterElsewhere = false;   // the result of the filter is copied to another place
    bool sortElsewhere = false;
    bool caseSensitiveSort = false;
    bool nodesOver = false;
    std::vector<OdsDbNode> nodes;
    QVector<OdsDbSortKey> sorts;
};

// What the first pass finds of the page styles and database ranges.
struct OdsPageDefs {
    QHash<QString, OdsPageLayout> layouts;
    QHash<QString, OdsMasterPage> masters;
    QHash<QString, QString> masterOfTableStyle;   // a table style's name -> the master page it names
    std::vector<OdsDbRange> dbRanges;
    qint64 pageStylesOver = 0, dbRangesOver = 0;   // past the limits: left out
    bool formattedHeaders = false;                   // a master page a sheet uses had more in its headers or footers than the model keeps
};

// Reads the elements that matter, as the parser of the document meets them. Not a parser by itself: the document's parser gives it each start, end, and run of text.
class OdsPageReader {
public:
    explicit OdsPageReader(OdsPageDefs *defs) : m_defs(*defs) {}
    void start(QStringView ns, QStringView name, const QXmlStreamAttributes &a);
    void end(QStringView ns, QStringView name);
    void text(QStringView text);

private:
    void startHeader(QStringView name, const QXmlStreamAttributes &a);
    void startDb(QStringView name, const QXmlStreamAttributes &a);
    void endDb(QStringView name);
    void closeParagraph();

    OdsPageDefs &m_defs;
    // the page layout being read
    QString m_layoutName;
    OdsPageLayout m_layout;
    bool m_inLayout = false;
    int m_headerStyle = 0;   // 1 inside header-style, 2 inside footer-style
    // the master page being read
    QString m_masterName;
    OdsMasterPage m_master;
    bool m_inMaster = false;
    int m_place = -1;           // the place of the header or footer being read (see OdsMasterPage), or -1
    int m_region = 1;           // 0 left, 1 center, 2 right
    QString m_regions[3];       // the text of each region so far
    int m_lines[3] = {0, 0, 0};
    bool m_inParagraph = false;
    int m_fieldDepth = 0;       // inside an element that stands for text worked out for each page: its own words are not the header's
    int m_elementDepth = 0;
    // the database range being read
    OdsDbRange m_db;
    bool m_inDb = false, m_keepDb = false;
    int m_filterDepth = 0;
    std::vector<int> m_nodeStack;
};

// ---- the model's page setup

// The page setup of a sheet from its master page (the layout it names). The print area and titles are not here.
PageSetup odsPageSetupOf(const OdsPageLayout &layout, const OdsMasterPage &master);

// Whether the layout says how many pages in all to fit the sheet to (more than one: the model holds a pair, wide and tall, and a total has no equal in it).
bool odsScaleIsTotal(const OdsPageLayout &layout);

// The sheet and the cells of an address as the file writes it ("Sheet1.A1:Sheet1.B2", "$Sheet1.$A$1:.$B$2", "'My Sheet'.A1"); false for one that is not a block of cells on one sheet.
bool odsParseRange(const QString &address, QString *sheet, CellRange *range);
// The blocks of a print-ranges attribute that are on the sheet `sheet` (as the document names it), at most kMaxPrintAreas; `left` counts those that were not kept (another sheet's, whole rows or
// columns, past the limit).
QVector<CellRange> odsPrintRanges(const QString &attribute, const QString &sheet, qint64 *left);

// ---- the model's filter

struct OdsFilterRead {
    AutoFilter filter;
    bool columnsUnheld = false;   // a condition the model has no word for was left out
    bool sortUnheld = false;      // the sort, or a part of it, was left out
};
// The filter and sort of a database range whose cells are `range`; false when the range is not one this program keeps as a filter (no filter buttons, or its first row is not the buttons').
bool odsFilterOf(const OdsDbRange &db, const CellRange &range, OdsFilterRead *out);

// The database range element of the model's filter on a sheet whose name, as a reference writes it, is `quotedSheet`; `unheld` is set when the filter has a kind of condition or a sort this
// form cannot say (a color, an icon, a kind of date, a sort by color), which is left out.
QString odsDatabaseRangeXml(const AutoFilter &filter, const QString &quotedSheet, const QString &name, bool *unheld);

// ---- links to files

// A relative address in an .ods is relative to the package (the file itself), so "../data/report.pdf" is the file "data/report.pdf" beside the .ods; the model (and the .xlsx form) hold the
// address relative to the folder of the workbook ("data/report.pdf"). These two turn one into the other: an address with a scheme, a drive, a leading slash, or a "#" is left as it is.
QString odsLinkToModel(const QString &href);
QString odsLinkFromModel(const QString &target);

} // namespace jp::office::sheet
