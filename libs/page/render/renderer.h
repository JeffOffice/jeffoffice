#pragma once
// Paints pages and frames with QPainter. The same code renders to the screen,
// thumbnails, PDF, pictures and the printer.

#include "core/bwmode.h"
#include "core/document.h"
#include "core/fill.h"
#include "core/stylefwd.h"
#include "core/wrapoutline.h"
#include "render/textbody.h"
#include "text/textenginefwd.h"
#include "text/textspecial.h"

#include <QDateTime>
#include <QFontMetricsF>
#include <QHash>
#include <QPainterPath>
#include <functional>
#include <memory>

class QPainter;

namespace jp {

// What the paint of SVG pictures did on this thread since the cache was cleared: pictures parsed, and paints that used one already parsed (a test reads them).
struct SvgCacheStats {
    int parses = 0, hits = 0;
};
SvgCacheStats svgCacheStats();
void clearSvgCache();

struct RenderOptions {
    bool output = false;          // printing/exporting: no placeholders or screen-only marks
    TextOutput textOutput = TextOutput::Picture;   // what the text is drawn for (a PDF export, the printer, or a screen or picture)
    int mergeRecord = -1;
    // The time the date and time fields show; unset, the time on the clock. A test, or a caller that needs
    // every page of a long job to say the same minute, sets it.
    QDateTime now;
    bool shadeFields = false;
    bool showSpecial = false;
    int specialKinds = tp::special::All;   // which marks (tp::special bits)
    bool tableGridlines = false;   // dashed gridlines along the edges of table cells that have no line (screen only: never printed, exported, or saved)
    bool grayscale = false;
    // What the page is drawn in (the Grayscale and Black and White views, and printing in them); Color converts nothing.
    ColorView colorView = ColorView::Color;
    // Which kinds of ink an object draws (InkKind bits): the conversion draws each on its own. Not for a caller to set.
    unsigned inkMask = kAllInk;
    // The mode of the group an object is in (an object with none of its own is shown by it); set by the drawing of groups.
    BwMode groupBwMode = BwMode::Auto;
    // In the Grayscale view (not Black and White): an object with a mode of its own is drawn as vectors with its colors made what the mode says, not as pixels (printing to a PDF).
    bool viewVector = false;
    // Black and White: a gradient fill is drawn as one color, its average (set by the drawing of an object's fill; not for a caller to set).
    bool flatFills = false;
    // The pictures a job has converted (each is converted once); a job that prints many pages sets one. Null: each object converts its own.
    std::shared_ptr<InkImageCache> inkCache;
    // Text editing visuals for one story.
    QString editStory;
    int selFrom = -1, selTo = -1;
    QVector<QPair<int, int>> selMore;   // more selected stretches of the same story
    QHash<QString, QVector<QPair<int, int>>> misspelled;   // storyId -> document ranges
    QHash<QString, QVector<QPair<int, int>>> grammar;      // storyId -> document ranges of grammar and style issues
    QHash<QString, QVector<QPair<int, int>>> found;        // storyId -> document ranges a search found (screen only)
    QSet<QString> hidden;         // item ids not to paint (e.g. while dragging a copy)
    // PDF/A forbids transparency: draw any item that needs it as an opaque
    // patch already blended with what lies beneath (rendered at flattenDpi).
    bool flattenTransparency = false;
    bool noWholePixels = false;   // a slide's edges are not made whole pixels (an object a slide show or a morph is moving; set for output flattened for a PDF)
    double flattenDpi = 300;
    // Text: the lines with see-through letters or effects are left out (StoryLayout::seeThroughLines; flattened output draws them as pictures of their own).
    bool plainLinesOnly = false;
    // Output only: pictures are downsampled to at most this resolution (0: keep).
    double maxImageDpi = 0;
    // With maxImageDpi: a picture is made that resolution exactly (a word processor's minimum size), not the first half of its own size that is no finer than a half more than that.
    bool exactImageDpi = false;
    bool noMaster = false;        // the master pages' objects are left out (printing a selection alone)
    bool skipPictures = false;    // spot color plates: pictures print on the process plates
    // Picture filters (core/picturefx.h): by default a picture waits for its filters, so that nothing is ever drawn unfiltered. A window that draws again by itself when they are done
    // (addBlipFilterListener; Editor::changed) may set this: it draws at once what is ready and the rest when the work beside the window ends. Even then a Blur or a Mosaic is never drawn
    // from the unfiltered picture: a flat patch of the picture's average color stands in until it is done. Output (print, PDF, export) always waits.
    bool filtersLater = false;
    // Remove Background: the picture with this id shows the part that goes in this color. Set only by the window's own drawing (the canvas), never by output of any kind.
    QString removalTintItem;
    QColor removalTint;
};

class LayoutCache {
public:
    struct FrameLayout {
        const StoryLayout *layout = nullptr;
        int frame = -1;           // index of this text box within its chain
        double fitScale = 1.0;
        double fitCut = 0;        // and the percent taken off the lines' spacing with it (a slide's text, fitted in the original's steps)
    };

