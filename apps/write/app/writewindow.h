#pragma once
// JeffWrite's main window: the ribbon, the pages, and the status bar, with the File screen over them.

#include "flow/tabledata.h"
#include "app/appwindow.h"
#include "core/pathops.h"
#include "io/blocklibrary.h"
#include "app/chartdesign.h"
#include "app/compatdialog.h"
#include "app/infopage.h"
#include "app/recovery.h"
#include "app/printpage.h"
#include "app/translate.h"
#include "app/translatepane.h"
#include "app/missingfonts.h"
#include "app/packandgo.h"
#include "app/readaloud.h"
#include "app/repeat.h"
#include <QStatusBar>
#include "core/snapguides.h"
#include "core/textexport.h"
#include "app/filetasks.h"
#include "io/pdfbookmarks.h"
#include "io/pdfcrypt.h"
#include "core/reviewops.h"
#include "core/styleops.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "core/pictureops.h"
#include "core/compareops.h"
#include "core/homeops.h"
#include "app/versionstore.h"
#include "app/optionsdialog.h"
#include "app/selectionpane.h"
#include "app/widgets.h"
#include "app/objects.h"
#include "app/objectsdialog.h"

#include <QHash>
#include <QImage>
#include <QMarginsF>
#include <QSizeF>
#include <QPointer>
#include <QPrinter>
#include <optional>
#include <QKeySequence>
#include <QSet>
#include <QTimer>
#include <functional>
#include <memory>

class QActionGroup;
class QDockWidget;
class QFrame;
class QLabel;
class QMenu;
class QSlider;
class QHBoxLayout;
class QSplitter;
class QVBoxLayout;
class QToolButton;

namespace jp {

class ColorButton;
class FontCombo;
class MiniToolbar;
class HelpView;
class HelpWindow;
class MeasureSpin;
class PageSheetEdit;
class Ribbon;
struct RibbonParts;
class SizeCombo;
class StylesPane;
class AppliedFormatPane;
class WriteFormatPane;
class NavigationPane;
class WriteOutlineView;
class WriteFileScreen;
class WriteFindPane;
struct MailUi;
class ReviewPane;
class OnlinePicturesPane;
namespace write {
class PageView;
class Ruler;
class VerticalRuler;
class SpellPane;
class LanguageWatch;
class AccessPane;
struct SheetLayout;
struct PrintLook;
}
namespace recovery {
struct Recovered;
}

// What Print and Export to PDF are asked to do: which pages and, for printing, where and how many copies.
struct WriteOutputOptions {
    enum class Range { All, Current, Pages, Selection };
    Range range = Range::All;
    QString pages;        // "1-3, 5": for Range::Pages
    QString printer;      // the name of the printer; empty is the default one
    bool toFile = false;  // a PDF file, asked for where it is printed, in place of a printer
    int copies = 1;
    bool collate = true;  // the whole set again for each copy, else each page's copies together
    bool grayscale = false;
    enum class Sides { All, Odd, Even };
    Sides sides = Sides::All;   // only the pages whose numbers are odd or even, of the pages the range covers
    bool reverse = false;       // last page first
    QPrinter::DuplexMode duplex = QPrinter::DuplexNone;   // the printer prints on both sides itself (never with a file)
    bool pagesGiven = false;    // both sides by hand: the pages of the run are `pageList` (the pages of its sheets one after another, a short sheet padded with -1, -1 for a blank page), not the range
    QVector<int> pageList;
    bool byHand = false;        // both sides of the paper with a printer that has no duplex: the odd pages, a prompt to turn the stack over, then the even pages last first
    bool pdfArchive = false;    // Export to PDF: a PDF/A-1b file, for keeping (fonts embedded, an sRGB output intent, and the standard's mark in its metadata)
    bool pdfMinimum = false;    // Export to PDF: Minimum size (pictures downsampled to 150 ppi, and compressed); else Standard
    bool pdfProperties = true;  // Export to PDF: the document's properties (title, author, subject, keywords) are the PDF's
    bool pdfBookmarks = true;   // Export to PDF: a bookmark for each heading
    bool pdfTags = false;       // Export to PDF: tagged for screen readers
    jp::PdfProtection pdfProtect;   // Export to PDF: a password to open it with (never with pdfArchive); wiped after the export
    int perSheet = 1;           // pages on a sheet: 1, 2, 4, 6, 9, or 16 (each scaled to fit its place)
    QSizeF scaleTo;             // points, upright: each page is scaled to fit this paper (empty: the page's own)
    jp::PrintTurn turn = jp::PrintTurn::AsSet;   // the paper turned tall or wide, whichever way each page is (its page is scaled to fit); as set: each page's own way
    bool openAfter = false;     // a PDF file: opened in the system's viewer once saved (Open the PDF after saving)
    bool markup = true;         // tracked changes as the screen shows them, and the comments in the margin; else the text as it stands, with no comments
    bool markupList = false;    // only a list of the tracked changes and comments is printed, in place of the pages (markup is on, as the pages the list names are laid out)
    bool hidden = false;        // text formatted as hidden is printed
    std::optional<bool> background;   // the page's color is on the paper (unset: a PDF has it, a printer is not sent it)
    std::optional<bool> fieldCodes;   // every field's code is printed in place of its result (unset: as the window shows the fields, as Export to PDF does)
    bool drawings = true;       // shapes, text boxes, and pictures that float are printed (off: left out, the text laid out as if they were there)
    bool docProperties = false; // the document's properties are printed on a page after its last (the document's own page numbers and count do not change)
};

class WriteWindow : public AppWindow, private ChartDesignHost {
    Q_OBJECT
public:
    // Saved blocks: puts a block of the library in at the caret as one step (the gallery's pick), and tells what went wrong in the status bar.
    bool insertSavedBlock(const jp::BlockInfo &info, const QByteArray &data);
    // The pick of the person's own cover pages, tables, and text boxes: a cover page becomes the document's cover (one step), the others go in as saved blocks.
    bool insertOwnBlock(const jp::BlockInfo &info, const QByteArray &data);
    explicit WriteWindow(QWidget *parent = nullptr);
    ~WriteWindow() override;

