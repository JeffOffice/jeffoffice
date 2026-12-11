#include "wml/wmlhtmlread.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QTextImageFormat>
#include <QRegularExpression>
#include <QUrl>
#include <atomic>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextList>
#include <QTextTable>
#include <QTextTableCell>

#include <algorithm>
#include <climits>
#include <vector>

namespace jp::office::wml {

namespace {

constexpr int kCellMargin = 108;   // the left and the right of a cell (twentieths of a point), as a table without margins of its own has them
const QString kRelBase = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");

struct Reader {
    Document *doc;
    int blocks = 0;
    QString baseDir;
    int images = 0, links = 0, nextNumId = 3, nextDrawingId = 1;
    qint64 imageBytes = 0;
    QHash<const QTextList *, int> listNums;
    QHash<QString, QString> linkIds;   // an address, and the relationship that has it
    // A clipboard table's look (readClipPage): cells keep their fills, borders, alignments, fonts, and sizes; a picture is left out; a cell and the cells all together are bounded.
    bool lookTables = false;   // the page's tables are read with their look
    bool look = false;         // reading inside a cell of such a table
    bool truncated = false, leftOutPictures = false, cutSize = false, cutText = false, cutNesting = false;
    int lookCells = 0, tablesRead = 0;
    qint64 pageChars = 0, pageParas = 0;   // the words and paragraphs inside the page's tables, all together
    int avail = 9360;                // the width in twentieths of a point the tables being read have to fit in (the place's text width, or the cell they are in)
    QVector<double> sourceColumns;   // the widths (pixels) a page gives its columns in <col> tags (0: not given)

    // The bytes of a picture an address names: a data: address (base64), or a file under the page's folder that a relative or file: address names. Never the network.
    bool pictureBytes(const QString &src, QByteArray *bytes) const
    {
        if (src.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) {
            const int comma = src.indexOf(QLatin1Char(','));
            if (comma < 0 || comma > 200 || !src.left(comma).contains(QLatin1String(";base64"), Qt::CaseInsensitive)) return false;
            if (src.size() > kMostHtmlImageBytes * 4 / 3 + 300) return false;
            *bytes = QByteArray::fromBase64(src.mid(comma + 1).toLatin1());
            return !bytes->isEmpty();
        }
        if (baseDir.isEmpty()) return false;
        QString path;
        const int scheme = src.indexOf(QLatin1Char(':'));
        if (scheme > 0 && scheme <= 6 && src.left(scheme).compare(QLatin1String("file"), Qt::CaseInsensitive) == 0) {
            path = QUrl(src).toLocalFile();
        } else if (scheme > 0 && scheme > 1) {
            return false;   // (http, ftp, and any other address)
        } else if (scheme == 1 || src.startsWith(QLatin1Char('/')) || src.startsWith(QLatin1Char('\\'))) {
            return false;   // (a drive or an absolute path: not beside the page)
        } else {
            QString rel = src;
            const int cut = rel.indexOf(QRegularExpression(QStringLiteral("[?#]")));
            if (cut >= 0) rel.truncate(cut);
            path = baseDir + QLatin1Char('/') + QUrl::fromPercentEncoding(rel.toUtf8());
        }
        if (path.isEmpty()) return false;
        const QString root = QDir(baseDir).canonicalPath();
        const QFileInfo info(path);
        const QString real = info.canonicalFilePath();
        if (root.isEmpty() || real.isEmpty() || !real.startsWith(root + QLatin1Char('/')) || !info.isFile() || info.size() > kMostHtmlImageBytes) return false;
        QFile f(real);
        if (!f.open(QIODevice::ReadOnly)) return false;
        *bytes = f.read(kMostHtmlImageBytes + 1);
        return !bytes->isEmpty() && bytes->size() <= kMostHtmlImageBytes;
    }

    // A picture as an inline drawing of the page's own: the media part, its relationship, and the XML (empty when it is not a picture that can be shown, or a limit is met).
    QByteArray drawing(const QString &src, double width, double height)
    {
        if (images >= kMostHtmlImages) return QByteArray();
        QByteArray bytes;
        if (!pictureBytes(src, &bytes) || imageBytes + bytes.size() > 4 * kMostHtmlImageBytes) return QByteArray();
        QString ext, type;
        if (bytes.startsWith("\x89PNG\r\n\x1a\n")) ext = QStringLiteral("png"), type = QStringLiteral("image/png");
        else if (bytes.startsWith("\xFF\xD8\xFF")) ext = QStringLiteral("jpeg"), type = QStringLiteral("image/jpeg");
        else if (bytes.startsWith("GIF8")) ext = QStringLiteral("gif"), type = QStringLiteral("image/gif");
        else if (bytes.startsWith("BM")) ext = QStringLiteral("bmp"), type = QStringLiteral("image/bmp");
        else return QByteArray();
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        const QSize natural = QImageReader(&buffer).size();
        if (natural.width() <= 0 || natural.height() <= 0 || natural.width() > 30000 || natural.height() > 30000 || qint64(natural.width()) * natural.height() > 100000000) return QByteArray();
        // The size the page gives it (pixels, 96 to the inch), else its own; no wider than the text and no taller than a page.
        double w = width > 0 ? width : natural.width(), h = height > 0 ? height : natural.height();
        if (width > 0 && height <= 0) h = natural.height() * width / natural.width();
        if (height > 0 && width <= 0) w = natural.width() * height / natural.height();
        w = std::min(std::max(1.0, w), 1e7) * 0.75;   // (an infinite size from the page: the scale below would be 0 times infinity)
        h = std::min(std::max(1.0, h), 1e7) * 0.75;   // (points)
        const double scale = std::min({1.0, 468.0 / w, 648.0 / h});
        const qint64 cx = qint64(w * scale * 12700), cy = qint64(h * scale * 12700);
        ++images;
        imageBytes += bytes.size();
        const QString name = QStringLiteral("/word/media/image%1.%2").arg(images).arg(ext);
        const QString rid = QStringLiteral("rIdHtmlImage%1").arg(images);
        doc->parts.push_back({name, type, bytes});
        doc->mainRelationships.push_back({rid, kRelBase + QStringLiteral("image"), name.mid(6), false});
        auto n = [](qint64 v) { return QByteArray::number(v); };
        const int id = nextDrawingId++;
        return "<w:drawing xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
               "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
               "<wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"" + n(cx) + "\" cy=\"" + n(cy) + "\"/><wp:docPr id=\"" + n(id) + "\" name=\"Picture " + n(id) +
               "\"/><wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></wp:cNvGraphicFramePr><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
               "<pic:pic><pic:nvPicPr><pic:cNvPr id=\"" + n(id) + "\" name=\"Picture " + n(id) + "\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"" + rid.toLatin1() +
               "\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) +
               "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>";
    }

