#pragma once
// Custom QTextFormat properties JeffPub stores alongside Qt's own.

#include "core/export.h"
#include "text/textspecial.h"

#include <QColor>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QSet>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFormat>
#include <QTextListFormat>

#include <cmath>

namespace jp {
// Qt's list styles are all negative; these three are bullets, the rest numbers.
inline bool isBulletList(QTextListFormat::Style s)
{
    return s == QTextListFormat::ListDisc || s == QTextListFormat::ListCircle || s == QTextListFormat::ListSquare;
}
} // namespace jp

namespace jp::tp {

// The most tab stops a paragraph keeps: the .pub format holds a paragraph's properties in one 512-byte formatting page, and 24 stops
// with the other paragraph properties fit it. The Tabs dialog, the ruler, and the importers stop here.
inline constexpr int kMaxTabStops = 24;

enum : int {
    // character
    ColorRefP = QTextFormat::UserProperty + 1,   // QString ColorRef for the text color
    HighlightRefP,                               // QString ColorRef for highlight
    ThemeFont,                                   // QString "major" or "minor": follows the font scheme
    Field,                                       // QString field code, run text is U+FFFC
    CharStyle,                                   // QString character style name
    Shadow,                                      // bool
    Emboss,                                      // bool
    Engrave,                                     // bool
    OutlineRef,                                  // QString ColorRef for text outline
    OutlineWidth,                                // double points
    Language,                                    // QString BCP-47
    NumberStyle,                                 // int: 0 default, 1 lining, 2 old-style
    NumberSpacing,                               // int: 0 default, 1 proportional, 2 tabular
    Ligatures,                                   // int: 0 standard, 1 none, 2 all
    StylisticSet,                                // int 0..20
    Swash,                                       // bool
    Alternates,                                  // bool
    TrueSmallCaps,                               // bool
    TextFill,                                    // QString Fill JSON (gradient text)
    GlowRef,                                     // QString ColorRef, glow on text
    NoProof,                                     // bool, skip spelling
    KernAbove,                                   // double: automatic pair kerning from this size up (points; 14 when unset)
    Tracking,                                    // double: percent of normal letter spacing (100 when unset)
    LineSize,                                    // double: layout only, the (Qt) size a run's line spacing counts at
    InlineObject,                                // QString item JSON: an object set in the text, run text is U+FFFC
    GlyphScaleY,                                 // double: layout only, letters drawn this much taller (a stand-in imitating a missing font's height)
    UnderlineKind,                               // int flags beside the underline's style: 1 double, 2 words only (not under spaces), 4 thick, 8 long dashes
    SyntheticItalic,                             // double: layout only, the upright letters are drawn slanted this much (a stand-in for a font with no italic)
    HandBold,                                    // int: layout only, the letters are bold drawn by hand (a font with no bold face): 1 when bold is set, 2 whether or not (Arial Black, Rockwell Extra Bold)
    TextFx,                                      // QString TextEffects JSON: a:effectLst of a run (shadows, glow, reflection), drawn under the letters
    HiddenText,                                  // bool: the run is not shown or counted (LayoutEnv::wordLines)
    DisplayFamily,                               // QString: layout only, the family a run is set in when it isn't the family the format says (a symbol's font): never written to a file (LayoutEnv::wordLines)
    RunBorder,                                   // QString: a border round the run, "style;eighths;space;RRGGBB" (style single, double, dashed...; space in points; color empty for automatic): drawn by LayoutEnv::wordLines text
    DisplayStyle,                                // QString: layout only, how a run is set when its format does not say: "i" italic, "b" bold, "ib" both (an equation's letters, a styled letter of the mathematical alphanumeric block shown as its letter): never written to a file (LayoutEnv::wordLines)
    FieldId,                                     // int: layout only, the field (a number of this program's own) whose result or code a run belongs to; never written to a file (see kShowFieldCodes)
    FieldCodeText,                               // QString: layout only, on the mark that stands for a field's code, the code in braces ("{ PAGE }"), shown in place of the result while the field's codes are shown
    MergeField,                                  // bool: layout only, on a field of a mail merge (its result, or its mark): the ones Highlight Merge Fields shades
    BlankFieldResult,                            // bool: layout only, the run is the result of a field (a reference) that is nothing but blanks: it is shown, and takes no part in its line's height (LayoutEnv::wordLines)
    ContextualAlts,                              // int: 0 default, 1 on, 2 off (the font's contextual alternates, calt)
    InlineHangBelow,                             // double: layout only, how far (points, -1000 to 1000) the run's inline object hangs below its line's baseline (an equation's descent; a raised object, a negative number); only a program that sets such an object writes it
    AutoLanguage,                                // bool: the run's Language was set by the program's own guess of the language as the text is typed, not by the person (never written to a file; a language the person sets takes it away)
    LanguageNumber,                              // int: the number a .pub file has for the run's language, where dict::languageCode gives another for its Language, or it has none (no language is known by the number). It counts only while the Language is the one the number gives