    QAction *act(const QString &id) const override;
    // After a command: says in the status bar that its change was not recorded as a tracked change, when Track Changes is on, the command changed the document (the document has steps past
    // `stepsBefore`), and it is one that does not record its change (by its id, or because it said so).
    void showTrackNotice(const QString &id, quint64 stepsBefore, bool wasInTable);
    void showUntrackedNotice();
    QStringList actionIds() const override;
    Ribbon *ribbon() const override { return m_ribbon; }
    // Keys for styles and symbols (Options > Customize > Keyboard): the commands the page offers to add, the making of one by its id, and its name brought up to date with the document
    // (a style key whose style is not there says so).
    QList<KeyExtra> keyExtras() override;
    QAction *makeKeyCommand(const QString &id) override;
    void refreshKeyCommands();
    // The key a symbol has now (as shown to the person; empty for none), and giving it one (an empty key takes the symbol's key off; false, with the reason in `problem`, where it can't).
    // The key is a command of the window, kept with the other keys, so a window opened later has it.
    QString symbolKeyOf(const QString &ch, const QString &font);
    bool assignSymbolKey(const QString &ch, const QString &font, const QKeySequence &key, QString *problem);
    // Each icon of the names at the caret, one step each (the picker's choice).
    void insertIcons(const QStringList &names);
    // The editor every program shares for charts (app/chartdesign.h) and the three buttons beside a selected chart (null until a chart is selected).
    ChartDesign *chartDesign() const { return m_chartDesign; }
    ChartButtons *chartButtons() const { return m_chartButtons; }
    write::PageView *view() const { return m_view; }
    write::LanguageWatch *languageWatch() const { return m_langWatch; }   // (for the tests)
    // Fills a menu with what a right click offers where the pointer was (or the caret): the commands for text, and for a link, a field, a note, a picture, a table, or a change under it.
    void fillContextMenu(QMenu &menu);
    // Brings the commands up to date with the selection at once (the window does it a moment after a change; a test does not wait for the moment).
    void refreshNow() { refreshUi(); }
    // The copy of the document that holds only the selection, as the last print or preview of the selection made it (for a test of what it shows).
    write::WriteDoc *selectionCopyForTest() const { return m_selectionDoc.get(); }
    write::WriteDoc *document() const { return m_doc.get(); }
    // The one question for a change made by a pane or a view of its own: may the text be edited now (not held for reading only, and no search under way that holds it as it is)?
    bool mayEdit() const { return !isReadOnly() && !searchBlocked(); }
    // After Reject: says in the status bar when it left text as it is because the file did not hold how it looked before (nothing otherwise).
    void sayRejectedWithoutEarlierLook();
    bool readOnlyBarWanted() const override { return !readOnlyOnlyForReadMode(); }
    // The window is read only only because Read Mode holds it so (a document that is open for reading, or protected, is read only in its own right): Save still saves it.
    bool readOnlyOnlyForReadMode() const { return m_readMode && !m_readOnlyOwn; }
    // Review > Compare: this document and the file at `revisedPath` made into a new document of tracked changes (this one is the original), shown in a window of its own. How many changes it
    // holds; -1 when a file can't be read or compared (the reason is told).
    void setUrlOpener(const std::function<bool(const QUrl &)> &opener) { m_urlOpener = opener; }
    bool openTranslation(const QString &text, const QString &target, const QString &server) { return jp::openTranslation([this](const QString &message, int ms) { statusBar()->showMessage(message, ms); }, text, target, server, m_urlOpener); }
    int sortSelection(const write::SortOptions &options);
    int compareWith(const QString &revisedPath, const write::CompareOptions &options);
    QString ribbonErrors() const { return m_ribbonErrors; }