    // The relationship of a link that goes to the web or to a mail address (http, https, mailto); empty for any other address.
    QString linkId(const QString &href)
    {
        const QUrl url(href.trimmed());
        const QString scheme = url.scheme().toLower();
        if (scheme != QLatin1String("http") && scheme != QLatin1String("https") && scheme != QLatin1String("mailto")) return QString();
        const QString address = url.toEncoded().left(2000);
        const auto done = linkIds.constFind(address);
        if (done != linkIds.constEnd()) return done.value();
        if (links >= kMostHtmlLinks) return QString();
        const QString rid = QStringLiteral("rIdHtmlLink%1").arg(++links);
        doc->mainRelationships.push_back({rid, kRelBase + QStringLiteral("hyperlink"), QString::fromUtf8(QUrl::fromEncoded(address.toUtf8()).toString(QUrl::FullyDecoded).toUtf8()), true});
        linkIds.insert(address, rid);
        return rid;
    }

    // The list a paragraph is in: bullets are the document's first list; each numbered list is a numbering of its own that begins again at 1.
    int listFor(const QTextList *list, bool ordered)
    {
        if (!ordered) return 1;
        const auto done = listNums.constFind(list);
        if (done != listNums.constEnd()) return done.value();
        if (listNums.size() >= 2000) return 2;
        Num num;
        num.id = nextNumId++;
        num.abstractId = 1;
        for (int level = 0; level < 9; ++level) num.startOverrides.insert(level, 1);
        doc->numbering.nums.push_back(num);
        listNums.insert(list, num.id);
        return num.id;
    }

