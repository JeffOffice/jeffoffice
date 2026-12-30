#pragma once
// WordprocessingML (ECMA-376 part 1, chapter 17): the word processor's document, as the package of a .docx holds it. The reader turns
// the package into the Document below; the writer turns a Document back into a package.
//
// The Document holds what a word processor edits (paragraphs, their runs of text, styles, lists, and sections) as plain data,
// and keeps everything else as it was read, to be written back unchanged:
//  - a part it doesn't edit (headers, footers, footnotes, comments, pictures, the theme, settings, custom XML...) is kept whole,
//    with its relationships and their Ids, as bytes;
//  - an element inside a part it edits that it doesn't understand (a table, a picture, a field's code, a bookmark, a hyperlink's
//    tags, a property of a paragraph or run it has no field for) is kept as the slice of XML it was, and written back in the place
//    the schema gives it.
// Properties hold only what the paragraph, run, or style states (std::optional is "not stated"); the style that applies and the
// document's defaults give the rest (StyleSheet::paragraph, StyleSheet::run).

#include "core/blipeffect.h"
#include "office/embeddedfonts.h"
#include "office/relationship.h"
#include "ole/embedobj.h"
#include "office/theme.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QHash>
#include <QMap>
#include <QPolygonF>
#include <QSet>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <algorithm>
#include <memory>
#include <atomic>
#include <functional>
#include <optional>
#include <vector>

namespace jp::office::wml {

// An element kept as written, with the place the schema gives it among its siblings (written in this order).
struct RawChild {
    int rank = 0;
    QByteArray xml;
    bool operator==(const RawChild &o) const { return rank == o.rank && xml == o.xml; }
};

// The typefaces of a run, a script each; a theme name (minorHAnsi) in place of a face when the file gave one.
struct Fonts {
    QString ascii, hAnsi, eastAsia, cs;
    QString asciiTheme, hAnsiTheme, eastAsiaTheme, csTheme;
    QString hint;                     // which script's font the characters that could be either take ("eastAsia", "cs", or "default")
    // The fonts of the scripts the text engine's formats have no place for (everything but the Latin ones, and the hint).
    bool hasOtherScripts() const { return !eastAsia.isEmpty() || !cs.isEmpty() || !eastAsiaTheme.isEmpty() || !csTheme.isEmpty() || !hint.isEmpty(); }
    bool sameOtherScripts(const Fonts &o) const { return eastAsia == o.eastAsia && cs == o.cs && eastAsiaTheme == o.eastAsiaTheme && csTheme == o.csTheme && hint == o.hint; }
    bool operator==(const Fonts &o) const;
    bool operator!=(const Fonts &o) const { return !(*this == o); }
    bool isEmpty() const;
    void overlay(const Fonts &top);   // each script `top` states replaces this one's
};

struct Color {
    QString val;                      // "RRGGBB" or "auto"
    QString theme, tint, shade;       // themeColor, themeTint, themeShade as written
    bool operator==(const Color &o) const { return val == o.val && theme == o.theme && tint == o.tint && shade == o.shade; }
    bool operator!=(const Color &o) const { return !(*this == o); }
};

struct Underline {
    QString val;                      // single, double, thick, dotted, dash, wave... or none
    QString color;                    // "RRGGBB", "auto", or empty
    QByteArray attrs;                 // the other attributes of w:u (themeColor, themeTint, themeShade...), as written
    bool operator==(const Underline &o) const { return val == o.val && color == o.color && attrs == o.attrs; }
    bool operator!=(const Underline &o) const { return !(*this == o); }
};

struct RunProps {
    QString style;                    // rStyle
    std::optional<Fonts> fonts;
    std::optional<bool> bold, italic, caps, smallCaps, strike, dstrike, vanish, noProof;
    std::optional<Color> color;
    std::optional<int> spacing;       // twentieths of a point added after each letter
    std::optional<int> scale;         // percent width of the letters (w:w), 1 to 600 (100 when not stated)
    std::optional<int> position;      // half-points raised (lowered when negative)
    std::optional<int> kern;          // half-points: the letters are kerned from this size up (0: not kerned)
    std::optional<int> size;          // half-points
    QString highlight;                // yellow, green...; "none"; empty when not stated
    std::optional<Underline> underline;
    QString vertAlign;                // baseline, superscript, subscript; empty when not stated
    QVector<RawChild> extra;          // the rest of rPr (kept as written)

    // Every field `top` states takes the place of this one's; style and extra are left alone.
    void overlay(const RunProps &top);
    // The same properties with every one that isn't stated given the value it has when nothing says (not bold, automatic color...), to
    // compare what two sets of properties come to.
    RunProps normalized() const;
    // The fields where this differs from `base` in effect, the rest left unstated; style and extra are kept.
    RunProps differences(const RunProps &base) const;
    bool operator==(const RunProps &o) const;
};

struct TabStop {
    int pos = 0;                      // twentieths of a point from the margin
    QString val;                      // left, center, right, decimal, bar, clear
    QString leader;                   // none, dot, hyphen, underscore...
    bool operator==(const TabStop &o) const { return pos == o.pos && val == o.val && leader == o.leader; }
    bool operator!=(const TabStop &o) const { return !(*this == o); }
};

struct SectionProps;

// The namespace of the elements that JeffWrite puts among a table's properties of its own (jwr:decorative: the table adds nothing a screen reader should read; the formats have no mark for it).
inline constexpr char kTableDecorativeNamespace[] = "http://jeffoffice.com/ns/write/2026";

// One side of a paragraph's borders (w:pBdr), as the paragraph or its style states it.
struct Border {
    QString val;                      // single, double, dashed, dotted, thick, nil or none (no border)...
    int size = 0;                     // eighths of a point
    int space = 0;                    // points between the border and the text
    QString color;                    // "RRGGBB", or auto
    bool operator==(const Border &o) const { return val == o.val && size == o.size && space == o.space && color == o.color; }
    bool visible() const { return !val.isEmpty() && val != QLatin1String("nil") && val != QLatin1String("none") && size > 0; }
};
struct ParaBorders {
    std::optional<Border> top, left, bottom, right, between;
    bool operator==(const ParaBorders &o) const { return top == o.top && left == o.left && bottom == o.bottom && right == o.right && between == o.between; }
};

// A paragraph's shading (w:shd).
struct Shading {
    QString val;                      // clear, solid, pct10...
    QString color, fill;              // "RRGGBB" or auto
    bool operator==(const Shading &o) const { return val == o.val && color == o.color && fill == o.fill; }
};

struct ParaProps {
    QString style;                    // pStyle
    std::optional<bool> keepNext, keepLines, pageBreakBefore, widowControl, contextualSpacing, suppressAutoHyphens;
    std::optional<int> numId, ilvl;   // numPr
    std::optional<QVector<TabStop>> tabs;
    std::optional<int> before, after; // twentieths of a point
    // The space before or after is "automatic" (w:beforeAutospacing, w:afterAutospacing): the word processor's own for a paragraph that came from a web
    // page, which is not what `before` and `after` say. Stated with them: a paragraph that gives its space overrides its style's automatic one.
    std::optional<bool> beforeAuto, afterAuto;
    std::optional<int> line;          // 240ths of a line, or twentieths of a point (see lineRule)
    QString lineRule;                 // auto, exact, atLeast
    std::optional<int> indLeft, indRight;   // twentieths of a point
    std::optional<int> indFirst;      // the first line's, from indLeft; negative for a hanging indent
    QString jc;                       // left, center, right, both, distribute... as written
    std::optional<int> outlineLvl;    // 0 to 8, 9 for body text
    QByteArray spacingAttrs, indAttrs;   // attributes of w:spacing and w:ind that aren't fields here, as written
    QByteArray numExtra;              // the rest of numPr (a tracked numbering: w:ins, w:numberingChange), as written
    // The borders and shading the paragraph states, read from w:pBdr and w:shd (which are kept as written in `extra` too, and are what is written): a
    // side a style states and the paragraph doesn't is the style's.
    std::optional<ParaBorders> borders;
    std::optional<Shading> shading;
    // Whether punctuation may extend past the margin (w:overflowPunct): read for the layout, and kept as written in `extra` too, which is what is written.
    std::optional<bool> overflowPunct;
    std::optional<RunProps> markRun;  // the paragraph mark's own run properties
    std::shared_ptr<SectionProps> section;   // sectPr: this paragraph ends a section
    QVector<RawChild> extra;