    // block
    StyleName = QTextFormat::UserProperty + 100, // QString paragraph style
    DropCapLines,                                // int
    DropCapChars,                                // int
    DropCapFont,                                 // QString
    DropCapColor,                                // QString ColorRef
    DropCapUpper,                                // bool: raise above first line instead of dropping
    KeepWithNext,                                // bool
    KeepTogether,                                // bool
    WidowControl,                                // bool
    StartInNextBox,                              // bool
    AlignToBaseline,                             // bool
    Distribute,                                  // bool: distributed alignment
    BulletChar,                                  // QString custom bullet
    BulletFont,                                  // QString
    BulletColor,                                 // QString ColorRef
    ListLevel,                                   // int
    NumberFormat,                                // int: 0 bullet, 1 "1.", 2 "a.", 3 "A.", 4 "i.", 5 "I.", 6 "1)", 7 "(1)"
    NumberStart,                                 // int
    ListId,                                      // QString: blocks with the same id share numbering
    TabLeaders,                                  // QString per-tab leader characters
    BulletSize,                                  // double points: a list marker's own size (list format)
    TocLevel,                                    // int: a table of contents' paragraph (0 its title, 1-3 an entry), rebuilt by Update
    BulletTab,                                   // double points: the list's indent: its text starts this far from the text area's edge, or at the bullet's end (list format)
    SpaceBeforeShare,                            // double: a slide paragraph's space before as a share of its line (0.2: 20 percent), where its file gave it so; the top margin holds what that came to
    SpaceAfterShare,                             // double: the same for the space after (the bottom margin)
    SpaceBeforeFrom,                             // double: the top margin (points) the share came to when it was set; the share counts only while the margin still is that
    SpaceAfterFrom,                              // double: the same for the bottom margin
    ContextualSpacing,                           // bool: no space before or after between paragraphs of this style (LayoutEnv::wordLines)
    OutOfFlow,                                   // bool: a paragraph set where the next one begins and taking no room (a word processor's frame beside the text); LayoutEnv::wordLines
    Borders,                                     // QString: the paragraph's borders and shading (ParaBox::spec), drawn by LayoutEnv::wordLines text
    BorderTopOff,                                // bool: the paragraph is the rest of one a page began, or one whose box the page before began (no top border)
    SpaceBeforeAuto,                             // bool: the space before is a word processor's automatic spacing (14 points), not the top margin (LayoutEnv::wordLines)
    SpaceAfterAuto,                              // bool: the same for the space after
    BorderBottomOff,                             // bool: the paragraph's box goes on after it, on the next page (no bottom border)
    NoHangPunct,                                 // bool: no mark of punctuation hangs past the margin in the paragraph (a word processor's overflowPunct turned off; LayoutEnv::wordLines)
    ListKey,                                     // int (list format): which list an item is in, where a file's lists are told apart (a word processor's numbering id; 0 when none)
    BulletOutline,                               // bool (list format): the marker is drawn hollow, as its level's outline effect asks (LayoutEnv::wordLines)
    NumberTab,                                   // double (block): the list tab stop the paragraph's numbering gives it (a word processor's "num" tab), in points from the text area's edge (LayoutEnv::wordLines)
    NoteMarkCustom,                              // bool: a note's reference whose mark is the text after it (w:customMarkFollows): it shows no number and takes none (LayoutEnv::wordLines)
    OutOfLayout,                                 // bool: the paragraph is set apart from the text (a word processor's frame, which the page sets where it asks): it has no lines and no room, and shows nothing (LayoutEnv::wordLines)
    BoxIndent,                                   // double (block): the first-line indent the paragraph's box begins from, where its text's own was taken off (the piece that goes on after a page break)
    LegacyNumber,                                // bool (list format): the text after the number begins at the indent, whatever the file says of the hanging indent as a tab stop (a level of an older program's list; LayoutEnv::wordLines)
    BulletBold,                                  // bool (list format): the marker is bold or, when false, not, as its level's run properties say; absent: as the paragraph's mark (LayoutEnv::wordLines)
    BulletItalic,                                // bool (list format): the same for italic
    NoAutoHyphen,                                // bool (paragraph): its words are not hyphenated by the layout though the story's frames hyphenate (a word processor's suppressAutoHyphens)
    AlignTab,                                    // QString (on a tab): a word processor's absolute position tab, "right|center|left:margin|indent:none|dot|hyphen|underscore|middleDot": the text after it goes to that place, whatever the paragraph's stops (LayoutEnv::wordLines)
    DisplayAlignment,                            // int (block): layout only, the paragraph is set with this horizontal alignment (Qt::Alignment) where its format does not say (an equation alone in its paragraph is centered): never written to a file (LayoutEnv::wordLines)
    PageSideAlign,                               // int (block): the paragraph is aligned to the side of the page's outside (1) or inside (2) by the page's number: the right and the left, or the left and the right, of a page with an odd and an even number (LayoutEnv::wordLines)
    LinkResult,                                  // bool (char format): a field's result text is a link's address (HYPERLINK): a line does not break after a slash in it (LayoutEnv::wordLines)
    NumberSuffixKind,                            // int (list format): what follows the number or bullet where it is not a tab: 1 a space, 2 nothing (a word processor's w:suff); absent: a tab (LayoutEnv::wordLines)
    Revision,                                    // int (char format): the run is in a tracked change of the text: 1 inserted, 2 deleted, 3 moved away, 4 moved here; a paragraph's mark (its block's char format) says so of the mark. Only for the look of the lines (LayoutEnv::revisionView); the file keeps the change as its own marks
    RevisionAuthor,                              // int (char format): who made the change the run is in, a place in the document's list of people (the color it is marked with)
    RevisionInserted,                            // bool (char format): a run that a change deleted (tp::Revision 2 or 3) was inserted by a change too: it was never in the document as it was (LayoutEnv::revisionView)
    RevisionFormat,                              // bool (char format): the run's properties were changed by a tracked change (a change bar beside its line)
    RaisedRef,                                   // bool (char format): layout only, a note's reference whose run names no style and says nothing of raising is shown raised on the page: never written to a file
    DoubleStrike,                                // bool (char format): the strike-through is drawn twice (a moved-away text, or a deletion the person asked to see double struck)
    BulletPicture,                               // QByteArray (list format): the bytes of the picture (PNG or JPEG) that is the bullet (a word processor's picture bullet), drawn in place of the marker's character (LayoutEnv::wordLines)
    DirectProps,                                 // QString (char and block formats): the properties the text was given by hand, ",id,id," (the rest come from its style: a style change reaches them)
    BarTabs,                                     // QString (block): the places, in points from the text area's edge and separated by spaces, of a word processor's bar tab stops: a vertical line on each line of the paragraph (LayoutEnv::wordLines)
    EmptyLineMark,                               // bool (block): the file gave the paragraph's end mark a text format of its own, and an empty last line after a line break is as tall as it (LayoutEnv::slideLines); layout only
    BulletUnderline,                             // bool (list format): the marker is underlined, as its level's run properties say (LayoutEnv::wordLines)
};

// How tracked changes are shown in the lines (LayoutEnv::revisionView, and the same number as the story's property kRevisionViewProperty, which the places that have no environment
// read): flags. A text that has none shows the document as it stands, with what tracked changes deleted left out.
constexpr int kRevisionShowDeleted = 1;   // text a change deleted or moved away takes its place in the lines
constexpr int kRevisionMark = 2;          // text a change inserted, deleted, or moved is marked in its author's color (underlined, struck through)
constexpr int kRevisionHideInserted = 4;  // text a change inserted or moved here is not shown (the document as it was)
constexpr int kRevisionShowMoved = 32;    // text a change moved away takes its place in the lines even where deleted text does not (the choice for deletions is to hide them)
constexpr int kRevisionMarkFormat = 64;   // a run whose properties a tracked change changed is marked (tp::RevisionFormat)
constexpr int kRevisionShowHidden = 16;   // text its author hid is shown (with the formatting marks), as it is in the file: not for text a change deleted
inline constexpr char kRevisionViewProperty[] = "jp.revisionView";
// Collapsed headings (a view of the text, never a change to it): a paragraph a heading's collapse hides has this user state, and is left out of the lines like hidden text while the story's
// property kCollapseProperty is true (LayoutEnv::collapseEpoch is what tells a layout made before from one made after).
constexpr int kCollapsedBlock = 0x4A43;
inline constexpr char kCollapseProperty[] = "jp.collapse";
inline bool collapsedBlock(const QTextBlock &b) { return b.userState() == kCollapsedBlock && b.document()->property(kCollapseProperty).toBool(); }
// The color of the marks of a person's changes (a place in the document's list of people).
inline QColor revisionColor(int author)
{
    static const char *const colors[] = {"#c0392b", "#1f6fb2", "#2e8b57", "#9b3fa0", "#b8860b", "#00838f", "#d35400", "#5d6d7e"};
    return QColor(QLatin1String(colors[(author < 0 ? 0 : author) % 8]));
}
// How a person likes tracked changes drawn (kept in the app's settings, not in the document; one for every window). A color that is not valid is the author's own.
struct RevisionMarkup {
    enum Insertion { InsUnderline, InsDoubleUnderline, InsStrike, InsBold, InsItalic, InsColorOnly, InsNone };
    enum Deletion { DelStrike, DelDoubleStrike, DelHidden, DelCaret, DelColorOnly };
    enum Bars { BarsLeft, BarsRight, BarsOutside, BarsNone };
    enum Formatting { FmtBold, FmtColorOnly, FmtNone };
    int insertion = InsUnderline, deletion = DelStrike, moveFrom = DelDoubleStrike, moveTo = InsDoubleUnderline, formatting = FmtBold, bars = BarsLeft;
    QColor insertionColor, deletionColor, moveFromColor = QColor(0x1A, 0x7F, 0x37), moveToColor = QColor(0x1A, 0x7F, 0x37), formattingColor, barColor;
    bool trackMoves = true, trackFormatting = true;
    int generation = 0;   // changes with every choice, so that what was laid out for the old look is laid out again
};
// (out of line, in the library: a static in an inline function is a copy of its own in each program and in the library on Windows)
JO_COMMON_EXPORT RevisionMarkup &revisionMarkup();
// The color of the marks of a change of `kind` (1 inserted, 2 deleted, 3 moved away, 4 moved here, 5 formatting) by a person (a place in the document's list of people): the person's own, or the one chosen for the kind.
inline QColor revisionMarkColor(int kind, int author)
{
    const RevisionMarkup &m = revisionMarkup();
    if (!m.trackMoves) kind = kind == 3 ? 2 : kind == 4 ? 1 : kind;
    const QColor chosen = kind == 1 ? m.insertionColor : kind == 2 ? m.deletionColor : kind == 3 ? m.moveFromColor : kind == 4 ? m.moveToColor : m.formattingColor;
    return chosen.isValid() ? chosen : revisionColor(author);
}
// Show Field Codes: a view of the text, not a change to it. `view` has kShowFieldCodes for every field's codes, or the ids of single fields are in the set kept for the token in its high bits (shownFieldCodeSets()); the high bits of `view`
// are a count that changes with each toggle, so that what was laid out for the old view is laid out again.
constexpr int kShowFieldCodes = 8;
constexpr int kFieldCodesCountShift = 8;
// The fields whose codes a document shows singly, by the token in the high bits of the view that document lays out with: each document has a token of its own, so what one shows is no
// other's.
JO_COMMON_EXPORT QHash<int, QSet<int>> &shownFieldCodeSets();   // (out of line, as revisionMarkup)
// Whether the field the run belongs to has its codes shown in this view.
inline bool fieldCodesShown(const QTextFormat &f, int view)
{
    if (!(view & ~(kRevisionShowDeleted | kRevisionMark | kRevisionHideInserted | kRevisionShowMoved | kRevisionMarkFormat))) return false;
    const int id = f.intProperty(FieldId);
    return id > 0 && ((view & kShowFieldCodes) || shownFieldCodeSets().value(view >> kFieldCodesCountShift).contains(id));
}
// Whether the run (or paragraph mark) the format is of is left out of the lines when changes are shown as `view` says.
inline bool hiddenInView(const QTextFormat &f, int view)
{
    // (The result of a field whose code is shown, and what is in it, gives way to the code: the mark that stands for the code is not left out.)
    if (view >> kFieldCodesCountShift && f.hasProperty(FieldId) && !f.hasProperty(FieldCodeText) && fieldCodesShown(f, view)) return true;
    const int kind = f.intProperty(Revision);
    if (f.boolProperty(HiddenText)) {
        if ((view & kRevisionShowHidden) && kind == 0) return false;
        if ((kind == 2 || kind == 3) && (view & (kind == 3 ? (kRevisionShowDeleted | kRevisionShowMoved) : kRevisionShowDeleted))) return (view & kRevisionHideInserted) && f.boolProperty(RevisionInserted);   // (text inserted and deleted was never there before)
        return true;
    }
    return (view & kRevisionHideInserted) && (kind == 1 || kind == 4);
}

// The block property that holds the key of the table cell a paragraph is in (libs/flow's fp::Cell, which is this number): the text engine never joins paragraphs of two cells, or
// a cell's and one outside a table, whatever their marks (LayoutEnv::wordLines).
constexpr int TableCell = QTextFormat::UserProperty + 302;

// A run's click action that is no link here (a program, a macro: never followed), kept as the file had it so that saving does not lose it: a QString, the address it names, then
// the element's XML (office::keptClickOf).
constexpr int KeptClick = QTextFormat::UserProperty + 330;

// A paragraph's borders and shading as a word processor draws them (LayoutEnv::wordLines): each side's line style, width in eighths of a point, and its
// distance from the text in points, and the color the paragraph is filled with. Kept in a block's tp::Borders as text, ParaBox::spec.
struct BoxSide {
    QString style;                 // "single", "double", "dotted", "dashed", "thick"; empty for none
    int eighths = 0;
    int space = 0;
    QColor color;                  // invalid: automatic (black)
    bool visible() const { return !style.isEmpty() && eighths > 0; }
    // The width of the line or lines in points (a double border is three times a line: two lines and the gap between).
    double width() const { return eighths / 8.0 * (style == QLatin1String("double") ? 3 : 1); }
    // The room it takes above or below the text: its width and the space.
    double reserve() const { return visible() ? width() + space : 0.0; }
    bool operator==(const BoxSide &o) const { return style == o.style && eighths == o.eighths && space == o.space && color == o.color; }
};
struct ParaBox {
    BoxSide top, left, bottom, right, between;
    QColor fill;                   // invalid: none
    bool any() const { return top.visible() || left.visible() || bottom.visible() || right.visible() || between.visible() || fill.isValid(); }
    bool operator==(const ParaBox &o) const { return top == o.top && left == o.left && bottom == o.bottom && right == o.right && between == o.between && fill == o.fill; }
    // "T=single,4,1,FF0000;L=...;B=...;R=...;I=...;S=C0C0C0": a side by its letter (I: between), its style, width, space, and color (none for automatic).
    QString spec() const
    {
        QStringList parts;
        auto add = [&](const char *letter, const BoxSide &s) {
            if (s.visible())
                parts << QStringLiteral("%1=%2,%3,%4,%5").arg(QLatin1String(letter), s.style).arg(s.eighths).arg(s.space).arg(s.color.isValid() ? s.color.name().mid(1) : QStringLiteral("none"));
        };
        add("T", top);
        add("L", left);
        add("B", bottom);
        add("R", right);
        add("I", between);
        if (fill.isValid()) parts << QStringLiteral("S=") + fill.name().mid(1);
        return parts.join(QLatin1Char(';'));
    }
    static ParaBox parse(const QString &spec)
    {
        ParaBox b;
        for (const QString &part : spec.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
            const QString key = part.section(QLatin1Char('='), 0, 0), value = part.section(QLatin1Char('='), 1);
            if (key == QLatin1String("S")) {
                b.fill = QColor(QLatin1Char('#') + value);
                continue;
            }
            const QStringList f = value.split(QLatin1Char(','));
            if (f.size() < 4) continue;
            BoxSide s;
            s.style = f[0];
            s.eighths = f[1].toInt();
            s.space = f[2].toInt();
            if (f[3] != QLatin1String("none")) s.color = QColor(QLatin1Char('#') + f[3]);
            if (key == QLatin1String("T")) b.top = s;
            else if (key == QLatin1String("L")) b.left = s;
            else if (key == QLatin1String("B")) b.bottom = s;
            else if (key == QLatin1String("R")) b.right = s;
            else if (key == QLatin1String("I")) b.between = s;
        }
        return b;
    }
};
// Whether text of the automatic color is white on this fill: it is dark (its brightness, by the weights of a gray picture of it, is under a quarter of the range). A fill that
// is none, or clear, is not.
inline bool isDarkFill(const QColor &fill) { return fill.isValid() && fill.alpha() > 0 && 0.299 * fill.red() + 0.587 * fill.green() + 0.114 * fill.blue() < 64; }

// A slide paragraph's space before (or after) as a share of its line, 0 when it has none in force. The share a file gave counts while the
// margin is still the points it came to (to the hundredth of a point that the Paragraph dialog shows it in, so pressing OK there changes
// nothing): a margin set to something else since ends it, and the text changing size doesn't.
inline double spaceShareOf(const QTextBlockFormat &bf, bool before)
{
    const double share = bf.doubleProperty(before ? SpaceBeforeShare : SpaceAfterShare);
    const double margin = before ? bf.topMargin() : bf.bottomMargin(), from = bf.doubleProperty(before ? SpaceBeforeFrom : SpaceAfterFrom);
    return share > 0 && std::isfinite(share) && std::abs(margin - from) < 0.0051 ? share : 0.0;
}

// Copies every property of `from` onto `to`. QTextFormat::properties()
// builds a new map on each call, so a loop must walk one copy of it: begin()
// of one call and end() of another belong to two maps (and the first is
// gone by then).
inline void setProperties(QTextFormat &to, const QTextFormat &from)
{
    const QMap<int, QVariant> props = from.properties();
    for (auto it = props.cbegin(); it != props.cend(); ++it) to.setProperty(it.key(), it.value());
}

// The properties of a run or a paragraph that were set by hand rather than taken from its style (tp::DirectProps): a change to the style does not reach them.
inline bool isBookkeeping(int key) { return key == StyleName || key == CharStyle || key == DirectProps; }
inline QSet<int> directOf(const QTextFormat &f)
{
    QSet<int> out;
    const QString s = f.stringProperty(DirectProps);
    if (s.isEmpty()) return out;
    for (const QStringView part : QStringView(s).split(QLatin1Char(','), Qt::SkipEmptyParts)) out.insert(part.toInt());
    return out;
}
inline void setDirectOf(QTextFormat &f, const QSet<int> &keys)
{
    if (keys.isEmpty()) {
        f.clearProperty(DirectProps);
        return;
    }
    QList<int> sorted(keys.cbegin(), keys.cend());
    std::sort(sorted.begin(), sorted.end());
    QString s = QStringLiteral(",");
    for (int k : sorted) s += QString::number(k) + QLatin1Char(',');
    f.setProperty(DirectProps, s);
}
// Adds the properties `what` sets to the format's hand-set ones; whether that changed anything.
inline bool addDirect(QTextFormat &f, const QTextFormat &what)
{
    QSet<int> keys = directOf(f);
    const int before = int(keys.size());
    const QMap<int, QVariant> props = what.properties();
    for (auto it = props.cbegin(); it != props.cend(); ++it)
        if (!isBookkeeping(it.key())) keys.insert(it.key());
    if (keys.size() == before) return false;
    setDirectOf(f, keys);
    return true;
}
// Adds the properties whose values differ between the two formats.
inline void addDirectDiff(QTextFormat &after, const QTextFormat &before)
{
    const QMap<int, QVariant> a = after.properties(), b = before.properties();
    QSet<int> keys = directOf(after);
    for (auto it = a.cbegin(); it != a.cend(); ++it)
        if (!isBookkeeping(it.key()) && b.value(it.key()) != it.value()) keys.insert(it.key());
    for (auto it = b.cbegin(); it != b.cend(); ++it)
        if (!isBookkeeping(it.key()) && !a.contains(it.key())) keys.insert(it.key());
    setDirectOf(after, keys);
}
// Takes the properties out of the hand-set ones (a style applied over them, or the property cleared).
inline bool removeDirect(QTextFormat &f, const QSet<int> &gone)
{
    QSet<int> keys = directOf(f);
    const int before = int(keys.size());
    keys.subtract(gone);
    if (keys.size() == before) return false;
    setDirectOf(f, keys);
    return true;
}
inline QSet<int> keysOf(const QTextFormat &f)
{
    QSet<int> out;
    const QMap<int, QVariant> props = f.properties();
    for (auto it = props.cbegin(); it != props.cend(); ++it)
        if (!isBookkeeping(it.key())) out.insert(it.key());
    return out;
}

// Publisher's two kinds of letter spacing. Tracking is a percentage (100
// normal); older files kept it as Qt percentage spacing. Kerning is space in
// points added after each letter, kept as Qt absolute spacing.
inline double trackingOf(const QTextCharFormat &f)
{
    if (f.hasProperty(Tracking)) return f.property(Tracking).toDouble();
    if (f.hasProperty(QTextFormat::FontLetterSpacing) && f.fontLetterSpacingType() == QFont::PercentageSpacing) return f.fontLetterSpacing();
    return 100;
}
inline double kerningOf(const QTextCharFormat &f)
{
    return f.hasProperty(QTextFormat::FontLetterSpacing) && f.fontLetterSpacingType() == QFont::AbsoluteSpacing ? f.fontLetterSpacing() : 0;
}

} // namespace jp::tp