    void paragraph(const QTextBlock &b, QVector<Block> *out)
    {
        if (++blocks > kMostHtmlBlocks) {
            if (look) truncated = cutText = true;
            return;
        }
        if (look && ++pageParas > kMostClipPageParagraphs) {
            truncated = cutText = true;
            return;
        }
        Block blk;
        if (look) {
            // (a sheet's cell is tight: no space around its paragraph)
            blk.para.props.before = 0;
            blk.para.props.after = 0;
        }
        const QTextBlockFormat bf = b.blockFormat();
        const int level = bf.headingLevel();
        if (level >= 1 && level <= 6) blk.para.props.style = QStringLiteral("Heading%1").arg(level);
        const Qt::Alignment al = bf.alignment();
        if (al & Qt::AlignHCenter) blk.para.props.jc = QStringLiteral("center");
        else if (al & Qt::AlignRight) blk.para.props.jc = QStringLiteral("right");
        else if (al & Qt::AlignJustify) blk.para.props.jc = QStringLiteral("both");
        if (QTextList *list = b.textList()) {
            const int depth = std::clamp(list->format().indent(), 1, 9);
            const QTextListFormat::Style style = list->format().style();
            const bool ordered = style == QTextListFormat::ListDecimal || style == QTextListFormat::ListLowerAlpha || style == QTextListFormat::ListUpperAlpha || style == QTextListFormat::ListLowerRoman || style == QTextListFormat::ListUpperRoman;
            blk.para.props.numId = listFor(list, ordered);
            blk.para.props.ilvl = depth - 1;
        }
        QString openHref;
        auto closeLink = [&] {
            if (openHref.isEmpty()) return;
            Inline close;
            close.kind = Inline::ParaAtom;
            close.role = Inline::Close;
            close.tag = QStringLiteral("hyperlink");
            close.raw = "</w:hyperlink>";
            blk.para.content.push_back(close);
            openHref.clear();
        };
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            const QTextCharFormat cf = fr.charFormat();
            QString rid;
            const QString href = cf.isAnchor() ? cf.anchorHref() : QString();
            if (href != openHref) {
                closeLink();
                if (!href.isEmpty()) rid = linkId(href);
                if (!rid.isEmpty()) {
                    Inline open;
                    open.kind = Inline::ParaAtom;
                    open.role = Inline::Open;
                    open.tag = QStringLiteral("hyperlink");
                    open.raw = "<w:hyperlink r:id=\"" + rid.toLatin1() + "\" w:history=\"1\">";
                    blk.para.content.push_back(open);
                    openHref = href;
                }
            }
            if (cf.isImageFormat() && look) {
                leftOutPictures = true;
                continue;
            }
            if (cf.isImageFormat()) {
                const QTextImageFormat image = cf.toImageFormat();
                const QByteArray xml = drawing(image.name(), image.width(), image.height());
                if (!xml.isEmpty()) {
                    Inline in;
                    in.kind = Inline::RunAtom;
                    in.tag = QStringLiteral("drawing");
                    in.raw = xml;
                    blk.para.content.push_back(in);
                }
                continue;
            }
            QString text = fr.text();
            text.remove(QChar::ObjectReplacementCharacter);
            text.replace(QChar::ParagraphSeparator, QChar(QChar::LineSeparator));
            if (look) {
                if (pageChars + text.size() > kMostClipPageChars) {
                    text.truncate(int(std::max<qint64>(0, kMostClipPageChars - pageChars)));
                    truncated = cutText = true;
                }
                pageChars += text.size();
            }
            if (text.isEmpty()) continue;
            Inline in;
            in.kind = Inline::Text;
            in.text = text;
            if (!openHref.isEmpty()) in.props.style = QStringLiteral("Hyperlink");
            if (cf.fontWeight() >= QFont::Bold && level == 0) in.props.bold = true;
            if (cf.fontItalic()) in.props.italic = true;
            if (cf.fontUnderline() && !cf.isAnchor()) {
                Underline u;
                u.val = QStringLiteral("single");
                in.props.underline = u;
            }
            if (cf.fontStrikeOut()) in.props.strike = true;
            if (cf.verticalAlignment() == QTextCharFormat::AlignSuperScript) in.props.vertAlign = QStringLiteral("superscript");
            else if (cf.verticalAlignment() == QTextCharFormat::AlignSubScript) in.props.vertAlign = QStringLiteral("subscript");
            if (!cf.isAnchor() && cf.hasProperty(QTextFormat::ForegroundBrush) && cf.foreground().style() == Qt::SolidPattern) {
                const QColor c = cf.foreground().color();
                if (c != Qt::black) {
                    Color col;
                    col.val = c.name().mid(1).toUpper();
                    in.props.color = col;
                }
            }
            if (look) lookRun(cf, &in.props);
            blk.para.content.push_back(in);
        }
        closeLink();
        out->push_back(blk);
    }

    // The font, size, and color a cell's words are given (only what the page states: the rest is the document's own).
    static void lookRun(const QTextCharFormat &cf, RunProps *props)
    {
        QString family = cf.hasProperty(QTextFormat::FontFamilies) ? cf.fontFamilies().toStringList().value(0) : QString();
        if (family.isEmpty() && cf.hasProperty(QTextFormat::FontFamily)) family = cf.fontFamily();
        family = family.left(64);
        if (!family.isEmpty() && family.compare(QLatin1String("monospace"), Qt::CaseInsensitive) != 0 && !family.contains(QLatin1Char('<'))) {
            Fonts f;
            f.ascii = f.hAnsi = family;
            props->fonts = f;
        }
        double points = 0;
        if (cf.hasProperty(QTextFormat::FontPointSize)) points = cf.fontPointSize();
        else if (cf.hasProperty(QTextFormat::FontPixelSize)) points = cf.intProperty(QTextFormat::FontPixelSize) * 0.75;
        else if (cf.hasProperty(QTextFormat::FontSizeAdjustment)) {
            static const double sizes[] = {7.5, 10, 12, 13.5, 18, 24, 36};
            points = sizes[std::clamp(cf.intProperty(QTextFormat::FontSizeAdjustment) + 2, 0, 6)];
        }
        if (points >= 1 && points <= 400) props->size = int(std::lround(points * 2));
    }

    static Block part(const QString &tag, Inline::Role role, const QByteArray &raw, std::shared_ptr<const TableMark> mark = nullptr)
    {
        Block b;
        b.isRaw = true;
        b.role = role;
        b.tag = tag;
        b.raw = raw;
        b.table = std::move(mark);
        return b;
    }

    void frameContent(QTextFrame::iterator begin, QTextFrame::iterator end, QVector<Block> *out, int depth)
    {
        for (QTextFrame::iterator it = begin; it != end; ++it) {
            if (blocks > kMostHtmlBlocks) return;
            if (it.currentBlock().isValid()) {
                paragraph(it.currentBlock(), out);
            } else if (auto *table = qobject_cast<QTextTable *>(it.currentFrame())) {
                if (lookTables) {
                    if (depth < kMaxTableDepth) {
                        lookTableBlocks(table, out, depth + 1);
                    } else {
                        truncated = cutNesting = true;
                    }
                } else if (depth < kMaxTableDepth) {
                    tableBlocks(table, out, depth + 1);
                }
            }
        }
    }

    // ---- a clipboard table with its look (readClipPage)
    static QString colorHex(const QColor &c) { return c.name().mid(1).toUpper(); }

