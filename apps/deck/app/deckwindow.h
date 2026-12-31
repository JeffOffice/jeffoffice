#pragma once
// JeffDeck's main window: the ribbon, the slide thumbnails, the slide being
// edited with its notes below, and the status bar.

#include "app/appwindow.h"
#include <array>
#include "app/compatdialog.h"
#include "app/lossywarning.h"
#include "app/missingfonts.h"
#include "app/packandgo.h"
#include "app/filetasks.h"
#include "app/formatpane.h"
#include "app/recovery.h"
#include "app/infopage.h"
#include "app/pageaccesspane.h"
#include "app/pageselectionpane.h"
#include "app/pdfprotection.h"
#include "app/versionstore.h"
#include "core/gridview.h"
#include "core/themes.h"
#include "office/packageprops.h"
#include "office/themelib.h"
#include "app/slideshow.h"
#include "app/objects.h"
#include "app/objectsdialog.h"
#include "app/pastedefaults.h"
#include "app/pasteoffer.h"

#include <optional>
#include <QHash>
#include <QKeySequence>
#include <QPointer>
#include <QPrinter>
#include <QSet>
#include <QTimer>
#include <atomic>
#include <functional>
#include <memory>

class QCheckBox;
class QDockWidget;
class QLabel;
class QMenu;
class QTextCharFormat;
class QSlider;
class QSplitter;
class QStackedWidget;

namespace jp {

namespace deck {
struct DeckComparison;
}
class DeckReviewPane;
class SplitMover;
class AnimationPane;
class ColorButton;
class ChartActions;
class ColorRef;
class Document;
class CommentsPane;
class DeckCanvas;
class DeckFileScreen;
class Editor;
class RemoveBackgroundProgress;
class DeckFindPane;
class FontCombo;
struct GalleryItem;
class HelpView;
class MeasureSpin;
class TableItem;
struct TableStyles;
class HelpWindow;
class MasterPane;
class NotesPageView;
class NotesPane;
class OnlinePicturesPane;
class OutlineView;
class Ribbon;
class ReusePane;
struct RibbonParts;
class SizeCombo;
class SlideSorter;
class SlidesPane;

namespace deck {
enum class PlaceholderKind;
struct ColorSet;
struct FontSet;
struct FooterOptions;
struct SlidePicturesOptions;
struct PicturePresentationOptions;
struct MasterParts;
struct MediaPlay;
struct OutputOptions;
struct Outline;
}
namespace recovery {
struct Recovered;
}

class PageSheetVisit;

class DeckWindow : public AppWindow {
    Q_OBJECT
public:
    explicit DeckWindow(QWidget *parent = nullptr);
    ~DeckWindow() override;