    // ---- the file
    // The name the title shows: the file's, or "Document1" for one never saved.
    QString displayName() const;
    // The name Save As offers: a file's own; for a document never saved, its first words (the default name, "Document1", when there are none).
    QString suggestedName() const;
    QString filePath() const { return m_path; }
    bool isModified() const;
    bool commitShapeText();
    // Shows the look of the words being typed in a shape on the ribbon's buttons and boxes.
    void reflectShapeEditor();
    // Replaces the document shown (as a new window's blank one, or one just read); the path is "" for an unsaved one.
    void setDocument(std::unique_ptr<write::WriteDoc> doc, const QString &path);
    // Design > Themes: a theme file (.thmx), or the theme of a presentation, template, or document, put on this document (its colors, fonts, and effect styles); Save Current Theme writes
    // the document's own as a .thmx file; Reset gives back the theme the document was opened with. Each is one step of the history. False, with the reason shown, if a file can't be used.
    bool applyThemeFile(const QString &path);
    bool saveThemeFile(const QString &path);
    bool resetTheme();
    bool themeDiffers() const;
    // Opens a .docx in this window if it holds a new document nobody has touched, else in a window of its own. False, with the reason
    // shown, if the file can't be read.
    // `how`: as it is (the default), read-only, as a copy (an unsaved document made from the file; the file is never written), or in a window of its own even if this one holds nothing.
    bool openFile(const QString &path, OpenHow how = OpenHow::Normal);
    // Shows the file dialog and opens what is chosen the way `how` says.
    void browseAndOpen(OpenHow how = OpenHow::Normal);
    void setReadOnly(bool on) override;
    void applyReadOnly();
    // Saves to the file the document came from, else asks where (Save As). False if nothing was written.
    bool save();
    bool saveAs();
    // Save a Copy: asks for a name as Save As does, writes the document there, and goes on with the original (its name, and the changes it has not saved).
    bool saveCopy();
    void runSaveCopy() override { saveCopy(); }
    // Save as Template: asks for a name and puts a template made from the document in My Templates (File > New); the document is as it was.
    bool saveAsTemplate();
    // Writes the file; the document is saved and takes the file's name (not for a copy, which is only written). On failure says why and leaves it unsaved.
    bool saveTo(const QString &path, bool asCopy = false);
    // What Insert > Picture asks for a file with: the file dialog, unless this stands in for it (tests): the path chosen, empty for none.
    // What a followed link is opened with: the system's browser or mail program, unless this stands in for it (tests): the address.
    // What Insert > Text from File asks for a file with: the file dialog, unless this stands in for it (tests): the path chosen, empty for none.
    void setTextFileChooser(const std::function<QString()> &chooser) { m_textFileChooser = chooser; }
    // Objects of other apps (Insert > Object, Paste Special, the list in File > Info). The program that edits an object, and how it is opened, is the window's own EmbeddedEdit (tests give it an
    // opener of their own); the box that asks where an object comes from is the shared one unless this stands in for it (tests).
    EmbeddedEdit *objectEditor();
    void setObjectSourceAsker(const std::function<bool(objects::Source, bool, objects::SourceChoice *)> &asker) { m_objectAsker = asker; }
    bool insertObjectFrom(objects::Source source, const QString &path, const QString &detail);
    bool insertObjectFromCopy();
    // Insert > Worksheet: a new blank worksheet that shows this many columns and rows, put at the caret, and the visit that lets the person type in it begins at once (two steps of Undo: the insert, then the visit).
    bool insertWorksheet(int columns, int rows);
    void insertObjectFromAsk(objects::Source source);
    // Opens the object at the position in its own app; the edit's saves come back as one step each.
    bool editObjectAt(int position);
    // A double click on an object (or Enter with it selected): a worksheet is edited in place on the page, as one step of the document's undo; any other object, a worksheet over the limits of a page, and
    // a refusal that is not about the worksheet, go to editObjectAt (the program that made it) as before. The Objects list's Open always opens the object in that program.
    bool activateObjectAt(int position);
    // Ends the visit of a worksheet edited in place, keeping what was done (before a save, and whenever the window needs the document whole).
    void endSheetEdit();
    PageSheetEdit *sheetEdit() const { return m_sheetEdit; }
    void showObjects();
    bool inCompatibilityMode() const;
    void convertCompatibility(bool ask = true);
    // What asks the person before a link is followed that needs it (tests stand in for the message box): the question; true to go on.
    void setLinkAsker(const std::function<bool(const QString &)> &asker) { m_linkAsker = asker; }
    // What asks for a field's new code when it is edited (tests stand in for the box): the field's code now; the new code, empty for none.
    void setFieldCodeAsker(const std::function<QString(const QString &)> &asker) { m_fieldCodeAsker = asker; }
    // What asks for the hyphenation zone and limit (tests stand in for the box): changes them in place, true to take them.
    void setHyphenationAsker(const std::function<bool(double &, int &)> &asker) { m_hyphenationAsker = asker; }
    // What asks for the alignment tab to put in a header or footer (tests stand in for the box): its alignment, what it is measured from, and its leader, changed in place; true to take them.
    void setAlignmentTabAsker(const std::function<bool(QString &, QString &, QString &)> &asker) { m_alignmentTabAsker = asker; }
    // What asks what becomes of the text a header or footer already holds when a Page Number design goes in (tests stand in for the box): 1 replaces it, 2 keeps it and adds the number, 0 cancels.
    void setPageNumberAsker(const std::function<int()> &asker) { m_pageNumberAsker = asker; }
    // The Page Number gallery: its designs, as the menu shows them; and a design put in at the page the caret is on (a top, bottom, or margin design) or at the caret (the current position), as one
    // step that undoes. False for a design that is not one, or one that could not go in (the person cancelled the question).
    QVector<GalleryItem> pageNumberItems() const;
    bool insertPageNumberDesign(const QString &id);
    // Remove Page Numbers: what the gallery marked, in every header and footer; one step of Undo. How many marks went.
    int removePageNumbers();
    // For tests: brings the commands' state up to date (the work refreshUi does after every change).
    void refreshForTest() { refreshUi(); }
    void setLinkOpener(const std::function<void(const QString &)> &opener) { m_linkOpener = opener; }
    void setPictureChooser(const std::function<QString()> &chooser) { m_pictureChooser = chooser; }
    // Compress Pictures with the choices made (no box): every picture of the document or the selected ones, as one step that undoes; the bytes saved.
    qint64 compressPictures(double ppi, bool all, bool deleteCropped, int *left = nullptr);
    // Insert > Pictures > Online Pictures: the pane (null until it was first asked for).
    OnlinePicturesPane *onlinePictures() const { return m_online; }
    void showOnlinePictures();
    // Review > Translate: the pane on the right translates the selected text (or the paragraph) on this computer.
    void showTranslatePane();
    // Review > Read Aloud (the body from the caret or the selection, then the footnotes), and the fonts the document uses that this computer lacks (the bar made after a document opens).
    jp::ReadAloudHost readAloudHost();
    jp::MissingFontsHost missingFontsHost();
    // Replace in Document of the missing-fonts dialog: how many runs changed, -1 when the document can't be changed.
    int replaceMissingFont(const QString &from, const QString &to);
    write::Ruler *ruler() const { return m_ruler; }
    // Shows the vertical ruler when View > Vertical Ruler is on and the pages are on show (not in Outline view or Focus).
    void syncVerticalRuler();
    // What Save As asks for a name with: the file dialog, unless this stands in for it (tests): the name to suggest and the filter to
    // start on in, the path chosen out (empty for none).
    // The kinds the last Save As offered (the filter texts of its box), for a test of what it lists.
    int recoveryIntervalMs() const { return m_recoverTimer.interval(); }
    QStringList offeredSaveFilters() const { return m_offeredFilters; }
    void setSavePathChooser(const std::function<QString(const QString &suggested, const QString &filter)> &chooser) { m_pathChooser = chooser; }
    // What a short message to the person (a sentence said at Save, or on a refusal to write over a file) is shown with: a message box, unless this stands in for it
    // (tests): the title and the sentence.
    void setNotifier(const std::function<void(const QString &title, const QString &text)> &notifier) { m_notifier = notifier; }
    // What asks how a plain text file is read (at Open) or written (at Save As), unless this stands in for it (tests): the form to start from and out, and the file's bytes when reading; true to go on.
    void setTextFormChooser(const std::function<bool(write::TextForm *, const QByteArray *)> &chooser) { m_textFormChooser = chooser; }
    // What asks the person before a save to a format that holds less than the document (the parts it would lose, listed): Keep saves it there anyway, Docx
    // saves a .docx beside it instead, Cancel saves nothing. A message box, unless this stands in for it (tests). Without it, and with a notifier standing in
    // for the messages, the save goes ahead and says afterward what was left out.
    enum class FormatChoice { Keep, Docx, Cancel };
    void setFormatAsker(const std::function<FormatChoice(const QStringList &)> &asker) { m_formatAsker = asker; }
    // The pages JeffWrite adds to Options after the shared ones (Save, Display); what they set applies to this window at once and to each new one.
    QVector<OptionsPage> optionsPages();
    // The folder the Open and Save As boxes start in when no file leads them: the one Options > Save names, else Documents.
    // Starts an untitled document from one of the templates JeffWrite comes with (by its id, see core/templates.h): in this window if it holds a new document nobody has touched,
    // else in a window of its own. False for an id that names none.
    bool newFromBuiltInTemplate(const QString &id);
    // The two runs a print on both sides by hand is made of: the odd pages of the range, then the even ones, last first.
    QVector<WriteOutputOptions> handDuplexRuns(const WriteOutputOptions &options);
    // What asks the person to turn the stack over between the two runs: a message box, unless this stands in for it (tests); false to stop there.
    void setStackTurner(const std::function<bool()> &turner) { m_stackTurner = turner; }
    // Email: makes a message as a .eml file (asking where to put it) with the document, the document as a PDF, or its pages as pictures; the person opens it in an email program.
    enum class EmailWhat { Document, Pdf, Pages };
    // `protect`: a password for the PDF of the Pdf form (a document as a file keeps the password it has)
    bool exportEmail(EmailWhat what, const jp::PdfProtection &protect = jp::PdfProtection());
    // The pages (by index) as a PDF, in memory; empty, with the reason, when they can't be made.
    QByteArray pdfBytes(const QVector<int> &pages, QString *error, bool archive = false);
    // The same with the choices of Export to PDF (the size, the properties, the bookmarks, the tags, and PDF/A); `notTagged` is given the reason when tags were asked for and left out.
    QByteArray pdfBytes(const QVector<int> &pages, QString *error, const WriteOutputOptions &options, QString *notTagged = nullptr);
    // Version history: named copies of the document kept on this computer (see app/versionstore.h). Each needs a file the document has been saved as.
    QVector<write::DocVersion> versions() const;
    bool saveVersion(const QString &name);
    // The document becomes the version (what it was is kept first, as a version, so that nothing is lost); it is then changed, to be saved.
    bool restoreVersion(const QString &file);
    // Opens a kept version as a copy of its own, under the ending of its kind when it holds macros.
    bool openVersionCopy(const QString &file);
    // The version and the document compared, in a new window (as Review > Compare makes it); the changes found, -1 when it can't be done.
    int compareWithVersion(const QString &file);
    // Version History on the Info page: the list with its buttons.
    void versionHistory();
    // Export to PDF with the pages the options name (the range only: the printer choices are for Print); false, with nothing written, when no page is named.
    bool exportPdfPages(const WriteOutputOptions &options);
    // Asks which pages (all, the current page, or a range), then exports them.
    bool exportPdfAsk();
    // A copy of the document with only the selection left in it (its page setup, styles, headers, and footers stay), for printing the selection; null when nothing is selected.
    std::unique_ptr<write::WriteDoc> selectionDocument();
    // The page `index` of what `options` prints, as a picture `width` pixels wide (the selection's own pages for Range::Selection), and its size in points.
    QImage outputPageImage(const WriteOutputOptions &options, int index, int width);
    QSizeF outputPageSize(const WriteOutputOptions &options, int index);
    // How far the page is turned on its sheet when it prints (0, 90, 180, or 270 degrees clockwise): an envelope fed another way, a page alone on its sheet. 0 wherever the turn does not apply.
    int outputPageTurn(const WriteOutputOptions &options, int index);
    // Whether the print as the options ask would leave a fed envelope unturned (several pages to a sheet, scaled to paper, a turned sheet, or a book fold) while the document has one.
    bool outputLeavesEnvelopeUnturned(const WriteOutputOptions &options);
    // The printed view of the document (its markup and hidden text as the options say): its pages are counted, sized, and drawn once for a choice and kept until a choice or the document changes.
    struct PrintedView {
        QString key;
        int count = 0, current = 0;
        QVector<int> sections;
        QVector<QSizeF> sizes;
        QHash<QPair<int, int>, QImage> images;   // (page, width in pixels)
        int own = 0;   // the document's own pages: `count` is these and the pages of `tail`
        std::shared_ptr<write::WriteDoc> tail;   // the page or pages that list the properties (none unless asked for)
    };
    std::shared_ptr<write::WriteDoc> blankTail();
    std::shared_ptr<write::WriteDoc> propertiesPages(int ownPages, std::shared_ptr<write::WriteDoc> after = nullptr);
    std::shared_ptr<write::WriteDoc> markupListPages();
    PrintedView &printedView(const WriteOutputOptions &options);
    PrintedView m_printedView;
    int m_printedLayouts = 0;
    // Where editing stopped: the place is kept with the file's name when the window closes and when the file is saved, and the file opens there again.
    void rememberPlace();
    // The last three places the text was edited, the latest first (Shift+F5 goes to each in turn).
    QList<int> editPlaces() const { return m_editPlaces; }
    void resetEditPlaces();
    void goToLastPlace();
    // What a printer is made ready with after the window has set it up (tests: a printer that writes to a file stands in for a real one).
    void setPrinterPreparer(const std::function<void(QPrinter &)> &preparer) { m_printerPreparer = preparer; }
    // The printer the jobs go to, kept between them so that what Printer Properties set on it is what prints.
    QPrinter &printer();
    // Automatic recovery: a copy of unsaved work (the timer writes it at the interval Options sets), and the copies a run that crashed left.
    void autoRecover();
    QString recoveryCopy() const { return m_recoveryCopy; }
    // A copy is being made on a worker thread (the timer skips its turn meanwhile). `hook` is called on that thread before the copy is made: a test holds the thread there while the window goes on.
    bool recoveryBusy() const { return m_recoveryWriter.busy(); }
    void setRecoveryHook(std::function<void()> hook) { m_recoveryHook = std::move(hook); }
    void offerRecovery(bool askIfNone = false);
    WriteWindow *openRecovered(const recovery::Recovered &r, QString *error = nullptr);