    // A side of a cell: the border the page gave it (empty val: none).
    static TableBorder sideOf(double widthPx, QTextFrameFormat::BorderStyle style, const QBrush &brush)
    {
        TableBorder b;
        if (widthPx <= 0 || style == QTextFrameFormat::BorderStyle_None || brush.style() == Qt::NoBrush) return b;
        switch (style) {
        case QTextFrameFormat::BorderStyle_Dotted: b.val = QStringLiteral("dotted"); break;
        case QTextFrameFormat::BorderStyle_Dashed: b.val = QStringLiteral("dashed"); break;
        case QTextFrameFormat::BorderStyle_Double: b.val = QStringLiteral("double"); break;
        case QTextFrameFormat::BorderStyle_DotDash: b.val = QStringLiteral("dotDash"); break;
        case QTextFrameFormat::BorderStyle_DotDotDash: b.val = QStringLiteral("dotDotDash"); break;
        default: b.val = QStringLiteral("single"); break;
        }
        b.size = std::clamp(int(std::lround(widthPx * 6)), 2, 96);   // (a pixel is three quarters of a point: eighths of a point)
        const QColor c = brush.color();
        b.color = brush.style() == Qt::SolidPattern && c.isValid() ? colorHex(c) : QStringLiteral("auto");
        return b;
    }

    static QByteArray borderXml(const char *side, const TableBorder &b)
    {
        return QByteArray("<w:") + side + " w:val=\"" + b.val.toLatin1() + "\" w:sz=\"" + QByteArray::number(b.size) + "\" w:space=\"0\" w:color=\"" + b.color.toLatin1() + "\"/>";
    }

    // The columns' widths in twentieths of a point: the page's where it gives them, else each a natural 1.5 inches (an even share where that is more than the place has); the whole is scaled to fit
    // `avail` (the text width of the place the table lands in) when it is wider, keeping the columns' proportions, and never wider than that.
    QVector<int> lookGrid(QTextTable *t, int cols) const
    {
        const int total = avail;
        const int least = std::min(360, total / cols);
        constexpr int natural = 2160;
        QVector<double> want(cols, 0);
        const QList<QTextLength> given = t->format().columnWidthConstraints();
        for (int c = 0; c < cols; ++c) {
            if (c < given.size() && given[c].type() == QTextLength::FixedLength && given[c].rawValue() > 0) want[c] = given[c].rawValue() * 15 + 2 * kCellMargin;
            else if (c < given.size() && given[c].type() == QTextLength::PercentageLength && given[c].rawValue() > 0) want[c] = given[c].rawValue() * total / 100;
            else if (c < sourceColumns.size() && sourceColumns[c] > 0) want[c] = sourceColumns[c] * 15 + 2 * kCellMargin;   // (a column's width is its words' room: the cell's margins come on top)
            want[c] = std::min(want[c], 1e6);
        }
        int known = 0;
        double sum = 0;
        for (double w : std::as_const(want))
            if (w > 0) ++known, sum += w;
        QVector<int> out(cols);
        if (known == 0) {
            for (int c = 0; c < cols; ++c) out[c] = std::max(least, std::min(natural, total / cols));
            return out;
        }
        // (a column the page gives nothing for takes what the given ones have on average)
        const double share = sum / known;
        for (double &w : want)
            if (w <= 0) w = share;
        double all = 0;
        for (double w : std::as_const(want)) all += w;
        const double scale = all > total ? total / all : 1.0;
        qint64 made = 0;
        for (int c = 0; c < cols; ++c) made += out[c] = std::max(least, int(want[c] * scale));
        // (a column kept at the least takes from the widest, so the whole still fits)
        while (made > total) {
            const int widest = int(std::max_element(out.begin(), out.end()) - out.begin());
            const int take = int(std::min<qint64>(made - total, std::max(0, out[widest] - least)));
            if (take <= 0) break;
            out[widest] -= take;
            made -= take;
        }
        return out;
    }