    QAction *act(const QString &id) const override;
    QStringList actionIds() const override;
    Ribbon *ribbon() const override { return m_ribbon; }
    Editor *editor() const { return m_ed; }
    RemoveBackgroundProgress *removeBackgroundProgress() const { return m_removeProgress; }
    // The fonts of the presentation that this computer lacks (the bar after a presentation opens): where each is used, and how one is replaced in the file.
    jp::MissingFontsHost missingFontsHost();
    DeckCanvas *canvas() const { return m_canvas; }
    static QVector<PasteDefaultRow> pasteDefaultRows();   // Set Default Paste: the ways of pasting and the forms of each
    SlidesPane *slidesPane() const { return m_slides; }
    // Brings the commands up to date with the selection at once (the window does it a moment after a change; a test does not wait for the moment).
    void refreshNow() { refreshUi(); }
    static int actionSweeps() { return s_actionSweeps; }   // times refreshUi() went through every command (for the tests)
    NotesPane *notesPane() const { return m_notes; }
    CommentsPane *commentsPane() const { return m_comments; }
    SlideShow *slideShow() const { return m_show; }
    SlideSorter *slideSorter() const { return m_sorter; }
    // The slides selected in the Slide Sorter; anywhere else, the slide being edited.
    QList<int> selectedSlides() const;
    // Print > Header & Footer: the date, header, footer, and page number of notes pages and handouts (one choice for both).
    void showPrintHeaderFooter();
    OutlineView *outlineView() const { return m_outline; }
    // The Reuse Slides pane on the right, once it has been opened (Reuse
    // Slides on the New Slide menu): a click on one of its slides puts a copy
    // after the slide being edited, as one step that undoes.
    ReusePane *reusePane() const { return m_reuse; }
    void showReusePane();
    void reuseSlide(int slide, bool keepFormatting);
    // Slides from Outline (deckwindow_outline.cpp): the slides a text, Markdown, rich text, or .docx outline makes, after the current slide, as one step that undoes.
    // The file is read on a thread of its own, with nothing of the window held (the window can be closed meanwhile: the read is stopped); the slides come in
    // when it ends, and the reason is said to the person if it gives none. False only when this window can't be changed.
    bool insertOutlineFile(const QString &path);
    // For tests: run on the reading thread before it reads, given the flag that closing the window sets.
    void setOutlineReadHold(const std::function<void(const std::atomic<bool> &)> &hold) { m_outlineHold = hold; }
    // Review > Compare (deckwindow_compare.cpp): another presentation is compared with this one, the changes it has are listed in the Reviewing Pane and marked on
    // the slides, and each is accepted into this presentation or rejected (this one kept) as one undo step. The changes not decided are kept in the file.
    // The Compare command asks for the file with compareFileChooser when that is set (a test sets it), else a file dialog.
    std::function<QString()> compareFileChooser;
    // Compares with the presentation at `path`; false, with the reason in `error`, when it can't be read. Replaces a comparison that was going on.
    bool compareWith(const QString &path, QString *error = nullptr);
    DeckReviewPane *reviewPane() const { return m_reviewPane; }
    const deck::DeckComparison *comparison() const { return m_cmp.get(); }
    void showReviewPane(bool on);
    // Accept or reject change `index` of the comparison, all of the pending ones, or go to the next (previous) pending change; each decision is one undo step.
    bool acceptChange(int index);
    bool rejectChange(int index);
    void acceptAllChanges();
    void rejectAllChanges();
    void stepChange(bool forward);
    // The ways to see the slides: Normal (the thumbnails, the slide, and its
    // notes), Outline (the text in the thumbnails' place), the Slide Sorter, and
    // Slide Master view (the slide masters and layouts in the thumbnails' place,
    // the one chosen on the canvas, and the Slide Master tab).
    // Notes Page shows a slide's page the way its notes print (the notes typed on the page); Notes Master and Handout Master edit the layout of the printed notes
    // page and handout (deckwindow_notesmaster.cpp), and Close Master View returns to the view they were opened from.
    enum class View { Normal, Outline, Sorter, Master, NotesPage, NotesMaster, HandoutMaster };
    View view() const { return m_view; }
    static bool borrowsZoom(View view);   // the views that use the zoom controls for their own zoom
    void setView(View view);
    // Reading View: the show played inside this window, with its title bar and status bar, from the view the person came from (deckwindow_views.cpp). Esc, End Show, or
    // choosing another view returns to that view.
    void startReadingView();
    // Ends Reading View as Esc does (the ink question comes next); a show or a view that starts goes through this first.
    void endReadingView();
    bool inReadingView() const { return !m_reading.isNull(); }
    SlideShow *readingShow() const { return m_reading; }
    // Slide Master view (deckwindow_master.cpp). It opens on a slide master or layout (the layout of the slide being edited when none is
    // named), and Close Master View returns to the slide. Each command is one step that undoes. Insert Slide Master and Insert Layout
    // open what they made (after the master or layout being edited) and return its id; Delete says why in `why` when it won't (the
    // master or layout that slides stand on); Preserve is for the master or layout named. Insert Placeholder (on a layout) selects the
    // new placeholder and returns its id, or "" when there is no layout open.
    MasterPane *masterPane() const { return m_masterPane; }
    NotesPageView *notesPageView() const { return m_notesPage; }
    void editMasters(const QString &page = QString());
    void closeMasters();
    QString insertSlideMaster();
    QString insertLayout();
    bool deleteMasterPage(const QString &id, QString *why = nullptr);
    void renameMasterPage(const QString &id, const QString &name);
    void setPreserve(const QString &id, bool on);
    QString insertPlaceholder(deck::PlaceholderKind kind);
    void setLayoutTitle(bool on);
    void setLayoutFooters(bool on);
    void setMasterParts(const deck::MasterParts &parts);
    // Hide Background Graphics: on the layout being edited, or, outside Slide Master view, on the slide being edited. The pictures and shapes of
    // the slide masters under it stop showing.
    void hideBackgroundGraphics(bool hide);
    // What Delete says when it won't take the page away: the message box, unless this stands in for it (tests).
    void setMasterNotice(const std::function<void(const QString &)> &tell) { m_masterNotice = tell; }
    // The Animation Pane on the right (Animations tab > Animation Pane), with the effects of the slide being edited; the
    // numbers by the shapes show while it, or the tab, does (deckwindow_animations.cpp).
    AnimationPane *animationPane() const { return m_animPane; }
    void showAnimationPane(bool on = true);
    // The Format Shape pane on the right (Shape Format tab > Format Pane, Format Shape on the slide's right-click menu, Ctrl+1): the fill and line,
    // effects, size and position, text options, picture, and alt text of what is selected. It is open or shut as the person left it, in this window and
    // the next (deckwindow_format.cpp). formatSelection opens it on a page (Ctrl+1 on a picture opens the Picture page) and puts the keyboard on its tabs.
    FormatPane *formatPane() const { return m_formatPane; }
    QDockWidget *formatDock() const { return m_formatDock; }
    void showFormatPane(bool on = true);
    void formatSelection(FormatPane::Tab tab);
    // Shape Format > Change Shape: gives the shapes selected another geometry of Insert > Shapes, keeping their text and look (one step).
    // False for an id the shape library doesn't have, or when no shape is selected.
    bool changeShape(const QString &shapeId);
    // Shape Format > Shape Styles: the gallery's tiles (each the shape a style gives, drawn as the slide draws it, on the theme of the slide master
    // being edited), and the style with that id given to the shapes selected (one step). False for an id there is none of, or when nothing
    // selected takes a style.
    QVector<GalleryItem> shapeStyleItems() const;
    bool applyShapeStyle(const QString &styleId);
    // Shape Format > Text Art Styles: the gallery is Insert > Text Art's styles. One gives the words selected (the words of the shapes selected, or
    // those being edited) its fill, outline, and shadow, and Text Art selected the whole style but for its words (one step). False for an id there is
    // none of, or when nothing selected has letters to change.
    QVector<GalleryItem> textArtStyleItems() const;
    bool applyTextStyle(const QString &styleId);
    // What the ribbon file named that the window doesn't have (empty when
    // the ribbon built cleanly).
    QString ribbonErrors() const { return m_ribbonErrors; }