    // How many layouts of a text box's story this thread has made since the program began (a count for tests of cost: a layout that is in the cache is not made again).
    static qint64 layoutsMadeForTest();
    // Layout for a text box (and its whole linked chain). pageNumber is used for
    // boxes on master pages, which show the number of the page being drawn.
    FrameLayout textFrame(const Document &doc, const TextItem &frame, int pageNumber, const RenderOptions &opt);
    // Layout for a single story in one box (shape text, table cells).
    // `fitScale` and `lineCut` are what a shape's text that shrinks to fit is drawn at (see ShapeItem::shrinks).
    // The one way a box's words are set and kept: by a body's fit rule (see render/textbody.h). `fitScale` and `fitCut` get what they are drawn at.
    const StoryLayout *bodyBox(const Document &doc, const QString &storyId, const FrameSpec &spec, const QString &key, const FitRule &rule, double *fitScale = nullptr, double *fitCut = nullptr);
    const StoryLayout *storyBox(const Document &doc, const QString &storyId, const FrameSpec &spec, const QString &key, double fitScale = 1.0, double lineCut = 0);
    // Likewise for a slide's shape whose text shrinks on overflow and isn't kept as a file had it: the first of the program's steps that fits,
    // returned in `fitScale` and `fitCut`.
    const StoryLayout *storyBoxFit(const Document &doc, const QString &storyId, const FrameSpec &spec, const QString &key, double *fitScale, double *fitCut);
    void clear() { m_entries.clear(); m_fields.clear(); m_passFrames.clear(); m_passWrapRooms.clear(); m_flatPatches.clear(); }
    // A flattened page's picture, or the one the same as it that an earlier page had (so that a see-through master's is made one picture for all the pages).
    QImage sharedPatch(const QImage &patch);
    // While a Pass is alive the publication is not changed (a page being painted), so the layout of each text box is worked out once: a chain of
    // boxes is set up whole for each of its boxes otherwise, the square of the chain's length.
    bool inPass() const { return m_pass > 0; }
    // What the pass knows of an object that text goes round (see Renderer::wrapObstacles): how far it reaches, and the room round it once it is made (or that it is a rectangle now, the
    // budget having run out). The work left for the pass's rooms is counted here, in the pass, not in any thread's state: a pass on another cache has its own.
    struct WrapEntry {
        bool known = false, rect = false;
        QRectF reach;
        std::shared_ptr<const WrapRoom> room;
    };
    QHash<QString, WrapEntry> &passWrapRooms() { return m_passWrapRooms; }
    WrapBudget &wrapBudget() { return m_wrapBudget; }
    class Pass {
    public:
        explicit Pass(LayoutCache *c);
        ~Pass();
        Pass(const Pass &) = delete;
        Pass &operator=(const Pass &) = delete;
    private:
        LayoutCache *m_c;
    };

private:
    // What the fields of a story show that its layout's key doesn't say (the date and time, business information, mail merge values), as text,
    // and its notes' text as a number: both in the key, so that the layout is laid out again when they change. The story's fields are found
    // again when it, or a note it refers to, changes.
    QString fieldsKey(const Document &doc, const Story &story, const FieldContext &ctx);
    struct FieldNote {
        int revision = -1;
        quint64 notes = 0;
        StoryFields fields;
    };
    QHash<quint64, FieldNote> m_fields;   // by story serial
    struct Entry {
        QString sig;
        std::shared_ptr<StoryLayout> layout;
        double fitScale = 1.0, fitCut = 0;
    };
    QHash<QString, Entry> m_entries;
    int m_pass = 0;
    QHash<QString, FrameLayout> m_passFrames;   // by box and page, while a Pass is alive
    QHash<QString, WrapEntry> m_passWrapRooms;
    WrapBudget m_wrapBudget = WrapBudget::forPage();   // the room round an object that text goes round, by object, place, and distance: made once for all the boxes
    QList<QImage> m_flatPatches;                // the last few flattened pictures
};

struct PaintContext {
    const Document *doc = nullptr;
    LayoutCache *cache = nullptr;
    RenderOptions opt;
    int pageNumber = 1;           // 1-based number of the page being drawn
    int pageCount = 1;
    std::shared_ptr<QImage> tones;   // Black and White: the tone (0 or 255) of each device pixel drawn so far, which a line or text is made to stand out from (paintPage makes one)
    std::shared_ptr<FieldWork> fieldWork;   // the budget and the texts of the fields of the page being drawn (paintPage makes one; null: each field has its own)
    // For a caller that moves things on a page (a slide show's animations).
    // Unset, a page is painted as it is. `around` is called for each of the
    // page's own objects, not the master pages' (and not when transparency is
    // flattened), in place of painting it: `draw` paints it.
    std::function<void(QPainter *, const Item &, const std::function<void(QPainter *)> &draw)> around;
    // Likewise for the text of a text box or a shape: `paintText` paints the
    // lines of `layout`'s `frame`, with the painter placed as they are placed.
    std::function<void(QPainter *, const Item &, const StoryLayout &layout, int frame, const std::function<void(QPainter *)> &paintText)> aroundText;
    // For a caller that tags the output (a PDF's structure, see render/pagetags.h): called just before and just after each of the page's own objects is painted (`opens`
    // says which; not for a hidden one), and around the text of each cell of a table. Unset, nothing is called.
    std::function<void(QPainter *, const Item &, bool opens)> mark;
    std::function<void(QPainter *, const TableItem &, int row, int col, bool opens)> markCell;
    // Likewise around each paragraph of the text of a text box (given the box, the position where the paragraph begins, and where it is from the box's top), and around each object set in a story's text (a picture
    // in a line). Unset, nothing is called.
    std::function<void(QPainter *, const Item &, int position, double top, bool opens)> markBlock;
    std::function<void(QPainter *, const Item &, bool opens)> markInline;
    // Likewise for what a page draws that is not one of its objects (its background, the objects of its master pages, a catalog's repeated cells): decoration.
    std::function<void(QPainter *, bool opens)> markArtifact;
};

class Renderer {
public:
    // How a document's text is set: its colors, fonts, tab stops, and (a
    // presentation's) slide lines.
    static LayoutEnv layoutEnv(const Document &doc);
    // Paints one page (background, master items, page items) in page coordinates.
    static void paintPage(QPainter *p, const PaintContext &ctx, int pageIndex);
    static void paintMaster(QPainter *p, const PaintContext &ctx, const MasterPage &m, double xOffset = 0);
    // A master page as the canvas shows it while it is edited, over the page rectangle `r`: its background (else the one of the master
    // page under it), the objects of the master pages under it (unless it hides them), and its own objects, placeholders and all.
    static void paintMasterView(QPainter *p, const PaintContext &ctx, const MasterPage &m, const QRectF &r);
    // `mode`: how the slide's background is shown in the Grayscale and Black and White views (the standard's default for it is White, which in Black and White is a white page).
    static void paintBackground(QPainter *p, const PaintContext &ctx, const Fill &bg, const QRectF &r, BwMode mode = BwMode::Auto);
    static void paintItems(QPainter *p, const PaintContext &ctx, const ItemList &items);
    // Whether drawing this item produces any transparency (see-through picture
    // pixels, translucent fills or lines, shadows, glows, soft edges...).
    static bool usesTransparency(const Document &doc, const Item &it);
    // The same for the object itself, not (`withText` false) for see-through letters or effects in the text of a text box or a shape.
    static bool itemUsesTransparency(const Document &doc, const Item &it, bool withText);
    static void paintItem(QPainter *p, const PaintContext &ctx, const Item &it);