    void lookCellBlocks(QTextTable *t, int r, int c, const QTextTableCell &cell, bool continued, int span, const QVector<int> &grid, QVector<Block> *out, int depth)
    {
        auto cm = std::make_shared<TableMark>();
        cm->kind = TableMark::Cell;
        cm->span = span;
        int width = 0;
        for (int k = c; k < c + span && k < grid.size(); ++k) width += grid[k];
        cm->cellWidth.type = QStringLiteral("dxa");
        cm->cellWidth.w = width;
        QByteArray tc = "<w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(width) + "\" w:type=\"dxa\"/>";
        if (span > 1) tc += "<w:gridSpan w:val=\"" + QByteArray::number(span) + "\"/>";
        if (continued) {
            cm->vMerge = QStringLiteral("continue");
            tc += "<w:vMerge/>";
        } else if (cell.rowSpan() > 1 && r + 1 < t->rows()) {
            cm->vMerge = QStringLiteral("restart");
            tc += "<w:vMerge w:val=\"restart\"/>";
        }
        if (!continued) {
            const QTextTableCellFormat f = cell.format().toTableCellFormat();
            const TableBorder top = sideOf(f.topBorder(), f.topBorderStyle(), f.topBorderBrush()), left = sideOf(f.leftBorder(), f.leftBorderStyle(), f.leftBorderBrush()),
                              bottom = sideOf(f.bottomBorder(), f.bottomBorderStyle(), f.bottomBorderBrush()), right = sideOf(f.rightBorder(), f.rightBorderStyle(), f.rightBorderBrush());
            if (top.stated() || left.stated() || bottom.stated() || right.stated()) {
                tc += "<w:tcBorders>";
                if (top.stated()) tc += borderXml("top", top), cm->top = top;
                if (left.stated()) tc += borderXml("left", left), cm->left = left;
                if (bottom.stated()) tc += borderXml("bottom", bottom), cm->bottom = bottom;
                if (right.stated()) tc += borderXml("right", right), cm->right = right;
                tc += "</w:tcBorders>";
            }
            const QBrush fill = f.background();
            if (f.hasProperty(QTextFormat::BackgroundBrush) && fill.style() == Qt::SolidPattern && fill.color().alpha() > 0) {
                cm->shdFill = colorHex(fill.color());
                cm->shdVal = QStringLiteral("clear");
                tc += "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"" + cm->shdFill.toLatin1() + "\"/>";
            }
            if (f.hasProperty(QTextFormat::TextVerticalAlignment)) {
                const QTextCharFormat::VerticalAlignment va = f.verticalAlignment();
                if (va == QTextCharFormat::AlignMiddle) cm->vAlign = QStringLiteral("center");
                else if (va == QTextCharFormat::AlignBottom) cm->vAlign = QStringLiteral("bottom");
                if (!cm->vAlign.isEmpty()) tc += "<w:vAlign w:val=\"" + cm->vAlign.toLatin1() + "\"/>";
            }
        }
        tc += "</w:tcPr>";
        out->push_back(part(QStringLiteral("tc"), Inline::Open, tc, cm));
        const qsizetype before = out->size();
        const bool inCell = look;
        const int outer = avail;
        look = true;
        avail = std::max(720, width - 2 * kCellMargin);   // (a table in this cell fits what is left of it)
        if (!continued) frameContent(cell.begin(), cell.end(), out, depth);
        avail = outer;
        look = inCell;
        bool content = false;
        for (qsizetype i = before; i < out->size() && !content; ++i) content = !(*out)[i].isRaw;
        if (!content) {
            Block empty;
            empty.para.props.before = 0;
            empty.para.props.after = 0;
            out->push_back(empty);
        }
        out->push_back(part(QStringLiteral("tc"), Inline::Close, "</w:tc>"));
    }

    void lookTableBlocks(QTextTable *t, QVector<Block> *out, int depth)
    {
        const int rows = std::min(t->rows(), kMostClipRows), cols = std::min(t->columns(), kMostClipColumns);
        if (rows <= 0 || cols <= 0) return;
        if (rows < t->rows() || cols < t->columns()) truncated = cutSize = true;
        if (lookCells + qint64(rows) * cols > kMostClipLookCells) {
            truncated = cutSize = true;
            return;
        }
        lookCells += rows * cols;
        ++tablesRead;
        auto tm = std::make_shared<TableMark>();
        tm->kind = TableMark::Table;
        const QVector<int> grid = lookGrid(t, cols);
        QByteArray gridXml = "<w:tblGrid>";
        for (int w : grid) {
            tm->grid << w;
            gridXml += "<w:gridCol w:w=\"" + QByteArray::number(w) + "\"/>";
        }
        gridXml += "</w:tblGrid>";
        const bool lines = t->format().border() > 0;
        const QByteArray props = "<w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblLayout w:type=\"fixed\"/>" + QByteArray(lines ? "<w:tblBorders><w:top w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:left w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:bottom w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:right w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:insideH w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:insideV w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/></w:tblBorders>" : "") + "</w:tblPr>";
        tm->layout = QStringLiteral("fixed");
        if (lines) {
            TableBorder b;
            b.val = QStringLiteral("single");
            b.size = 4;
            tm->top = tm->left = tm->bottom = tm->right = tm->insideH = tm->insideV = b;
        }
        QByteArray open = "<w:tbl>" + props;
        tm->gridBegin = open.size();
        open += gridXml;
        tm->gridEnd = open.size();
        out->push_back(part(QStringLiteral("tbl"), Inline::Open, open, tm));
        for (int r = 0; r < rows; ++r) {
            auto rm = std::make_shared<TableMark>();
            rm->kind = TableMark::Row;
            out->push_back(part(QStringLiteral("tr"), Inline::Open, "<w:tr>", rm));
            for (int c = 0; c < cols; ++c) {
                const QTextTableCell cell = t->cellAt(r, c);
                if (!cell.isValid() || cell.column() != c) continue;   // (a cell a neighbor spans across is the neighbor's)
                const bool continued = cell.row() != r;
                const int span = std::max(1, std::min(cell.columnSpan(), cols - c));
                lookCellBlocks(t, r, c, cell, continued, span, grid, out, depth);
            }
            out->push_back(part(QStringLiteral("tr"), Inline::Close, "</w:tr>"));
        }
        out->push_back(part(QStringLiteral("tbl"), Inline::Close, "</w:tbl>"));
        out->push_back(Block());
    }

