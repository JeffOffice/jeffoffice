#include "render/pdfpage.h"

#include "io/crypto.h"
#include "render/pictureguard.h"
#include "render/pdfpieces.h"

#include <fpdf_annot.h>
#include <fpdf_catalog.h>
#include <fpdf_doc.h>
#include <fpdf_edit.h>
#include <fpdf_ppo.h>
#include <fpdf_save.h>
#include <fpdf_structtree.h>
#include <fpdf_text.h>
#include <fpdf_transformpage.h>
#include <fpdfview.h>

#include <QHash>
#include <QMutex>
#include <QPainter>
#include <QPainterPath>
#include <QRegion>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <set>
#include <vector>

namespace jp {

namespace {

// PDFium keeps global state and isn't safe to use from two threads at once.
QRecursiveMutex &pdfiumLock()
{
    static QRecursiveMutex m;
    return m;
}

void initPdfium()
{
    static const bool done = [] {
        FPDF_LIBRARY_CONFIG cfg{};
        cfg.version = 2;
        FPDF_InitLibraryWithConfig(&cfg);
        return true;
    }();
    Q_UNUSED(done);
}

QTransform toQ(const FS_MATRIX &m) { return QTransform(m.a, m.b, m.c, m.d, m.e, m.f); }

// A path from PDFium's segments: moves, lines, and curves given as their
// two control points and end point, each segment perhaps closing its figure.
template <class Get>
QPainterPath pathFrom(int count, Get segment)
{
    QPainterPath path;
    QVector<QPointF> curve;
    for (int i = 0; i < count; ++i) {
        FPDF_PATHSEGMENT s = segment(i);
        if (!s) continue;
        float x = 0, y = 0;
        FPDFPathSegment_GetPoint(s, &x, &y);
        const QPointF pt(x, y);
        switch (FPDFPathSegment_GetType(s)) {
        case FPDF_SEGMENT_MOVETO: path.moveTo(pt); curve.clear(); break;
        case FPDF_SEGMENT_LINETO: path.lineTo(pt); curve.clear(); break;
        case FPDF_SEGMENT_BEZIERTO:
            curve << pt;
            if (curve.size() == 3) {
                path.cubicTo(curve[0], curve[1], curve[2]);
                curve.clear();
            }
            break;
        default: break;
        }
        if (FPDFPathSegment_GetClose(s)) path.closeSubpath();
    }
    return path;
}

QImage toImage(FPDF_BITMAP bmp)
{
    if (!bmp) return {};
    const int w = FPDFBitmap_GetWidth(bmp), h = FPDFBitmap_GetHeight(bmp), stride = FPDFBitmap_GetStride(bmp);
    const auto *buf = static_cast<const uchar *>(FPDFBitmap_GetBuffer(bmp));
    if (!buf || w <= 0 || h <= 0) return {};
    switch (FPDFBitmap_GetFormat(bmp)) {
    case FPDFBitmap_Gray: return QImage(buf, w, h, stride, QImage::Format_Grayscale8).copy();
    case FPDFBitmap_BGR: return QImage(buf, w, h, stride, QImage::Format_RGB888).rgbSwapped();
    case FPDFBitmap_BGRx: return QImage(buf, w, h, stride, QImage::Format_RGB32).copy();
    case FPDFBitmap_BGRA: return QImage(buf, w, h, stride, QImage::Format_ARGB32).copy();
    default: return {};
    }
}

QColor colorOf(unsigned r, unsigned g, unsigned b, unsigned a) { return QColor(int(r), int(g), int(b), int(a)); }

struct WriteToBytes : FPDF_FILEWRITE {
    QByteArray *out = nullptr;
    static int write(FPDF_FILEWRITE *self, const void *data, unsigned long size)
    {
        static_cast<WriteToBytes *>(self)->out->append(static_cast<const char *>(data), qsizetype(size));
        return 1;
    }
};

} // namespace

namespace {

// What a page's tiling patterns and Type 3 glyph procedures hold, each counted once (at one pixel to the unit of its own space, cut to its own box): the pieces of PdfPieces, and the cost
// of the content of each node from 1.
struct PieceModel {
    PdfPieces pieces;
    QVector<PdfPageCost> ref;
    QVector<char> glyph;
};

} // namespace

struct PdfDocument::Impl {
    QByteArray bytes;
    FPDF_DOCUMENT doc = nullptr;
    bool passwordWanted = false;
    QHash<int, Check> checks;
    QHash<int, bool> complex;
    QHash<int, std::shared_ptr<const PieceModel>> models;
    QHash<qint64, PdfPageCost> costs;   // what pageCost made, by the page and the size (a few)
    const PdfDocument *owner = nullptr;
    // The pieces of page `page`, made from its own file once.
    const PieceModel &model(int page);
    // Whether a reader would make more objects of the page (with its forms, as often as they are drawn) than it can hold (see kMostPageObjects): such a page is not loaded at all.
    bool tooManyObjects(int page);
    // The page, or null for one that does not load or has too many objects to.
    FPDF_PAGE load(int page);
};

PdfDocument::PdfDocument(const QByteArray &bytes, const QString &password) : d(std::make_unique<Impl>())
{
    QMutexLocker lock(&pdfiumLock());
    d->owner = this;
    initPdfium();
    d->bytes = bytes;
    QByteArray word = password.toUtf8();
    d->doc = FPDF_LoadMemDocument64(d->bytes.constData(), size_t(d->bytes.size()), word.isEmpty() ? nullptr : word.constData());
    d->passwordWanted = !d->doc && FPDF_GetLastError() == FPDF_ERR_PASSWORD;
    crypto::wipe(word);
}

PdfDocument::~PdfDocument()
{
    QMutexLocker lock(&pdfiumLock());
    if (d->doc) FPDF_CloseDocument(d->doc);
}

bool PdfDocument::isValid() const { return d->doc != nullptr; }

bool PdfDocument::needsPassword() const { return d->passwordWanted; }

bool PdfDocument::asksNotToBeCopied() const
{
    QMutexLocker lock(&pdfiumLock());
    // (bit 5 of the permissions: copy or extract text and graphics)
    return d->doc && !(FPDF_GetDocPermissions(d->doc) & (1UL << 4));
}

bool PdfDocument::looksLikePdf(const QByteArray &bytes) { return bytes.left(1024).contains("%PDF-"); }

std::shared_ptr<const PdfDocument> PdfDocument::shared(const QByteArray &bytes)
{
    QMutexLocker lock(&pdfiumLock());
    static QList<std::shared_ptr<const PdfDocument>> recent;   // most recent first
    for (int i = 0; i < recent.size(); ++i)
        if (recent[i]->d->bytes == bytes) {
            recent.move(i, 0);
            return recent.first();
        }
    auto doc = std::make_shared<const PdfDocument>(bytes);
    recent.prepend(doc);
    while (recent.size() > 6) recent.removeLast();
    return doc;
}

int PdfDocument::pageCount() const
{
    QMutexLocker lock(&pdfiumLock());
    return d->doc ? FPDF_GetPageCount(d->doc) : 0;
}

QSizeF PdfDocument::pageSize(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    FS_SIZEF s{};
    if (!d->doc || !FPDF_GetPageSizeByIndexF(d->doc, page, &s)) return {};
    return QSizeF(s.width, s.height);
}

QByteArray PdfDocument::extractPage(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    QByteArray out;
    if (!d->doc || page < 0 || page >= FPDF_GetPageCount(d->doc)) return out;
    FPDF_DOCUMENT one = FPDF_CreateNewDocument();
    if (!one) return out;
    const int index = page;
    if (FPDF_ImportPagesByIndex(one, d->doc, &index, 1, 0)) {
        WriteToBytes w;
        w.version = 1;
        w.WriteBlock = &WriteToBytes::write;
        w.out = &out;
        if (!FPDF_SaveAsCopy(one, &w, FPDF_NO_INCREMENTAL)) out.clear();
    }
    FPDF_CloseDocument(one);
    return out;
}

QString PdfDocument::text(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    if (!d->doc || page < 0 || page >= FPDF_GetPageCount(d->doc)) return {};
    FPDF_PAGE pg = d->load(page);
    if (!pg) return {};
    QString out;
    if (FPDF_TEXTPAGE tp = FPDFText_LoadPage(pg)) {
        if (const int n = FPDFText_CountChars(tp); n > 0) {
            QVector<unsigned short> chars(n + 1);
            const int got = FPDFText_GetText(tp, 0, n, chars.data());
            out = QString::fromUtf16(reinterpret_cast<const char16_t *>(chars.constData()), std::max(0, got - 1));
        }
        FPDFText_ClosePage(tp);
    }
    FPDF_ClosePage(pg);
    return out;
}

namespace {

// A UTF-16 string PDFium fills in through a two-call function: first the size in bytes, then the text.
template <class Get>
QString utf16Of(Get get)
{
    const unsigned long n = get(nullptr, 0);
    if (n < 2) return {};
    QByteArray buf(qsizetype(n), '\0');
    get(buf.data(), n);
    return QString::fromUtf16(reinterpret_cast<const char16_t *>(buf.constData()), qsizetype(n / 2) - 1);
}

void readOutline(FPDF_DOCUMENT doc, FPDF_BOOKMARK first, int level, QVector<PdfDocument::OutlineEntry> *out, int *budget)
{
    for (FPDF_BOOKMARK b = first; b && (*budget)-- > 0; b = FPDFBookmark_GetNextSibling(doc, b)) {
        PdfDocument::OutlineEntry e;
        e.level = level;
        e.title = utf16Of([&](void *buf, unsigned long n) { return FPDFBookmark_GetTitle(b, buf, n); });
        if (FPDF_DEST dest = FPDFBookmark_GetDest(doc, b)) e.page = FPDFDest_GetDestPageIndex(doc, dest);
        *out << e;
        if (level < 16) readOutline(doc, FPDFBookmark_GetFirstChild(doc, b), level + 1, out, budget);
    }
}

void readStruct(FPDF_STRUCTELEMENT el, int depth, const QHash<int, QString> &words, QVector<PdfDocument::StructElement> *out, int *budget)
{
    if (!el || (*budget)-- <= 0 || depth > 32) return;
    PdfDocument::StructElement e;
    e.depth = depth;
    e.type = utf16Of([&](void *buf, unsigned long n) { return FPDF_StructElement_GetType(el, buf, n); });
    e.alt = utf16Of([&](void *buf, unsigned long n) { return FPDF_StructElement_GetAltText(el, buf, n); });
    e.mcid = FPDF_StructElement_GetMarkedContentID(el);
    const int kids = FPDF_StructElement_CountChildren(el);
    // (an element drawn in more than one piece lists the marked content of each)
    QVector<int> ids;
    for (int i = 0; i < kids; ++i)
        if (const int id = FPDF_StructElement_GetChildMarkedContentID(el, i); id >= 0) ids << id;
    if (ids.isEmpty() && e.mcid >= 0) ids << e.mcid;
    if (e.mcid < 0 && !ids.isEmpty()) e.mcid = ids.first();
    for (int id : std::as_const(ids)) e.text += (e.text.isEmpty() ? QString() : QStringLiteral(" ")) + words.value(id);
    *out << e;
    for (int i = 0; i < kids; ++i) readStruct(FPDF_StructElement_GetChildAtIndex(el, i), depth + 1, words, out, budget);
}

} // namespace

QVector<PdfDocument::OutlineEntry> PdfDocument::outline() const
{
    QMutexLocker lock(&pdfiumLock());
    QVector<OutlineEntry> out;
    int budget = 100000;
    if (d->doc) readOutline(d->doc, FPDFBookmark_GetFirstChild(d->doc, nullptr), 0, &out, &budget);
    return out;
}

QString PdfDocument::meta(const QString &key) const
{
    QMutexLocker lock(&pdfiumLock());
    if (!d->doc) return {};
    const QByteArray name = key.toLatin1();
    const unsigned long need = FPDF_GetMetaText(d->doc, name.constData(), nullptr, 0);
    if (need <= 2) return {};
    QByteArray buffer(int(need), '\0');
    FPDF_GetMetaText(d->doc, name.constData(), buffer.data(), need);
    return QString::fromUtf16(reinterpret_cast<const char16_t *>(buffer.constData()), int(need / 2) - 1);
}

QVector<PdfDocument::LinkInfo> PdfDocument::links(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    QVector<LinkInfo> out;
    if (!d->doc || page < 0 || page >= FPDF_GetPageCount(d->doc)) return out;
    FPDF_PAGE pg = d->load(page);
    if (!pg) return out;
    for (int i = 0, n = FPDFPage_GetAnnotCount(pg); i < n && i < 100000; ++i) {
        FPDF_ANNOTATION annot = FPDFPage_GetAnnot(pg, i);
        if (!annot) continue;
        FS_RECTF r{};
        FPDF_LINK link = FPDFAnnot_GetSubtype(annot) == FPDF_ANNOT_LINK ? FPDFAnnot_GetLink(annot) : nullptr;
        if (link && FPDFAnnot_GetRect(annot, &r)) {
            LinkInfo info;
            info.rect = QRectF(QPointF(r.left, r.bottom), QPointF(r.right, r.top)).normalized();
            FPDF_DEST dest = FPDFLink_GetDest(d->doc, link);
            if (FPDF_ACTION action = FPDFLink_GetAction(link)) {
                if (FPDFAction_GetType(action) == PDFACTION_URI) {
                    const unsigned long len = FPDFAction_GetURIPath(d->doc, action, nullptr, 0);
                    QByteArray bytes(int(len), '\0');
                    if (len > 0) FPDFAction_GetURIPath(d->doc, action, bytes.data(), len);
                    info.uri = QString::fromLatin1(bytes.constData());
                } else if (!dest) {
                    dest = FPDFAction_GetDest(d->doc, action);
                }
            }
            if (info.uri.isEmpty() && dest) {
                info.page = FPDFDest_GetDestPageIndex(d->doc, dest);
                FPDF_BOOL hasX = 0, hasY = 0, hasZoom = 0;
                FS_FLOAT x = 0, y = 0, zoom = 0;
                if (FPDFDest_GetLocationInPage(dest, &hasX, &hasY, &hasZoom, &x, &y, &zoom) && hasX && hasY) {
                    info.hasSpot = true;
                    info.spot = QPointF(x, y);
                }
            }
            out << info;
        }
        FPDFPage_CloseAnnot(annot);
    }
    FPDF_ClosePage(pg);
    return out;
}

bool PdfDocument::isTagged() const
{
    QMutexLocker lock(&pdfiumLock());
    return d->doc && FPDFCatalog_IsTagged(d->doc);
}

QVector<PdfDocument::StructElement> PdfDocument::structure(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    QVector<StructElement> out;
    if (!d->doc || page < 0 || page >= FPDF_GetPageCount(d->doc)) return out;
    FPDF_PAGE pg = d->load(page);
    if (!pg) return out;
    // The words each marked content draws.
    QHash<int, QString> words;
    if (FPDF_TEXTPAGE tp = FPDFText_LoadPage(pg)) {
        for (int i = 0, n = FPDFPage_CountObjects(pg); i < n; ++i) {
            FPDF_PAGEOBJECT obj = FPDFPage_GetObject(pg, i);
            const int id = FPDFPageObj_GetMarkedContentID(obj);
            if (id < 0 || FPDFPageObj_GetType(obj) != FPDF_PAGEOBJ_TEXT) continue;
            words[id] += utf16Of([&](void *buf, unsigned long len) { return FPDFTextObj_GetText(obj, tp, reinterpret_cast<FPDF_WCHAR *>(buf), len); });
        }
        FPDFText_ClosePage(tp);
    }
    if (FPDF_STRUCTTREE tree = FPDF_StructTree_GetForPage(pg)) {
        int budget = 100000;
        for (int i = 0, n = FPDF_StructTree_CountChildren(tree); i < n; ++i) readStruct(FPDF_StructTree_GetChildAtIndex(tree, i), 0, words, &out, &budget);
        FPDF_StructTree_Close(tree);
    }
    FPDF_ClosePage(pg);
    return out;
}

QStringList PdfDocument::lines(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    QStringList out;
    if (!d->doc || page < 0 || page >= FPDF_GetPageCount(d->doc)) return out;
    FPDF_PAGE pg = d->load(page);
    if (!pg) return out;
    if (FPDF_TEXTPAGE tp = FPDFText_LoadPage(pg)) {
        QString line;
        double baseline = 0, height = 0;
        for (int i = 0, n = FPDFText_CountChars(tp); i < n; ++i) {
            const unsigned u = FPDFText_GetUnicode(tp, i);
            if (u == '\r' || u == '\n') continue;
            double x = 0, y = 0, l = 0, r = 0, b = 0, t = 0;
            // A letter whose baseline is more than half its height off the line's (the line's first letter's, or its own if taller) is on another
            // line; spaces PDFium makes up have no place.
            if (u != ' ' && !FPDFText_IsGenerated(tp, i) && FPDFText_GetCharOrigin(tp, i, &x, &y) && FPDFText_GetCharBox(tp, i, &l, &r, &b, &t) && t > b) {
                if (!line.isEmpty() && std::abs(y - baseline) > 0.5 * std::max(height, t - b)) {
                    out << line;
                    line.clear();
                }
                if (line.isEmpty()) {
                    baseline = y;
                    height = t - b;
                }
            }
            if (u < 0x10000) line += QChar(char16_t(u));
            else line += QString::fromUcs4(reinterpret_cast<const char32_t *>(&u), 1);
        }
        if (!line.isEmpty()) out << line;
        FPDFText_ClosePage(tp);
    }
    FPDF_ClosePage(pg);
    return out;
}

namespace {

struct Box {
    double l, b, r, t;
    Box intersected(const Box &o) const { return {std::max(l, o.l), std::max(b, o.b), std::min(r, o.r), std::min(t, o.t)}; }
    double area() const { return r > l && t > b ? (r - l) * (t - b) : 0; }
};

// Where the walk is: the matrix from the objects' coordinates to the page's, and the box that clips them (the page's, cut to each form's).
struct Walk {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Box clip;
    double scale2 = 1;                       // pixels to the square point
    PdfPageCost *cost = nullptr;
    std::set<int> *sizes = nullptr;          // the letters' sizes seen, to a few percent
};

Box mapped(const Walk &w, float l, float b, float r, float t)
{
    const double xs[4] = {l, r, l, r}, ys[4] = {b, b, t, t};
    Box out{1e300, 1e300, -1e300, -1e300};
    for (int i = 0; i < 4; ++i) {
        const double x = w.a * xs[i] + w.c * ys[i] + w.e, y = w.b * xs[i] + w.d * ys[i] + w.f;
        out.l = std::min(out.l, x); out.r = std::max(out.r, x);
        out.b = std::min(out.b, y); out.t = std::max(out.t, y);
    }
    return out;
}

// A picture stored as a JPEG stream is decoded by PDFium's own decoder, which the picture counter never meets: its scans and the bytes of its file take the time they take for a picture of
// the program's own (jp::jpegDecodeWork: measured 0.4 nanoseconds a pixel-pass on a made page of 480 scans of a 3,000-pixel square, 1.7 seconds). The stream is read as it is stored (the
// library's call for an image object's raw data), at most kMostPageJpegBytes bytes of it for a page; where the stream is not a JPEG that can be read (other filters first, or more than that
// to read) nothing is added, or the page is counted as past what can be counted.
constexpr double kJpegPassNs = 0.5;

void countJpegWork(FPDF_PAGEOBJECT obj, PdfPageCost &cost)
{
    const int filters = FPDFImageObj_GetImageFilterCount(obj);
    if (filters < 1) return;
    char name[16] = {};
    if (FPDFImageObj_GetImageFilter(obj, filters - 1, name, sizeof name) == 0) return;
    if (strcmp(name, "DCTDecode") != 0 && strcmp(name, "DCT") != 0) return;
    // (with other filters before it, the stream as the JPEG decoder is given it is what those filters make of the raw data)
    const auto length = [&](void *buffer, unsigned long size) { return filters == 1 ? FPDFImageObj_GetImageDataRaw(obj, buffer, size) : FPDFImageObj_GetImageDataDecoded(obj, buffer, size); };
    const unsigned long bytes = length(nullptr, 0);
    if (bytes == 0) return;
    if (double(bytes) > jp::kMaxPictureFile || cost.jpegBytes + double(bytes) > double(kMostPageJpegBytes)) {
        cost.capped = true;
        return;
    }
    QByteArray data(qsizetype(bytes), Qt::Uninitialized);
    if (length(data.data(), bytes) != bytes) return;
    cost.jpegBytes += double(bytes);
    if (data.size() < 2 || uchar(data[0]) != 0xFF || uchar(data[1]) != 0xD8) return;
    const jp::PictureHeader header = jp::pictureHeaderOf(data, "jpeg");
    // (the picture's own pixels are counted once already, at the weight of a single pass over them)
    cost.jpegWork += double(header.work) * kJpegPassNs;
}

// The page's objects (and, inside each form, its own, to any depth) added up by what they are. Counting ends at `most` objects.
void countObjects(int count, const std::function<FPDF_PAGEOBJECT(int)> &at, const Walk &w, qint64 most, int depth)
{
    PdfPageCost &cost = *w.cost;
    for (int i = 0; i < count; ++i) {
        if (cost.objects >= double(most)) {
            cost.capped = true;
            return;
        }
        FPDF_PAGEOBJECT obj = at(i);
        cost.objects += 1;
        float l = 0, b = 0, r = 0, t = 0;
        if (!obj || !FPDFPageObj_GetBounds(obj, &l, &b, &r, &t)) continue;
        const int type = FPDFPageObj_GetType(obj);
        const Box whole = mapped(w, l, b, r, t);
        const Box box = whole.intersected(w.clip);
        // (what is outside the page costs nothing but the walk; and no length, however large, is more than the page)
        const double px = box.area() * w.scale2;
        unsigned fillAlpha = 255, strokeAlpha = 255, red, green, blue;
        bool pattern = false, strokePattern = false;
        if (type != FPDF_PAGEOBJ_IMAGE) {
            // (paint that has no color of its own, a pattern or a shading, is drawn pixel by pixel as a shading is)
            pattern = FPDFPageObj_GetFillColor(obj, &red, &green, &blue, &fillAlpha) == 0;
            if (pattern) fillAlpha = 255;
            if (FPDFPageObj_GetStrokeColor(obj, &red, &green, &blue, &strokeAlpha) == 0) strokeAlpha = 255, strokePattern = true;
        }
        // (shows through: a color that is not opaque, a blend that is not the plain one, or a mask over it)
        const bool seen = fillAlpha < 255 || strokeAlpha < 255 || FPDFPageObj_HasTransparency(obj);
        switch (type) {
        case FPDF_PAGEOBJ_TEXT:
            cost.textObjects += 1;
            {
                // (The letters, from the run's length over what a letter is wide, a fifth of the font's size as it is on the page at the least: a run of letters stacked on one another
                // is drawn from the same few shapes, and the shape of each is drawn once. A run that is a space or two counts as one letter.)
                float fontSize = 0;
                FS_MATRIX text{1, 0, 0, 1, 0, 0};
                FPDFTextObj_GetFontSize(obj, &fontSize);
                FPDFPageObj_GetMatrix(obj, &text);
                const double along = std::hypot(w.a * text.a + w.c * text.b, w.b * text.a + w.d * text.b);
                const double em = double(fontSize) * along;
                const double run = std::max(whole.r - whole.l, whole.t - whole.b);
                const double letters = em > 0 && std::isfinite(run) && std::isfinite(em) ? std::min(1e8, std::max(1.0, run / (0.2 * em))) : 1;
                cost.textLetters += letters;
                cost.textEm2 += letters * (em > 0 && std::isfinite(em) ? std::min(em, 1e6) * std::min(em, 1e6) : 0);
                if (pattern) cost.patternPx += px;
                if (w.sizes && w.sizes->size() < 64 && em > 0 && std::isfinite(em)) w.sizes->insert(int(std::lround(std::log(em) * 50)));
            }
            break;
        case FPDF_PAGEOBJ_PATH: {
            int fillMode = 0;
            FPDF_BOOL stroke = 0;
            const bool fills = FPDFPath_GetDrawMode(obj, &fillMode, &stroke) && fillMode != FPDF_FILLMODE_NONE;
            (pattern && fills ? cost.shadingPx : seen ? cost.alphaPx : cost.opaquePx) += px;
            if ((pattern && fills) || (strokePattern && stroke)) cost.patternPx += px;
            cost.segments += std::max(0, FPDFPath_CountSegments(obj));
            break;
        }
        case FPDF_PAGEOBJ_IMAGE: {
            unsigned pw = 0, ph = 0;
            if (FPDFImageObj_GetImagePixelSize(obj, &pw, &ph)) cost.imagePx += double(pw) * double(ph);
            countJpegWork(obj, cost);
            cost.imageAreaPx += px;
            break;
        }
        case FPDF_PAGEOBJ_SHADING:
            cost.shadingPx += px;
            break;
        case FPDF_PAGEOBJ_FORM: {
            cost.forms += 1;
            if (seen) cost.formAlphaPx += px;
            FS_MATRIX m{1, 0, 0, 1, 0, 0};
            Walk inner = w;
            if (FPDFPageObj_GetMatrix(obj, &m)) {
                // (this form's matrix, then the ones outside it)
                inner.a = m.a * w.a + m.b * w.c;
                inner.b = m.a * w.b + m.b * w.d;
                inner.c = m.c * w.a + m.d * w.c;
                inner.d = m.c * w.b + m.d * w.d;
                inner.e = m.e * w.a + m.f * w.c + w.e;
                inner.f = m.e * w.b + m.f * w.d + w.f;
            }
            inner.clip = box;
            const int n = FPDFFormObj_CountObjects(obj);
            if (depth < 64 && n > 0) countObjects(n, [&](int k) { return FPDFFormObj_GetObject(obj, (unsigned long)k); }, inner, most, depth + 1);
            break;
        }
        default:
            break;
        }
        if (cost.capped) return;
    }
}

} // namespace

namespace {

// The page's objects counted, at `scale` pixels to the point.
PdfPageCost walkPage(FPDF_PAGE pg, double scale)
{
    PdfPageCost cost;
    const double wide = FPDF_GetPageWidthF(pg), high = FPDF_GetPageHeightF(pg);
    FS_RECTF box{0, 0, 0, 0};
    Walk w;
    w.cost = &cost;
    w.scale2 = scale * scale;
    std::set<int> sizes;
    w.sizes = &sizes;
    if (FPDF_GetPageBoundingBox(pg, &box)) w.clip = Box{box.left, box.bottom, box.right, box.top};
    else w.clip = Box{0, 0, wide, high};
    countObjects(FPDFPage_CountObjects(pg), [&](int i) { return FPDFPage_GetObject(pg, i); }, w, kMostPageObjects, 0);
    cost.textSizes = double(sizes.size());
    return cost;
}

constexpr double kHugeWork = 1e19;
constexpr double kTileBlit = 40;         // nanoseconds to place one tile of a pattern (a blit of the cell's picture), whatever is in it
constexpr double kGlyphUse = 1500;       // ... to place one glyph from what was made of its procedure
constexpr double kGlyphMake = 3000;      // ... to read a glyph procedure the first time
constexpr int kMostPieceEvaluations = 200000;

// Work in the weights of PdfDocument::weigh, not rounded and not saturated.
double weighed(const PdfPageCost &c)
{
    double work = c.objects * 1000 + c.forms * 2000 + c.opaquePx * 0.5 + c.alphaPx * 9 + c.formAlphaPx * 9 + c.shadingPx * 30 + c.imagePx * 20 + c.imageAreaPx * 1 + c.textObjects * 1000 +
                  c.textLetters * 1500 + c.segments * 1000 + c.viaWork + c.jpegWork;
    if (c.capped) work = std::max(work, double(kMostPageWork) * 2);
    return work;
}

// What the content of a piece costs when a unit of its space is `k2` pixels square: its areas grow with the square of the scale, and are never more than `capPx` for each object (a glyph
// is drawn on the page, whatever its procedure says it covers).
PdfPageCost scaledTo(const PdfPageCost &c, double k2, double capPx)
{
    PdfPageCost o = c;
    const double cap = capPx * std::max(1.0, c.objects);
    for (double PdfPageCost::*field : {&PdfPageCost::opaquePx, &PdfPageCost::alphaPx, &PdfPageCost::formAlphaPx, &PdfPageCost::shadingPx, &PdfPageCost::imageAreaPx, &PdfPageCost::patternPx})
        o.*field = std::min(c.*field * k2, cap);
    return o;
}

// The work of what a node's objects hide, for one page counted: the tiles of its patterns (the cells that its pattern fills cover, each at the cost of its own content, to any depth) and the
// glyph procedures of its Type 3 fonts (each at the cost of its content for each letter, the procedure of a glyph that is one picture counted once). Past what it can count it says so in
// a work no page has.
class PieceWork {
public:
    PieceWork(const PieceModel &m, double pagePx) : m_m(m), m_pagePx(pagePx), m_busy(size_t(m.ref.size()), 0) {}