    // Frame-local outline used for selection, wrap and shadows.
    static QPainterPath silhouette(const Document &doc, const Item &it);
    // Starting points for Edit Wrap Points: the object's outline, simplified
    // to a polygon of a few dozen points in frame-local coordinates.
    static QPolygonF defaultWrapPolygon(const Document &doc, const Item &it);
    static QPainterPath textArtOutline(const TextArtItem &w);
    // An equation's outlines, in the frame's own coordinates: the layout of its markup (wml/wmlmathpath.h) stretched to the frame. The size the layout is at (its letters' height)
    // is the item's `size`; the natural size of the equation at it, in points, is `natural` if given.
    static QPainterPath equationOutline(const EquationItem &w, QSizeF *natural = nullptr);
    // How many Text Art outlines, and how many pictures of a long one, have been made on this thread since the program began (both are kept): counts for tests of cost.
    // The most pixels an effect buffer (a blurred shadow, a glow, a reflection) has been made with since the program began, and how many sets of them have been made (a picture's are
    // kept for the next paint): for tests of cost.
    static qint64 largestEffectBufferForTest();
    static qint64 effectLayersMadeForTest();
    // Empties the cache of scaled and adjusted copies of pictures (named by the picture's bytes, so one test's copy can stand in for another's), for tests.
    static void clearScaledCopiesForTest();
    static void keepEffectLayersForTest(bool on);   // off: every paint makes them again (to time what keeping them saves)
    static qint64 textArtOutlinesMadeForTest();
    static qint64 linearFormsMadeForTest();
    static qint64 textArtPicturesMadeForTest();
    // shown: a picture drawn into pixels smaller than it is comes back at that size, each pixel the average of those it covers.
    // waitForFilters false: the filters are worked out beside the window and, until they are done, a Blur or Mosaic comes back as a flat patch and the other filters as the unfiltered picture.
    static QImage processedImage(const Document &doc, const PictureItem &pic, const QSizeF &deviceSize, const QSizeF &shown = QSizeF(), const QColor &removalTint = QColor(),
                                bool waitForFilters = true);
    static QImage renderToImage(const PaintContext &ctx, int pageIndex, double scale, bool transparent = false);
    static QImage renderItemsToImage(const PaintContext &ctx, const ItemList &items, double scale, double pad = 4);