    void tableBlocks(QTextTable *t, QVector<Block> *out, int depth)
    {
        const int rows = t->rows(), cols = t->columns();
        if (rows <= 0 || cols <= 0 || qint64(rows) * cols > kMaxTableCells) return;
        auto tm = std::make_shared<TableMark>();
        tm->kind = TableMark::Table;
        QByteArray grid = "<w:tblGrid>";
        const int each = 9000 / cols;
        for (int c = 0; c < cols; ++c) {
            tm->grid << each;
            grid += "<w:gridCol w:w=\"" + QByteArray::number(each) + "\"/>";
        }
        grid += "</w:tblGrid>";
        const QByteArray props = "<w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/>" + QByteArray(t->format().border() > 0 ? "<w:tblBorders><w:top w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:left w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:bottom w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:right w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:insideH w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:insideV w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/></w:tblBorders>" : "") + "</w:tblPr>";
        if (t->format().border() > 0) {
            TableBorder b;
            b.val = QStringLiteral("single");
            b.size = 4;
            tm->top = tm->left = tm->bottom = tm->right = tm->insideH = tm->insideV = b;
        }
        QByteArray open = "<w:tbl>" + props;
        tm->gridBegin = open.size();
        open += grid;
        tm->gridEnd = open.size();
        out->push_back(part(QStringLiteral("tbl"), Inline::Open, open, tm));
        for (int r = 0; r < rows; ++r) {
            auto rm = std::make_shared<TableMark>();
            rm->kind = TableMark::Row;
            out->push_back(part(QStringLiteral("tr"), Inline::Open, "<w:tr>", rm));
            for (int c = 0; c < cols; ++c) {
                const QTextTableCell cell = t->cellAt(r, c);
                if (!cell.isValid() || cell.row() != r || cell.column() != c) continue;
                auto cm = std::make_shared<TableMark>();
                cm->kind = TableMark::Cell;
                cm->span = std::max(1, cell.columnSpan());
                QByteArray tc = "<w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(each * cm->span) + "\" w:type=\"dxa\"/>";
                if (cm->span > 1) tc += "<w:gridSpan w:val=\"" + QByteArray::number(cm->span) + "\"/>";
                tc += "</w:tcPr>";
                out->push_back(part(QStringLiteral("tc"), Inline::Open, tc, cm));
                const qsizetype before = out->size();
                frameContent(cell.begin(), cell.end(), out, depth);
                // A cell holds a paragraph, or a table followed by one: an empty cell is given an empty paragraph.
                bool content = false;
                for (qsizetype i = before; i < out->size() && !content; ++i) content = !(*out)[i].isRaw;
                if (!content) out->push_back(Block());
                out->push_back(part(QStringLiteral("tc"), Inline::Close, "</w:tc>"));
            }
            out->push_back(part(QStringLiteral("tr"), Inline::Close, "</w:tr>"));
        }
        out->push_back(part(QStringLiteral("tbl"), Inline::Close, "</w:tbl>"));
        // (A paragraph after a table keeps it from joining what follows.)
        out->push_back(Block());
    }
};

} // namespace

namespace {

QString refusalText(HtmlRefusal why) { return htmlRefusalText(why); }

} // namespace

bool looksLikeHtml(const QByteArray &bytes)
{
    QByteArray head = bytes.left(512);
    if (head.startsWith("\xEF\xBB\xBF")) head.remove(0, 3);
    const QByteArray t = head.trimmed().toLower();
    return t.startsWith("<!doctype html") || t.startsWith("<html") || t.startsWith("<head") || t.startsWith("<body");
}

// The rows of cell texts of a table of the page (the first `rows` rows and `cols` columns).
static HtmlTable rowsOf(QTextTable *table, int rows, int cols)
{
    HtmlTable out;
    for (int r = 0; r < rows; ++r) {
        QStringList row;
        for (int c = 0; c < cols; ++c) {
            const QTextTableCell cell = table->cellAt(r, c);
            QString text;
            if (cell.isValid() && cell.row() == r && cell.column() == c) {
                QTextCursor cursor = cell.firstCursorPosition();
                cursor.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
                text = cursor.selectedText();
                text.replace(QChar(0x2029), QLatin1Char('\n')).replace(QChar(0x2028), QLatin1Char('\n'));
                text = text.trimmed();
            }
            row << text;
        }
        out.rows.push_back(row);
    }
    return out;
}

QVector<HtmlTable> readHtmlTables(const QByteArray &html, bool *tooMany, QString *error)
{
    QVector<HtmlTable> tables;
    if (tooMany) *tooMany = false;
    // (only the words of the cells are read: the styles of the page are left out, which is what takes the parser most of its time on a copy of cells)
    HtmlLimits limits;
    limits.styles = 0;
    const GuardedHtml guarded = guardHtml(html, limits);
    if (guarded.refusal != HtmlRefusal::None) {
        if (error) *error = refusalText(guarded.refusal);
        return tables;
    }
    QTextDocument page;
    page.setUndoRedoEnabled(false);
    page.setHtml(guarded.html);
    qint64 cells = 0;
    bool tooBig = false;
    for (QTextFrame::iterator it = page.rootFrame()->begin(); !it.atEnd(); ++it) {
        auto *table = qobject_cast<QTextTable *>(it.currentFrame());
        if (!table) continue;
        if (tables.size() >= kMostHtmlTables) {
            if (tooMany) *tooMany = true;
            break;
        }
        const int rows = table->rows(), cols = table->columns();
        if (rows <= 0 || cols <= 0) continue;
        if (cells + qint64(rows) * cols > 4 * qint64(kMaxTableCells)) {
            tooBig = true;
            continue;
        }
        cells += qint64(rows) * cols;
        HtmlTable out = rowsOf(table, rows, cols);
        tables.push_back(out);
    }
    if (tables.isEmpty() && tooBig && error) *error = refusalText(HtmlRefusal::TooManyCells);
    return tables;
}

static std::atomic<int> g_clipTableParses{0};

int clipTableParses() { return g_clipTableParses; }