    // What node `node`'s content costs with `kx` and `ky` pixels to its unit across and down.
    double nodeWork(int node, double kx, double ky, int depth)
    {
        if (node <= 0 || node >= m_m.ref.size() || depth > 8 || m_busy[size_t(node)]) return kHugeWork;
        const PdfPageCost c = scaledTo(m_m.ref[node], kx * ky, m_m.glyph[node] ? m_pagePx : std::numeric_limits<double>::infinity());
        m_busy[size_t(node)] = 1;
        const double work = weighed(c) + extras(node, c, kx, ky, depth + 1);
        m_busy[size_t(node)] = 0;
        return work;
    }

    // What the pieces node `node` can reach add to its own count `c` (made at `kx` and `ky` pixels to the unit).
    double extras(int node, const PdfPageCost &c, double kx, double ky, int depth)
    {
        if (++m_calls > kMostPieceEvaluations || depth > 9) return kHugeWork;
        if (m_m.pieces.tooMany) return kHugeWork;
        const PdfPieces::Node &reach = m_m.pieces.nodes[node];
        double work = 0;
        // (PDFium does not say which fills are painted with a pattern, and its color for one is a plain gray: so all that is painted may be)
        const double paintedPx = std::max(c.patternPx, c.opaquePx + c.alphaPx + c.shadingPx);
        if (paintedPx > 0) {
            double most = 0;
            for (int t : reach.tiles) {
                const PdfPieces::Tile &tile = m_m.pieces.tiles[t];
                if (!(tile.box[2] > tile.box[0] && tile.box[3] > tile.box[1])) continue;
                const double tx = std::hypot(tile.matrix[0], tile.matrix[1]) * kx, ty = std::hypot(tile.matrix[2], tile.matrix[3]) * ky;
                const double step = std::max(tile.xStep * tx, 1e-9) * std::max(tile.yStep * ty, 1e-9);
                const double tiles = std::max(1.0, paintedPx / step);
                most = std::max(most, tiles * (nodeWork(tile.node, tx, ty, depth) + kTileBlit));
            }
            work += most;
        }
        if (c.textLetters > 0 && !reach.fonts.isEmpty()) {
            const double em = std::sqrt(c.textEm2 / c.textLetters);
            double use = 0, once = 0;
            for (int f : reach.fonts) {
                const PdfPieces::Font &font = m_m.pieces.fonts[f];
                const double gx = std::hypot(font.matrix[0], font.matrix[1]) * em * kx, gy = std::hypot(font.matrix[2], font.matrix[3]) * em * ky;
                for (int g : font.glyphs) {
                    // (a glyph that is one picture is made once for each size it is drawn at, then placed; any other is drawn each time, as measured: a glyph of 300 fills takes what 300 fills take)
                    const double drawn = nodeWork(g, gx, gy, depth);
                    const PdfPageCost &ref = m_m.ref[g];
                    once += kGlyphMake;
                    if (ref.objects == 1 && ref.imagePx > 0) {
                        once += drawn * std::max(1.0, c.textSizes);
                        use = std::max(use, kGlyphUse);
                    } else {
                        use = std::max(use, drawn + kGlyphUse);
                    }
                }
            }
            work += c.textLetters * use + once;
        }
        return work;
    }

private:
    const PieceModel &m_m;
    double m_pagePx;
    std::vector<char> m_busy;
    int m_calls = 0;
};

// The pieces of page `page`, made from its own file once (`doc` is its page's document).
std::shared_ptr<const PieceModel> makePieceModel(const QByteArray &onePage)
{
    auto model = std::make_shared<PieceModel>();
    model->pieces = readPdfPieces(onePage);
    const int nodes = int(model->pieces.nodes.size());
    model->ref.resize(nodes);
    model->glyph.assign(nodes, 0);
    for (const PdfPieces::Font &f : std::as_const(model->pieces.fonts))
        for (int g : f.glyphs) model->glyph[g] = 1;
    if (!model->pieces.synthetic.isEmpty()) {
        FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(model->pieces.synthetic.constData(), size_t(model->pieces.synthetic.size()), nullptr);
        if (!doc) model->pieces.unreadable = true;
        for (int node = 1; doc && node < nodes; ++node) {
            if (model->pieces.nodes[node].objects > double(kMostPageObjects)) {
                model->ref[node].capped = true;
            } else if (FPDF_PAGE pg = FPDF_LoadPage(doc, node - 1)) {
                model->ref[node] = walkPage(pg, 1.0);
                FPDF_ClosePage(pg);
            } else {
                model->ref[node].capped = true;
            }
        }
        if (doc) FPDF_CloseDocument(doc);
        model->pieces.synthetic.clear();
    }
    return model;
}

} // namespace

const PieceModel &PdfDocument::Impl::model(int page)
{
    auto it = models.find(page);
    if (it == models.end()) it = models.insert(page, makePieceModel(owner->extractPage(page)));
    return **it;
}

bool PdfDocument::Impl::tooManyObjects(int page)
{
    const PieceModel &m = model(page);
    return !m.pieces.unreadable && !m.pieces.nodes.isEmpty() && m.pieces.nodes[0].objects > double(kMostPageObjects);
}

FPDF_PAGE PdfDocument::Impl::load(int page)
{
    if (!doc || page < 0 || tooManyObjects(page)) return nullptr;
    return FPDF_LoadPage(doc, page);
}

double PdfDocument::pieceWork(int page, const PdfPageCost &cost, double scale) const
{
    const PieceModel &model = d->model(page);
    // (a file that cannot be read as it is written: what it hides cannot be counted, and is not taken to be nothing)
    if (model.pieces.unreadable) return 0;
    if (model.pieces.nodes.isEmpty()) return 0;
    FS_SIZEF size{};
    FPDF_GetPageSizeByIndexF(d->doc, page, &size);
    PieceWork work(model, double(size.width) * size.height * scale * scale);
    return work.extras(0, cost, scale, scale, 0);
}

PdfPageCost PdfDocument::pageCost(int page, const QSize &px) const
{
    QMutexLocker lock(&pdfiumLock());
    PdfPageCost cost;
    if (!d->doc || px.isEmpty()) return cost;
    const qint64 key = (qint64(page) << 40) ^ (qint64(px.width()) << 20) ^ qint64(px.height());
    if (const auto it = d->costs.constFind(key); it != d->costs.cend()) return it.value();
    FPDF_PAGE pg = d->load(page);
    if (!pg) {
        // (a page with more objects than can be held is not read: it is over its budget)
        cost.capped = d->doc && d->tooManyObjects(page);
        return cost;
    }
    const double wide = FPDF_GetPageWidthF(pg), high = FPDF_GetPageHeightF(pg);
    const double scale = wide > 0 && high > 0 ? std::max(px.width() / wide, px.height() / high) : 1;
    cost = walkPage(pg, scale);
    FPDF_ClosePage(pg);
    if (cost.opaquePx + cost.alphaPx + cost.shadingPx > 0 || cost.textLetters > 0) cost.viaWork = pieceWork(page, cost, scale);
    if (d->costs.size() >= 32) d->costs.clear();
    d->costs.insert(key, cost);
    return cost;
}

double PdfDocument::weighExact(const PdfPageCost &c) { return weighed(c); }

qint64 PdfDocument::weigh(const PdfPageCost &c)
{
    // (Nanoseconds a unit takes on the computer the weights were measured on: see the table in tests/pub/tst_pub_pictures.cpp.)
    const double work = weighed(c);
    return work >= 9e18 ? qint64(9000000000000000000LL) : qint64(work);
}

qint64 PdfDocument::drawingWork(int page, const QSize &px) const
{
    // (and the picture itself: made, cleared, and read out, about three nanoseconds a pixel)
    const qint64 raster = qint64(px.width()) * px.height() * 3;
    const qint64 work = weigh(pageCost(page, px));
    return work > std::numeric_limits<qint64>::max() - raster ? std::numeric_limits<qint64>::max() : work + raster;
}

QImage PdfDocument::render(int page, const QSize &px) const
{
    if (!d->doc || px.isEmpty() || px.width() > 20000 || px.height() > 20000) return {};
    if (drawingWork(page, px) > kMostPageWork) return {};
    QMutexLocker lock(&pdfiumLock());
    FPDF_PAGE pg = d->load(page);
    if (!pg) return {};
    FPDF_BITMAP bmp = FPDFBitmap_Create(px.width(), px.height(), 1);
    QImage img;
    if (bmp) {
        // Clear behind it, as a picture with no background.
        FPDFBitmap_FillRect(bmp, 0, 0, px.width(), px.height(), 0x00000000);
        FPDF_RenderPageBitmap(bmp, pg, 0, 0, px.width(), px.height(), 0, 0);
        img = toImage(bmp);
        FPDFBitmap_Destroy(bmp);
    }
    FPDF_ClosePage(pg);
    return img;
}

namespace {

// The page's objects drawn into target as vectors, as well as they can be;
// what PDFium's raster shows differently is found by checkPage().
void playVectors(FPDF_DOCUMENT doc, QPainter *p, int page, const QRectF &target)
{
    FPDF_PAGE pg = FPDF_LoadPage(doc, page);
    if (!pg) return;
    // The page's own space (y up, its shown box) to the target: unturned
    // first, then turned as the page shows, then scaled into place.
    FS_RECTF box{};
    if (!FPDF_GetPageBoundingBox(pg, &box)) box = FS_RECTF{0, float(FPDF_GetPageHeightF(pg)), float(FPDF_GetPageWidthF(pg)), 0};
    const double w0 = box.right - box.left, h0 = box.top - box.bottom;
    if (w0 <= 0 || h0 <= 0) {
        FPDF_ClosePage(pg);
        return;
    }
    QTransform pageXf(1, 0, 0, -1, -box.left, box.top);
    const int turns = ((FPDFPage_GetRotation(pg) % 4) + 4) % 4;
    double dw = w0, dh = h0;
    if (turns == 1) { pageXf *= QTransform(0, 1, -1, 0, h0, 0); dw = h0; dh = w0; }
    else if (turns == 2) pageXf *= QTransform(-1, 0, 0, -1, w0, h0);
    else if (turns == 3) { pageXf *= QTransform(0, -1, 1, 0, 0, w0); dw = h0; dh = w0; }
    pageXf *= QTransform::fromScale(target.width() / dw, target.height() / dh) * QTransform::fromTranslate(target.left(), target.top());

    p->save();
    p->setClipRect(target, Qt::IntersectClip);
    p->setRenderHint(QPainter::Antialiasing);

    // Which characters each text object draws (text in groups included).
    FPDF_TEXTPAGE tp = FPDFText_LoadPage(pg);
    QHash<FPDF_PAGEOBJECT, QVector<int>> chars;
    if (tp)
        for (int i = 0, n = FPDFText_CountChars(tp); i < n; ++i)
            if (FPDF_PAGEOBJECT o = FPDFText_GetTextObject(tp, i)) chars[o] << i;

    // Shadings and anything else without a vector form: from PDFium's
    // raster of the whole page, made once when first needed.
    QImage raster;
    double rasterScale = 0;
    auto rasterOf = [&]() -> const QImage & {
        if (raster.isNull()) {
            rasterScale = std::min(300.0 / 72.0, 6000.0 / std::max(dw, dh));
            FPDF_BITMAP bmp = FPDFBitmap_Create(std::max(1, int(std::ceil(dw * rasterScale))), std::max(1, int(std::ceil(dh * rasterScale))), 1);
            if (bmp) {
                FPDFBitmap_FillRect(bmp, 0, 0, FPDFBitmap_GetWidth(bmp), FPDFBitmap_GetHeight(bmp), 0x00000000);
                FPDF_RenderPageBitmap(bmp, pg, 0, 0, FPDFBitmap_GetWidth(bmp), FPDFBitmap_GetHeight(bmp), 0, 0);
                raster = toImage(bmp);
                FPDFBitmap_Destroy(bmp);
            }
        }
        return raster;
    };
    const QTransform targetToRaster = [&] {
        // Target space to the raster's pixels (the page as shown, scaled).
        return QTransform::fromTranslate(-target.left(), -target.top()) * QTransform::fromScale(dw / target.width(), dh / target.height());
    }();

    std::function<void(FPDF_PAGEOBJECT, const QTransform &, int)> draw = [&](FPDF_PAGEOBJECT obj, const QTransform &parent, int depth) {
        if (depth > 32) return;
        const int type = FPDFPageObj_GetType(obj);
        FS_MATRIX m{1, 0, 0, 1, 0, 0};
        FPDFPageObj_GetMatrix(obj, &m);
        const QTransform objXf = toQ(m) * parent;
        if (type == FPDF_PAGEOBJ_FORM) {
            for (int k = 0, n = FPDFFormObj_CountObjects(obj); k < n; ++k)
                if (FPDF_PAGEOBJECT c = FPDFFormObj_GetObject(obj, (unsigned long)k)) draw(c, objXf, depth + 1);
            return;
        }
        p->save();
        // Its clip: every path of it at once, in the page's space.
        if (FPDF_CLIPPATH clip = FPDFPageObj_GetClipPath(obj)) {
            for (int k = 0, n = FPDFClipPath_CountPaths(clip); k < n; ++k) {
                QPainterPath cp = pathFrom(FPDFClipPath_CountPathSegments(clip, k), [&](int s) { return FPDFClipPath_GetPathSegment(clip, k, s); });
                if (!cp.isEmpty()) p->setClipPath(pageXf.map(cp), Qt::IntersectClip);
            }
        }
        unsigned r = 0, g = 0, b = 0, a = 255;
        if (type == FPDF_PAGEOBJ_PATH) {
            QPainterPath path = pathFrom(FPDFPath_CountSegments(obj), [&](int s) { return FPDFPath_GetPathSegment(obj, s); });
            int fillMode = FPDF_FILLMODE_NONE;
            FPDF_BOOL stroke = false;
            FPDFPath_GetDrawMode(obj, &fillMode, &stroke);
            path.setFillRule(fillMode == FPDF_FILLMODE_ALTERNATE ? Qt::OddEvenFill : Qt::WindingFill);
            p->setTransform(objXf, true);
            p->setPen(Qt::NoPen);
            p->setBrush(Qt::NoBrush);
            if (fillMode != FPDF_FILLMODE_NONE && FPDFPageObj_GetFillColor(obj, &r, &g, &b, &a)) p->fillPath(path, colorOf(r, g, b, a));
            if (stroke && FPDFPageObj_GetStrokeColor(obj, &r, &g, &b, &a)) {
                float width = 1;
                FPDFPageObj_GetStrokeWidth(obj, &width);
                QPen pen(colorOf(r, g, b, a));
                // A width of 0 is the thinnest line the device draws.
                pen.setWidthF(width);
                pen.setCosmetic(width <= 0);
                switch (FPDFPageObj_GetLineJoin(obj)) {
                case FPDF_LINEJOIN_ROUND: pen.setJoinStyle(Qt::RoundJoin); break;
                case FPDF_LINEJOIN_BEVEL: pen.setJoinStyle(Qt::BevelJoin); break;
                default: pen.setJoinStyle(Qt::MiterJoin); break;
                }
                switch (FPDFPageObj_GetLineCap(obj)) {
                case FPDF_LINECAP_ROUND: pen.setCapStyle(Qt::RoundCap); break;
                case FPDF_LINECAP_PROJECTING_SQUARE: pen.setCapStyle(Qt::SquareCap); break;
                default: pen.setCapStyle(Qt::FlatCap); break;
                }
                const int dashes = FPDFPageObj_GetDashCount(obj);
                if (dashes > 0 && dashes < 64 && width > 0) {
                    QVector<float> dash(dashes);
                    if (FPDFPageObj_GetDashArray(obj, dash.data(), size_t(dashes))) {
                        // Qt measures dashes in pen widths.
                        QVector<qreal> pattern;
                        for (float v : dash) pattern << std::max<qreal>(v / width, 0.01);
                        if (pattern.size() % 2) pattern << pattern;
                        pen.setDashPattern(pattern);
                        float phase = 0;
                        if (FPDFPageObj_GetDashPhase(obj, &phase)) pen.setDashOffset(phase / width);
                    }
                }
                p->strokePath(path, pen);
            }
        } else if (type == FPDF_PAGEOBJ_TEXT && tp) {
            // Each character as its glyph's outline, where the text page
            // puts it (its matrix carries the text's size, slant and turn).
            const FPDF_TEXT_RENDERMODE mode = FPDFTextObj_GetTextRenderMode(obj);
            const bool fill = mode == FPDF_TEXTRENDERMODE_FILL || mode == FPDF_TEXTRENDERMODE_FILL_STROKE || mode == FPDF_TEXTRENDERMODE_FILL_CLIP ||
                              mode == FPDF_TEXTRENDERMODE_FILL_STROKE_CLIP || mode == FPDF_TEXTRENDERMODE_UNKNOWN;
            const bool strokeText = mode == FPDF_TEXTRENDERMODE_STROKE || mode == FPDF_TEXTRENDERMODE_FILL_STROKE ||
                                    mode == FPDF_TEXTRENDERMODE_STROKE_CLIP || mode == FPDF_TEXTRENDERMODE_FILL_STROKE_CLIP;
            FPDF_FONT font = FPDFTextObj_GetFont(obj);
            float size = 0;
            FPDFTextObj_GetFontSize(obj, &size);
            if (font && size > 0 && (fill || strokeText)) {
                QPainterPath glyphs, missing;
                const QVector<int> idx = chars.value(obj);
                for (int k = 0; k < idx.size();) {
                    // The characters one glyph stands for (a ligature's
                    // letters) share its box, which PDFium measures from
                    // the glyph the text really uses.
                    QRectF box;
                    QVector<unsigned> text;
                    for (; k < idx.size(); ++k) {
                        double l = 0, r = 0, b = 0, t = 0;
                        if (!FPDFText_GetCharBox(tp, idx[k], &l, &r, &b, &t)) break;
                        const QRectF bk(QPointF(l, b), QPointF(r, t));
                        if (!text.isEmpty() && bk != box) break;
                        box = bk;
                        text << FPDFText_GetUnicode(tp, idx[k]);
                    }
                    if (text.isEmpty()) {
                        ++k;
                        continue;
                    }
                    const int i = idx[k - 1];
                    if (box.width() <= 0 || box.height() <= 0) continue;   // draws nothing
                    unsigned u = text.size() == 1 ? text[0] : 0;
                    if (text.size() > 1) {
                        static const QHash<QString, unsigned> ligatures{{QStringLiteral("ff"), 0xFB00}, {QStringLiteral("fi"), 0xFB01}, {QStringLiteral("fl"), 0xFB02},
                                                                        {QStringLiteral("ffi"), 0xFB03}, {QStringLiteral("ffl"), 0xFB04}, {QStringLiteral("st"), 0xFB06}};
                        QString str;
                        for (unsigned c : text) str += QChar(char16_t(c < 0x10000 ? c : 0xFFFD));
                        u = ligatures.value(str);
                    }
                    QPainterPath glyph;
                    QRectF gb;
                    FS_MATRIX cm{1, 0, 0, 1, 0, 0};
                    double ox = 0, oy = 0;
                    if (u && u < 0xFFFE && FPDFText_GetMatrix(tp, i, &cm) && FPDFText_GetCharOrigin(tp, i, &ox, &oy))
                        if (FPDF_GLYPHPATH gp = FPDFFont_GetGlyphPath(font, u, size)) {
                            // Glyph paths come a font unit (one em) tall; the
                            // matrix turns, slants and scales them, and the
                            // size makes them the text's size, at its origin.
                            const QTransform at(cm.a * size, cm.b * size, cm.c * size, cm.d * size, ox, oy);
                            const QPainterPath em = pathFrom(FPDFGlyphPath_CountGlyphSegments(gp), [&](int s) { return FPDFGlyphPath_GetGlyphPathSegment(gp, s); });
                            glyph = at.map(em);
                            // PDFium's box is the glyph's own box turned.
                            gb = at.mapRect(em.boundingRect());
                        }
                    // The outline found by its character must be the glyph
                    // drawn; when it isn't (or there's none: a picture
                    // font, a character the font can't name), the glyph's
                    // box comes from the raster.
                    const double tol = 0.2 + 0.06 * size * std::sqrt(std::abs(cm.a * cm.d - cm.b * cm.c));
                    if (!glyph.isEmpty() && std::abs(gb.left() - box.left()) <= tol && std::abs(gb.right() - box.right()) <= tol &&
                        std::abs(gb.top() - box.top()) <= tol && std::abs(gb.bottom() - box.bottom()) <= tol)
                        glyphs.addPath(glyph);
                    else
                        missing.addRect(box.adjusted(-0.5, -0.5, 0.5, 0.5));
                }
                if (!missing.isEmpty() && !rasterOf().isNull()) {
                    p->save();
                    p->setClipPath(pageXf.map(missing), Qt::IntersectClip);
                    p->drawImage(target, raster);
                    p->restore();
                }
                if (!glyphs.isEmpty()) {
                    glyphs.setFillRule(Qt::WindingFill);
                    p->setTransform(pageXf, true);
                    if (fill && FPDFPageObj_GetFillColor(obj, &r, &g, &b, &a)) p->fillPath(glyphs, colorOf(r, g, b, a));
                    if (strokeText && FPDFPageObj_GetStrokeColor(obj, &r, &g, &b, &a)) {
                        float width = 1;
                        FPDFPageObj_GetStrokeWidth(obj, &width);
                        QPen pen(colorOf(r, g, b, a));
                        pen.setWidthF(width);
                        pen.setCosmetic(width <= 0);
                        p->strokePath(glyphs, pen);
                    }
                }
            }
        } else if (type == FPDF_PAGEOBJ_IMAGE) {
            // The picture as PDFium draws it (its masks applied), on its box.
            FPDF_BITMAP bmp = FPDFImageObj_GetRenderedBitmap(doc, pg, obj);
            const QImage img = toImage(bmp);
            if (bmp) FPDFBitmap_Destroy(bmp);
            float l = 0, bt = 0, rt = 0, t = 0;
            if (!img.isNull() && FPDFPageObj_GetBounds(obj, &l, &bt, &rt, &t) && rt > l && t > bt) {
                p->setTransform(QTransform((rt - l) / img.width(), 0, 0, -(t - bt) / img.height(), l, t) * pageXf, true);
                p->setRenderHint(QPainter::SmoothPixmapTransform);
                p->drawImage(QPointF(0, 0), img);
            }
        } else if (type == FPDF_PAGEOBJ_SHADING) {
            float l = 0, bt = 0, rt = 0, t = 0;
            const QImage &page = rasterOf();
            if (!page.isNull() && FPDFPageObj_GetBounds(obj, &l, &bt, &rt, &t)) {
                const QRectF where = pageXf.mapRect(QRectF(QPointF(l, bt), QPointF(rt, t)));
                const QRectF src = QTransform(targetToRaster * QTransform::fromScale(rasterScale, rasterScale)).mapRect(where);
                p->drawImage(where, page, src);
            }
        }
        p->restore();
    };
    for (int i = 0, n = FPDFPage_CountObjects(pg); i < n; ++i)
        if (FPDF_PAGEOBJECT o = FPDFPage_GetObject(pg, i)) draw(o, pageXf, 0);
    if (tp) FPDFText_ClosePage(tp);
    p->restore();
    FPDF_ClosePage(pg);
}

// The tiles (of tile pixels) where two drawings of a page differ by more
// than antialiasing: a pixel differs when its color lies well outside the
// range of the colors within a pixel of it in the other drawing.
QRegion differingTiles(const QImage &a, const QImage &b, int tile)
{
    auto white = [](const QImage &img) {
        QImage out(img.size(), QImage::Format_RGB32);
        out.fill(Qt::white);
        QPainter p(&out);
        p.drawImage(0, 0, img);
        return out;
    };
    const QImage wa = white(a), wb = white(b);
    const int w = wa.width(), h = wa.height();
    auto matched = [&](const QImage &in, int x, int y, QRgb c) {
        int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
        for (int yy = std::max(0, y - 1); yy <= std::min(h - 1, y + 1); ++yy) {
            const auto *row = reinterpret_cast<const QRgb *>(in.constScanLine(yy));
            for (int xx = std::max(0, x - 1); xx <= std::min(w - 1, x + 1); ++xx) {
                const int v[3] = {qRed(row[xx]), qGreen(row[xx]), qBlue(row[xx])};
                for (int k = 0; k < 3; ++k) {
                    lo[k] = std::min(lo[k], v[k]);
                    hi[k] = std::max(hi[k], v[k]);
                }
            }
        }
        const int v[3] = {qRed(c), qGreen(c), qBlue(c)};
        // Text edges vary most (PDFium draws small text a little bolder):
        // where the colors around vary, more leeway than in flat color.
        for (int k = 0; k < 3; ++k) {
            const int slack = std::min(96, 40 + (hi[k] - lo[k]) / 2);
            if (v[k] < lo[k] - slack || v[k] > hi[k] + slack) return false;
        }
        return true;
    };
    const int tw = (w + tile - 1) / tile, th = (h + tile - 1) / tile;
    QVector<int> count(tw * th);
    for (int y = 0; y < h; ++y) {
        const auto *ra = reinterpret_cast<const QRgb *>(wa.constScanLine(y));
        const auto *rb = reinterpret_cast<const QRgb *>(wb.constScanLine(y));
        for (int x = 0; x < w; ++x)
            if (ra[x] != rb[x] && (!matched(wb, x, y, ra[x]) || !matched(wa, x, y, rb[x]))) ++count[(y / tile) * tw + x / tile];
    }
    QRegion bad;
    for (int ty = 0; ty < th; ++ty)
        for (int tx = 0; tx < tw; ++tx)
            if (count[ty * tw + tx] >= 3) bad += QRect(tx * tile, ty * tile, tile, tile);
    return bad;
}

} // namespace

bool PdfDocument::tooComplex(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    const auto it = d->complex.constFind(page);
    if (it != d->complex.cend()) return it.value();
    bool complex = false;
    const QSizeF pt = pageSize(page);
    if (d->doc && !pt.isEmpty()) {
        const double scale = std::min(300.0 / 72.0, 2400.0 / std::max(pt.width(), pt.height()));
        complex = drawingWork(page, QSize(std::max(1, qRound(pt.width() * scale)), std::max(1, qRound(pt.height() * scale)))) > kMostPageWork;
    }
    d->complex.insert(page, complex);
    return complex;
}

PdfDocument::Check PdfDocument::check(int page) const
{
    QMutexLocker lock(&pdfiumLock());
    auto it = d->checks.find(page);
    if (it != d->checks.end()) return *it;
    if (tooComplex(page)) {
        // (neither PDFium's drawing nor the vectors are made for it)
        d->checks.insert(page, Check());
        return Check();
    }
    // The vectors drawn at about 100 dpi beside PDFium's own raster.
    Check c;
    const QSizeF pt = pageSize(page);
    if (d->doc && !pt.isEmpty()) {
        const double scale = std::min(100.0 / 72.0, 1600.0 / std::max(pt.width(), pt.height()));
        c.size = QSize(std::max(1, qRound(pt.width() * scale)), std::max(1, qRound(pt.height() * scale)));
        const QImage ref = render(page, c.size);
        QImage played(c.size, QImage::Format_ARGB32_Premultiplied);
        played.fill(Qt::transparent);
        {
            QPainter p(&played);
            playVectors(d->doc, &p, page, QRectF(QPointF(0, 0), QSizeF(c.size)));
        }
        if (!ref.isNull()) c.raster = differingTiles(ref, played, 16);
    }
    d->checks.insert(page, c);
    return c;
}

double PdfDocument::rasterShare(int page) const
{
    const Check c = check(page);
    if (c.size.isEmpty()) return 0;
    qint64 area = 0;
    for (const QRect &r : c.raster) area += qint64(r.intersected(QRect(QPoint(0, 0), c.size)).width()) * r.intersected(QRect(QPoint(0, 0), c.size)).height();
    return double(area) / (qint64(c.size.width()) * c.size.height());
}

bool PdfDocument::play(QPainter *p, int page, const QRectF &target) const
{
    QMutexLocker lock(&pdfiumLock());
    if (!d->doc || target.isEmpty()) return true;
    if (tooComplex(page)) return false;
    const Check c = check(page);
    if (c.raster.isEmpty() || c.size.isEmpty()) {
        playVectors(d->doc, p, page, target);
        return true;
    }
    // Where the vectors don't match PDFium's drawing, its raster is used
    // (at 300 dpi) and the vectors are left out.
    const QTransform toTarget = QTransform::fromScale(target.width() / c.size.width(), target.height() / c.size.height()) * QTransform::fromTranslate(target.left(), target.top());
    QPainterPath rasterPart;
    rasterPart.addRegion(c.raster);
    rasterPart = toTarget.map(rasterPart);
    QPainterPath vectorPart;
    vectorPart.addRect(target);
    vectorPart = vectorPart.subtracted(rasterPart);
    p->save();
    p->setClipPath(vectorPart, Qt::IntersectClip);
    playVectors(d->doc, p, page, target);
    p->restore();
    const QSizeF pt = pageSize(page);
    const double scale = std::min(300.0 / 72.0, 6000.0 / std::max(pt.width(), pt.height()));
    const QImage img = render(page, QSize(std::max(1, qRound(pt.width() * scale)), std::max(1, qRound(pt.height() * scale))));
    if (img.isNull()) return true;
    p->save();
    p->setClipPath(rasterPart, Qt::IntersectClip);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->drawImage(target, img);
    p->restore();
    return true;
}

} // namespace jp