    // The objects looked at, and the wrap shapes made, for text boxes since the program began on this thread: a count for tests of cost.
    static qint64 wrapWorkForTest();
    static qint64 wrapRoomsMadeForTest();
    // Wrap obstacles (frame-local polygons and rooms) for a text box on a page.
    static QVector<WrapObstacle> wrapObstacles(const Document &doc, const TextItem &frame, bool *covered = nullptr, LayoutCache *cache = nullptr);   // covered: an object in front wraps around the whole box
    // What a text box's or a shape's words are set by (see render/textbody.h); for a shape, `origin` gets where its text area begins in the shape.
    static TextBody bodyOf(const Document &doc, const TextItem &t);
    static TextBody bodyOf(const Document &doc, const ShapeItem &s, QPointF *origin = nullptr);
    // How much room the words of a text box (its height; its width when its words are turned) or of a shape (its height) need, at least 18 points; -1 for a thing with no words.
    // What "make the box fit its words" sets; one measure for both.
    static double bodyNeed(const PaintContext &ctx, const Item &it);
    static FrameSpec frameSpec(const Document &doc, const TextItem &t, int pageNumber, const RenderOptions &opt, LayoutCache *cache = nullptr);
    // Layout of the text inside a shape or a table cell, with its frame-local origin.
    static const StoryLayout *shapeTextLayout(const PaintContext &ctx, const ShapeItem &s, QPointF *origin, double *fitScale = nullptr, double *fitCut = nullptr);
    // half: 0, or 1 for the second half of a cell divided by a diagonal.
    static const StoryLayout *cellLayout(const PaintContext &ctx, const TableItem &t, int row, int col, QPointF *origin, int half = 0);
    // snap: a slide's solid rules and rectangle outlines into pixels are whole pixels (libs/draw/render/pixelsnap.h); TableRule: a table's cell border, whose ends meet the rules across it.
    enum class Snap { Off, Edges, TableRule };
    static void strokePath(QPainter *p, const QPainterPath &path, const Stroke &s, const ColorScheme &cs, Snap snap = Snap::Off);
};

void boxBlur(QImage &img, int radius);

// Whether the words under the mark of a picture that is too complex to draw fit in `frame` (the picture's frame, in the units it is drawn in), and the box they go in (the frame's own where
// they do not): `fm` are the metrics of the font they are drawn in, and `perUnit` the pixels of that font's device to a unit of the frame. When they do not, only the mark is drawn.
bool tooComplexNoteFits(const QRectF &frame, const QFontMetricsF &fm, double perUnit, const QString &text, QRectF *where);

} // namespace jp