    void overlay(const ParaProps &top);
    ParaProps normalized() const;
    ParaProps differences(const ParaProps &base) const;
};

struct ColumnDef {
    int width = 0, space = 0;
};

struct SectionProps {
    QString type;                     // nextPage (when empty), continuous, evenPage, oddPage, nextColumn
    int pageW = 12240, pageH = 15840; // twentieths of a point (Letter)
    QString orient;                   // portrait or landscape
    int top = 1440, right = 1440, bottom = 1440, left = 1440, header = 720, footer = 720, gutter = 0;
    int cols = 1, colSpace = 720;
    bool colSep = false, colEqual = true;
    QVector<ColumnDef> colDefs;
    std::optional<int> pageStart;     // pgNumType start (empty: not stated; 0 is a number a section can start at)
    QString pageFormat;               // pgNumType fmt (decimal when empty)
    bool titlePg = false;
    // Not a property of a section in a file: the document's use of different headers on odd and even pages (w:evenAndOddHeaders of the settings), carried by the record of the
    // last section in a program that edits it, so that a change to it goes with the text's steps. Never written to a section.
    bool oddEvenHeaders = false;
    // The same for the document's facing pages with mirrored margins (w:mirrorMargins) and its automatic hyphenation (w:autoHyphenation).
    bool mirrorMargins = false, autoHyphenation = false;
    bool doNotHyphenateCaps = false;   // w:doNotHyphenateCaps: words in capitals are left whole
    QByteArray footnoteSettings;       // the same for the footnotes' settings the person changed (a program's own record of them; empty: as the file has them)
    QByteArray endnoteSettings;        // and for the endnotes'
    int hyphenationZone = 360, consecutiveHyphenLimit = 0;   // w:hyphenationZone (twentieths of a point) and w:consecutiveHyphenLimit (0: none), the settings' own
    QString pageColor;                // and the page color (w:background): "RRGGBB", empty for none
    int defaultTabStop = 0;           // and the distance of the default tab stops (w:defaultTabStop, twentieths of a point; 0: not recorded, as in a record made before it)
    int gridSpacing = 0;              // and the drawing grid's unit (w:drawingGridHorizontalSpacing, twentieths of a point; 0: the document has none, and the person's own is used)
    bool hasPgSz = false, hasPgMar = false, hasCols = false;   // stated in the file
    QByteArray attrs;                 // the attributes of w:sectPr (revision marks), as written
    // The attributes of w:pgSz (code...), w:pgMar, w:pgNumType (chapStyle, chapSep...), and w:cols that have no field here, as written.
    QByteArray pgSzAttrs, pgMarAttrs, pgNumAttrs, colsAttrs;
    QVector<RawChild> extra;          // header and footer references, borders, line numbers, grid... as written
};

// What a paragraph holds, in order.
struct Inline {
    // Text is a run of text (a tab is U+0009, a line break U+2028, a column break U+000E, and a page break U+000C: <w:br w:type="page"/> reads as that character and
    // is written from it); a RunAtom is a child of a run that is kept as written (a picture, a field's code or mark, a footnote
    // reference...); a ParaAtom is an element between runs that is kept as written (a bookmark, the start or end tag of a hyperlink).
    enum Kind : quint8 { Text, RunAtom, ParaAtom };
    // A tag or a field mark that has a partner (the end of what the Open one began) is written only with it.
    enum Role : quint8 { Single, Open, Close };
    Kind kind = Text;
    Role role = Single;
    RunProps props;                   // the run's (Text and RunAtom)
    QString text;                     // Text: a tab is '\t', a line break U+2028, a no-break hyphen U+2011, a soft hyphen U+00AD
    QByteArray raw;                   // atoms: the XML (a RunAtom's is the child of the run, a ParaAtom's is the element, or the tag)
    QString display;                  // atoms: the text shown in the atom's place, none for most
    QByteArray look;                  // a field group (kFieldGroupTag): the properties (as XML) that its `props` came to as the group was made; while they are still those, its runs are
                                      // written with the properties they have of their own, else every run is written with the group's
    QString tag, key;                 // atoms: the element's local name, and what pairs it with its partner (a bookmark's id, a field mark's type); an equation's or a styled letter's style (i, b, ib, d)
};

struct Paragraph {
    ParaProps props;
    QByteArray attrs;                 // the attributes of w:p (revision marks, paragraph ids), as written
    QVector<Inline> content;
};

// A width a table says of itself, of a column, or of a cell: dxa is twentieths of a point, pct fiftieths of a percent, auto and nil have none.
struct TableWidth {
    QString type;                     // dxa, pct, auto, nil; empty when not stated
    int w = 0;
    bool stated() const { return !type.isEmpty(); }
    bool isDxa() const { return type == QLatin1String("dxa") || type.isEmpty(); }
    bool operator==(const TableWidth &o) const { return type == o.type && w == o.w; }
};

// A border of a table or a cell as w:top, w:left... state it.
struct TableBorder {
    QString val;                      // single, double, dotted, dashed, thick, nil, none... (empty when not stated)
    int size = 0;                     // eighths of a point
    int space = 0;                    // points
    QString color;                    // "RRGGBB", "auto", or empty
    bool stated() const { return !val.isEmpty(); }
    bool operator==(const TableBorder &o) const { return val == o.val && size == o.size && space == o.space && color == o.color; }
};

// What a w:tbl, w:tr, or w:tc says, read for the program that lays tables out (the element is written from the raw bytes of its block, which
// are what the file had, so what is not read here is kept).
struct TableMark {
    enum Kind : quint8 { Table, Row, Cell };
    Kind kind = Table;
    // ---- a table (tblPr and tblGrid)
    QVector<int> grid;                // the columns' widths, twentieths of a point
    qsizetype gridBegin = -1, gridEnd = -1;   // where w:tblGrid is in the raw bytes of the block
    QString style;                    // tblStyle
    TableWidth width, indent, spacing;        // tblW, tblInd, tblCellSpacing
    QString jc;                       // left, center, right, start, end
    QString layout;                   // fixed or autofit (empty when not stated)
    std::optional<TableWidth> marTop, marLeft, marBottom, marRight;   // tblCellMar
    TableBorder top, left, bottom, right, insideH, insideV;           // tblBorders (also tcBorders for a cell)
    QString shdFill;                  // shd: "RRGGBB", "auto", or empty (also a cell's)
    QString shdVal, shdColor;         // its pattern (clear, solid, pct25...) and the color of the pattern
    int look = 0x04A0;                // tblLook as the bit field (0x20 first row, 0x40 last row, 0x80 first column, 0x100 last column, 0x200 no row bands, 0x400 no column bands)
    int rowBand = 1, colBand = 1;     // tblStyleRowBandSize and tblStyleColBandSize
    bool floating = false;            // tblpPr
    bool overlapNever = false;        // tblOverlap never (of the table's own properties: not a nested table's, not the record of a change)
    bool bidi = false;
    // ---- a row (trPr)
    int gridBefore = 0, gridAfter = 0;
    TableWidth widthBefore, widthAfter;
    int height = 0;                   // trHeight, twentieths of a point (0: not stated)
    QString heightRule;               // atLeast (when empty), exact, auto
    bool cantSplit = false, header = false;
    bool hidden = false;              // hidden: the row is not shown
    // ---- a cell (tcPr)
    TableWidth cellWidth;             // tcW
    int span = 1;                     // gridSpan
    QString vMerge;                   // "", restart, or continue
    TableBorder diagDown, diagUp;     // tl2br, tr2bl
    std::optional<TableWidth> cMarTop, cMarLeft, cMarBottom, cMarRight;   // tcMar
    QString vAlign;                   // top, center, bottom, both
    bool noWrap = false;
    bool fitText = false;             // tcFitText: the text of each line is spaced to fill the cell's width, and does not wrap
    QString textDirection;
    // ---- a table, for writing it as it was
    // The whole element as it was read, and a fingerprint of the blocks it was read into as the writer would write them: when the table's blocks come to
    // the same fingerprint as they are written (nothing in the table changed), the table is written as these bytes, not from its blocks.
    QByteArray original, fingerprint;
};

// An element of the body: a paragraph, or an element that is kept as written (a table's parts that are not read, the start or end of a
// content control). A table is a run of blocks: an Open block (tag "tbl", with the table's start tag, properties, and grid as raw bytes), the
// rows in it (an Open block with tag "tr", a block of tag "tc" for each cell with the cell's content after it, and a Close block of each),
// and a Close block. Anything else in a table that is not understood (a bookmark between rows) is a raw block between them.
struct Block {
    bool isRaw = false;
    Paragraph para;
    QByteArray raw;
    QString display;                  // a raw block: the text shown in its place
    Inline::Role role = Inline::Single;
    QString tag, key;
    std::shared_ptr<const TableMark> table;   // the Open block of a table, a row, or a cell: what it says
};

// What a table style says (or one of its parts: the first row, banded rows...) of the table, its cells, and the paragraphs in them.
struct TableStylePart {
    TableMark tbl, cell;              // its tblPr and tcPr, as a table and a cell say theirs
    std::optional<ParaProps> pPr;
    std::optional<RunProps> rPr;
};

// A table style, with the styles it is based on: the whole table's part, and the parts of rows, columns, bands, and corners ("firstRow", "lastRow",
// "firstCol", "lastCol", "band1Vert", "band2Vert", "band1Horz", "band2Horz", "neCell", "nwCell", "seCell", "swCell"), each over the styles it is based on.
struct TableStyleDef {
    TableStylePart base;
    QMap<QString, TableStylePart> parts;
    std::optional<int> rowBand, colBand;   // how many rows or columns a band is
};

// The paragraph and run properties the style of a table gives the paragraphs in a cell (with the parts of it that apply to the cell): they come over the
// document's defaults and under the paragraph's own style.
struct TableLayer {
    ParaProps p;
    RunProps r;
    QString key;                      // what tells it from another (for the caches)
};

struct Style {
    QString id, name, type;           // type: paragraph, character, table, numbering
    QString basedOn, next, link;
    bool isDefault = false, customStyle = false, qFormat = false, semiHidden = false, unhideWhenUsed = false;
    bool autoRedefine = false, hidden = false;   // (w:autoRedefine: the style follows the formatting a person gives its paragraphs)
    std::optional<int> uiPriority;
    QByteArray aliases;               // the w:aliases element, as written (it follows the name)
    QByteArray late;                  // w:locked, w:personal..., w:rsid, and any child before rPr that is not known here, as written (they follow qFormat)
    QByteArray attrs;                 // the attributes of w:style besides type, default, customStyle, and styleId (w:rsid..., w14:...), as written, each with a space before it
    ParaProps pPr;
    RunProps rPr;
    QByteArray tail;                  // what follows rPr (tblPr, trPr, tcPr, tblStylePr), as written
    QByteArray raw;                   // the element as written, while it is unchanged
};

class StyleSheet {
public:
    QByteArray rootStart;             // the start tag of w:styles as written (empty: write the usual one)
    QByteArray docDefaults, latentStyles;   // the elements as written
    RunProps defaultRun;
    ParaProps defaultPara;
    QVector<Style> styles;
    QByteArray original;              // the part as read; written back as it was unless something changed
    bool modified = false;