bool mayBeClipTable(const QString &html, const QString &text)
{
    if (!html.isEmpty() && html.size() <= kMostClipHtmlBytes && html.contains(QLatin1String("<table"), Qt::CaseInsensitive)) return true;
    const qsizetype tab = text.indexOf(QLatin1Char('\t'));
    return tab >= 0 && text.indexOf(QLatin1Char('\n')) >= 0;
}

std::optional<ClipTable> clipTable(const QString &html, const QString &text)
{
    ++g_clipTableParses;
    ClipTable out;
    if (!html.isEmpty() && html.size() <= kMostClipHtmlBytes && html.contains(QLatin1String("<table"), Qt::CaseInsensitive)) {
        HtmlLimits limits;
        limits.bytes = kMostClipHtmlBytes;
        limits.styles = 0;   // (only the words of the cells are read)
        const GuardedHtml guarded = guardHtml(html, limits);
        if (guarded.refusal != HtmlRefusal::None) return std::nullopt;
        QTextDocument page;
        page.setUndoRedoEnabled(false);
        page.setHtml(guarded.html);
        QTextTable *only = nullptr;
        for (QTextFrame::iterator it = page.rootFrame()->begin(); !it.atEnd(); ++it) {
            if (auto *table = qobject_cast<QTextTable *>(it.currentFrame())) {
                if (only) return std::nullopt;
                only = table;
            } else if (it.currentBlock().isValid() && !it.currentBlock().text().trimmed().isEmpty()) {
                return std::nullopt;
            }
        }
        if (!only || only->rows() <= 0 || only->columns() <= 0) return std::nullopt;
        const int rows = std::min(only->rows(), kMostClipRows), cols = std::min(only->columns(), kMostClipColumns);
        out.truncated = rows < only->rows() || cols < only->columns();
        out.rows = rowsOf(only, rows, cols).rows;
    } else {
        const QString body = text.left(kMostClipChars);
        out.truncated = body.size() < text.size();
        const QStringList lines = body.split(QLatin1Char('\n'));
        int count = 0;
        for (int i = 0; i < lines.size(); ++i) {
            QString line = lines[i];
            if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
            if (line.isEmpty() && i == lines.size() - 1) break;
            if (!line.contains(QLatin1Char('\t'))) return std::nullopt;
            if (++count > kMostClipRows) {
                out.truncated = true;
                break;
            }
            QStringList cells = line.split(QLatin1Char('\t'));
            if (cells.size() > kMostClipColumns) {
                cells = cells.mid(0, kMostClipColumns);
                out.truncated = true;
            }
            out.rows.push_back(cells);
        }
        if (out.rows.size() < 2) return std::nullopt;
    }
    int wide = 0;
    for (const QStringList &r : std::as_const(out.rows)) wide = std::max(wide, int(r.size()));
    if (qint64(wide) * out.rows.size() < 2) return std::nullopt;
    for (QStringList &r : out.rows) {
        while (r.size() < wide) r << QString();
        for (QString &cell : r)
            if (cell.size() > kMostClipCellChars) {
                cell.truncate(kMostClipCellChars);
                out.truncated = true;
            }
    }
    return out;
}

static std::atomic<int> g_clipLookParses{0};

int clipLookParses() { return g_clipLookParses; }