    // ---- the File screen's Info page: properties, protection, and Inspect
    // The page, for the document as it is now.
    QWidget *buildInfoPage(QWidget *parent);
    // What Inspect Document looks for and can take out; the box shows them.
    QVector<InspectItem> inspectItems();
    void inspectDocument();
    // Lists what an .odt file can't hold of the document; Check Compatibility offers it with .rtf and .txt (the shared box, libs/shell/app/compatdialog.h).
    QStringList incompatibilities();
    jp::CompatAnswer odtAnswer();   // the same, or that it could not be worked out
    // A test's hook: called after each file Save Each as a File has made, with the number made so far (empty in the program).
    std::function<void(int)> afterMergeFileForTest;
    jp::CompatAnswer withMergeExclusions(jp::CompatAnswer answer);   // with the line for the recipients a mail merge leaves out, where it has some
    jp::CompatHost compatHost();
    void checkCompatibility(int format = 0);
    // Mark as Final: the document is saved, then held for reading only; off, it can be edited again.
    void setMarkedFinal(bool on);
    // Encrypt with Password: asks for the password and keeps it; the file is written protected when it is saved.
    void encryptWithPassword();
    bool isPasswordProtected() const { return m_fileProtected; }
    // The reason Mark as Final can't be done for this document, "" when it can.
    QString markFinalBlocked() const;
    // Whether the document is set to open for reading only each time (a property it keeps in its file); turning it off also lets this window edit.
    bool alwaysOpensReadOnly() const;
    QString alwaysReadOnlyBlocked() const;
    void setAlwaysOpenReadOnly(bool on);
    // Takes the personal information out of the properties, and keeps it out (a later change of a property does not name the person again).
    int removePersonalInformation();
    void authorNewDocument();   // a document made new has the user name of Options as its author, when it has none
    // Applies properties the person edited (the dates and counts are brought up to date).
    void applyProperties(const office::PackageProps &props);

    // The File screen over the window, on a page ("new", "open", "print", "export", "about"; Open when none is named), and back.
    void showFileScreen(const QString &page = QString());
    FileScreen *fileScreen() const override;
    void showFileScreenPage(const QString &page) override { showFileScreen(page); }
    QStringList optionsPageTitles() const override;
    void hideFileScreen();
    bool printOutput(const WriteOutputOptions &options, bool asked = false);
    void updateFieldsBeforePrinting();
    bool exportPdf();
    // The margins of the document as the Print page has them: the id of the preset every section has ("normal", "narrow", "moderate", "wide", or "mirrored"; empty for the same other
    // margins in every section; "different" when the sections differ), the margins of the cursor's section in points (the gutter on the left), and the Print page's choice: a preset gives all
    // four margins of every section its numbers, keeps each section's gutter, and sets the document's mirror margins (on for Mirrored, off for the others), as one step; "custom" opens Page
    // Setup; "different" is not a choice and does nothing. False when nothing was changed.
    QString marginsPreset() const;
    QMarginsF pageMargins() const;
    bool setMargins(const QString &preset);
    // Shrink by One Page: the text made a little smaller, step by step, until the document is one page shorter. It is tried on a copy first: when it can't be done, nothing is changed
    // (and nothing is left to redo); when it can, the document is changed in one step of the history. False when nothing was changed.
    bool shrinkByOnePage();
    // Save as Plain Text: asks for the encoding, the line ends, and the file; and the writing itself (an empty path asks nothing and writes nothing).
    bool exportTextAsk();
    bool exportText(const QString &path, write::TextEncoding encoding, write::LineEnds ends, int codePage = 1252, bool lineBreaks = false);
    // Save as Web Page (the page with its looks and pictures in one file) or as Filtered Web Page (the structure alone): asks for the file, and the writing itself.
    bool exportWebAsk(bool singleFile);
    bool exportWeb(const QString &path, bool singleFile);
    // Save as E-book (EPUB): asks for the title, the author, whether the first picture is the cover, and the file; and the writing itself (an empty title or author is the document's own).
    bool exportEpubAsk();
    bool exportEpub(const QString &path, const QString &title, const QString &author, bool cover);
    // Asks how a text file is read or written (the encoding and line ends, with a preview of `sample`, the file's bytes, if given); false if cancelled. Tests stand in for the dialog.
    bool askTextForm(const QString &title, const QString &intro, write::TextForm *form, const QByteArray *sample = nullptr);
    // Asks what the message holds (the document, a PDF, or the pages), then makes it as exportEmail does.
    bool exportEmailAsk();
    // What the Make an Email box says about macros when the document goes as a file: that it keeps them and what the attachment is named; empty when it has none.
    QString emailMacrosNote() const;
    // Pack and Go (File > Export): the document saved in a ZIP or a folder with the fonts it uses and the files it links to, their links moved inside (libs/shell/app/packandgo.h). packAndGo asks where
    // and shows what was packed; packAndGoTo makes the package at `destination` (a test calls it).
    bool packAndGo(bool toFolder);
    PackReport packAndGoTo(const QString &destination, PackMode mode, const PackAsk &ask = PackAsk(), const PackLimits &limits = PackLimits());
    // The pages that an output covers (from 0), for the options and the document.
    QVector<int> outputPages(const WriteOutputOptions &options);
    // The pages the printed view has (what the Print page says the document has), and how many times the document was laid out for it (a test counts them).
    int outputPageCount(const WriteOutputOptions &options) { return printedView(options).count; }
    // Forgets the printed view (the Print page does when it opens: the page setup may have changed since).
    void forgetPrintedView() { m_printedView = PrintedView(); }
    int printedViewLayouts() const { return m_printedLayouts; }