    // A new slide after the current one, with the layout of that type ("" for
    // the current slide's layout, or Title and Content after a title slide).
    void newSlide(const QString &layoutType = QString());
    void duplicateSlide();
    // Whole slides on the clipboard (app/slideclipboard.h): the selected slides of the Slide Sorter when it shows, else the current slide.
    void copySlides();
    void cutSlides();
    void pasteSlides(bool keepFormatting);
    bool slideListFocused() const;
    void deleteSlide();
    void toggleHidden();
    // Comments: the pane beside the slide and the markers on it, together.
    void showComments(bool on);
    // A new comment on the slide: asks who is writing the first time, and opens the box to type it in.
    void newComment();
    // Sections (deckwindow_sections.cpp), each one step that undoes. A section
    // is named by its index, -1 for the one the slide being edited is in.
    // Add Section starts one at that slide (-1: the slide being edited);
    // Rename asks for the name; moving takes the section's slides along (by -1
    // up, 1 down); Remove Section & Slides keeps at least one slide.
    void addSection(int before = -1);
    void renameSection(int section = -1);
    void removeSection(int section = -1);
    void removeSectionAndSlides(int section = -1);
    void moveSection(int section, int by);
    void removeAllSections();
    void setLayout(const QString &layoutType);
    void resetSlide();
    // Gives the slides another size, everything on them scaled to fit (as
    // one step that undoes).
    // `notes` 1 or 0 sets the notes pages upright or on their side in the same step; -1 leaves them.
    void setSlideSize(const QSizeF &size, bool scale = true, int notes = -1, std::optional<int> first = std::nullopt);
    // A solid background for the slide being edited, or for all of them.
    void setBackground(const QColor &color, bool all);
    void setBackground(const Fill &fill, bool all);
    // Reset Background: the selected slides (every slide and layout with `all`) show their layout's background again.
    void resetBackground(bool all);
    // Header & Footer for the slide being edited, or for all of them.
    void applyFooters(const deck::FooterOptions &options, bool all);
    // Design > Themes and Variants (deckwindow_design.cpp), each one step that undoes. A theme is one of the built-in ones (by number) or
    // the one a presentation file has, for every slide or for the selected ones (the slides selected in the Slide Sorter, else the slide
    // being edited, who get a slide master of their own). The file is any the program opens; false, with the reason shown, if it can't
    // be used. A variant (by number, in variantsOf), colors, fonts, and background styles apply to the whole presentation.
    void applyTheme(int theme, bool allSlides);
    bool applyThemeFile(const QString &path, bool allSlides);
    void browseForTheme(bool allSlides = true);
    // Save Current Theme: the first slide master's theme (its colors, fonts, and the effect styles of its part) written as a .thmx file; false, with the reason shown, if it can't be written. The
    // other way is Browse for Themes: a .thmx file (or a document's theme part) gives its colors and fonts, as one step.
    bool saveThemeFile(const QString &path);
    void saveCurrentTheme();
    // Reset to the template's theme: the colors and fonts the presentation had when it was opened or made (one step); false if it has them already.
    bool resetTheme();
    // Whether the presentation's colors and fonts differ from those it was opened with.
    bool themeChanged() const;
    // Theme colors and fonts of the Colors and Fonts galleries, chosen from a menu or made in Create New.
    void chooseThemeColors(const office::ThemeColors &colors);
    void chooseThemeFonts(const office::ThemeFonts &fonts);
    void chooseThemeEffects(const office::ThemeEffects &effects);
    office::ThemeEffects ownEffectsSample() const;   // the file's own list that the gallery offers (the first master's that is not one of ours), or none
    void chooseVariant(int variant);
    void chooseColors(const deck::ColorSet &colors);
    void chooseFonts(const deck::FontSet &fonts);
    void chooseBackgroundStyle(int style);
    // A picture from a file, centered on the slide (or with its corner at `at`
    // when that isn't negative) and selected. False when the file can't be
    // read as a picture. With `altText` the picture has it for screen readers;
    // with `credit` a line of small text under it names its author (all one step).
    bool insertPicture(const QString &path, const QPointF &at = QPointF(-1, -1), const QString &altText = QString(), const QString &credit = QString());
    // Icons by name (the bundled ones), each put on the slide as an SVG picture an inch square in the
    // theme's text color, side by side across the middle, selected, as one step that undoes. A name that is
    // no icon is left out. (deckwindow_insert.cpp)
    void insertIcons(const QStringList &names);
    // A Text Art in a style of the Text Art gallery, in the middle of the slide and selected, and the box that
    // asks for its words, with the old ones selected so that typing replaces them. (deckwindow_insert.cpp)
    void insertTextArt(const QString &styleId);
    // Insert > Equation: an equation typed in a line, put in the middle of the slide and selected (one step that undoes). False, with a note in the status
    // bar, for a line that makes none. editEquation changes the line of the equation `id` (one step); a double click on an equation, or the command with
    // one selected, opens the shared editor on it. (deckwindow_equation.cpp)
    bool insertEquation(const QString &linear);
    bool insertEquationMarkup(const QByteArray &markup);   // a person's own equation, from the gallery
    bool editEquation(QString id);   // (by value: `id` is often an item's own id, and an edit replaces that item, Nov 17)
    void insertEquationDialog();
    // The Online Pictures pane on the right (Insert > Pictures > Online Pictures), once it has been opened: a
    // picture chosen in it is put on the slide, with its credit under it when asked.
    OnlinePicturesPane *onlinePictures() const { return m_online; }
    // Objects of other apps (Insert > Object, Paste Special, the list in File > Info). The program that edits an object, and how it is opened, is the window's own EmbeddedEdit (tests give it an
    // opener of their own); the box that asks where an object comes from is the shared one unless this stands in for it (tests).
    EmbeddedEdit *objectEditor();
    // A worksheet object is edited in place on the slide (a double click, or Enter on the selected object); one in another program's form, or over the limits of a page, in JeffCrunch as before (the
    // Objects list's Open always opens it there). The visit is one undo step.
    PageSheetVisit *sheetVisit();
    bool activateObject(const QString &itemId);
    void setObjectSourceAsker(const std::function<bool(objects::Source, bool, objects::SourceChoice *)> &asker) { m_objectAsker = asker; }
    bool insertObjectFrom(objects::Source source, const QString &path, const QString &detail);
    bool insertObjectFromCopy();
    // Insert > Worksheet: a new blank worksheet that shows this many columns and rows, in the middle of the slide, and the visit that lets the person type in it begins at once (two steps of Undo: the insert, then the visit).
    bool insertWorksheet(int columns, int rows);
    // True, after saying why, when a worksheet can't be put in now: the document is read-only, or a slide master or layout is being edited (a worksheet on one could not be edited).
    bool refuseWorksheetHere();
    void insertObjectFromAsk(objects::Source source);
    // Opens the object that is the picture `itemId` in its own app; each save there comes back as one step.
    bool editObject(const QString &itemId);
    void showObjects();
    void showOnlinePictures();
    // A table of that size, centered on the slide, with its first cell ready to type in.
    void insertTable(int rows, int columns);
    // The Table Design and Table Layout tabs (deckwindow_table.cpp), each one step that undoes. A style is one of the Table Styles gallery's, by
    // its id: the selected table takes its look, whatever it was shaded or lined with before. Shading colors the selected cells (or the
    // cell the cursor is in, or with the table selected every cell).
    void applyTableStyle(const QString &styleId);
    TableStyles tableStylesNow() const;   // the theme's colors and the file's table styles, for the Accessibility Checker's fix
    void setCellShading(const ColorRef &color);
    // The Picture Format tab's Crop to Shape (deckwindow_picture.cpp), for the selected pictures: a shape's id, as the Shapes gallery has it.
    void cropPictureToShape(const QString &shape);
    // Picture Format > Change Picture: the selected picture shows the picture of `path` (asked for when empty), keeping its size, place, crop, and formatting;
    // one step. False when none is chosen or the file can't be read as a picture.
    bool changePictureFromFile(const QString &path = QString());
    bool changePictureFromClipboard();   // Change Picture > From Clipboard
    // The color the selected pictures have clear (Set Transparent Color picks it from the window).
    void setPictureTransparentColor(const QColor &color);
    // Set Transparent Color at a click (in the window's coordinates): the color is that of the picture's own pixel there, from the picture as it was put in, not from what is
    // drawn (zoom, recoloring, and smoothing change that). False, with a word in the status bar, when the click is not on a selected picture.
    bool setTransparentColorAt(const QPoint &windowPoint);
    // A movie ("video") or a sound ("audio") from a file, put on the slide as the presentation program does: kept in the
    // presentation, with its first picture as the poster and the timing that plays it in the click sequence. False, with
    // the reason shown, when the file can't be put on the slide. (deckwindow_media.cpp)
    bool insertMedia(const QString &path, const QString &kind = QString());
    // A sound for an animation effect: the file (asked for when `path` is empty) is checked, kept in the presentation, and named in `anim`; false when none is.
    bool chooseEffectSound(deck::Anim *anim, const QString &path = QString());
    // Names the file a sound is taken from in place of asking the person (a test's way of picking one; no picker, or an empty name, asks).
    void setSoundFilePicker(const std::function<QString()> &picker) { m_soundFilePicker = picker; }
    // Captions for the selected video: a WebVTT file read as the track for a language (one step of Undo), and a language's track (or all of them, with `all`) taken out.
    bool insertCaptions(const QString &path, const QString &language);
    bool removeCaptions(const QString &language, bool all = false);
    // Changes how the selected movie or sound plays, as one step that undoes (the Playback tab's boxes).
    // `fileLength` is how long the whole file lasts, in milliseconds, when the change knows it (a trim does).
    void editMedia(const QString &label, const std::function<void(deck::MediaPlay &)> &change, qint64 fileLength = 0);
    // Plays the selected movie or sound on the slide, or pauses it.
    void playMedia();
    // Starts the slide show at `slide` (0 is the first), with every slide in
    // play from there; the rest of how it goes is what the presentation is set
    // up for (Set Up Slide Show).
    void startShow(int slide);
    // The Slide Show tab (deckwindow_show.cpp). From Beginning plays the slides
    // the show is set up for. Set Up Slide Show and Custom Shows ask in dialogs
    // and are each one step that undoes; a custom show plays by its id.
    // Rehearse Timings plays the show with the timing bar. What a show leaves
    // behind is asked about when it ends: ink (kept as freeform lines on the
    // slides) and the new times (kept as each slide's After, with Use Timings on).
    void startShowFromBeginning();
    void startCustomShow(qint64 id);
    void setUpShow();
    void editCustomShows();
    void rehearseTimings();
    // What those questions are asked with, and the notices the show gives (a range
    // of slides past the end): the message box, unless this stands in for it
    // (tests). Given the question, it says whether to keep; a notice's answer is ignored.
    void setShowQuestion(const std::function<bool(const QString &)> &ask) { m_showQuestion = ask; }
    // The right-click menu of the slide (and of Shift+F10 and the Menu key, at the selection): what it offers depends on
    // whether text is being typed in (spelling suggestions, cut, copy, paste, font, paragraph, bullets, numbering, a link),
    // an object is selected (cut, copy, paste, delete, edit text, group, order, alignment of its text, a link), or neither
    // (paste, layout, reset, background, grid and guides, the ruler). Every command is the ribbon's own action, or
    // calls it. Built each time; the caller owns the menu (deckwindow_menu.cpp).
    QMenu *slideContextMenu(QWidget *parent = nullptr);
    // Opens it at a place on the screen, and does nothing while it is already open.
    void showSlideContextMenu(const QPoint &global);
    void saveSelectionAsPicture();
    // Find and Replace (Home > Editing, Ctrl+F and Ctrl+H): the pane on the right, with the cursor in Find what
    // (Ctrl+H as well as Ctrl+F). (deckwindow_find.cpp)
    DeckFindPane *findPane() const { return m_find; }
    void showFindPane(bool replace = false);
    // Replace Fonts: the box that swaps one font the presentation uses for another everywhere (slides, notes, masters, and layouts); one step of Undo.
    void replaceFonts();
    static int replaceThemeFont(Document &d, const QString &key, const QString &to);
    // Opens a presentation file (.pptx, .potx, .ppsx, .ppt, .pps, .pot, .odp, .otp) in this window if it
    // holds a new presentation nobody has touched, else in a window of its
    // own. False, with the reason shown, if the file can't be read.
    // `how`: as it is (the default), read-only, as a copy (an unsaved presentation made from the file; the file is never written), or in a window of its own even if this one holds nothing.
    bool openFile(const QString &path, OpenHow how = OpenHow::Normal);
    // Shows the file dialog and opens what is chosen the way `how` says.
    void browseAndOpen(OpenHow how = OpenHow::Normal);
    void setReadOnly(bool on) override;
    // What a sentence for the person (what Open and Repair left out) is shown with: a message box, unless this stands in for it (tests).
    void setNotifier(const std::function<void(const QString &title, const QString &text)> &notifier) { m_notifier = notifier; }
    // Review > Translate opens the web page of the translation service through this (the browser's own when none is set); a test sets its own.
    void setUrlOpener(const std::function<bool(const QUrl &)> &opener) { m_urlOpener = opener; }
    // Saves to the file the presentation came from, else asks where (Save As).
    // A presentation opened from a template always asks, so the template is
    // not written over. False if nothing was written.
    bool save();
    // Asks for a name and writes the presentation there (.pptx, .potx, or .ppsx).
    bool saveAs();
    // The name Save As offers a presentation with no file: the text of its first slide's title ("Presentation1", the default name, when that is empty or isn't a usable name). A file's own name, or
    // a name the presentation was given, is kept. (The first text of some other box is not used: a slide with no title is one whose name is not known.)
    QString suggestedName() const;
    // Save a Copy: asks for a name as Save As does, writes the presentation there, and goes on with the original (its name and unsaved changes).
    bool saveCopy();
    void runSaveCopy() override { saveCopy(); }
    // Save as Template: asks for a name and puts a template (.potx) made from the presentation in My Templates (File > New); the presentation is as it was.
    bool saveAsTemplate();
    // Writes the file, and the presentation is saved and takes the file's name (not for a copy, which is only written).
    // On failure, says why and leaves the presentation unsaved.
    bool saveTo(const QString &path, bool asCopy = false);
    // A stand-in for the clock a save reads (tests only); an empty function puts the real clock back.
    static void setClockForTests(const std::function<QDateTime()> &clock);
    QStringList odpLosses(const QString &path);   // what an .odp file would leave out, worked out by writing it to memory
    jp::CompatAnswer odpFound(bool tmpl);            // what the writer itself leaves out (a template or not), without the file's own choices
    jp::CompatHost compatHost();
    void checkCompatibility(int format = 0);    // File > Info: the same list, without saving (the shared box, libs/shell/app/compatdialog.h)
    // What Save As asks for a name with: the file dialog, unless this stands
    // in for it (tests). Given the name to suggest and the filter to start on;
    // returns the path chosen, empty for none.
    void setSavePathChooser(const std::function<QString(const QString &suggested, const QString &filter)> &chooser) { m_pathChooser = chooser; }
    // The Info page of the File screen (deckwindow_info.cpp): the presentation's properties, Mark as Final, a password, Inspect Presentation, and Version History. The properties are kept
    // with the presentation (and undone with it) and written to the file's properties when it is saved.
    QWidget *buildInfoPage(QWidget *parent);
    // Review > Check Accessibility: the list of what is hard for some readers to use (a picture or shape with no alt text, a slide with no title), which goes to a problem when it is clicked.
    void showAccessibilityPane();
    PageAccessibilityPane *accessibilityPane() const { return m_accessPane; }
    office::PackageProps properties() const;
    void applyProperties(const office::PackageProps &edited);
    // Takes the personal information out of the properties, and keeps it out (a later change of a property does not name the person again). How many names were there.
    int removePersonalInformation();
    // Whether Inspect took the personal information out (a PDF made now keeps the names, and a title from the file's name, out too).
    bool personalInfoRemoved() const { return m_personalInfoRemoved; }
    bool markedAsFinal() const;
    QString markFinalBlocked() const;
    void setMarkedFinal(bool on);
    // Whether the presentation is set to open for reading only each time (a property it keeps in its file); turning it off also lets this window edit.
    bool alwaysOpensReadOnly() const;
    QString alwaysReadOnlyBlocked() const;
    void setAlwaysOpenReadOnly(bool on);
    bool m_readOnlyByChoice = false;   // this window is read-only only because the presentation is set to always open that way
    // Whether the file asks for a password when it is opened (it was opened with one, or Encrypt with Password was used); the password is put on when the presentation is saved.
    bool isPasswordProtected() const { return m_fileProtected; }
    void encryptWithPassword();
    QVector<InspectItem> inspectItems();
    void inspectPresentation();
    // Version History: copies of the presentation kept on this computer, for the file it has.
    QVector<write::DocVersion> versions() const;
    bool saveVersion(const QString &name);
    bool restoreVersion(const QString &file);
    // Opens a kept version as a copy of its own, under the ending of its kind when it holds macros.
    bool openVersionCopy(const QString &file);
    bool compareWithVersion(const QString &file, QString *error = nullptr);   // Review > Compare against a kept version
    void versionHistory();
    // Automatic recovery: writes a .pptx copy of unsaved work (the timer does, at the
    // interval Options sets), and offers the copies a run that crashed left.
    void autoRecover();
    int autoRecoverInterval() const { return m_recoverTimer.interval(); }   // ms
    QString recoveryCopy() const { return m_recoveryCopy; }
    // A copy is being made on a worker thread (the timer skips its turn meanwhile). `hook` is called on that thread before the copy is made: a test holds the thread there while the window goes on.
    bool recoveryBusy() const { return m_recoveryWriter.busy(); }
    void setRecoveryHook(std::function<void()> hook) { m_recoveryHook = std::move(hook); }
    void offerRecovery(bool askIfNone = false);
    // Opens a recovered copy as unsaved work, in this window while it holds
    // nothing, else in a window of its own. Null, with the reason, if it can't be read.
    DeckWindow *openRecovered(const recovery::Recovered &r, QString *error = nullptr);

