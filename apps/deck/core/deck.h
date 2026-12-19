#pragma once
// Presentations on the shared page model (libs/page). Each slide is a Page,
// each slide layout a MasterPage whose base is its slide master, and each
// placeholder a text box whose role is "ph:<type>" or "ph:<type>:<index>"
// with the type named as presentation files name it ("title", "ctrTitle",
// "subTitle", "body", "obj", "pic", "dt", "ftr", "sldNum"). A layout's and a
// slide master's placeholders are prompts that new slides copy; they never
// show on the slides themselves. The masters say which they are in their
// props ("kind": "master" or "layout", a layout's "type" as files name it:
// "title", "obj", "secHead", "twoObj", "twoTxTwoObj", "titleOnly", "blank",
// "objTx", "picTx"). The theme is the document's appData "theme".

#include "core/document.h"
#include "ole/embedobj.h"

#include <QColor>
#include <QJsonArray>
#include <QSet>
#include <functional>
#include <QString>
#include <QVector>

namespace jp::deck {

// The gray of a new presentation's footers (date, footer text, slide number): its dark 1 this many percent toward white; the gray of the text of a
// Section Header is `kSectionTint`. Files made before footers were darkened to read (4.5 to 1 on white) have them at 45 percent.
constexpr int kFooterTint = 30, kSectionTint = 40, kOldFooterTint = 45;

// 16:9 slides, 13.333 by 7.5 inches.
constexpr double kSlideWidth = 960, kSlideHeight = 540;
// 4:3 slides, 10 by 7.5 inches.
constexpr double kStandardWidth = 720, kStandardHeight = 540;

// The colors and fonts a presentation's slides draw with.
struct DeckTheme {
    QString name;
    // dark 1, light 1, dark 2, light 2, accents 1-6, hyperlink, followed
    QColor colors[12];
    QString headingFont, bodyFont;
    QJsonObject toJson() const;
    static DeckTheme fromJson(const QJsonObject &o);
};
DeckTheme defaultTheme();
DeckTheme themeOf(const Document &d);
void setTheme(Document &d, const DeckTheme &t);

// "ph:title" -> "title"; "" when the item isn't a placeholder.
QString placeholderType(const Item &it);
QString placeholderRole(const QString &type, qint64 index = 0);
// What an empty placeholder of that type says on screen.
QString promptFor(const QString &type);

bool isSlideMaster(const MasterPage &m);
bool isLayout(const MasterPage &m);
QString layoutType(const MasterPage &m);
// The layouts, in the order the New Slide gallery lists them: of the slide
// master `masterId`, or of every master.
QVector<MasterPage *> layouts(const Document &d, const QString &masterId = QString());
MasterPage *layoutOfType(const Document &d, const QString &type, const QString &masterId = QString());
// How the layout galleries name a layout: its type, or, when an earlier layout of its slide master has the same type (custom layouts all
// have), "id:" and its id. And the layout a key names, among the layouts of `masterId` (or of every master).
QString layoutKey(const Document &d, const MasterPage &layout);
MasterPage *layoutByKey(const Document &d, const QString &key, const QString &masterId = QString());
// The slide master under slide `slide` (its layout's base), or "".
QString slideMasterOf(const Document &d, int slide);

// A new presentation: 16:9 slides, the default theme, a slide master with
// the nine standard layouts, and one Title Slide.
std::unique_ptr<Document> newPresentation();
// A new slide master with the nine standard layouts, in the presentation's theme and for its slide size, after the slide master
// `after` and its layouts (a layout names its slide master); the end when `after` names none. Their names are free ones.
MasterPage *addSlideMaster(Document &d, const QString &after = QString());
// A new layout, "Custom Layout", of the slide master `masterId` after the layout `after` (the master's last when none): a title and the
// date, footer, and slide number in the places the slide master has for them. Null if `masterId` is no slide master.
MasterPage *addLayout(Document &d, const QString &masterId, const QString &after = QString());
// A master's placeholder of that type ("title", "body", "dt", "ftr", or "sldNum") as a new presentation has it, for the slide size: null
// for any other type.
ItemPtr standardPlaceholder(Document &d, const QString &type);
// The place of `layout` that a slide's placeholder stands in, as applyLayout finds it: the same type and number, else the first of its family
// (text, content, and subtitle places are one family; so are a title and a centered title) that `taken` does not hold already, which then holds it.
// Null when there is none.
Item *matchPlaceholder(const MasterPage &layout, const Item &placeholder, QSet<const Item *> &taken);
// A copy of a layout's or a slide master's placeholder; with `empty`, its text is gone and its formatting kept for what is typed.
ItemPtr copyPlaceholder(Document &d, const Item &place, bool empty);

// A presentation saved with no slides (a template can be) gets one, as a
// new presentation starts: a Title Slide, or the first layout or master it
// has. False if it has neither.
bool ensureASlide(Document &d);

// Adds a slide with `layout` at `at` (-1: at the end): copies of the
// layout's title, body, and other content placeholders, empty, with their
// formatting and prompts (the date, footer, and slide number only when the
// slide shows them), and an empty notes page. Returns its index.
int addSlide(Document &d, const MasterPage &layout, int at = -1);
// A copy of slide `index` right after it, notes included: its objects keep
// their shape numbers, so its animations and charts stay theirs. Returns its index.
int duplicateSlide(Document &d, int index, int *workbooksLeft = nullptr, int *notesLeft = nullptr);

// What the notes pages of a presentation may carry through a save untouched (the pictures and other shapes that are not shown, in each page's props under "notesKept"): the sample decks'
// notes pages hold a handful of shapes and parts in all, so these are far above real files. They are the presentation's own budget, apart from the one that slides' tables and charts use.
constexpr int kMaxNotesShapes = 20000, kMaxNotesParts = 5000;
constexpr qint64 kMaxNotesBytes = 64 << 20, kMaxNotesNodes = 150000;
// What the notes pages of `d` carry now: shapes, parts, and bytes of both.
struct NotesKeptTotals {
    int shapes = 0, parts = 0;
    qint64 bytes = 0;
};
NotesKeptTotals notesKeptIn(const Document &d);
NotesKeptTotals notesKeptOf(const Page &page);
// A page that is about to join `d` (a copy, or a slide from another presentation) carries no notes shapes if they would take `d` past the budget: true if they were taken off.
bool limitNotesKeptOn(const Document &d, Page &page);
// What a copy that carried no notes shapes says.
QString notesShapesNotCopiedSentence();

// What the embedded objects of the presentation's slides and masters (kept in each page's "charts") come to, taken in as a budget: their packages and their pictures. `leave` is the picture
// whose object a new one takes the place of, which is not counted. False if they are over the caps already.
bool objectBudgetOf(const Document &d, const QString &leave, office::ole::ObjectBudget *budget);
// Takes out of `charts` (a page's entries, for the copy `items` of a page of `d` that is not in it yet) the objects the caps do not take in on top of what `d` holds: the copy keeps their
// pictures only.
void keepObjectsThatFit(const Document &d, const ItemList &items, QJsonArray *charts);
// Gives the slide another layout: its placeholders take the new layout's
// places and formatting by type (title to title, body to body...), the text
// staying; placeholders the new layout has no place for stay where they were.
void applyLayout(Document &d, Page &slide, const MasterPage &layout);
// What followLook set from the other look.
struct Following {
    bool color = false, family = false;
};
// Text that looked as one placeholder's text said looks as another's says: of the font, size, weight, slant, capitals, and color of `cf`, each
// that was as `was` has it (or as it has none) becomes as `now` has it (or none). `cf` says which of the colors and fonts it set.
Following followLook(QTextCharFormat &cf, const QTextCharFormat &was, const QTextCharFormat &now);

// The text of a slide's placeholder `t` takes the look of the layout `to` has for it where it had that of the layout `from` had (either may be
// null: then nothing is followed): paragraph by paragraph, by their levels, each one's list (bullet, font, color, size), indent, spacing, and
// alignment where they were the old paragraph's, and its text's font, size, weight, slant, capitals, and color that were. After each run
// (and each paragraph's end) has what it followed, `rest` is called with the run's format and what was followed, to change what wasn't; it says
// whether it changed anything.
void followLayout(Document &d, TextItem &t, const Item *from, const Item *to, const std::function<bool(QTextCharFormat &, const Following &)> &rest);
// A slide's placeholders that have nothing in them take the list of their layout's paragraph for their level, as a new slide's do (a file
// leaves an empty paragraph out of its list), so that what is typed in them has its bullets. Nothing else about them changes.
void inheritLayoutLists(Document &d);
// Whether the layout of the slide that `placeholder` is on has a list in the place it has for it: the levels of a slide's text then have bullets
// of their own to take (changeListLevel).
bool layoutHasList(const Document &d, const Item &placeholder);
// The paragraphs `first` to `last` (counted from 0) of the text of `placeholder`, a placeholder on a slide, go `dir` levels in (or out, when
// negative): each takes the layout's paragraph of its new level (the deepest the layout has, indented as far again for each level past it): its
// list (bullet character, font, color, and size), indent, and spacing, and its text that looked as the old level's does the same. Nothing
// changes, and it says so, when the layout has no list for the placeholder.
bool changeListLevel(Document &d, const Item &placeholder, int first, int last, int dir);
// Puts the slide's placeholders back where its layout has them.
void resetSlide(Document &d, Page &slide);

QString notesText(const Document &d, const Page &slide);

// The sizes to choose from, besides a custom one: the name each goes by in setup.sizeName ("Standard" for 4:3, "Widescreen" for 16:9, "Letter Paper", "A4 Paper",
// "On-screen Show (16:10)", "Banner"...), its key for an action, the type a presentation file names it by (empty for the two that need none), and its size in points,
// landscape (a portrait slide is the same turned).
struct SlideSizePreset {
    QString name, key, type;
    QSizeF size;
};
const QVector<SlideSizePreset> &slideSizePresets();
// The sizes of the presets in points (the sizes a printer's own paper is told apart from).
QList<QSizeF> slideSizeStandardList();
// The name a slide size goes by in setup.sizeName: that of the preset it is (as wide and as tall to a quarter of a point), or "Custom".
QString slideSizeName(const QSizeF &size);
// Gives every slide, layout, and the slide master another size, as Ensure
// Fit does: text sizes and outline weights scale by the smaller of the
// width's and the height's ratio; the layouts, the master,
// and the placeholders on slides stretch to the new shape; the other objects
// on slides keep their shape, scaled by that ratio and centered. Ruler guides
// keep their share of the slide. Notes keep their text sizes.
// With `scale` false the slides only change their size: no object is moved or scaled, so what lies beyond a smaller slide's edge stays where it was.
void setSlideSize(Document &d, const QSizeF &size, bool scale = true);
// The same for one slide, layout, or slide master that was made for slides of
// size `from` and now stands in a presentation of size `to` (a copy brought
// from another one): `slide` for a slide, whose other objects keep their
// shape, else everything stretches to the new shape. With `keepSquares`, what
// is a square on a master (a circle, a square, a corner triangle) is not
// stretched: it scales by the smaller ratio about the middle of where
// stretching puts it, and keeps to the edge of the slide it was on.
void fitPageToSize(Document &d, PageBase &page, const QSizeF &from, const QSizeF &to, bool slide, bool keepSquares = false);

// What Header & Footer shows on slides: the date (as the field that keeps
// it current), the slide number, and a line of footer text, each in the
// placeholder its layout has for it.
struct FooterOptions {
    bool date = false, slideNumber = false, footer = false;
    QString footerText;
    // The date shows as the field that keeps it current ("date", or the field's code, say "datetime:M/d/yyyy", in `dateCode`); a fixed date is
    // the text it is, in `dateText`.
    QString dateText, dateCode;
    // The date, or the number, is the text typed in the place that its slide's own layout has for it (a .ppt's master holds "Page 3 of 12" or a
    // line of its own in its date place): each slide gets the text its layout has, so that each master's stays its own. U+FFFC stands for the
    // field in a text; the number's, and this date's, are `numberText` and `dateText` as they are made for a layout, and aren't kept.
    QString numberText;
    bool dateFromMaster = false, numberFromMaster = false;
    bool skipTitleSlide = false;   // not on slides whose layout is Title Slide
    bool any() const { return date || slideNumber || footer; }
    // Whether a slide with this layout type shows the placeholder of that type ("dt", "ftr", "sldNum").
    bool shows(const QString &placeholderType, const QString &layoutType) const;
    QJsonObject toJson() const;
    static FooterOptions fromJson(const QJsonObject &o);
};
// Where the slide number goes on the slides: left, center, or right, at the top or the bottom. It is the place of the slide master's slide-number placeholder (the first
// master's), which the layouts' and the slides' follow.
enum class NumberAcross { Left, Center, Right };
enum class NumberDown { Top, Bottom };
struct SlideNumberPlace {
    NumberAcross across = NumberAcross::Right;
    NumberDown down = NumberDown::Bottom;
    bool operator==(const SlideNumberPlace &o) const { return across == o.across && down == o.down; }
};
SlideNumberPlace slideNumberPlace(const Document &d);
// Moves the slide-number placeholder of every slide master, layout, and slide to the place (its size and its distance from the edges stay, and its number is set to that side).
void setSlideNumberPlace(Document &d, const SlideNumberPlace &place);
// What the presentation says: its appData "footerOptions", or, when only
// appData "footers" is on, all three.
FooterOptions footerOptions(const Document &d);
// Gives `only`, or every slide (and new ones, through appData), the
// placeholders the options want, with the date, number, and text in them,
// and takes away the ones they don't.
void applyFooters(Document &d, const FooterOptions &o, Page *only = nullptr);
// Gives a slide the placeholders the options want that it doesn't have, where its layout has the place for them, with the date, number, and text
// in them. The ones the slide has are left as they are, and none is taken away.
void addMissingFooters(Document &d, const FooterOptions &o, Page &slide);
// The text the footer place of a slide's layout (or its master) holds: empty when it has no footer place, or none in it.
QString layoutFooterText(const Document &d, const Page &slide);
// The text typed in the place of that type ("dt", "sldNum") of a layout (or its master), with U+FFFC where it holds a field (the code of the first
// is given in `fieldCode`), cut at a thousand letters; empty when it has no such place, none in it, or only the field (the program's own date or
// number, not text).
QString layoutTypedText(const Document &d, const MasterPage &layout, const QString &type, QString *fieldCode = nullptr);

// A solid background for one slide; for all of them, the slide master's,
// with the slides' and layouts' own cleared so they follow it.
void setSlideBackground(Page &slide, const QColor &color);
void setAllBackgrounds(Document &d, const QColor &color);
// The same for any fill: gradient (linear or radial, with its stops), picture, or pattern as well as solid.
void setSlideBackground(Page &slide, const Fill &fill);
void setAllBackgrounds(Document &d, const Fill &fill);
// Reset Background: a slide's own background goes, so it shows its layout's (or the master's); for all, every slide's and layout's own goes and the slide
// masters keep theirs.
void resetSlideBackground(Page &slide);
void resetAllBackgrounds(Document &d);

// Whether the notes pages stand upright (the default) or lie on their side; the choice turns the notes page size, which presentation files keep (notesSz,
// the notes page's layout).
bool notesArePortrait(const Document &d);
void setNotesPortrait(Document &d, bool portrait);

} // namespace jp::deck