    // The Spelling pane on the right of the window, begun at the caret.
    void showSpelling();
    void showHelp(const QString &topic = QString());
    HelpView *helpView() const { return m_help; }

    // The Navigation pane on the left (made when first shown, so null before): View > Navigation Pane.
    void showNavigationPane(bool show = true);
    // Moves the section the caret is in (the nearest heading above it, with what is under it) past its neighbor of the same level.
    void moveSectionAtCaret(bool up);
    NavigationPane *navigationPane() const { return m_nav; }
    // Focus mode: the ribbon, ruler, status bar, and panes hidden and the window full screen (View > Focus, F11; Esc leaves it).
    void setFocusMode(bool on);
    bool focusMode() const { return m_focusMode; }
    // Read Mode (View > Read Mode): Focus mode with the pages side by side, each fitted to the window, and nothing typed; Esc, F11, or the command again leaves it.
    bool readMode() const { return m_readMode; }
    void setReadMode(bool on);
    // Read Mode's bar (at the foot of the window): the page you are on, previous and next, zoom, and the way out. Made the first time Read Mode is on.
    void makeReadBar();
    void syncReadBar();
    void readPage(int step);
    int readAt() const;
    // Outline view (View > Outline): the paragraphs as a tree to promote, demote, and move, in place of the pages; the Outlining tab is there while it is.
    bool outlineMode() const { return m_outlineOn; }
    void setOutlineMode(bool on);
    // Draft (View > Draft): the pages run on without edges, headers, or footers; Print Layout and Outline each end it.
    void setDraftView(bool on);
    void setWebView(bool on);
    WriteOutlineView *outlineView() const { return m_outline; }
    // View > Split: a second pane under the pages shows the same document, scrolled and zoomed on its own, for looking at one place while writing in another. It does not take typing.
    write::PageView *splitView() const { return m_split; }
    void setSplit(bool on);
    // View > Window: windows of JeffWrite placed side by side with their scrolling tied together (the other window is `sideBySidePartner()`), and the windows placed in rows or a stack.
    void setSideBySide(bool on);
    WriteWindow *sideBySidePartner() const { return m_sidePartner; }
    static QList<WriteWindow *> writeWindows();
    static void arrangeAllWindows();
    static void cascadeWindows();

    // The Styles pane on the right (made when first asked for, so null before).
    void showStylesPane();
    // The Style Inspector: the paragraph style, the character style, and what the text says besides them where the caret is, with a button to take each off.
    void showStyleInspector();
    AppliedFormatPane *styleInspector() const { return m_inspector; }
    StylesPane *stylesPane() const { return m_styles; }

    // The Reviewing pane on the right (made when first asked for, so null before): Review > Reviewing Pane, with the page ("comments" or "changes") it is to show.
    void showReviewPane(bool changes = false);
    ReviewPane *reviewPane() const { return m_review; }
    // Shows a change where it is: in the text, or in the header, footer, or note that holds it.
    void showRevision(const write::StoryRevision &r);
    // Display for Review: how the document shows its tracked changes and comments. Not saved with the document.
    enum class ReviewView { SimpleMarkup, AllMarkup, NoMarkup, Original };
    ReviewView reviewView() const { return m_reviewView; }
    void setReviewView(ReviewView view);
    // How tracked changes are drawn (the person's choice, kept in the app's settings for every window): takes the choice, keeps it, and redraws every open window. loadRevisionMarkup
    // takes what the settings hold (the first window does it; the tests do it to see what was kept).
    static void applyRevisionMarkup(const tp::RevisionMarkup &markup);
    static void loadRevisionMarkup();

    // Copy Formatting: picked up (Once, or Locked by a double click on its button) it holds the look of the selection, and paints it on each selection made with the mouse until it
    // paints once, or until Esc. Turning it on copies the look of the selection as it is then.
    enum class PainterMode { Off, Once, Locked };
    PainterMode painterMode() const { return m_painter; }
    // Highlighting with the pointer: each selection made with the mouse is highlighted in the color chosen (an empty name takes the highlight off), until Stop Highlighting or Esc.
    bool highlighting() const { return m_highlighting; }
    void startHighlighting(const QString &name);
    void stopHighlighting();
    void setPainterMode(PainterMode mode);
    // Paints the selection with the look held (what the end of a selection by the mouse does while the painter is on).
    void paintFormatNow();