    // The File screen over the window, on a page ("new", "open", "print",
    // "export", "about"; the Open page when none is named), and back to the slides.
    void showFileScreen(const QString &page = QString());
    FileScreen *fileScreen() const override;
    void showFileScreenPage(const QString &page) override { showFileScreen(page); }
    QStringList optionsPageTitles() const override;
    void hideFileScreen();
    // What the File screen's Print and Export pages do: ask where, then write
    // or print. False when nothing was written or sent.
    // `duplex` is what the printer is set to (the Print page's Sides choice); a PDF file is made with none. The printer, the copies, and the order are in `options`.
    // With `byHand`, the pages go in two runs for both sides by hand: the first, third, ... pages, a message to turn the stack over, then the others last first.
    bool printOutput(const deck::OutputOptions &options, QPrinter::DuplexMode duplex = QPrinter::DuplexNone, bool byHand = false);
    // A test sets it to see the printer as the pages are about to go to it (the program never does).
    void setPrinterPreparer(const std::function<void(QPrinter &)> &preparer) { m_printerPreparer = preparer; }
    // The printer the Print page's Printer Properties button configures and the job is then printed on, so that what is chosen there (paper, tray, quality) is kept.
    QPrinter &printer();
    bool exportPdf();
    bool exportPicture();
    // Save slides as pictures: every slide to a folder as Slide 1, Slide 2, and so on; how many were written (0, and the reason said, when none could be). The Ask form shows the box first.
    int exportSlidePictures(const deck::SlidePicturesOptions &options);
    bool exportSlidePicturesAsk();
    // Save as a presentation of pictures: a new presentation file with each slide as one picture (a file name is asked for; the Ask form shows the width box first). False, with the reason
    // said, when none could be made.
    bool exportPicturePresentation(const deck::PicturePresentationOptions &options);
    bool exportPicturePresentationAsk();
    // Make an Email: a message as a .eml file (asking where to put it) with the presentation, or the presentation as a PDF; the person opens it in an email program. Nothing is sent.
    enum class EmailWhat { Presentation, Pdf };
    // `protect`: a password for the PDF of the Pdf form (the presentation as a file keeps the password the presentation has)
    bool exportEmail(EmailWhat what, const PdfProtection &protect = PdfProtection());
    // Asks which of the two, then makes the message as exportEmail does.
    bool exportEmailAsk(const PdfProtection &fromPage = PdfProtection());
    // What the Make an Email box says about macros when the presentation goes as a file: that it keeps them and what the attachment is named; empty when it has none.
    QString emailMacrosNote() const;
    // Pack and Go (File > Export): the presentation saved in a ZIP or a folder with the fonts it uses and the files it links to, their links moved inside (libs/shell/app/packandgo.h). packAndGo asks where
    // and shows what was packed; packAndGoTo makes the package at `destination` (a test calls it).
    bool packAndGo(bool toFolder);
    PackReport packAndGoTo(const QString &destination, PackMode mode, const PackAsk &ask = PackAsk(), const PackLimits &limits = PackLimits());

