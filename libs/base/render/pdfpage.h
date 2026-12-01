#pragma once
// PDF pages through PDFium. A page placed in a publication is a picture
// whose image is a one-page PDF (format "pdf"): on screen it's drawn from a
// raster (PDFium's own), and in PDFs, printing and SVG it's drawn as the
// page's own paths, glyph outlines and pictures, so it stays sharp.

#include <QByteArray>
#include <QImage>
#include <QRectF>
#include <QRegion>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QVector>

#include <memory>

class QPainter;

namespace jp {

// The most a page may take to draw, in the weighted pixels of PdfDocument::drawingWork (about a nanosecond each, so about 4 seconds): real pages take under 1 second on a
// computer of today, and the fewest it takes to hold a page up that long is a page of a thousand see-through fills the page's size.
constexpr qint64 kMostPageWork = 4000000000LL;
// The most bytes of pictures stored as JPEG that a page's count reads (to count their scans): real pages hold a few megabytes; past it the page is counted as one that takes more than a page may.
constexpr qint64 kMostPageJpegBytes = 512LL * 1024 * 1024;
// The most objects a page's count walks (those inside forms too): a page of real work has under 300,000, and the walk takes about a microsecond for each.
constexpr qint64 kMostPageObjects = 3000000;

// What a page holds that takes time to draw, counted from its objects and without drawing: each in pixels at the size asked for, cut to the page, so a shape much larger than
// the page counts as the page.
struct PdfPageCost {
    double objects = 0;          // objects walked, those in forms too
    double forms = 0;
    double opaquePx = 0;         // plain fills and strokes, and (as text) the area its letters' lines cover
    double alphaPx = 0;          // fills and strokes that show through
    double formAlphaPx = 0;      // forms that show through as a whole (each is drawn into a picture of its own first)
    double shadingPx = 0;
    double imagePx = 0;          // the pictures' own pixels
    double jpegWork = 0;         // what the scans and bytes of the pictures stored as JPEG add to decode (PDFium's own decoder), in the weighted pixels of weigh: the work of jp::jpegDecodeWork, about half a nanosecond a pixel-pass
    double jpegBytes = 0;        // the bytes of those pictures that were read to count their scans (at most kMostPageJpegBytes for a page; past it the page is counted as past what can be counted, as at kMostPageObjects)
    double imageAreaPx = 0;      // the area pictures cover
    double textObjects = 0;
    double textLetters = 0;      // as many as the runs' lengths allow, at the most
    double segments = 0;         // the points of the outlines
    double patternPx = 0;        // what fills and strokes painted with a tiling pattern cover (its tiles are counted from the file, see viaWork)
    double textSizes = 0;        // the different sizes the letters are drawn at (to a few percent, 64 at the most)
    double textEm2 = 0;          // the letters' count times the square of each run's size in points: what the glyph procedures of Type 3 fonts are drawn over
    double viaWork = 0;          // the weighted pixels of what the page's objects hide: the tiles of its patterns and the glyph procedures of its Type 3 fonts, from their own content
    bool capped = false;         // the walk stopped at kMostPageObjects
};

class PdfDocument {
public:
    // keeps its own copy; `password` opens a PDF that has one (the open password or the owner's)
    explicit PdfDocument(const QByteArray &bytes, const QString &password = QString());
    ~PdfDocument();
    PdfDocument(const PdfDocument &) = delete;
    PdfDocument &operator=(const PdfDocument &) = delete;

    bool isValid() const;
    // Whether the PDF could not be opened for want of the right password (none was given, or it was wrong).
    bool needsPassword() const;
    // Whether the PDF, opened as it was, asks not to have its text and pictures copied (an owner's limit: a request, not a protection).
    bool asksNotToBeCopied() const;
    int pageCount() const;
    QSizeF pageSize(int page) const;             // points, as the page shows (turned pages turned)
    QByteArray extractPage(int page) const;      // the page alone, as a one-page PDF
    QImage render(int page, const QSize &px) const;   // PDFium's raster, white behind it; a null image when the page would take more than kMostPageWork to draw at `px`
    // What the page holds that takes time to draw at `px`, counted from its objects (those in forms too, to any depth) without drawing it.
    PdfPageCost pageCost(int page, const QSize &px) const;
    // That cost in weighted pixels (about a nanosecond each; saturating): what the page takes to draw. A page past kMostPageWork is not drawn by render().
    static qint64 weigh(const PdfPageCost &cost);
    // The same, not rounded to whole numbers and not saturated (for counts that are added up and multiplied before they are).
    static double weighExact(const PdfPageCost &cost);
    qint64 drawingWork(int page, const QSize &px) const;
    // Draws the page's objects into target as vectors: paths, text (each
    // glyph's outline), pictures, form contents; shadings come from a raster.
    // The drawing is checked against PDFium's own (once per page), and
    // wherever they differ (hidden layers, blending, glyphs it can't name)
    // PDFium's raster is drawn there instead.
    // False, and nothing drawn, for a page that takes more than kMostPageWork to draw (tooComplex).
    bool play(QPainter *p, int page, const QRectF &target) const;
    // Whether the page takes more than kMostPageWork to draw at the size pictures of pages are made (up to 300 dpi, 2,400 pixels on a side). Counted once for each page.
    bool tooComplex(int page) const;
    double rasterShare(int page) const;   // how much of the page play() draws from the raster, 0-1
    // The page's text as a reader that copies it gets it (the letters each glyph says it stands for, in the order the page draws them); empty
    // for a page with none, or past the last.
    QString text(int page) const;
    // The same by lines: the letters on one baseline, in the order the page draws them (what a reader that copies them gets as a line, where a
    // text's lines are not told apart by its own line breaks).
    QStringList lines(int page) const;

    // The bookmarks the reader shows (depth first, `level` 0 for a top one) and the page each goes to (from 0, -1 for none).
    struct OutlineEntry {
        QString title;
        int level = 0;
        int page = -1;
    };
    QVector<OutlineEntry> outline() const;
    // An entry of the document information ("Title", "Author", "Subject", "Keywords", "Creator", "Producer", "CreationDate", "ModDate"), or empty when the file has none.
    QString meta(const QString &key) const;
    // Whether the file says it is tagged (its catalog's mark info), and the tags of a page: its structure elements in the order a screen reader reads them (depth first), each
    // with the words the page draws in its marked content.
    struct StructElement {
        QString type;     // the structure type: P, H1, Figure, Table...
        QString alt;      // its alternative text
        QString text;     // the text drawn in it
        int depth = 0;
        int mcid = -1;    // its marked content on the page, or -1
    };
    // The links a page has (its link annotations): the area to click in points from the page's bottom left, and where it goes: an address, or the page (from 0) and the spot on it.
    struct LinkInfo {
        QRectF rect;
        QString uri;
        int page = -1;
        bool hasSpot = false;
        QPointF spot;
    };
    QVector<LinkInfo> links(int page) const;
    bool isTagged() const;
    QVector<StructElement> structure(int page) const;

    static bool looksLikePdf(const QByteArray &bytes);
    // The document for these bytes, kept for the next ask (a few at a time)
    // so each page is checked once however often it's drawn.
    static std::shared_ptr<const PdfDocument> shared(const QByteArray &bytes);

private:
    struct Check {
        QSize size;        // the check's pixels
        QRegion raster;    // in those pixels: where the raster is used
    };
    Check check(int page) const;
    double pieceWork(int page, const PdfPageCost &cost, double scale) const;
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace jp