// The widths (pixels) the first table's <col> and <colgroup> tags give its columns (a tag that spans n columns counts n times; a group that holds <col> tags is the tags'), found by one pass over the
// start of the page, which is cut short at the first row. Nothing here opens an address or runs anything: a number is read from a width attribute or a width style.
static QVector<double> sourceColumnWidths(const QString &html)
{
    QVector<double> out;
    const qsizetype first = html.indexOf(QLatin1String("<table"), 0, Qt::CaseInsensitive);
    if (first < 0) return out;
    qsizetype end = html.indexOf(QLatin1String("<tr"), first, Qt::CaseInsensitive);
    if (end < 0) end = html.size();
    end = std::min<qsizetype>(end, first + (256 << 10));
    static const QRegularExpression tag(QStringLiteral("<(/?)(colgroup|col)(?![\\w-])([^>]{0,400})>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression widthAttr(QStringLiteral("(?<![\\w-])width\\s*[=:]\\s*[\"']?\\s*([0-9]{1,6}(?:\\.[0-9]{1,3})?)\\s*(px|pt|in|cm|mm)?"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression spanAttr(QStringLiteral("(?<![\\w-])span\\s*=\\s*[\"']?([0-9]{1,3})"), QRegularExpression::CaseInsensitiveOption);
    auto widthOf = [&](const QString &attrs) {
        const QRegularExpressionMatch w = widthAttr.match(attrs);
        if (!w.hasMatch()) return 0.0;
        const double v = w.captured(1).toDouble();
        const QString unit = w.captured(2).toLower();
        return unit == QLatin1String("pt") ? v / 0.75 : unit == QLatin1String("in") ? v * 96 : unit == QLatin1String("cm") ? v * 96 / 2.54 : unit == QLatin1String("mm") ? v * 96 / 25.4 : v;
    };
    auto spanOf = [&](const QString &attrs) {
        const QRegularExpressionMatch sp = spanAttr.match(attrs);
        return sp.hasMatch() ? std::clamp(sp.captured(1).toInt(), 1, kMostClipColumns) : 1;
    };
    auto emit = [&](double px, int n) {
        for (int i = 0; i < n && out.size() < kMostClipColumns; ++i) out.push_back(px);
    };
    bool inGroup = false, groupHasCols = false;
    double groupPx = 0;
    int groupSpan = 1;
    auto closeGroup = [&] {
        if (inGroup && !groupHasCols) emit(groupPx, groupSpan);
        inGroup = groupHasCols = false;
    };
    const QStringView head = QStringView(html).mid(first, end - first);
    auto it = tag.globalMatchView(head);
    while (it.hasNext() && out.size() < kMostClipColumns) {
        const QRegularExpressionMatch m = it.next();
        const bool closing = !m.captured(1).isEmpty(), group = m.captured(2).compare(QLatin1String("colgroup"), Qt::CaseInsensitive) == 0;
        const QString attrs = m.captured(3);
        if (group) {
            closeGroup();
            if (!closing) inGroup = true, groupPx = widthOf(attrs), groupSpan = spanOf(attrs);
        } else if (!closing) {
            if (inGroup) groupHasCols = true;
            emit(widthOf(attrs), spanOf(attrs));
        }
    }
    closeGroup();
    return out;
}

// Whether a picture stands in a cell of a table of the page (the tags are looked at once, in order: no backtracking, no parse).
static bool pictureInACell(const QString &html)
{
    static const QRegularExpression tag(QStringLiteral("<(/?)(table|td|th|img)(?![\\w-])"), QRegularExpression::CaseInsensitiveOption);
    int tables = 0, cells = 0;
    auto it = tag.globalMatchView(QStringView(html));
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const bool closing = !m.captured(1).isEmpty();
        const QString name = m.captured(2).toLower();
        if (name == QLatin1String("table")) {
            tables = std::max(0, tables + (closing ? -1 : 1));
            if (tables == 0) cells = 0;
        } else if (name == QLatin1String("img")) {
            if (!closing && tables > 0 && cells > 0) return true;
        } else {
            cells = std::max(0, cells + (closing ? -1 : 1));
        }
    }
    return false;
}

bool readClipPage(const QString &html, ClipPage *result, int widthTwips, ClipRefusal *why)
{
    ++g_clipLookParses;
    if (why) *why = ClipRefusal::NoTable;
    if (html.isEmpty() || !html.contains(QLatin1String("<table"), Qt::CaseInsensitive)) return false;
    if (why) *why = ClipRefusal::TooLarge;
    if (html.size() > kMostClipHtmlBytes) return false;
    HtmlLimits limits;
    limits.bytes = kMostClipHtmlBytes;
    const GuardedHtml guarded = guardHtml(html, limits);
    if (guarded.refusal != HtmlRefusal::None) return false;   // (the page is past a limit of the guard: `why` says too large)
    QTextDocument page;
    page.setUndoRedoEnabled(false);
    page.setHtml(guarded.html);
    // (a lone table with fewer than two cells is not worth a table: it is words)
    int tables = 0;
    qint64 most = 0;
    for (QTextFrame::iterator it = page.rootFrame()->begin(); !it.atEnd(); ++it)
        if (auto *table = qobject_cast<QTextTable *>(it.currentFrame())) {
            ++tables;
            most = std::max(most, qint64(std::min(table->rows(), kMostClipRows)) * std::min(table->columns(), kMostClipColumns));
        }
    if (why) *why = ClipRefusal::NoTable;
    if (tables == 0 || most < 2) return false;
    ClipPage out;
    out.doc = newDocument();
    Reader r{&out.doc};
    r.lookTables = true;
    r.avail = std::clamp(widthTwips, 720, 200000);
    r.sourceColumns = sourceColumnWidths(html);
    QVector<Block> body;
    r.frameContent(page.rootFrame()->begin(), page.rootFrame()->end(), &body, 0);
    if (r.tablesRead == 0) {
        if (why && r.cutSize) *why = ClipRefusal::TooLarge;
        return false;
    }
    if (body.isEmpty()) body.push_back(Block());
    out.doc.body = body;
    out.truncated = r.truncated;
    out.cutSize = r.cutSize, out.cutText = r.cutText, out.cutNesting = r.cutNesting;
    // (the guard keeps a picture only when it is held in the page: any other is gone before the reader sees it, and still is left out)
    out.leftOutPictures = r.leftOutPictures || pictureInACell(html);
    *result = std::move(out);
    return true;
}

bool readHtml(const QByteArray &html, Document *out, QString *error, const QString &baseDir)
{
    // (the guard keeps a path beside the page only when there is a folder for it to be read from)
    HtmlLimits limits;
    limits.folderPictures = !baseDir.isEmpty();
    const GuardedHtml guarded = guardHtml(html, limits);
    if (guarded.refusal != HtmlRefusal::None) {
        if (error) *error = refusalText(guarded.refusal);
        return false;
    }
    QTextDocument page;
    page.setUndoRedoEnabled(false);
    page.setHtml(guarded.html);
    Document d = newDocument();
    Reader r{&d};
    r.baseDir = baseDir;
    for (const Num &n : d.numbering.nums) r.nextNumId = std::max(r.nextNumId, n.id < INT_MAX ? n.id + 1 : n.id);
    QVector<Block> body;
    r.frameContent(page.rootFrame()->begin(), page.rootFrame()->end(), &body, 0);
    if (body.isEmpty()) body.push_back(Block());
    d.body = body;
    *out = std::move(d);
    return true;
}

} // namespace jp::office::wml