    // JeffDeck's Help (F1 and the ribbon's "?"): the Help pane on the right,
    // on `topic` ("" for the topic of what is being done, else the contents);
    // over the File screen, a window of its own.
    void showHelp(const QString &topic = QString());
    HelpView *helpView() const { return m_help; }

protected:
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void changeEvent(QEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    // The ending of a presentation file as the usage statistics name its kind: one JeffDeck reads or writes ("pptx", "odp", ...),
    // else "other". Never any part of the name.
    static QString fileKind(const QString &path);
    QAction *mk(const QString &id, const QString &text, const QString &iconName, const QKeySequence &key, const std::function<void()> &fn,
                bool checkable = false);
    void createShowActions();
    void playShow(int slide, const deck::ShowPlan &plan, bool recording, bool rehearsal = false);
    void watchShow(SlideShow *show, bool recording);
    void leaveReadingView();
    QList<QWidget *> readingHiddenStatusWidgets() const;
    void afterShow(const QHash<QString, QVector<deck::InkStroke>> &ink, const QMap<int, double> &seconds, double total, bool recording);
    bool askAboutShow(const QString &question, const QString &keep, const QString &discard);
    void tellAboutShow(const QString &text);
    void createViewModeActions();   // deckwindow_views.cpp
    void createColorViewActions();   // deckwindow_views.cpp: Color, Grayscale, and Black and White, and how selected objects are shown in the last two
    void setColorView(ColorView view);
    void refreshBwModes();
    void createMasterActions();     // deckwindow_master.cpp
    void createNotesMasterActions();   // deckwindow_notesmaster.cpp
    void addNotesMasterParts(struct RibbonParts &parts);
    void refreshNotesMasterActions();
    int notesMasterLevelBullet() const;   // The Notes Master view's picked level: 1 when it has a bullet, 0 when not, -1 when no level is picked (or another view)
    bool notesMasterIndent(int dir);   // Increase and Decrease List Level in the Notes Master view: the picked level's indent (false: not that view)
    void addMasterParts(struct RibbonParts &parts);
    bool enterMasterView();
    void leaveMasterView();
    void syncMasterView();
    void ensureMasterView();
    QWidget *actionCheckBox(const QString &id);
    void fillColorsMenu(QMenu *menu);
    void fillFontsMenu(QMenu *menu);
    void fillEffectsMenu(QMenu *menu);
    void fillBackgroundsMenu(QMenu *menu, QMenu *root);
    void changeMasters(const QString &label, const std::function<void(Document &)> &fn, const QString &touched = QString());
    void refreshMasterActions();
    void askMasterLayout();
    void addShowParts(struct RibbonParts &parts);
    void addDesignParts(struct RibbonParts &parts);   // deckwindow_design.cpp
    bool applyThemeFrom(const Document &source, bool allSlides);
    void changeDesign(const QString &label, const std::function<void(Document &)> &fn);
    void createActions();
    void createSaveActions();     // deckwindow_save.cpp
    void createDialogActions();   // deckwindow_dialogs.cpp
    void createCommentActions();  // deckwindow_comments.cpp
    void createReviewActions();   // deckwindow_compare.cpp
    // Makes the comparison, and the pane's rows, what the presentation's appData says: after an undo or redo, and when a presentation is opened (the changes are found again
    // against the other presentation the file holds). `fresh`: a presentation was opened or replaced.
    void syncComparison(bool fresh);
    void recordComparison();   // the states of the changes, into appData (inside a change: it is undone with it)
    void updateReviewMarks();
    void updateReviewActions();
    void dropComparison();
    void followChange(int index);
    void createSectionActions();  // deckwindow_sections.cpp
    void createReuseActions();    // deckwindow_reuse.cpp, from createSectionActions()
    void createOutlineActions();  // deckwindow_outline.cpp, from createSectionActions()
    bool saveOutlineCopy(const QString &path);   // Save a Copy as a Markdown outline
    // Reads an outline file on a thread of its own and then calls `done` on this thread (never when this window is gone first: the read is stopped and joined).
    void readOutlineAsync(const QString &path, std::function<void(bool ok, deck::Outline &outline, const QString &why)> done);
    void stopOutlineReads();
    void finishOutlineOpen(const QString &path, OpenHow how, bool ok, deck::Outline &outline, const QString &why);   // File > Open of an outline file: a new presentation
    void createAnimationActions();   // deckwindow_animations.cpp
    void addAnimationParts(struct RibbonParts &parts);
    void createOutputActions();   // deckwindow_output.cpp
    void createFormatActions();   // deckwindow_actions.cpp
    void createInsertActions();
    void createDesignActions();
    void createViewActions();
    void createGridActions();   // deckwindow_grid.cpp: Grid and Guides
    void applyGridView(bool showGuides);
    void buildRibbon();           // deckwindow_ribbon.cpp
    void ribbonControlParts(RibbonParts &parts);
    void ribbonGalleryParts(RibbonParts &parts);
    void ribbonMenuParts(RibbonParts &parts);
    void buildStatusBar();
    void showZoomDialog();   // a zoom typed as a percent, within what the view allows
    void refreshUi();
    void showHeaderFooter();
    void showFormatBackground();
    void setSlideNumberOn(bool on);
    void setSlideNumberSkipsTitle(bool skip);
    // `across` and `down` are deck::NumberAcross and deck::NumberDown.
    void moveSlideNumber(int across, int down);
    void changeFooters(const deck::FooterOptions &o, const QString &step);
    QString chooseBackgroundPicture();
    void showLinkDialog();
    void askSlideSize(const QSizeF &size, int notes = -1, std::optional<int> first = std::nullopt);
    void insertPictureFromFile();
    void updateTitle();
    bool maybeSave();
    void dropRecoveryCopy();      // deckwindow_save.cpp
    void makeRecoveryCopy(bool now);
    void createEditingActions();  // deckwindow_find.cpp: Find, Replace, Select Objects
    QMenu *layoutMenu(QWidget *owner, bool change);
    void createHelpActions();     // deckwindow_help.cpp
    void createMediaActions();    // deckwindow_media.cpp
    void createTableActions();    // deckwindow_table.cpp
    void addTableParts(struct RibbonParts &parts);
    void refreshTable();
    void styleNewTable(TableItem *table);
    void createShapeFormatActions();   // deckwindow_format.cpp
    void addShapeFormatParts(struct RibbonParts &parts);
    void refreshShapeFormat();
    void fillShapeFillMenu(QMenu *menu);
    void fillShapeOutlineMenu(QMenu *menu);
    void fillShapeEffectsMenu(QMenu *menu);
    void fillTableShadowMenu(QMenu *menu);
    void fillTextFillMenu(QMenu *menu);
    void fillTextOutlineMenu(QMenu *menu);
    void fillTextEffectsMenu(QMenu *menu);
    bool lettersSelected() const;
    QColor selectedFillColor() const;
    QColor selectedOutlineColor() const;
    QColor selectedTextFillColor() const;   // deckwindow_format.cpp: the colors More Colors… opens at (not valid: none to show)
    QColor selectedTextOutlineColor() const;
    void changeLetters(const QString &label, const std::function<void(QTextCharFormat &)> &runs, const std::function<void(Item &)> &art);
    void createChartActions();    // deckwindow_chart.cpp
    void addChartParts(struct RibbonParts &parts);
    void refreshChart();
    ChartActions *m_chartActions = nullptr;
public:
    ChartActions *chartActions() const { return m_chartActions; }
private:
    void createCropActions();     // deckwindow_picture.cpp
    void addCropParts(struct RibbonParts &parts);
    void refreshCrop();
    void createPictureActions();  // deckwindow_insert.cpp: Online Pictures, Icons, This Device
    void createObjectActions();   // deckwindow_objects.cpp: objects of other apps
    // The Paste Options button (deckwindow_pasteoffer.cpp)
    void createPasteOffer();
    void pasteAndOffer();
    bool pasteOnce(int form);
    bool repasteAs(int form);
    void endPasteOffer();
    void updatePasteOffer();
    QVector<PasteChoice> pasteOfferChoices();
    void refreshObjectUi();
    void objectSaved(int editId, const QByteArray &part, const QByteArray &png, bool stale);
    void addInsertParts(struct RibbonParts &parts);
    void createEquationActions();  // deckwindow_equation.cpp: Equation and the built-in equations
    void addEquationParts(struct RibbonParts &parts);
    void addMediaParts(struct RibbonParts &parts);
    void insertMediaFromFile(const QString &kind);
    void trimMedia();
    void insertCaptionsFromFile();
    void removeCaptionsAsked();
    void refreshMedia();
    QString helpContext() const;
    HelpWindow *showHelpOver(const QString &topic);

    Editor *m_ed = nullptr;
    RemoveBackgroundProgress *m_removeProgress = nullptr;   // the box that shows while a big picture's background is found
    QPointer<PageAccessibilityPane> m_accessPane;
    QPointer<SelectionPane> m_selectionPane;
    DeckCanvas *m_canvas = nullptr;
    PasteOffer *m_pasteOffer = nullptr;
    quint64 m_changes = 0, m_pasteAt = 0;   // the changes the slide has had, and the count at the paste the button is for
    bool m_pasteLive = false, m_pasting = false;
    // Where the words were typed that the paste went into, and what it replaced: a choice on the button takes the paste back (which ends the typing) and puts the caret and selection back first.
    QString m_pasteItem, m_pasteStory;
    int m_pasteRow = -1, m_pasteCol = -1, m_pasteHalf = 0, m_pasteFrom = 0, m_pasteTo = 0;
    Ribbon *m_ribbon = nullptr;
    SlidesPane *m_slides = nullptr;
    NotesPane *m_notes = nullptr;
    std::array<int, 5> m_sweepKey = {-1, -1, -1, -1, -1};   // what the sweeps over all the commands in refreshUi() were last made for
    int m_sweepCount = 0;
    static inline int s_actionSweeps = 0;
    QList<QAction *> m_notesTargets;   // the commands the notes turn off
    QSet<QString> m_notesOff;   // the commands turned off while the caret is in the notes (turned on again when it leaves)
    CommentsPane *m_comments = nullptr;
    DeckFileScreen *m_fileScreen = nullptr;
    SplitMover *m_splitMover = nullptr;
    QSplitter *m_split = nullptr, *m_rightSplit = nullptr, *m_commentSplit = nullptr;   // the last: the slide and the Comments pane
    QStackedWidget *m_views = nullptr;   // the split, and the Slide Sorter
    SlideSorter *m_sorter = nullptr;
    std::shared_ptr<deck::DeckComparison> m_cmp;
    DeckReviewPane *m_reviewPane = nullptr;
    QDockWidget *m_reviewDock = nullptr;
    QString m_cmpKey;                 // the key of the other presentation's bytes in the store (io/pptxreview.h)
    QTimer m_marksTimer;
    bool m_syncingReview = false;
    ReusePane *m_reuse = nullptr;
    QDockWidget *m_reuseDock = nullptr;
    OnlinePicturesPane *m_online = nullptr;
    QDockWidget *m_onlineDock = nullptr;
    std::function<bool(objects::Source, bool, objects::SourceChoice *)> m_objectAsker;
    EmbeddedEdit *m_objectEdit = nullptr;
    PageSheetVisit *m_sheetVisit = nullptr;
    QHash<int, QString> m_objectEdits;   // an edit's number, and the item that shows the object
    HelpView *m_help = nullptr;
    QDockWidget *m_helpDock = nullptr;
    FormatPane *m_formatPane = nullptr;
    QDockWidget *m_formatDock = nullptr;
    QList<MeasureSpin *> m_shapeSizeBoxes;   // Shape Format's Height and Width
    QList<QWidget *> m_changeShapeButtons;   // Shape Format's Change Shape, on while a shape is selected
    QList<QWidget *> m_shapeStyleGalleries;  // and its Shape Styles, on while a shape, text box, or line is
    QList<QWidget *> m_textArtGalleries;     // and its Text Art Styles, on while words or Text Art are
    DeckFindPane *m_find = nullptr;
    QDockWidget *m_findDock = nullptr;
    bool m_menuOpen = false;   // the slide's right-click menu is up
    AnimationPane *m_animPane = nullptr;
    QDockWidget *m_animDock = nullptr;
    std::shared_ptr<void> m_animations;   // what the animation controls do (deckwindow_animations.cpp)
    OutlineView *m_outline = nullptr;    // in the split, where the thumbnails are in Normal view
    MasterPane *m_masterPane = nullptr;  // in the split, in Slide Master view
    NotesPageView *m_notesPage = nullptr;   // in the split, in the Notes Page, Notes Master, and Handout Master views
    View m_viewBeforeMasters = View::Normal;   // where Close Master View returns from Notes Master or Handout Master
    bool m_notesWereShown = true;        // the notes box before Slide Master view hid it
    QSet<QString> m_waiting;             // the commands Slide Master view turned off
    bool m_switchingView = false;        // setView is changing what the editor shows: its signals are its own
    QString m_masterFirst;               // the page Slide Master view opens on, when asked for one
    bool m_carryEdits = true;            // an edit of a master or layout reaches what follows it (not a change of theme, colors, fonts, or size, which do)
    // While one lives, what is changed in Slide Master view is not carried that way.
    struct OwnEdit {
        explicit OwnEdit(DeckWindow *w) : m_w(w), m_was(w->m_carryEdits) { w->m_carryEdits = false; }
        ~OwnEdit() { m_w->m_carryEdits = m_was; }
        DeckWindow *m_w;
        bool m_was;
    };
    std::function<void(const QString &)> m_masterNotice;
    View m_view = View::Normal;
    // Normal view's zoom while the Slide Sorter borrows the zoom controls: its Canvas::Fit and the zoom.
    int m_normalFit = 0;
    double m_normalZoom = 1;
    QLabel *m_slideLabel = nullptr, *m_zoomLabel = nullptr;
    QSlider *m_zoomSlider = nullptr;
    QList<FontCombo *> m_fontCombos;
    QList<SizeCombo *> m_sizeCombos;
    QList<ColorButton *> m_colorButtons;
    QList<MeasureSpin *> m_tableSizeBoxes;   // Table Layout's Row Height and Column Width
    QList<MeasureSpin *> m_tableFrameBoxes;   // Table Layout's Table Size: Height and Width of the whole table
    QList<QCheckBox *> m_tableLockBoxes;      // and its Lock Aspect Ratio
    QSizeF m_shownSize;   // the slide size the view was last fitted to
    QPointer<SlideShow> m_show;
    QPointer<SlideShow> m_reading;        // the show Reading View plays
    QPointer<QWidget> m_readingBar;       // its controls in the status bar
    QPointer<QWidget> m_readingFocus;     // what had the keyboard when it started
    QList<QPointer<QDockWidget>> m_readingDocks;   // the panes that were open when it started
    deck::GridView m_gridSeen;   // the presentation's grid settings as the view last took them (applyGridView)
    QHash<QString, QAction *> m_actions;
    QString m_ribbonErrors;
    QTimer m_refreshTimer, m_recoverTimer;
    QPair<QString, int> m_fitWatch;   // the text box being edited, and its story's revision when that began
    QString m_recoveryCopy;      // this window's automatic recovery copy, if written
    std::function<void()> m_recoveryHook;
    recovery::AsyncWriter m_recoveryWriter{this};   // makes the copy on a worker thread
    QString m_defaultUntitled;   // the name this window began with (a new presentation's): a name given later (a recovered title) is kept
    QString m_recoveredFrom;     // a recovered presentation's original file, for Save As
    std::function<void(const QString &, const QString &)> m_notifier;
    std::function<QString()> m_soundFilePicker;
    QList<QPointer<QObject>> m_outlineJobs;   // the outline files being read
    std::function<void(const std::atomic<bool> &)> m_outlineHold;
    LossyCache m_lossCache;   // what an .odp save would lose, until the presentation changes
    std::function<bool(const QUrl &)> m_urlOpener;
    QHash<QString, office::ThemeEffects> m_openedEffects;   // each slide master's effect styles as they were then, by the master's id
    deck::DeckTheme m_openedTheme;   // the presentation's theme as it was opened or made: what Reset to the template's theme gives back
    QString m_templatePath;      // a template this window wrote: saving again writes over it
    std::function<QString(const QString &, const QString &)> m_pathChooser;
    std::function<void(QPrinter &)> m_printerPreparer;
    std::unique_ptr<QPrinter> m_printer;
    std::function<bool(const QString &)> m_showQuestion;
    quint64 m_serial = 0;
    bool m_fileProtected = false;         // the file is saved with a password
    QString m_filePassword;
    write::VersionKey m_versions;   // what the versions kept for the file are protected with (they follow a new password when the file is saved)
    bool hasMacros() const;
    void noteMacrosLeftOut(const QString &path);
    bool m_macrosNoted = false;           // the person was told that the macros of this presentation are not saved (in a file of a kind that can't hold them)
    bool m_personalInfoRemoved = false;   // Inspect took the names out of the properties: they stay out until the presentation is closed
    bool m_protectionNoted = false;       // a note was made that no recovery copy is kept
    void notice(const QString &title, const QString &text, bool warning = false);
    // What a save to a .pptx left out (the slide, and what), said in full: the status bar only counts it.
    void tellOfLeftOut(const QString &title, const QString &fileName, const QStringList &skipped);
};

} // namespace jp