    // The Find and Replace pane on the right (made when first asked for, so null before); `replace` puts the cursor in Replace with.
    void showFindPane(bool replace = false);
    // Replace Fonts: the box that swaps one font the document uses for another everywhere (text, styles, tables, shapes, headers, footers, and notes); one step of Undo.
    void replaceFonts();
    WriteFindPane *findPane() const { return m_find; }
    // A search on a thread of its own is under way (or is done): no change of the document, by the window's commands or by the page, until the end. Counted, and the read-only state is not touched.
    void blockEditsForSearch(bool on);

protected:
    void closeEvent(QCloseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void changeEvent(QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void openDropped(const QStringList &paths);
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

public:
    // For tests: a command of the window, with the id given, that Repeat does again.
    QAction *addRepeatableCommandForTest(const QString &id, const std::function<void()> &fn);
    // A test's hook: told each command's id and whether the numbers were still picked once the rule had been applied; true runs nothing of the command.
    void setCommandHookForTest(std::function<bool(const QString &, bool)> hook) { m_commandHookForTest = std::move(hook); }
    // Whether Repeat does the command again: formatting, paragraph, style, list, table, and insert commands that take nothing from a box; not file, view, find, review, or clipboard ones.
    static bool repeatableCommand(const QString &id);

private:
    // Repeat (F4): the last command done again on the selection of now. A command that can be repeated is recorded by mk (by its id) or by recordRepeat (one whose value is chosen elsewhere);
    // the typing of a run of words is recorded when the run begins. Nothing is kept for a document that is gone, and a command is refused as it was when it was given.
    bool refuseCommand(const QString &id, bool *openHere = nullptr);
    // The one rule for picked numbers (PageView::numbersPicked), asked as each command is dispatched: a command of the look of characters, Copy, Undo, Redo, or Select Numbers works on them; every other
    // command lets them go first (the highlight is gone) and then runs as it does at the caret. True only when a test's hook (below) says to run nothing.
    bool numbersLetGoBefore(const QString &id);
    void runWhereOpen(bool openHere, const std::function<void()> &fn);
    void recordRepeat(const QString &name, std::function<void()> again, quint64 document = 0);
    // A change whose value was chosen in a box of the ribbon: done now, and recorded so that Repeat does it again on the selection of then. False when it was refused.
    bool changeAndRepeat(const QString &name, const std::function<void()> &change, bool boxTakesIt = false);
    static bool boxTakesCommand(const QString &id);
    bool refuseInBox(bool boxTakesIt);
    void syncHistoryActions();
    std::optional<bool> toggleResult(const QString &id) const;
    void applyToggle(const QString &id, bool on);
    void runRepeat();
    void runRepeatStep(const QString &name, const std::function<void()> &fn);
    void createRepeatActions();
    void updateRepeatActions();
    QMenu *buildHistoryMenu(QWidget *owner, bool redo);
    jp::RepeatCommand *m_repeat = nullptr;
    QSet<QString> m_testRepeatable;
    std::function<bool(const QString &, bool)> m_commandHookForTest;
    QAction *m_repeatCtrlY = nullptr;
    quint64 m_documentCounter = 0;
    bool m_repeatIsTyping = false;
    QAction *mk(const QString &id, const QString &text, const QString &iconName, const QKeySequence &key, const std::function<void()> &fn, bool checkable = false);
    void createActions();
    void createFormatActions();
    void createLayoutActions();
    void createViewActions();
    void createFileActions();
    void createHelpActions();
    void createReviewActions();
    void applyReviewView();
    void refreshReviewUi();
    void updateReviewState();
    void newComment();
    void gotoChange(bool forward);
    QString resolvedMessage(bool accept, int n, int kept, bool stopTracking) const;
    void gotoComment(bool forward);
    int resolveShown(bool accept);
    QVector<write::StoryRevision> shownRevisions() const;
    void resolveHere(bool accept);
    void showBoxRevision(const write::StoryRevision &r);
    void resolveInBox(bool accept);
    void addReviewContextMenu(QMenu &menu);
    void addLinkFieldNoteContextMenu(QMenu &menu);
    void createEditingActions();
    void createHeaderFooterActions();
    void createNoteActions();
    void insertNoteWithMark(bool endnote, const QString &mark);
    void createFieldActions();
    void createRefsActions();
    void reloadDocument();
    void updateFieldsNow();
    void createTableActions();
    void createPictureActions();
    void createShapeActions();
    void createGridActions();   // writewindow_grid.cpp: the drawing grid and the alignment guides
    void applyGridView();
    void keepGridChoices(const SnapOptions &options, bool spacingAsDefault = false);
    void mergeShapes(jp::pathops::Op op);
    void createPictureAdjustActions();
    void insertEquationDialog();
    void equationDialog(const QString &pick);   // Insert or Edit Equation, with what a button of the Equation tab puts in the line
    int equationNearCaret(QByteArray *markup = nullptr) const;   // the position of the equation selected by itself or next to the caret (what the Equation tab's commands change), or -1
    int selectedEquation() const;               // the position of the equation selected by itself, or -1
    void createEquationTabActions();
    void createChartActions();
    void chartRibbonParts(RibbonParts &parts);
    void refreshChartUi();
    void placeChartButtons();
    // (the shared chart editor, app/chartdesign.h, asks these of the window)
    QWidget *chartParent() override { return this; }
    bool chartKeepsDataTable() const override { return !isOpenDocumentPath(m_path); }
    bool chartNow(office::Chart *out) override;
    QString chartId() override;
    QSizeF chartSize() override;
    office::Theme chartTheme() override;
    bool changeChart(const QString &label, const std::function<void(office::Chart *)> &edit) override;
    void chartNotice(const QString &title, const QString &text, bool warning) override;
    QByteArray chartWorkbook() override;
    bool changeChartWorkbookData(const QString &label, const office::sheet::ChartData &data) override;
    bool chartSheetSource(office::Chart *chart, QByteArray *workbook, bool *ours) override;
    bool changeChartSheet(const QString &label, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues) override;
    ChartDesign *m_chartDesign = nullptr;
    ChartButtons *m_chartButtons = nullptr;
    QTimer m_chartButtonsTimer;
    void editChartData();
    void editChartTitle();
    void editChartAxisTitle(bool values);
    void cropSelectedPicture();
    // Sharpen and soften, color temperature, and the artistic effects: `change` sets what the selected picture's filters come to (the shared commands of app/picturetools.h).
    void changePictureFilters(const std::function<void(PictureItem &)> &change);
    void editWrapPoints();
    void addWrapDetails(QMenu *menu);
    void wrapDistanceDialog();
    void sizePositionDialog();
    void changeSelectedPicture();
    void changeSelectedPictureFromClipboard();
    void compressPicturesDialog();
    void shapeRibbonParts(RibbonParts &parts);
    void refreshShapeUi();
    // Format Shape and Format Picture: the pane for the look of the selected object, and the command that opens it.
    void showFormatPane(bool show);
    void refreshFormatPane();
    void refreshShapeEffectsMenus();
    void editShapeText();
    void turnSelectedShape(double degrees, bool relative);
    void alignSelectedObject(int align);
    void gradientSelectedShape(double angle, bool twoColors);
    void createInsertActions();
    void createObjectActions();
    void refreshObjectUi();
    void objectSaved(int editId, const QByteArray &part, const QByteArray &png, bool stale);
    void createControlActions();
    void refreshControlUi();
    void createLayoutExtraActions();
    void createViewExtraActions();
    void createOutlineActions();
    void outlineEdited();
    void refreshViewUi();
    QString sectionMoveBlocker(int *heading = nullptr) const;
    void refreshSectionMoveUi();
    void refreshGuidesUi();   // View > Ruler Guides and Clear Ruler Guides: off, with the reason, where the guides are not drawn or may not be changed
    void layoutRibbonParts(RibbonParts &parts);
    void themeRibbonParts(RibbonParts &parts);
    void createThemeActions();
    void refreshLayoutUi();
    void insertRibbonParts(RibbonParts &parts);
    void saveSelectionAsBlock();
    // The person's own cover page, table, or text box: saved from the selection to the gallery of its kind (jp::kCoverPagesGallery and the others), and put in from that gallery's list.
    bool saveToOwnGallery(const QString &gallery);
    QMenu *ownBlocksMenu(QWidget *owner, const QString &gallery, const QString &title, QAction *save);
    void expandTextShortcut();
    void refreshInsertUi();
    QString frameBlocker(bool inserting) const;   // why Frame or Insert Frame is off here (empty where it is on)
    void refreshFrameUi();
    void createStyleActions();
    void makeSavedKeyCommands();
    void applyStyleByName(const QString &name);
    void createHomeActions();
    void createListActions();
    void listRibbonParts(RibbonParts &parts);
    void createProtectActions();
    void restrictEditing(bool lockTracking);
    void applyProtection();
    bool protectionAllows(const QString &id) const;
    void updateLanguage();
    void createMailActions();
    void mailRibbonParts(RibbonParts &parts);
    void refreshMailUi();   // (the Mailings commands that need a list of recipients are dimmed without one)
    friend struct MailUi;
    std::shared_ptr<void> m_mailHolder;   // (the Mailings tab: app/writewindow_mail.cpp)
    MailUi *m_mail = nullptr;
    void showStyleDialog(bool create, const QString &styleId = QString());   // (styleId: the style to modify, where it is not the caret's paragraph's)
    void styleNameActivated(int position);   // a double click on a name in the style area
    void modifyListStyleDialog(const QString &id);
    void pictureRibbonParts(RibbonParts &parts);
    void headerRibbonParts(RibbonParts &parts);
    void removeEdited(bool footer);
    void insertPictureFromFile();
    void fillSelectedShapeWithPicture();
    void showSelectionPane();
    QPointer<SelectionPane> m_selectionPane;
    QVector<write::FloatingObject> m_paneObjects;   // what the pane lists, read when the content changes
    QVector<int> m_paneSelection;
    bool m_paneStale = true;
    void insertPictureFromClipboard();
    void insertIconsFromPicker();
    // Insert > Barcode: the shared dialog; with a barcode picture selected it edits that one.
    void insertBarcodeFromDialog();
    void editBarcodeField(int position);   // the dialog of a barcode field, which is changed as the person asks
    void showPageSetupDialog();
    void refreshPictureUi();
    // The Graphics Format tab (app/writewindow_graphics.cpp): the commands for an SVG picture.
    void createGraphicsActions();
    void graphicsRibbonParts(RibbonParts &parts);
    void refreshGraphicsUi(const write::PictureInfo &info);
    void changeSelectedGraphic(bool fromIcons);
    void convertSelectedGraphic();
    void setSelectedGraphicColors(bool fill, const ColorRef &color);
    void addPictureContextMenu(QMenu &menu);
    void tableRibbonParts(RibbonParts &parts);
    void tableCommand(const std::function<void(write::WriteDoc &, QTextCursor &)> &fn);
    void insertTableNow(const write::NewTable &table);
    void refreshTableUi();
    void refreshHeaderFooterTableUi(bool inHeaderFooterTable);
    bool cursorInTable() const;
    void addTableContextMenu(QMenu &menu);
    void headerFooterModeChanged();
    void buildRibbon();
    void watchCopyFormatting(QWidget *root);
    void ribbonParts(RibbonParts &parts);
    void buildStatusBar();
    void refreshUi();
    // The mini toolbar: the common character and paragraph commands in a small bar that floats above words selected with the mouse.
    void createMiniToolbar();
    void updateMiniToolbar(bool show);
    void updateTitle();
    bool maybeSave();
    void notice(const QString &title, const QString &text, bool warning = false);
    void dropRecoveryCopy();
    void makeRecoveryCopy(bool now);
    void changeSection(const std::function<void(flow::Section &)> &change);
    void applyIndentFields();
    void showFontDialog();
    void showParagraphDialog();
    void showZoomDialog();
    void showCustomZoom();
    void showContextMenu(const QPoint &globalPos);
    // Where a PDF is to be written: asked for, or what the stand-in (tests) gives. Empty when none was chosen.
    QString pdfPathToWrite(const QString &title);
    // The sheets (pages by index, -1 for a blank one) of `source` as a PDF with the choices of `options`, in memory; empty, with the reason, when they can't be made.
    // What prints besides the text for these options (the marks over the pages are the window's own, for the document in the window).
    write::PrintLook printLook(const WriteOutputOptions &options, const write::WriteDoc &source) const;
    PdfInfo pdfInfo(bool properties) const;
    void reportOpening(const QString &path);
    QByteArray pdfSheets(write::WriteDoc &source, int sourcePages, const QVector<int> &sheets, const write::SheetLayout &layout, bool grayscale, const WriteOutputOptions &options, QString *error, QString *notTagged);
    QString helpContext() const;
    HelpWindow *showHelpOver(const QString &topic);
    void updateStatus();
    void updateWords();
    void updateCaretPlace();
    void updateProofing();
    void watchProofing();
    void startProofTimer();
    void updateProofingPause();
    void goToNextProofingError();

    ReviewPane *m_review = nullptr;
    QDockWidget *m_reviewDock = nullptr;
    ReviewView m_reviewView = ReviewView::AllMarkup;
    bool m_showInsertionsAndDeletions = true, m_showFormatting = true, m_showComments = true;
    int m_balloons = 0;   // 0 revisions inline, 1 in balloons, 2 only comments and formatting in balloons
    QActionGroup *m_viewGroup = nullptr, *m_balloonGroup = nullptr;
    QToolButton *m_trackLabel = nullptr, *m_proofLabel = nullptr;
    QLabel *m_placeLabel = nullptr;
    QLabel *m_extendLabel = nullptr;   // in the status bar while extend mode (F8) is on
    bool m_updatingReview = false;
    // Whether the text has changes and comments (looked for again when the text changed: at once in a short document, else a moment after the last edit).
    bool m_hasRevisions = false, m_hasComments = false;
    qint64 m_reviewStateRevision = -1;
    // The change last shown by Next, Previous, or the Reviewing pane, with where the caret was put, so the next step goes on from it even when it could not be shown (a header no page uses) or other
    // changes begin at the same place.
    std::optional<write::StoryRevision> m_lastChange;
    const QTextDocument *m_lastCursorStory = nullptr;
    int m_lastCursorAnchor = -1, m_lastCursorPosition = -1;
    bool m_lastChangeShown = true;
    qint64 m_lastChangeStamp = 0;   // (what reviewStamp was when it was visited: an edit since, and Undo, make it no longer "the last one")
    bool m_lastInBox = false;       // (it was visited in the words of a text box being typed in, whose caret is then part of where the visit left things)
    int m_lastBoxAnchor = -1, m_lastBoxPosition = -1;
    const write::StoryRevision *lastVisitedChange() const;
    void rememberChange(const write::StoryRevision &r, bool shown);
    const void *m_reviewStateDoc = nullptr;
    QTimer m_reviewStateTimer;
    std::unique_ptr<write::WriteDoc> m_doc;
    write::PageView *m_view = nullptr;
    Ribbon *m_ribbon = nullptr;
    WriteFileScreen *m_fileScreen = nullptr;
    HelpView *m_help = nullptr;
    QDockWidget *m_helpDock = nullptr;
    QDockWidget *m_spellDock = nullptr;
    QDockWidget *m_onlineDock = nullptr;
    OnlinePicturesPane *m_online = nullptr;
    QDockWidget *m_accessDock = nullptr;
    write::AccessPane *m_accessPane = nullptr;
    write::SpellPane *m_spellPane = nullptr;
    write::LanguageWatch *m_langWatch = nullptr;   // the document's paragraphs typed in another language (owned by the window, made again for each document)
    WriteFindPane *m_find = nullptr;
    QDockWidget *m_findDock = nullptr;
    QDockWidget *m_translateDock = nullptr;
    TranslatePane *m_translatePane = nullptr;
    std::shared_ptr<FunctionHost> m_translateHost;
    std::shared_ptr<translate::EditHooks> m_translateHooks;
    QToolButton *m_langLabel = nullptr;
    QLabel *m_sectionLabel = nullptr;
    QLabel *m_pageLabel = nullptr, *m_wordLabel = nullptr, *m_zoomLabel = nullptr;
    QSlider *m_zoomSlider = nullptr;
    bool m_noteLimitShown = false;   // the status bar has said that the document holds the most notes
    QList<FontCombo *> m_fontCombos;
    QList<SizeCombo *> m_sizeCombos;
    QList<ColorButton *> m_colorButtons;
    flow::TableLine m_penLine{flow::TableLine::Style::Single, 0.5, QColor()};   // the line of the border painter and of the Borders menu (Table Design: Pen Style, Pen Weight, Pen Color)
    bool m_penErases = false;
    void applyBorderPen();
    QList<ColorButton *> m_fontColorButtons;   // (the ones that set the font color: their palette makes a tint as the file does)
    ColorScheme fontColorScheme() const;
    office::Theme m_openedTheme;   // the document's theme as it was opened (Reset to the template's theme)
    QList<ColorButton *> m_pageColorButtons;   // (Design > Page Color)
    QList<MeasureSpin *> m_indentFields;
    QWidget *m_styleGallery = nullptr;
    QPointer<write::WriteDoc> m_galleryDoc;   // the document, and the state of its styles, that the gallery's tiles were made of
    quint64 m_galleryStyles = 0;
    std::function<void(const QString &)> m_linkOpener;
    std::function<QString(const QString &)> m_fieldCodeAsker;
    std::function<bool(double &, int &)> m_hyphenationAsker;
    std::function<bool(QString &, QString &, QString &)> m_alignmentTabAsker;
    std::function<int()> m_pageNumberAsker;
    // Whether the headers and footers hold marked page numbers, kept for the document and the header epoch it was worked out for (refreshUi runs after every change).
    const write::WriteDoc *m_pageNumbersDoc = nullptr;
    quint64 m_pageNumbersEpoch = 0;
    bool m_pageNumbersMarked = false;
    std::function<bool(const QString &)> m_linkAsker;
    std::function<QString()> m_textFileChooser;
    std::function<bool(objects::Source, bool, objects::SourceChoice *)> m_objectAsker;
    EmbeddedEdit *m_objectEdit = nullptr;
    PageSheetEdit *m_sheetEdit = nullptr;
    int m_sheetEditAt = -1;
    QString m_sheetEditOrigin;
    QHash<int, QString> m_objectEdits;   // an edit's number, and the name of the object's package in the document now
    NavigationPane *m_nav = nullptr;
    QDockWidget *m_navDock = nullptr;
    bool m_focusMode = false;
    WriteOutlineView *m_outline = nullptr;
    QVBoxLayout *m_pagesColumn = nullptr;   // the window's column, and the row of the pages in it (it gives its room to the outline while that shows)
    QHBoxLayout *m_pagesBody = nullptr;
    QSplitter *m_splitter = nullptr;
    write::PageView *m_split = nullptr;
    bool m_outlineOn = false, m_outlineBusy = false;
    struct FocusWas {
        bool fullScreen = false, maximized = false, ribbon = true, ruler = true, status = true;
        QList<QPointer<QDockWidget>> docks;
    } m_focusWas;
    bool m_readMode = false;
    QWidget *m_readBar = nullptr;
    QLabel *m_readPosition = nullptr;
    QAbstractButton *m_readPrevious = nullptr, *m_readNext = nullptr;
    QPointer<WriteWindow> m_sidePartner;   // View > View Side by Side: the window this one's scrolling follows, and follows this one's
    QMetaObject::Connection m_sideScroll[2];
    bool m_readOnlyOwn = false;   // (the document's own read-only state: opened so, protected, or marked final; Read Mode holds the window on top of it and is never mixed in)
    struct {
        bool sideToSide = false;
        int zoomMode = 0;
        double zoom = 1;
    } m_readWas;
    StylesPane *m_styles = nullptr;
    QDockWidget *m_stylesDock = nullptr;
    AppliedFormatPane *m_inspector = nullptr;
    bool m_menuOpen = false;   // the right-click menu is up
    QDockWidget *m_inspectorDock = nullptr;
    WriteFormatPane *m_formatPane = nullptr;   // the Format pane of the selected picture, shape, or text box (made when it is first opened)
    QDockWidget *m_formatDock = nullptr;
    void refreshStyleInspector();
    void refreshStyleGallery();   // picks out, in the Styles gallery, the style of the text at the caret
    PainterMode m_painter = PainterMode::Off;
    bool m_highlighting = false;
    QString m_highlightName;
    qint64 m_painterPicked = 0;   // when the painter was picked up (milliseconds since the epoch)
    write::FormatBrush m_brush;
    QList<MeasureSpin *> m_pictureFields;   // the height and width of the Picture Format tab
    QList<MeasureSpin *> m_shapeFields;     // the height and width of the Shape Format tab
    QList<MeasureSpin *> m_graphicFields;   // the height and width of the Graphics Format tab
    QPointer<Gallery> m_graphicStyles;      // its styles, drawn on the graphic that is selected (`m_graphicSample`, made for the SVG whose SHA-1 is `m_graphicSampleKey`)
    QImage m_graphicSample;
    QByteArray m_graphicSampleKey;
    write::Ruler *m_ruler = nullptr;
    write::VerticalRuler *m_vruler = nullptr;
    QList<MeasureSpin *> m_hfFields;        // the header and footer distances of the Header & Footer tab
    QList<MeasureSpin *> m_tableFields;     // the row height and column width of the Table Layout tab
    QWidget *m_tableStyleGallery = nullptr;
    QList<QPointer<QWidget>> m_tableGrids;   // the grids of Insert > Table (off where no table can be made, as the commands beside them are)
    QHash<QString, QAction *> m_actions;
    QString m_ribbonErrors;
    QString m_path;
    QString m_untitled;
    QString m_defaultUntitled;   // the name this window began with ("Document1"): a name the window was given later ("Copy of ...", a recovered title) is kept
    QString m_recoveryCopy, m_recoveredFrom;
    std::function<void()> m_recoveryHook;
    recovery::AsyncWriter m_recoveryWriter{this};   // makes the copy on a worker thread
    write::SortOptions m_sortOptions;
    QString m_protectKind;   // what the enforced protection of the document allows (readOnly, comments, trackedChanges, or forms), else empty
    bool m_readOnlyByProtection = false;
public:
    // The document is protected for filling in forms: the window holds it read only, but the text that the protection leaves out can be replaced.
    bool formsAllows(const QString &id) const;
    bool formsHeld() const { return m_readOnlyByProtection && m_protectKind == QLatin1String("forms"); }
    // Held read only or for comments only, with the parts everyone may edit open (range permissions).
    bool partsHeld() const { return m_readOnlyByProtection && (m_protectKind == QLatin1String("readOnly") || m_protectKind == QLatin1String("comments")); }
private:
    QString m_titledKind;
    QTimer m_refreshTimer, m_recoverTimer, m_wordTimer, m_proofTimer;
    quint64 m_serial = 0;
    bool m_updatingFields = false;
    MiniToolbar *m_mini = nullptr;
    std::function<QString(const QString &, const QString &)> m_pathChooser;
    QStringList m_offeredFilters;
    std::function<QString()> m_pictureChooser;
    std::function<bool(const QUrl &)> m_urlOpener;
    std::function<void(const QString &, const QString &)> m_notifier;
    std::function<void(QPrinter &)> m_printerPreparer;
    std::unique_ptr<QPrinter> m_printer;
    std::function<FormatChoice(const QStringList &)> m_formatAsker;
    std::function<bool()> m_stackTurner;
    std::unique_ptr<write::WriteDoc> m_selectionDoc;   // the copy that the last count of the pages to print for the selection was made from
    QList<int> m_editPlaces;
    int m_placeStep = 0;
    void recordPlace(int position, int removed = 0, int added = 0);
    void applyDisplayDefaults();
    void applyEditingDefaults();   // Options > Advanced: how a link is followed, and dragging text
    void returnToPlace(const QString &path);
    static QString placeKey(const QString &path);
    FormatChoice askFormatChoice(const QStringList &lost, const QString &kind, const QString &path);
    QSet<QString> m_odtNoted;       // (what the person was told an .odt file can't hold: told again only of what is new)
    std::function<bool(write::TextForm *, const QByteArray *)> m_textFormChooser;
    write::TextForm m_textForm;     // how the plain text file this document came from (or was saved to) is written
    bool m_textFormKnown = false;   // (it was chosen: Save writes the same form without asking again)
    bool m_textNoted = false;       // (the person was told that a text file holds only the words)
    bool m_macrosNoted = false;     // (the person was told that the macros are not saved)
    write::VersionKey m_versions;   // what the versions kept for the file are protected with (they follow a new password when the file is saved)
    QString m_filePassword;         // the password the file opened with or was given: the file is written protected with it (never shown, wiped when the window goes)
    bool m_fileProtected = false;
    bool m_recoveryNoted = false;       // (the person was told that no recovery copy is kept of a protected document)
    bool m_readOnlyByChoice = false;    // (this window is read-only only because the document is set to always open that way)
    bool m_personalInfoRemoved = false; // (Inspect took the personal information out: saving does not put the name of the person back)
    QString m_protectedPath;        // the file a document that has had something left out (see WriteDoc::leftSomethingOut) was opened from: not written over
};

} // namespace jp