    const Style *find(const QString &id) const;
    // The id of the style that is the default of its type (Normal for paragraphs), or empty.
    QString defaultId(const QString &type) const;
    // Adds a style (replacing one of the id); false for an empty id.
    bool add(const Style &style);
    // Takes a style out (the styles based on it keep their word for it); false if there is none by that id.
    bool remove(const QString &id);
    // What a paragraph of style `id` has: the document's defaults, then the styles it is based on, then the style. A style no file
    // defines gives the defaults. In a table's cell, the table style's properties for it go after the defaults.
    ParaProps paragraph(const QString &id, const TableLayer *table = nullptr) const;
    // The table style `id` makes of tables (the styles it is based on under it); an empty one for no such style.
    const TableStyleDef &tableStyle(const QString &id) const;
    // The same, for a style whose own numbering gives its paragraphs the indents of `level` (the properties of the list's level): the
    // level's come below those of the style that says it is numbered, so that style's own indents win over the list's. (When a
    // paragraph itself says it is numbered, the list's come over its style's: that is `paragraph(id)` and then `overlay(level)`.)
    ParaProps paragraphWithNumbering(const QString &id, const ParaProps &level, const TableLayer *table = nullptr) const;
    // What a run has when nothing is said directly: the defaults, the paragraph style's run properties, then the character style's.
    RunProps run(const QString &paragraphStyle, const QString &characterStyle, const TableLayer *table = nullptr) const;
    void changed() { m_paragraph.clear(); m_run.clear(); m_index.clear(); m_indexed = -1; m_tableStyles.clear(); }

private:
    void reindex() const;
    mutable QHash<QString, int> m_index;
    mutable qsizetype m_indexed = -1;
    mutable QHash<QString, ParaProps> m_paragraph;
    mutable QHash<QString, RunProps> m_run;
    mutable QHash<QString, TableStyleDef> m_tableStyles;
};

// A level of a list.
struct Level {
    int start = 1;
    QString numFmt = QStringLiteral("decimal");   // decimal, lowerLetter, upperRoman, bullet...
    QString text;                     // lvlText: "%1." or a bullet character
    QString jc = QStringLiteral("left");
    QString suff = QStringLiteral("tab");
    QString pStyle;                   // the paragraph style this level is linked to
    bool legal = false;
    bool legacy = false;              // w:legacy: a list the older programs made (its text begins at the indent)
    bool tentative = false;           // w:tentative: a level that was defined but not used yet (kept as written)
    QString tplc;                     // w:tplc: the template code of the level (kept as written)
    std::optional<int> picBullet;     // lvlPicBulletId: the picture bullet (a numPicBullet of the part) the level's bullet is
    std::optional<int> restart;       // lvlRestart
    ParaProps pPr;                    // indents (and tabs) of the paragraphs in it
    RunProps rPr;                     // the number's own formatting (a bullet's font)
    bool present = false;
};

struct AbstractNum {
    int id = 0;
    QString multiLevelType;
    QString styleLink;                // the numbering style this definition is (w:styleLink)
    QString numStyleLink;             // the numbering style it only names (w:numStyleLink): its levels are those of the definition that is the style
    Level levels[9];
    QByteArray head, tail;            // what comes before the levels (nsid, tmpl, name, styleLink) and after, as written
    QByteArray raw;                   // the element as written, while it is unchanged
};

struct Num {
    int id = 0;
    int abstractId = 0;
    QMap<int, int> startOverrides;    // level -> startOverride
    QByteArray raw;
    QMap<int, Level> levelOverrides;  // level -> the level this id writes out itself (the w:lvl of a w:lvlOverride)
};

// The most numbering styles (list styles: definitions with a w:styleLink, and text:list-style in an .odt's styles) that a file is read for; the rest are not styles here.
constexpr int kMostListStyles = 1000;
// The most definitions that name one another through numbering styles that are followed (a file can link them in a ring): a longer chain, or one that comes round to its start, is refused.
constexpr int kMostStyleLinks = 16;

struct Numbering {
    QByteArray rootStart, prefix;     // w:numbering's start tag, and the numPicBullet elements, as written
    QVector<AbstractNum> abstracts;
    QVector<Num> nums;
    QByteArray suffix;                // numIdMacAtCleanup
    QByteArray original;              // the part as read; written back as it was unless something changed
    bool modified = false;
    // The definition a numbering id has: its own, or, when that only names a numbering style (w:numStyleLink), the definition that is the style (w:styleLink).
    const AbstractNum *abstractOf(int numId) const;
    const Num *num(int numId) const;
    // A level of a numbering id as the id has it: the level it writes out itself (in its w:lvlOverride), else its definition's; null when there is none.
    const Level *levelOf(int numId, int level) const;
    // The definition a numbering id's items are counted with (the id of abstractOf), -1 for none. The ids of one definition count together, whichever of its definitions
    // (linked to one style) they name.
    int definitionOf(int numId) const;
    // Whether the id counts a level of its own, from the number it says (w:startOverride): the rest go on with the definition's count. Only that level restarts.
    bool restartsLevel(int numId, int level) const;
    // The first number of a level for an id.
    int startOf(int numId, int level) const;
    int nextNumId() const;
    int nextAbstractId() const;
    // Says that the definitions or ids were changed (one's styleLink, its levels, one taken away or put back), so that what was worked out from them is worked out again. The counts alone do not
    // tell: a definition dropped and another put back leaves them as they were. Called by whatever changes them (a copy that is changed makes its own).
    void changed() { m_generation = ++s_generations; }
    // The places of the definitions that are numbering styles (those with a w:styleLink; of one style, the first), at most kMostListStyles, in the order of the part. These are the list styles
    // of the file; the others do not count as styles, and a definition that names one of them has its own levels.
    const QVector<int> &styleCarriers() const;

private:
    void index() const;
    static inline quint64 s_generations = 0;
    quint64 m_generation = 0;
    mutable quint64 m_indexed = ~quint64(0);
    mutable QVector<int> m_carriers;
    mutable QHash<int, int> m_nums, m_abstracts;   // the first of each id, by place
    mutable QVector<int> m_effective;              // for each definition (by place), the place of the one its levels are
    mutable qsizetype m_numCount = -1, m_abstractCount = -1;
};

// A part kept whole.
struct KeptPart {
    QString name;                     // absolute ("/word/header1.xml")
    QString contentType;
    QByteArray data;
};

struct Document {
    // The main part.
    QByteArray rootStart;             // w:document's start tag as written (empty: write the usual one)
    QByteArray beforeBody, afterBody; // what stands beside w:body (w:background...), as written
    QVector<Block> body;
    SectionProps lastSection;         // the section the body ends with
    bool lastSectionStated = false;
    // The styles, lists, theme, and settings the document uses.
    StyleSheet styles;
    Numbering numbering;
    Theme theme;
    bool hasTheme = false;
    int defaultTabStop = 720;         // settings.xml's, twentieths of a point
    bool evenAndOddHeaders = false;
    bool compatStated = false;        // the settings say a compatibilityMode (a file that says nothing gets no tag and no Convert, whatever it is read as)
    int compatMode = 12;              // compatibilityMode of settings.xml (11 for the 2003 programs' files, 12 for 2007's, 15 for 2013's and after); 12 when it says nothing

    // The package.
    QString mainName = QStringLiteral("/word/document.xml");
    QString mainContentType;
    QString stylesName, numberingName, themeName, settingsName;   // the parts the document has of those kinds (empty: none)
    QVector<Relationship> mainRelationships;      // every relationship of the main part, Ids as read
    QVector<Relationship> packageRelationships;   // those of the package (the main part's, the properties')
    QMap<QString, QVector<Relationship>> partRelationships;   // of the kept parts, by part name
    QVector<KeptPart> parts;                      // every part but the main one, the styles, and the numbering, in package order
};

// What reading may leave out, one note a kind (for the reader's caller to tell the person); empty when nothing was.
struct ReadNotes {
    QStringList notes;
    // The file has macros (they are not read, and are left out when the document is written as the plain kind).
    bool hadMacros = false;
    // Something of the file is not in the document: the end of a body past the limits, text deeper than the nesting limit made plain, a part or a
    // link that could not be read. Written over the original, it would lose that.
    bool leftOut = false;
};

// The relationship Ids a section's headers and footers have, empty where it states none: index 0 is the ordinary (default) page's, 1 the first
// page's (used when the section has titlePg), and 2 the even pages' (used when the document has evenAndOddHeaders). A section that names
// none of a kind takes the section before's.
struct HeaderRefs {
    QString header[3], footer[3];
    bool any() const;
};
HeaderRefs headerRefsOf(const SectionProps &section);

// The paragraphs of a header, footer, or note part, and the elements kept as written (a table, a content control's ends), read as the body
// is. False, with nothing read, when the part isn't XML. The tables are stand-ins, or (`tables`) the blocks of their parts, as the body's are.
// (`rootStart`, if given, gets the part's start tag as written, with the namespaces its pieces kept as XML use.)
bool readBlocks(const QByteArray &xml, QVector<Block> *blocks, bool tables = false, QByteArray *rootStart = nullptr);
// A header, footer, or note part from its blocks, written as the body is (a tag whose partner is missing is left out). `rootStart` is the start tag the part was read with (empty:
// the usual one for `rootName`, "w:hdr" or "w:ftr"); the prefixes the pieces kept as XML use are declared on it.
QByteArray blocksPartXml(const QVector<Block> &blocks, const QByteArray &rootStart, const QByteArray &rootName);
// One block (a paragraph, or an element kept as written) as XML, the way a body is written.
QByteArray blockXml(const Block &block);
// The content [from, to) of a paragraph as XML, the way a paragraph is written.
QByteArray inlinesXml(const QVector<Inline> &content, qsizetype from, qsizetype to);
// A complex field that a program shows and edits as one piece is a ParaAtom of this tag: `raw` is the runs that make the field (begin mark, code, separator, result, end mark)
// with no properties of their own, and the atom's `props` are every run's.
inline const QLatin1String kFieldGroupTag("jwfield");
// Makes the section's reference of this kind (slot 0 the ordinary pages', 1 the first page's, 2 the even pages') name the relationship `relationshipId`; with an empty Id, takes the
// reference out (the section then has the section before's).
void setHeaderReference(SectionProps *section, bool footer, int slot, const QString &relationshipId);
// The settings part with the use of different headers on odd and even pages (w:evenAndOddHeaders) on or off, in the place the schema gives it. An empty part gives a minimal one.
QByteArray settingsWithEvenAndOddHeaders(const QByteArray &settings, bool on);
// The same for facing pages with mirrored margins (w:mirrorMargins) and automatic hyphenation (w:autoHyphenation).
QByteArray settingsWithMirrorMargins(const QByteArray &settings, bool on);
// Book fold printing (w:bookFoldPrinting), and the number of sheets to a booklet (w:bookFoldPrintingSheets; 0 takes the element away).
QByteArray settingsWithBookFoldPrinting(const QByteArray &settings, bool on);
QByteArray settingsWithBookFoldPrintingSheets(const QByteArray &settings, int sheets);
QByteArray settingsWithAutoHyphenation(const QByteArray &settings, bool on);
// The hyphenation zone (w:hyphenationZone, twentieths of a point; 360, the usual, takes the element away) and the limit of lines in a row that end in a hyphen (w:consecutiveHyphenLimit; 0 takes it away).
QByteArray settingsWithHyphenationZone(const QByteArray &settings, int twips);
QByteArray settingsWithConsecutiveHyphenLimit(const QByteArray &settings, int limit);
// The compatibility mode of the settings (the compatibilityMode setting of the w:compat group, 8 to 99), changed where it is or put in the group; the group is made when there is none.
QByteArray settingsWithCompatibilityMode(const QByteArray &settings, int mode);
// The distance of the default tab stops (w:defaultTabStop, twentieths of a point), in the place the schema gives it.
QByteArray settingsWithDefaultTabStop(const QByteArray &settings, int twips);
// The drawing grid's unit (w:drawingGridHorizontalSpacing and w:drawingGridVerticalSpacing, both set to `twips`, kept between kMinGridTwips and kMostGridTwips), each in the place the schema gives it.
QByteArray settingsWithDrawingGrid(const QByteArray &settings, int twips);
// Words in capitals left whole (w:doNotHyphenateCaps).
QByteArray settingsWithDoNotHyphenateCaps(const QByteArray &settings, bool on);
// The settings with the page color shown (w:displayBackgroundShape), which a page color needs to be seen by the programs that read the file.
QByteArray settingsWithDisplayBackgroundShape(const QByteArray &settings, bool on);
// Whether the settings turn Track Changes on (w:trackRevisions, not turned off by a value), and the settings with it on or off, in the place the schema gives it. An empty part gives a minimal one.
bool settingsTrackRevisions(const QByteArray &settings);
QByteArray settingsWithTrackRevisions(const QByteArray &settings, bool on);
// The ruler guides of a JeffWrite document: thin lines across every page, `h` for the horizontal ones (measured down from the page's top edge) and `v` for the vertical ones (from the left
// edge), in points. They are kept in the settings part as our own element (jwr:rulerGuides, in kTableDecorativeNamespace, which the root declares ignorable), and in an .odt as one item of ours.
struct RulerGuideSet {
    QVector<double> h, v;
    bool isEmpty() const { return h.isEmpty() && v.isEmpty(); }
    bool operator==(const RulerGuideSet &o) const { return h == o.h && v == o.v; }
    bool operator!=(const RulerGuideSet &o) const { return !(*this == o); }
};
// The most guides a file is read to have (real documents use a few; the window lets a person make 100), and the farthest a guide lies from the page's edge (the pages' own limit, 63,360 twips).
constexpr int kMostRulerGuides = 200;
constexpr double kFarthestRulerGuide = 3168;
// The guides the settings part has in our own namespace (the first jwr:rulerGuides element): in range, no two at one place, no more than kMostRulerGuides; nothing else is looked at.
RulerGuideSet settingsRulerGuides(const QByteArray &settings);
// The settings with the guides as they are: any element of ours of the kind taken out, and, when there are guides, one put at the end of the root with the namespace declared on the root and
// made ignorable. No guides and none there: the part exactly as it is. An empty part gives a minimal one (or stays empty when there are no guides).
QByteArray settingsWithRulerGuides(const QByteArray &settings, const RulerGuideSet &guides);
// The guides as the one line of text an .odt keeps them in ("h:36.5 v:72"), and back (the same limits as the settings').
QString rulerGuidesText(const RulerGuideSet &guides);
RulerGuideSet rulerGuidesFromText(const QString &text);
// The document's protection (w:documentProtection of the settings part): what it allows (`edit`: none, readOnly, comments, trackedChanges, or forms), whether it is being enforced, and the
// element as it is written (kept as it is when nothing changes, so a password hash from another program survives).
struct DocumentProtection {
    QString edit;
    bool enforced = false;
    bool formatting = false;   // w:formatting: formatting is limited to the styles that are not locked (enforced when `enforced`)
    QByteArray xml;
    bool hasPassword() const;
};
std::optional<DocumentProtection> settingsDocumentProtection(const QByteArray &settings);
// The protection with w:formatting turned on or off (the rest of the element as it is written); with none given, a protection that allows all editing and only limits formatting when `on`.
DocumentProtection protectionWithFormatting(const std::optional<DocumentProtection> &protection, bool on);
// Whether a style (its `late` elements) is locked (w:locked): not to be used while formatting is limited. And the elements with the lock set or taken off.
bool styleLateLocked(const QByteArray &late);
QByteArray styleLateWithLock(const QByteArray &late, bool locked);
// The settings with the protection `protection` (none: the element taken out), in the place the schema gives it. An empty part gives a minimal one.
QByteArray settingsWithDocumentProtection(const QByteArray &settings, const std::optional<DocumentProtection> &protection);
// A protection that allows `edit` and is enforced, with the password's hash as other word processors write it (the attributes cryptProviderType, cryptAlgorithmClass, cryptAlgorithmType,
// cryptAlgorithmSid 14 for SHA-512, cryptSpinCount 100,000, hash, and salt); no password, no hash. The element is written with the prefix "w:" (settingsWithDocumentProtection changes it to the
// document's own). `salt` is 16 random bytes when empty (a fixed one is for a known-answer test).
DocumentProtection makeDocumentProtection(const QString &edit, const QString &password, const QByteArray &salt = QByteArray());
// The hash of a password as the file format has it: the salt and the UTF-16 password hashed, then the hash and a four-byte counter hashed again for each of `spins` rounds (SHA-512 here). `cancel`, when
// given, is looked at between rounds: true stops it, and the result is empty.
QByteArray protectionHash(const QByteArray &salt, const QString &password, int spins, const std::atomic<bool> *cancel = nullptr);
// The most rounds a protection may ask for (a file that asks for more is not checked).
constexpr int kMostProtectionSpins = 1000000;
enum class PasswordCheck { Right, Wrong, Unsupported, Canceled };
// Whether `password` is the protection's: Right for a protection with none. Unsupported for a hash made another way than SHA-1, SHA-256, SHA-384, or SHA-512 as above (MD5 and the like), or one that asks
// for more than kMostProtectionSpins rounds. `cancel` as above.
PasswordCheck checkDocumentPassword(const DocumentProtection &protection, const QString &password, const std::atomic<bool> *cancel = nullptr);
// checkDocumentPassword as a yes or no (only Right is yes).
bool documentProtectionAccepts(const DocumentProtection &protection, const QString &password);
// The mail merge of the settings part (w:mailMerge): what the document is merged as, and where its data comes from. The data source is a relationship of the settings part (its Id is
// kept in `dataSourceId`); `odso` and the rest the program does not change are kept as written. `type` is empty for a document with none.
struct MailMergeSettings {
    QString type;                  // w:mainDocumentType: formLetters, mailingLabels, envelopes, catalog, email, or fax
    bool linkToQuery = false;
    QString dataType;              // w:dataType: textFile, database, spreadsheet, query, odbc, or native
    QString connectString, query;
    QString dataSourceId, headerSourceId;
    bool doNotSuppressBlankLines = false, viewMergedData = false, mailAsAttachment = false;
    QString destination;           // newDocument, printer, email, or fax
    QString addressFieldName, mailSubject;
    int activeRecord = 0;          // from 1; 0 where the file says none
    int checkErrors = -1;          // -1 where the file says none
    QByteArray odso;               // the w:odso element as written (empty for none)
};
// The mail merge of the settings, false where there is none.
bool readMailMerge(const QByteArray &settings, MailMergeSettings *out);
// The settings with the mail merge replaced by `merge` (or put in the place the schema gives it; taken out where its type is empty).
QByteArray settingsWithMailMerge(const QByteArray &settings, const MailMergeSettings &merge);

// A drawn object of a run: a picture, a rule, a box, or a text box, read from the VML of a w:pict (or an object) or the DrawingML of a w:drawing. Sizes are
// points. An object is `floating` where its style says it is set at a place (anchored to a paragraph, the margin, or the page), else it is in the line.
struct Shape {
    enum Kind { Picture, Rect, Oval, Line, TextBox };
    // What a position is measured from; the margin areas are the strips of the page between its edge and the margins (inside and outside: the strip at the fold's side and the far side).
    enum Rel { Margin, Page, Column, Paragraph, LineOf, Character, LeftMargin, RightMargin, TopMargin, BottomMargin, InsideMargin, OutsideMargin };
    // (Inside and Outside, across, are the side of the binding and the side away from it, by the page's number; down, inside is the top and outside the foot, as Start and End.)
    enum Align { NoAlign, Start, Center, End, Inside, Outside };
    enum Wrap { WrapNone, Square, Tight, TopBottom };
    // Where the text goes beside a square or tight wrap.
    enum Side { SideBoth, SideLeft, SideRight, SideLargest };
    Kind kind = Rect;
    bool floating = false;
    std::vector<Shape> parts;             // the parts of a group set in the line (a drawing's group): their places are from the group's corner, in points; the group is this object's room
    bool room = false;                    // an empty object in the line that holds the room of a group set in the line (its members are set from it)
    double width = 0, height = 0;
    double left = 0, top = 0;             // from the reference, when the object is not aligned
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;   // a line's ends from the anchor
    Rel hRel = Column, vRel = Paragraph;
    Align hAlign = NoAlign, vAlign = NoAlign;
    bool behind = false;                  // set behind the text
    int z = 0;
    Wrap wrap = WrapNone;
    Side side = SideBoth;
    double gapLeft = 9, gapRight = 9, gapTop = 0, gapBottom = 0;   // room the wrapping text leaves
    QPolygonF wrapOutline;                // a tight or through wrap's outline, as shares of the frame (core/wrapoutline.h); empty for the frame itself
    bool filled = false, stroked = false;
    QString fillColor, strokeColor;       // "RRGGBB", or empty
    double fillOpacity = 1;               // how much of the fill shows (VML's v:fill opacity, from 0 to 1): a see-through fill is not drawn solid
    double strokeWeight = 0.75;
    double rotation = 0;
    bool flipH = false, flipV = false;
    bool arrowEnd = false, arrowStart = false;
    QString embed;                        // a picture's relationship Id
    QString chartEmbed;                   // a chart's: the Id of the relationship that names its part (DrawingML's c:chart)
    QString diagramEmbed;                 // a diagram's: the Id of the relationship that names its data part (DrawingML's dgm:relIds, r:dm); the drawing it keeps is named by that part
    QString fillEmbed;                    // the Id of a picture that fills the shape, stretched over it (VML's v:fill of type frame)
    QString pictEmbed;                    // the Id of the picture's other form (VML's r:pict: a compressed picture the program keeps beside it)
    QString alt;                          // its description
    QString barcodePngHash, barcodeSvgHash;   // the fingerprints of the pictures the marker was written with
    QString svgEmbed;                     // the Id of the picture's SVG (the blip's svgBlip), where it has one
    QString filterEmbed;                  // the Id of the original of a picture made by the picture filters (our extension of the blip: the blip is the finished picture), and the filters it was made with
    QVector<BlipEffect> filters;
    QJsonObject barcode;                  // a barcode of ours: the settings its wp:docPr holds as the marker (office/barcodemarker.h); the picture beside it is what other programs show
    bool hidden = false;                  // the file hides it (wp:docPr's hidden): it is kept, and neither drawn nor given room
    QByteArray textBox;                   // the w:txbxContent element of a text box, as written (insets: below)
    // A text box in a chain of linked boxes (wps:txbx's id, and wps:linkedTxbx's id and seq): the chain's number (0 is a number like any other; -1 for a box of its own) and the box's place in it, 0 for the first, which
    // holds the words, then 1, 2, and on. A box that is linked to the first has no words of its own: `textBox` is empty.
    int linkId = -1, linkSeq = 0;
    // A shape of the drawing format's own (wps:wsp, directly in the drawing's graphic data): the element as written, inside a root that declares the usual prefixes, so that it
    // reads as a document of its own. Its geometry, fill, line, effects, and turn are read from it by the one who draws the shape (the shared drawing reader).
    QByteArray wsp;
    double inset[4] = {7.2, 3.6, 7.2, 3.6};   // left, top, right, bottom
    // How a text box's words run (VML's layout-flow of the box's style, and mso-layout-flow-alt): 0 across, 1 turned a quarter clockwise (they read down), 2 turned back a quarter (they read up).
    int textFlow = 0;
    // A picture's cut edges, each a share of the whole picture (a negative one is room left round it), the color of it that is clear ("RRGGBB"),
    // and the border it is drawn with (its weight in points, 0 for none, and its color).
    double cropL = 0, cropT = 0, cropR = 0, cropB = 0;
    QString clearColor;
    QString cropShape;                    // the shape a picture is cut to (DrawingML's prstGeom in the picture's shape properties), empty for a rectangle
    // A picture's brightness and contrast (each from -1 to 1), and whether its colors are turned to gray or to black and white (DrawingML's a:lum, a:grayscl, a:biLevel in the blip).
    double bright = 0, contrast = 0;
    bool gray = false, biLevel = false;
    double biLevelThreshold = 0.5;
    double borderWeight = 0;              // the heaviest of its sides'
    QString borderColor;
    QString borderDash;                   // how the border is dashed (the drawing format's name: "dash", "sysDot"; empty for solid)
    // A picture's shape properties (pic:spPr) as written, inside a root that declares the usual prefixes (empty when it has none or it is longer than 64 KB): its effects
    // (shadow, reflection, glow, soft edges, bevel, and a turn in space) are read from it by the one who draws the picture (the shared drawing reader).
    QByteArray picLook;
    // The weights of the sides of a picture's border, in points (top, left, bottom, right): the sides the file sets, 0 for the others.
    double borderSides[4] = {0, 0, 0, 0};
    // The shape's own numbers (VML's adj, a list of numbers some of which it leaves empty: those are not a number), as written.
    QVector<double> adjust;
    // The number of the drawing format's shape the object is (VML's o:spt, from the shape's type), 0 when it says none: 75 is a picture, 202 a text
    // box, 19 an arc, 136 text on a path.
    int shapeType = 0;
    // Text on a path (an object that is its text, set to fill its frame): the text, its font, and whether it is bold and italic.
    QString pathText, pathFont;
    bool pathBold = false, pathItalic = false;
    // A shadow of the object (VML's v:shadow): its color and how far across and down it is, in points.
    bool shadow = false;
    QString shadowColor;
    double shadowX = 0, shadowY = 0;
    // A horizontal rule (VML's o:hr): as wide as this many percent of the text's width (0: as wide as the frame is) and as high as the frame, set as
    // its horizontal alignment says.
    bool rule = false;
    double rulePercent = 0;
};
// The objects of a w:pict, w:drawing, or mc:AlternateContent element kept as written (a run's atom): in order, nested ones (a group's members) after it.
// A VML shape that is only a template (a shape type) is none.
QVector<Shape> readShapes(const QByteArray &xml);
// How many times readShapes has read an element (not found one it kept) on this thread: a count for tests of cost.
qint64 readShapesParsesForTest();
// The objects of the fallback of an mc:AlternateContent element (the older form of the object, a picture usually); none for any other element.
QVector<Shape> readFallbackShapes(const QByteArray &xml);

// A footnote or endnote of footnotes.xml or endnotes.xml: its Id, its type (empty for an ordinary note; "separator", "continuationSeparator", and
// "continuationNotice" for the paragraphs the program sets between the text and the notes), and what it holds.
struct NotePart {
    int id = 0;
    QString type;
    QVector<Block> blocks;
};
// The most notes of one part that are read (a file with more has the rest left out).
constexpr int kMaxNotes = 20000;
// Reads the notes of a footnotes or endnotes part. False, with nothing read, when the part isn't XML. `highestId`, if given, gets the highest Id of any note the part has, the separators
// and the notes past the most that are read among them (a new note is to have an Id above every one).
bool readNotes(const QByteArray &xml, QVector<NotePart> *notes, int *highestId = nullptr);

// A comment of comments.xml: its Id, who wrote it (name and initials), when (as the file wrote it), and what it holds.
struct CommentPart {
    int id = 0;
    QString author, initials, date;
    QVector<Block> blocks;
};
// Reads the comments of a comments part (as many as kMaxNotes; the rest are left out). False, with nothing read, when the part isn't XML.
bool readComments(const QByteArray &xml, QVector<CommentPart> *comments);

// What changes in a notes part (footnotes or endnotes), the notes by their Ids.
struct NotesChange {
    QHash<int, QVector<Block>> replaced;   // notes whose paragraphs are written from these blocks (the note's own tag, with its attributes, is kept)
    QSet<int> removed;                     // notes left out
    QVector<std::pair<int, QVector<Block>>> added;   // new notes, after the others, in this order
    QHash<QString, QVector<Block>> separators;       // by type ("separator", "continuationSeparator", "continuationNotice"): the paragraphs the separator note is written with; one the part lacks is added, with an Id above the others
};
// The notes part with the changes made and every other child of it as it was written: a note that is not named is byte for byte what it was, and so are the separator and
// continuation notes. With no `original`, a new part: the separator and the continuation separator, then the added notes.
QByteArray notesPartXml(const QByteArray &original, bool endnotes, const NotesChange &change);
// The settings with the Ids of the separator notes named (w:footnotePr, or w:endnotePr, with a w:footnote or w:endnote child for each of -1 and 0), put where the schema has the
// group; one that names notes already is as it was. An empty part gives a minimal one.
QByteArray settingsWithNoteSeparators(const QByteArray &settings, bool endnotes);
// What a settings part says of how a kind of note is numbered and where it is set (its footnotePr or endnotePr group).
// The most columns the footnotes are set in (w15:footnoteColumns): the reader clamps to it, the writer and the notes dialog stop at it.
constexpr int kMaxFootnoteColumns = 64;
struct NoteProperties {
    QString position;   // pageBottom, beneathText, sectEnd, or docEnd (empty: not said)
    QString format;     // numFmt (empty: not said)
    int start = 0;      // numStart (0: not said)
    QString restart;    // continuous, eachSect, or eachPage (empty: not said)
    int columns = 0;    // the footnotes' columns (w15:footnoteColumns of the settings; 0 or 1: not said)
};
// The settings with that group made as these properties say (what was in it about the numbering is replaced; the notes it names for the separators stay); a part with none is made.
QByteArray settingsWithNoteProperties(const QByteArray &settings, bool endnotes, const NoteProperties &properties);
// Whether settingsWithNoteProperties can put the group in these settings (they are empty or can be read); on others it returns them as they were.
bool settingsAcceptNoteProperties(const QByteArray &settings);

// A font of a font table: its name, the alternate it names (a family to set it in where it is missing), its kind (roman, swiss, modern, script,
// decorative, or auto), its pitch (fixed, variable, or default), its PANOSE classification (ten two-digit numbers), and its character set (two hex digits,
// "02" for a symbol font), each empty when it says none.
struct FontEntry {
    QString name, alternate, family, pitch, panose, charset;
};
// The most fonts of a table that are read.
constexpr int kMaxFonts = 4000;
// Reads the fonts of a font table part. False, with nothing read, when the part isn't XML.
bool readFonts(const QByteArray &xml, QVector<FontEntry> *fonts);

// How the numbers of the notes begin again, from the settings part's w:footnotePr or w:endnotePr (`group`): the value of its w:numRestart (continuous, eachSect, or
// eachPage), empty if it says none.
QString noteNumberRestart(const QByteArray &settings, const char *group);
// How the notes of a group (w:footnotePr or w:endnotePr) are numbered, from the settings part or from a section's own properties: the format (w:numFmt: decimal, lowerRoman,
// upperLetter, chicago, none...) and the number the first begins with (w:numStart). Empty and 0 where the part says none. Reading the settings is counted, for a test of cost.
struct NoteNumbering {
    QString format;
    int start = 0;
    QString position;   // w:pos: where the notes are set (pageBottom, beneathText, sectEnd, docEnd); empty where the part says none
    int columns = 0;    // w15:footnoteColumns of the settings (footnotes only; 0 where it says none)
};
NoteNumbering readNoteNumbering(const QByteArray &settings, const char *group);
NoteNumbering noteNumberingOf(const SectionProps &section, const char *group);
qint64 noteNumberingReadsForTest();

// Whether a compatibility option of the settings part (an element of w:compat) is on: stated, and not turned off (w:val 0, false, or off).
bool compatOption(const QByteArray &settings, const char *name);
// The compatibility options the layout reads, from one reading of the settings part (compatOption reads the whole part for each one, and a part may be very large).
struct CompatOptions {
    bool useFELayout = false, doNotWrapTextWithPunct = false, doNotUseHTMLParagraphAutoSpacing = false, noTabHangInd = false;
    bool doNotUseIndentAsNumberingTabStop = false, splitPgBreakAndParaMark = false, suppressTopSpacingWP = false, noLeading = false, suppressSpBfAfterPgBrk = false, wpJustification = false, wrapTrailSpaces = false;
    // Automatic hyphenation (w:autoHyphenation: on when stated and not turned off, and w:hyphenationZone: the room in twentieths of a point that a word is not hyphenated to fill, 360
    // where the part says none), which are the settings' own, beside the options.
    bool autoHyphenation = false;
    int hyphenationZone = 360;
    int consecutiveHyphenLimit = 0;   // w:consecutiveHyphenLimit: the most lines in a row that may end in a hyphen (0: no limit)
    bool doNotHyphenateCaps = false;  // w:doNotHyphenateCaps: words in capitals are left whole
    // Facing pages (w:mirrorMargins, an element of the settings itself): the section's left and right margins are its inside and outside.
    bool mirrorMargins = false;
    // The document's page background (w:background) is shown (w:displayBackgroundShape): one in a file whose settings do not say so is kept and not seen.
    bool backgroundShown = false;
    // Book fold printing (w:bookFoldPrinting): the pages are printed two to a side in booklet order, in booklets of w:bookFoldPrintingSheets (0: all of the pages in one).
    bool bookFold = false;
    int bookFoldSheets = 0;
    // The two choices of Page Setup > Multiple pages that are not built: two pages to a sheet (w:printTwoOnOne) and a booklet of the reverse fold (w:bookFoldRevPrinting). They are only read, so that the
    // person can be told; the part keeps them as the file has them.
    bool twoPagesPerSheet = false, bookFoldReverse = false;
    // The drawing grid's unit (w:drawingGridHorizontalSpacing, else w:drawingGridVerticalSpacing), in twentieths of a point, kept between kMinGridTwips and kMostGridTwips (a real file's is 120 to 720); 0: the part says none.
    int gridSpacing = 0;
};
constexpr int kMinGridTwips = 20, kMostGridTwips = 14400;   // 1 point and 720 points
// A grid unit as a file states it (any size of number), kept between the two; 0 when it is not a positive number (no grid).
inline int gridTwipsFrom(qint64 twips) { return twips > 0 ? int(std::clamp<qint64>(twips, kMinGridTwips, kMostGridTwips)) : 0; }
CompatOptions readCompatOptions(const QByteArray &settings);

// Reads a .docx (or .docm, .dotx) package. False, with a message, if it isn't a word processing document or is damaged beyond reading.
// A file is held to limits: of parts together inflated, of the XML of a part (xmltree.h), and of what the body holds, past which the rest is
// left out and a note says so. Real files, in 1,795 .docx files of public collections: 125 KB inflated in the middle, 15 MB for 99 of 100, and
// 97.5 MB at the most (of which word/document.xml 20.6 MB); at most 45,000 paragraphs and 65,000 runs (the pieces kept as XML are about as many again). Each limit
// is 10 times the most or more.
constexpr qint64 kMaxInflatedBytes = qint64(1) << 30;
constexpr int kMaxParagraphs = 500000;
constexpr int kMaxInlines = 1500000;
// Sections, and the characters of one paragraph (the rest is left out, with a note). Real files, in the same public collections (1,799 documents, the older format among them): 1,447 sections
// at the most (the next has 812), and 105,977 characters in the longest paragraph. Each limit is 10 times the most or more.
constexpr int kMaxSections = 15000;
constexpr int kMaxParagraphChars = 1100000;
// An equation (m:oMath, m:oMathPara) is shown as a line of text of at most this many characters, from content nested at most this deep (the rest of it is kept as written
// and left out of the line), and all the equations of a document show at most the last number of characters.
constexpr int kMaxEquationChars = 4000;
constexpr int kMaxEquationDepth = 24;
constexpr int kMaxEquationCharsTotal = 2000000;
// The stretches of styled letters in a paragraph's text that are made atoms (the rest of the text is left as text, as it was), all together in a document, and for a test how many were made.
constexpr int kMaxStyledAtoms = 10000;
qint64 styledAtomsMadeForTest();
void resetStyledAtomsMadeForTest();
// A table is read as one of at most this many rows and columns (a word processor's own largest has 63 columns), of at most this many cells, nested at
// most this deep, and all the tables of a document hold at most the last number of cells (the most that are laid out in a document: 50,000 short cells open and
// are paged in a few seconds); a table that goes past any of them is kept whole as XML and shown as a stand-in, as every table was before, and the file's
// reader is told to say so (ReadNotes). (The dev half of the document collection has a table of 598 rows, which the suite's 256 would have left out.)
constexpr int kMaxTableRows = 20000;
constexpr int kMaxTableColumns = 256;
constexpr int kMaxTableCellsEach = 50000;
constexpr int kMaxTableDepth = 8;
constexpr int kMaxTableCells = 50000;
bool readDocx(const QByteArray &zip, Document *doc, QString *error = nullptr, ReadNotes *notes = nullptr);
// The fonts a document carries (word/fonts/*.odttf, as its font table lists them): each face with the font file unscrambled and inspected, so it is sound to hand to the
// font engine. At most kMaxEmbeddedFonts faces, kMaxEmbeddedFontsTotal bytes of parts, and kMaxEmbeddedFontBytes for one are read; a part that is not a usable font is skipped.
// A font whose license forbids embedding keeps its face but has no font data (it is not drawn with). `notes` get what couldn't be used.
QVector<EmbeddedFace> readEmbeddedFonts(const Document &doc, QStringList *notes = nullptr);
// A font part's bytes with the first 32 unscrambled by the font key (a GUID, with or without its braces and hyphens); empty if the key is not one.
QByteArray unscrambledFont(const QByteArray &part, const QString &fontKey);
// For a test: how many relationship and link lookups readEmbeddedFonts has made since the last call (reset by the call).
qint64 embeddedFontLookupsForTest();

// ---- fonts into a saved document

// A face the text uses, which the file may carry.
struct FontToEmbed {
    QString typeface;
    bool bold = false, italic = false;
};
// The font file (TrueType or OpenType, not scrambled) of a face, or empty when there is none to give (the computer's own fonts are never read here).
using FontFileSource = std::function<QByteArray(const QString &typeface, bool bold, bool italic)>;
struct FontsEmbedded {
    int faces = 0;             // parts written
    qint64 bytes = 0;          // their size
    QStringList leftOut;       // the families whose license (OS/2 fsType) forbids a copy in a file: none of their faces is written
    QStringList notes;         // what to tell the person: the license list, and any limit that was reached
};
// Writes the faces of `wanted` into `doc` as obfuscated font parts (word/fonts/fontN.odttf, each with a key made from the font), listed in the font table (made if
// there is none) by w:embedRegular, w:embedBold, w:embedItalic, and w:embedBoldItalic. A face the table already carries is left as it is. A font whose own license bits
// forbid embedding is never written (it is named in leftOut). At most `limits.faces` faces and `limits.totalBytes` bytes are carried in all, counting what the file
// already carries; a name longer than `limits.nameChars`, a font that is not sound (inspectFont), and a family `source` has no file for are skipped. The document is
// changed only when the font table could be rewritten; the work is in step with the table and the faces asked for.
FontsEmbedded embedFontsInDocx(Document *doc, const QVector<FontToEmbed> &wanted, const FontFileSource &source, const EmbeddedFontLimits &limits = EmbeddedFontLimits());
// The package of a document. Empty, with a message, if it can't be made (an Id or a part name that can't be written).
QByteArray writeDocx(const Document &doc, QString *error = nullptr);
// A new document: Letter paper with one-inch margins, the styles of a new document (Normal, Heading 1 to 3, Title, ...), and a theme.
Document newDocument();

// The built-in definitions of the styles a new document has and a person may apply (Normal, Heading 1 to 9, Title, Subtitle, List
// Paragraph...); used to add one a document lacks. The id is the style's name without spaces ("Heading1"). Empty id when unknown.
// A style as it is written to styles.xml (from its fields, whatever `raw` holds).
QByteArray styleXml(const Style &style);
Style builtinStyle(const QString &id);
// The styles our own commands put in a document when they make captions, tables of figures, indexes, tables of authorities, and bibliographies (Caption, Index1 to 9, ...). Not part of
// builtinStyle: a document that names one it does not define keeps showing it as Normal. A command adds one with WriteDoc::ensureStyle, which writes its definition to the file.
Style referenceStyle(const QString &id);
QStringList builtinStyleIds();
// The table styles a person may apply (the gallery's, in its order); builtinStyle gives each, and TableNormal, the style a table has when none is said.
QStringList builtinTableStyleIds();
// The name a built-in table style is shown by on the screen (the gallery's tips, the lists of styles): our own plain words ("Light Grid", "Banded Grid, Blue"). The name the file holds
// (style.name, written as w:name) is not changed, so files match. A style the file defines under another name than the built-in one's keeps its own name; one that has no built-in
// name here is shown by its own.
QString tableStyleScreenName(const Style &style);
// What the New Table Style and Modify Table Style dialogs choose: the lines, how the header row, the total row, and the first and last columns look, and the fills of banded rows and
// columns (colors as "RRGGBB", empty for none). tableStyleFromSpec gives the style (the id is left empty); tableStyleSpecOf reads one back (what the style and the styles under it say).
struct TableStyleSpec {
    enum Lines { NoLines, Box, Grid };
    QString name, basedOn = QStringLiteral("TableNormal");
    Lines lines = Grid;
    QString lineColor = QStringLiteral("auto");
    int lineWidth = 4;                // eighths of a point
    bool headerBold = true, totalBold = true, firstColumnBold = false, lastColumnBold = false;
    QString headerFill, headerText, bandedRowFill, bandedColumnFill;
    bool operator==(const TableStyleSpec &o) const
    {
        return name == o.name && basedOn == o.basedOn && lines == o.lines && lineColor == o.lineColor && lineWidth == o.lineWidth && headerBold == o.headerBold && totalBold == o.totalBold &&
               firstColumnBold == o.firstColumnBold && lastColumnBold == o.lastColumnBold && headerFill == o.headerFill && headerText == o.headerText && bandedRowFill == o.bandedRowFill &&
               bandedColumnFill == o.bandedColumnFill;
    }
};
Style tableStyleFromSpec(const TableStyleSpec &spec);
TableStyleSpec tableStyleSpecOf(const Style &style);

// A fingerprint of blocks [from, to) of a body as they are written (every piece kept, as nothing says otherwise), for telling a table that has not changed.
QByteArray blocksFingerprint(const QVector<Block> &body, qsizetype from, qsizetype to);
// The fingerprint of blocks that come one at a time: what blocksFingerprint finds of them together, without holding them.
class BlocksFingerprint {
public:
    BlocksFingerprint();
    void add(const Block &block);
    QByteArray finish();

private:
    QCryptographicHash m_hash;
    QByteArray m_piece;
};

// What one table style says of itself (not the styles it is based on).
TableStyleDef readTableStyle(const Style &style);
// What the start of a table (its tag, tblPr, and tblGrid), of a row (its tag and trPr), or of a cell (its tag and tcPr) says, read from those bytes as a file's would be
// (for a table that is made or changed by the program: the same marks come back when it is saved and opened).
TableMark readTableMark(TableMark::Kind kind, const QByteArray &bytes);
// What the properties of a table, a row, or a cell say when those of `src` are put over those of `dst`: its borders, margins, shading, and the other properties
// a style gives (not the ones a table or cell says only of itself: its width, its span, and its merge).
void overlayTableMark(TableMark *dst, const TableMark &src);

// The properties a w:rPr or w:pPr element says (as the reader reads them in a run or a paragraph), from the element's bytes; empty properties for anything else. (For the record of a tracked
// change of properties, which keeps the old ones as an element of its own.)
RunProps readRunPropsXml(const QByteArray &xml);
ParaProps readParaPropsXml(const QByteArray &xml);
// The properties of a section from a w:sectPr element given as bytes (the old properties a tracked change of a section keeps, section 17.13.5.32); the defaults for what it does not state.
SectionProps readSectionPropsXml(const QByteArray &xml);
// The old properties a record of a change of a section keeps (the w:sectPr inside the kept w:sectPrChange, any prefix: it is found by its namespace). False where the record holds none; `out` is then not set.
bool readRecordedSectionProps(const QByteArray &record, SectionProps *out);

// The place the schema gives each child of pPr, rPr, and sectPr (children are written in this order; unknown ones sort last).
int paraChildRank(const QByteArray &name);
int runChildRank(const QByteArray &name);
int sectionChildRank(const QByteArray &name);
// A section's printer trays (w:paperSrc, kept among the section's properties as written): the first page's and the other pages'. A value that is not a whole number that fits an
// int reads as none, and is kept as it is until a tray is set for that page. Setting puts the value in place and leaves the other attribute, and any attribute that is not known, as
// written (none takes the value out, and the element with it when nothing is left).
std::optional<int> paperSourceOf(const SectionProps &props, bool firstPage);
void setPaperSource(SectionProps *props, bool firstPage, std::optional<int> tray);

// Property elements for writing.
QByteArray runPropsXml(const RunProps &p, bool inParagraphMark = false);
QByteArray paraPropsXml(const ParaProps &p);
QByteArray sectionPropsXml(const SectionProps &s);

// The namespace declarations an element kept as written is read under (a slice of a part is not given the prefixes the part declares on its root).
QByteArray keptElementDeclarations();

// Embedded objects (a run's w:object: a VML shape holding the picture and an o:OLEObject naming the package). objectXml writes the element for an object of ours (the Ids are the
// relationships' of the package and of the picture; the size in points). readObject reads one back through `related`, which gives the bytes a relationship Id names (empty for a
// link that is missing, goes outside the package, or is not internal): nothing if the element names no program, no package, or the object is over a cap or the budget's.
// `withShapeType` puts the definition of the picture shape (_x0000_t75) in the element, for a document that has none.
QByteArray objectXml(const QString &progId, const QString &objectId, const QString &pictureId, int shapeNumber, double widthPt, double heightPt, bool withShapeType);
struct ObjectRefs {
    QString progId, objectId, pictureId;
    double widthPt = 0, heightPt = 0;
};
std::optional<ObjectRefs> objectRefsOf(const QByteArray &raw);
std::optional<ole::EmbeddedObject> readObject(const QByteArray &raw, const std::function<QByteArray(const QString &)> &related, ole::ObjectBudget &budget);
// The element with its two Ids set again (what is kept of it stays as written).
QByteArray objectXmlWith(const QByteArray &raw, const QString &objectId, const QString &pictureId);

} // namespace jp::office::wml

// (A block holds strings, vectors, and pointers to what is shared, none of which points into the block: a list of them grows by moving the bytes.)
Q_DECLARE_TYPEINFO(jp::office::wml::Inline, Q_RELOCATABLE_TYPE);
Q_DECLARE_TYPEINFO(jp::office::wml::Paragraph, Q_RELOCATABLE_TYPE);
Q_DECLARE_TYPEINFO(jp::office::wml::Block, Q_RELOCATABLE_TYPE);
