// An OpenDocument spreadsheet's shapes into the drawing the XML form keeps (see odsdraw.h): each shape is read into the drawing code's own objects (core/items.h: a picture, a shape, a text
// box, Text Art, a line, a group), and those are written by the shared writer (office/drawingml_write.h) as the elements of a drawing part, each in the anchor its place in the sheet says.

#include "core/textdirection.h"
#include "sheet/odschart.h"
#include "sheet/odsdraw.h"
#include "sheet/odsdraw_p.h"

#include "core/items.h"
#include "office/drawingml.h"
#include "office/drawingml_write.h"
#include "office/package.h"
#include "mathml/mathml.h"
#include "office/mathobject.h"
#include "wml/wmlmathedit.h"
#include "sheet/odsstyles.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <QSet>

namespace jp::office::sheet::odsdraw {

namespace {

constexpr double kEmuPerPoint = 12700.0;
using Props = QHash<QString, QString>;

struct Placed {
    ItemPtr item;
    int chart = -1;                        // for a chart: the place of its part among those the drawing keeps (no item)
    int object = -1;                       // for a picture that stands for an embedded object of another kind: the place of its package among those the drawing keeps
    QString name, description, title;      // for a chart: what it is called
    qint64 x = 0, y = 0, cx = 0, cy = 0;   // EMU, from the sheet's top left
    bool hasZ = false;
    double z = 0;
    int order = 0;
    // where the shape says it is anchored
    bool inCell = false;
    quint32 row = 0, col = 0;
    bool hasEnd = false, cellAnchored = false;
    bool unlocked = false;                 // its style says style:protect="none" (a protected sheet lets it be changed); a style that says nothing, or protects, leaves it locked
    quint32 endCol = 0, endRow = 0;
    qint64 endX = 0, endY = 0;
};

class Converter {
public:
    Converter(const Grid &grid, const StyleLookup &styles, const std::function<QByteArray(const QString &)> &parts, const ChartMaker &charts, Budget *budget, ImportedDrawing *out, const PartPeek &peek, ole::OdfObjectReader *objects)
        : m_grid(grid), m_styles(styles), m_parts(parts), m_charts(charts), m_peek(peek), m_budget(budget), m_out(out), m_objectReader(objects)
    {
        m_scheme = builtinColorSchemes().value(0);
    }

    void run(const QVector<SheetShape> &shapes, const Counters &counters)
    {
        if (counters.over) m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects past the limits on drawings"));
        std::vector<Placed> placed;
        int order = 0;
        for (const SheetShape &s : shapes) {
            if (m_full) break;
            m_objectsSeen += countObjects(s.node, 0);
            Placed p;
            p.order = order++;
            if (!shape(s.node, 0, s.inCell ? m_grid.columnStart(s.col) : 0, s.inCell ? m_grid.rowStart(s.row) : 0, &p)) continue;
            p.inCell = s.inCell;
            p.row = s.row;
            p.col = s.col;
            placed.push_back(std::move(p));
        }
        std::stable_sort(placed.begin(), placed.end(), [](const Placed &a, const Placed &b) {
            const double za = a.hasZ ? a.z : a.order, zb = b.hasZ ? b.z : b.order;
            return za < zb;
        });
        write(placed);
        // (an embedded object in a place that is not looked in, such as a text box, is named, and is not hidden by the others that are read)
        if (!m_full && m_objectsSeen > m_objectsHandled) m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects inside other objects (charts among them), which are not read"));
        for (const QString &n : std::as_const(m_notRead)) m_out->notRead << n;
    }

private:
    const Grid &m_grid;
    const StyleLookup &m_styles;
    const std::function<QByteArray(const QString &)> &m_parts;
    const ChartMaker &m_charts;
    const PartPeek &m_peek;
    int m_chartCount = 0;
    ole::OdfObjectReader *m_objectReader = nullptr;   // the embedded objects of other kinds: each part read once
    ole::ObjectBudget m_oleBudget;                    // what this sheet's come to, against the object core's caps (the workbook's are held by `m_budget`)
    int m_objectsSeen = 0, m_objectsHandled = 0;
    QHash<QString, bool> m_isMath;   // what each object the frames name was found to be (a formula or not), seen from its first bytes once
    struct Formula {
        QByteArray markup;   // empty for one that is refused
        qint64 bytes = 0;
        bool noRoom = false;
    };
    QHash<QString, Formula> m_formulaOf;   // the verdict on each formula object, kept so that frames that name it again do not read it again
    QHash<QString, int> m_chartOfHref;   // the chart part made of each Object the frames name (-1 for one that could not be): read and kept once, whatever number of frames show it
    Budget *m_budget;
    ImportedDrawing *m_out;
    ColorScheme m_scheme;
    std::set<QString> m_notRead;
    // the pictures and the stories kept for the shapes
    QHash<QString, QByteArray> m_images;
    QHash<QString, QString> m_imageFormats;
    QHash<QByteArray, QString> m_imageOfBytes;
    std::map<QString, std::unique_ptr<QTextDocument>> m_stories;
    qint64 m_pictureBytes = 0;
    // the objects taken so far on this sheet, at any depth (a group's members count as the objects they are), and whether a limit was reached
    int m_count = 0;
    bool m_full = false;
    // the pictures the frames name, by the file's name: made once however many frames use one
    struct KnownPicture {
        QString id;
        QSizeF natural;
    };
    QHash<QString, KnownPicture> m_pictureOfHref;

    // One more object, if the sheet's and the workbook's limits let it be.
    bool take()
    {
        if (m_count >= kMaxDrawingAnchors) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects past the %1 a sheet may have").arg(kMaxDrawingAnchors));
            m_full = true;
            return false;
        }
        if (m_budget && !m_budget->takeObject(kMaxWorkbookObjects)) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects past the %1 a workbook may have").arg(kMaxWorkbookObjects));
            m_full = true;
            return false;
        }
        ++m_count;
        return true;
    }

    Props style(const QString &family, const QString &name) const { return name.isEmpty() ? Props() : m_styles(family, name); }

    static bool number(const QString &text, double *v)
    {
        bool ok = false;
        const double d = text.trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(d)) return false;
        *v = d;
        return true;
    }
    static ColorRef colorOf(const QString &text, bool *ok)
    {
        quint32 rgb = 0;
        *ok = ods::colorOf(text, &rgb);
        return *ok ? ColorRef::rgb(QColor::fromRgb(rgb)) : ColorRef();
    }

    // ---- the look of a shape: its graphic style's fill and line
    void look(Item &item, const Props &p, bool defaultLine) const
    {
        const QString fill = p.value(QStringLiteral("graphic:draw:fill"));
        bool ok = false;
        const ColorRef color = colorOf(p.value(QStringLiteral("graphic:draw:fill-color")), &ok);
        if (fill == QLatin1String("solid")) {
            item.fill = Fill::solid(ok ? color : ColorRef::rgb(QColor(0x72, 0x9f, 0xcf)));
            double opacity = 100;
            const QString o = p.value(QStringLiteral("graphic:draw:opacity"));
            if (o.endsWith(QLatin1Char('%')) && number(o.chopped(1), &opacity)) item.fill.transparency = std::clamp(1.0 - opacity / 100.0, 0.0, 1.0);
        } else if ((fill == QLatin1String("gradient") || fill == QLatin1String("hatch") || fill == QLatin1String("bitmap")) && ok) {
            item.fill = Fill::solid(color);
        } else {
            item.fill = Fill::none();
        }
        const QString stroke = p.value(QStringLiteral("graphic:draw:stroke"));
        if (stroke == QLatin1String("none") || (stroke.isEmpty() && !defaultLine)) {
            item.stroke = Stroke::none();
            return;
        }
        const ColorRef sc = colorOf(p.value(QStringLiteral("graphic:svg:stroke-color")), &ok);
        double width = 0;
        qint64 emu = 0;
        if (lengthEmu(p.value(QStringLiteral("graphic:svg:stroke-width")), &emu)) width = double(emu) / kEmuPerPoint;
        Stroke s = Stroke::line(ok ? sc : ColorRef::rgb(Qt::black), width > 0 ? std::min(width, 1584.0) : 0.75);
        if (stroke == QLatin1String("dash")) {
            const QString dash = p.value(QStringLiteral("graphic:draw:stroke-dash")).toLower();
            s.dash = dash.contains(QLatin1String("dot")) && dash.contains(QLatin1String("dash")) ? Stroke::DashDot : dash.contains(QLatin1String("dot")) ? Stroke::RoundDot : dash.contains(QLatin1String("long")) ? Stroke::LongDash : Stroke::DashLine;
        }
        // (the line ends: the marker's name tells the kind, and its width, as a share of the line's, the size)
        const auto end = [&](const char *marker, Arrow *arrow, int *size) {
            const QString key = QStringLiteral("graphic:draw:marker-") + QLatin1String(marker);
            const QString name = p.value(key).toLower().replace(QLatin1String("_20_"), QLatin1String(" "));
            if (name.isEmpty()) return;
            *arrow = name.contains(QLatin1String("stealth")) || name.contains(QLatin1String("concave")) ? Arrow::Stealth
                     : name.contains(QLatin1String("diamond")) || name.contains(QLatin1String("square")) ? Arrow::Diamond
                     : name.contains(QLatin1String("oval")) || name.contains(QLatin1String("circle")) ? Arrow::Oval
                     : name.contains(QLatin1String("open")) || name.contains(QLatin1String("line arrow")) ? Arrow::Open : Arrow::Triangle;
            qint64 markerEmu = 0;
            if (lengthEmu(p.value(key + QLatin1String("-width")), &markerEmu) && s.width > 0) {
                const double ratio = double(markerEmu) / kEmuPerPoint / s.width;
                *size = ratio < 3.75 ? 0 : ratio < 5.25 ? 1 : 2;
            }
        };
        // (only a line has ends: a closed shape that names a marker has no head)
        if (item.type() == ItemType::Line) {
            end("start", &s.startArrow, &s.startSize);
            end("end", &s.endArrow, &s.endSize);
        }
        item.stroke = s;
    }

    // ---- text
    struct TextState {
        int chars = 0, paragraphs = 0;
        bool cut = false;
    };

    static QString collapse(const QString &s)
    {
        QString out;
        out.reserve(s.size());
        bool space = false;
        for (const QChar c : s) {
            if (c == QLatin1Char(' ') || c == QLatin1Char('\t') || c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
                if (!space) out += QLatin1Char(' ');
                space = true;
            } else {
                out += c;
                space = false;
            }
        }
        return out;
    }

    QTextCharFormat formatOf(const QTextCharFormat &base, const Props &p) const
    {
        QTextCharFormat f = base;
        qint64 emu = 0;
        if (lengthEmu(p.value(QStringLiteral("text:fo:font-size")), &emu) && emu > 0) f.setFontPointSize(std::min(409.0, double(emu) / kEmuPerPoint));
        const QString weight = p.value(QStringLiteral("text:fo:font-weight"));
        if (!weight.isEmpty()) f.setFontWeight(weight == QLatin1String("bold") || weight.toInt() >= 600 ? QFont::Bold : QFont::Normal);
        const QString italic = p.value(QStringLiteral("text:fo:font-style"));
        if (!italic.isEmpty()) f.setFontItalic(italic == QLatin1String("italic") || italic == QLatin1String("oblique"));
        const QString underline = p.value(QStringLiteral("text:style:text-underline-style"));
        if (!underline.isEmpty()) f.setFontUnderline(underline != QLatin1String("none"));
        const QString strike = p.value(QStringLiteral("text:style:text-line-through-style"));
        if (!strike.isEmpty()) f.setFontStrikeOut(strike != QLatin1String("none"));
        bool ok = false;
        const ColorRef c = colorOf(p.value(QStringLiteral("text:fo:color")), &ok);
        if (ok) f.setForeground(QBrush(c.rgbValue()));
        QString family = p.value(QStringLiteral("text:fo:font-family"));
        if (family.isEmpty()) family = p.value(QStringLiteral("text:style:font-name"));
        family.remove(QLatin1Char('\''));
        if (!family.isEmpty() && family.size() < 200) f.setFontFamilies({family});
        return f;
    }

    // The characters of an element of text (a paragraph or a span) into the cursor, in the format the styles give.
    void runs(QTextCursor &cur, const NodePtr &n, const QTextCharFormat &format, TextState *st, bool *atStart, int depth) const
    {
        if (depth > 12) return;
        auto put = [&](QString s, const QTextCharFormat &f) {
            if (s.isEmpty() || st->cut) return;
            if (st->chars + s.size() > kMaxTextChars) {
                s.truncate(kMaxTextChars - st->chars);
                st->cut = true;
            }
            st->chars += s.size();
            cur.insertText(s, f);
        };
        for (int i = 0; i <= int(n->children.size()); ++i) {
            QString t = collapse(n->texts.value(i));
            if (*atStart && !t.isEmpty()) {
                if (t.startsWith(QLatin1Char(' '))) t.remove(0, 1);
                if (!t.isEmpty()) *atStart = false;
            }
            put(t, format);
            if (i == n->children.size()) break;
            const NodePtr &c = n->children[i];
            if (c->name == QLatin1String("text:span") || c->name == QLatin1String("text:a")) {
                runs(cur, c, formatOf(format, style(QStringLiteral("text"), c->attrs.value(QStringLiteral("text:style-name")))), st, atStart, depth + 1);
            } else if (c->name == QLatin1String("text:s")) {
                bool ok = false;
                const int count = c->attrs.value(QStringLiteral("text:c")).toInt(&ok);
                put(QString(std::clamp(ok ? count : 1, 1, 1000), QLatin1Char(' ')), format);
                *atStart = false;
            } else if (c->name == QLatin1String("text:tab")) {
                put(QStringLiteral("\t"), format);
                *atStart = false;
            } else if (c->name == QLatin1String("text:line-break")) {
                put(QString(QChar(QChar::LineSeparator)), format);
                *atStart = true;
            }
        }
    }

    void paragraphs(QTextCursor &cur, const NodePtr &n, TextState *st, bool *first, int depth) const
    {
        if (depth > 8) return;
        for (const NodePtr &c : n->children) {
            if (c->name == QLatin1String("text:p") || c->name == QLatin1String("text:h")) {
                if (st->paragraphs >= kMaxParagraphs || st->cut) {
                    st->cut = true;
                    return;
                }
                ++st->paragraphs;
                const Props pp = style(QStringLiteral("paragraph"), c->attrs.value(QStringLiteral("text:style-name")));
                QTextBlockFormat block;
                const QString align = pp.value(QStringLiteral("para:fo:text-align"));
                if (align == QLatin1String("center")) block.setAlignment(Qt::AlignHCenter);
                else if (align == QLatin1String("end") || align == QLatin1String("right")) block.setAlignment(Qt::AlignRight);
                else if (align == QLatin1String("justify")) block.setAlignment(Qt::AlignJustify);
                else block.setAlignment(Qt::AlignLeft);
                if (*first) cur.setBlockFormat(block);
                else cur.insertBlock(block);
                *first = false;
                QTextCharFormat base;
                base.setFontPointSize(18);
                const QTextCharFormat format = formatOf(base, pp);
                cur.setBlockCharFormat(format);
                bool atStart = true;
                runs(cur, c, format, st, &atStart, 0);
            } else if (c->name == QLatin1String("text:list") || c->name == QLatin1String("text:list-item") || c->name == QLatin1String("text:list-header")) {
                paragraphs(cur, c, st, first, depth + 1);
            }
        }
    }

    bool hasText(const NodePtr &n) const
    {
        for (const NodePtr &c : n->children)
            if (c->name == QLatin1String("text:p") || c->name == QLatin1String("text:h") || c->name == QLatin1String("text:list")) return true;
        return false;
    }

    // The words of the shape's paragraphs as a story of the items; its id, or empty if there are none.
    QString story(const NodePtr &n)
    {
        if (!hasText(n)) return QString();
        auto doc = std::make_unique<QTextDocument>();
        QTextCursor cur(doc.get());
        TextState st;
        bool first = true;
        paragraphs(cur, n, &st, &first, 0);
        if (st.cut) m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "words of drawing objects past the %1 characters an object may have").arg(kMaxTextChars));
        const QString id = QStringLiteral("s%1").arg(m_stories.size() + 1);
        m_stories[id] = std::move(doc);
        return id;
    }

    // ---- the shapes

    static NodePtr childOf(const NodePtr &n, const char *name)
    {
        for (const NodePtr &c : n->children)
            if (c->name == QLatin1String(name)) return c;
        return nullptr;
    }

    // Where the shape's box is, its turn, and its name and alternative text, for any kind of shape with a width and a height.
    bool placeBox(const NodePtr &n, qint64 ox, qint64 oy, Placed *p, Item *item, double *turnDegrees) const
    {
        qint64 w = 0, h = 0, x = 0, y = 0;
        if (!lengthEmu(n->attrs.value(QStringLiteral("svg:width")), &w) || !lengthEmu(n->attrs.value(QStringLiteral("svg:height")), &h) || w <= 0 || h <= 0) return false;
        lengthEmu(n->attrs.value(QStringLiteral("svg:x")), &x);
        lengthEmu(n->attrs.value(QStringLiteral("svg:y")), &y);
        w = std::min(w, kMaxDrawingEmu);
        h = std::min(h, kMaxDrawingEmu);
        double turn = 0;
        const QString transform = n->attrs.value(QStringLiteral("draw:transform"));
        if (!transform.isEmpty()) {
            static const QRegularExpression rotate(QStringLiteral("rotate\\s*\\(\\s*([-+0-9.eE]+)\\s*\\)")), translate(QStringLiteral("translate\\s*\\(\\s*([^\\s,)]+)[\\s,]+([^\\s)]+)\\s*\\)"));
            const QRegularExpressionMatch r = rotate.match(transform), t = translate.match(transform);
            double angle = 0;
            if (r.hasMatch() && number(r.captured(1), &angle)) turn = -angle;   // (the standard turns against the clock; the drawing code with it)
            qint64 tx = x, ty = y;
            if (t.hasMatch()) {
                lengthEmu(t.captured(1), &tx);
                lengthEmu(t.captured(2), &ty);
            }
            if (turn != 0) {
                // the box's top left after the turn is (tx, ty): its center is half a box from it, turned
                const double c = std::cos(turn), s = std::sin(turn);
                const double hx = double(w) / 2, hy = double(h) / 2;
                x = qint64(std::llround(double(tx) + c * hx - s * hy - hx));
                y = qint64(std::llround(double(ty) + s * hx + c * hy - hy));
            } else {
                x = tx;
                y = ty;
            }
        }
        p->x = std::clamp<qint64>(x + ox, 0, kMaxDrawingEmu);
        p->y = std::clamp<qint64>(y + oy, 0, kMaxDrawingEmu);
        p->cx = w;
        p->cy = h;
        double degrees = std::fmod(turn * 180.0 / M_PI, 360.0);
        if (degrees < 0) degrees += 360.0;
        *turnDegrees = degrees;
        item->rect = QRectF(double(p->x) / kEmuPerPoint, double(p->y) / kEmuPerPoint, double(w) / kEmuPerPoint, double(h) / kEmuPerPoint);
        item->rotation = degrees;
        return true;
    }

    void names(const NodePtr &n, Item *item) const
    {
        item->name = n->attrs.value(QStringLiteral("draw:name")).left(255);
        const NodePtr title = childOf(n, "svg:title"), desc = childOf(n, "svg:desc");
        if (title) item->altTitle = title->texts.value(0).left(1000);
        if (desc) item->altText = desc->texts.value(0).left(5000);
    }

    // The picture a frame holds: its bytes, by the file's name or inside the document, and the format; empty if there is none or it is past a limit.
    QByteArray pictureOf(const NodePtr &image, QString *format)
    {
        QByteArray bytes;
        const QString href = image->attrs.value(QStringLiteral("xlink:href"));
        if (const NodePtr data = childOf(image, "office:binary-data")) {
            // (the picture is in the document: its bytes, as Base 64)
            qint64 chars = 0;
            for (const QString &t : data->texts) chars += t.size();
            if (chars > kMaxPictureBytes * 4 / 3 + 16) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures larger than %1 MB").arg(kMaxPictureBytes >> 20));
                return QByteArray();
            }
            if (data->cut || image->cut) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures past the limits on drawings"));
                return QByteArray();
            }
            // (Base 64 is whole or it is nothing: a text that stops short, or has what is not Base 64 in it, is not decoded as far as it goes)
            QByteArray text = data->texts.join(QString()).toLatin1();
            text.replace(' ', "").replace('\n', "").replace('\r', "").replace('\t', "");
            const QByteArray::FromBase64Result decoded = QByteArray::fromBase64Encoding(text, QByteArray::AbortOnBase64DecodingErrors);
            if (text.size() % 4 != 0 || !decoded) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures whose data is cut short or damaged"));
                return QByteArray();
            }
            bytes = decoded.decoded;
        } else if (!href.isEmpty()) {
            QString path = href;
            if (path.startsWith(QLatin1String("./"))) path.remove(0, 2);
            if (path.contains(QLatin1String("://")) || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('#')) || path.contains(QLatin1String("..")) || path.contains(QLatin1Char(':'))) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures that are not inside the file"));
                return QByteArray();
            }
            bytes = m_parts(path);
        }
        if (bytes.isEmpty()) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures the file names and does not hold"));
            return QByteArray();
        }
        if (bytes.size() > kMaxPictureBytes) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures larger than %1 MB").arg(kMaxPictureBytes >> 20));
            return QByteArray();
        }
        *format = imageFormatOf(bytes);
        if (format->isEmpty()) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures in a form this program does not read"));
            return QByteArray();
        }
        return bytes;
    }

    QString imageId(const QByteArray &bytes, const QString &format)
    {
        const auto known = m_imageOfBytes.constFind(bytes);
        if (known != m_imageOfBytes.constEnd()) return known.value();
        // (the room all the workbook's pictures may take, and this drawing's)
        if (m_pictureBytes + bytes.size() > kMaxPictureTotal || (m_budget && !m_budget->takeBytes(bytes.size(), kMaxPictureTotal))) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "pictures past the %1 MB a workbook may keep").arg(kMaxPictureTotal >> 20));
            return QString();
        }
        m_pictureBytes += bytes.size();
        const QString id = QStringLiteral("i%1").arg(m_images.size() + 1);
        m_images[id] = bytes;
        m_imageFormats[id] = format;
        m_imageOfBytes[bytes] = id;
        return id;
    }

    bool picture(const NodePtr &frame, const NodePtr &image, qint64 ox, qint64 oy, Placed *p)
    {
        auto item = std::make_shared<PictureItem>();
        double turn = 0;
        if (!placeBox(frame, ox, oy, p, item.get(), &turn)) return false;
        names(frame, item.get());
        // (a picture the file names is read, made, and measured once, for all the frames that show it)
        const QString href = childOf(image, "office:binary-data") ? QString() : image->attrs.value(QStringLiteral("xlink:href"));
        QByteArray bytes;
        QSizeF natural;
        const auto known = href.isEmpty() ? m_pictureOfHref.constEnd() : m_pictureOfHref.constFind(href);
        if (known != m_pictureOfHref.constEnd()) {
            if (known->id.isEmpty()) return false;
            item->imageId = known->id;
            natural = known->natural;
        } else {
            QString format;
            bytes = pictureOf(image, &format);
            QString id;
            if (!bytes.isEmpty()) id = imageId(bytes, format);
            if (!bytes.isEmpty()) natural = naturalSizePoints(bytes);
            if (!href.isEmpty()) m_pictureOfHref.insert(href, {id, natural});
            if (id.isEmpty()) return false;
            item->imageId = id;
        }
        const Props props = style(QStringLiteral("graphic"), frame->attrs.value(QStringLiteral("draw:style-name")));
        item->imgRect = QRectF(0, 0, item->rect.width(), item->rect.height());
        // the part of the picture that is cut off: fo:clip="rect(top, right, bottom, left)" in lengths of the picture's own size
        static const QRegularExpression clip(QStringLiteral("rect\\s*\\(\\s*([^,\\s)]+)[\\s,]+([^,\\s)]+)[\\s,]+([^,\\s)]+)[\\s,]+([^,\\s)]+)\\s*\\)"));
        const QRegularExpressionMatch m = clip.match(props.value(QStringLiteral("graphic:fo:clip")));
        if (m.hasMatch() && natural.width() > 0 && natural.height() > 0) {
            double v[4] = {0, 0, 0, 0};
            for (int i = 0; i < 4; ++i) {
                qint64 emu = 0;
                if (m.captured(i + 1) != QLatin1String("auto") && lengthEmu(m.captured(i + 1), &emu)) v[i] = double(emu) / kEmuPerPoint;
            }
            const double t = v[0] / natural.height(), r = v[1] / natural.width(), b = v[2] / natural.height(), l = v[3] / natural.width();
            if (l + r < 0.999 && t + b < 0.999 && (l || r || t || b)) {
                const double wholeW = item->rect.width() / (1 - l - r), wholeH = item->rect.height() / (1 - t - b);
                item->imgRect = QRectF(-l * wholeW, -t * wholeH, wholeW, wholeH);
            }
        }
        const QString mirror = props.value(QStringLiteral("graphic:style:mirror"));
        item->flipH = mirror.contains(QLatin1String("horizontal"));
        item->flipV = mirror.contains(QLatin1String("vertical"));
        item->lockAspect = true;
        look(*item, props, false);
        item->fill = Fill::none();
        p->item = item;
        return true;
    }

    // The picture of a frame that also holds an embedded object of another kind (a sub-document that is not a formula or a chart, or a binary part): the object's package is kept with the
    // picture, which stays what the frame shows. Past the limits (the workbook's, looked at before any part is inflated) the picture alone is kept.
    void keepObject(const NodePtr &frame, Placed *p)
    {
        if (!m_objectReader) return;
        NodePtr object = childOf(frame, "draw:object");
        if (!object) object = childOf(frame, "draw:object-ole");
        if (!object) return;
        const bool binary = object->name == QLatin1String("draw:object-ole");
        const QString href = object->attrs.value(QStringLiteral("xlink:href"));
        const qint64 size = m_objectReader->sizeOf(href, binary);
        if (size < 0) return;
        if (m_budget && !m_budget->roomForOle(size)) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "embedded objects past the %1 a workbook may have, or the size they may come to together (shown as their pictures)").arg(ole::limits().objects));
            return;
        }
        ole::EmbeddedObject kept;
        const auto result = m_objectReader->read(href, binary, p->cx, p->cy, QByteArray(), m_oleBudget, &kept);
        if (result == ole::OdfObjectReader::Result::PastLimit) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "embedded objects past the %1 a workbook may have, or the size they may come to together (shown as their pictures)").arg(ole::limits().objects));
            return;
        }
        if (result != ole::OdfObjectReader::Result::Kept) return;
        if (m_budget && !m_budget->takeOle(kept.partBytes.size())) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "embedded objects past the %1 a workbook may have, or the size they may come to together (shown as their pictures)").arg(ole::limits().objects));
            return;
        }
        if (m_budget && binary) ++m_budget->oleBinary;
        int index = -1;
        for (int i = 0; i < m_out->objects.size(); ++i)
            if (m_out->objects[i].progId == kept.progId && m_out->objects[i].odf == ole::odfFormName(kept.odfForm) && m_out->objects[i].mediaType == kept.mediaType && m_out->objects[i].bytes == kept.partBytes) index = i;
        if (index < 0) {
            index = int(m_out->objects.size());
            m_out->objects.push_back({kept.progId, ole::odfFormName(kept.odfForm), kept.mediaType, kept.partBytes});
        }
        p->object = index;
        ++m_objectsHandled;
    }

    static int countObjects(const NodePtr &n, int depth)
    {
        if (!n || depth > 40) return 0;
        int count = n->name == QLatin1String("draw:object") || n->name == QLatin1String("draw:object-ole") ? 1 : 0;
        for (const NodePtr &c : n->children) count += countObjects(c, depth + 1);
        return count;
    }

    // Whether the object is a formula (its document's root is MathML's math), seen from the first bytes of its document, once for each object the frames name.
    bool isFormula(const QString &path)
    {
        const auto known = m_isMath.constFind(path);
        if (known != m_isMath.constEnd()) return known.value();
        qint64 size = -1;
        const QByteArray head = m_peek ? m_peek(path + QStringLiteral("/content.xml"), &size) : QByteArray();
        const bool math = isMathObjectDocument(head);
        m_isMath.insert(path, math);
        return math;
    }

    // A frame that holds a formula object: its MathML document is read as the equation (false for any other kind of object, or one that is refused or past the limits: the frame is then read as its picture).
    bool equation(const NodePtr &frame, const NodePtr &object, qint64 ox, qint64 oy, Placed *p)
    {
        QString path = object->attrs.value(QStringLiteral("xlink:href")).trimmed();
        if (path.startsWith(QLatin1String("./"))) path.remove(0, 2);
        while (path.endsWith(QLatin1Char('/'))) path.chop(1);
        if (path.isEmpty() || path.contains(QLatin1String("..")) || path.contains(QLatin1Char(':')) || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('#')) || path.contains(QLatin1Char('\\')))
            return false;
        if (!isFormula(path)) return false;
        auto known = m_formulaOf.find(path);
        if (known == m_formulaOf.end()) {
            // (the count and the bytes are looked at before the document is read, and what is found is kept for the frames that name it again)
            Formula f;
            qint64 size = -1;
            const QString part = path + QStringLiteral("/content.xml");
            if (m_peek) m_peek(part, &size);
            if (size > 0 && size <= mathml::kMostBytes) {
                if (m_budget && !m_budget->roomForFormula(size)) {
                    f.noRoom = true;
                } else {
                    const QByteArray content = m_parts(part);
                    f.bytes = content.size();
                    if (!content.isEmpty()) f.markup = mathObjectToOmml(content);
                }
            }
            known = m_formulaOf.insert(path, f);
        }
        const Formula &formula = known.value();
        if (formula.noRoom) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "formula objects (equations) past the %1 a workbook may have, or the size they may come to together (shown as their pictures)").arg(kMostMathObjects));
            return false;
        }
        if (formula.markup.isEmpty()) return false;
        const QByteArray markup = formula.markup;
        const qint64 contentSize = formula.bytes;
        auto item = std::make_shared<EquationItem>();
        double turn = 0;
        if (!placeBox(frame, ox, oy, p, item.get(), &turn)) return false;
        if (m_budget && !m_budget->takeFormula(contentSize)) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "formula objects (equations) past the %1 a workbook may have, or the size they may come to together (shown as their pictures)").arg(kMostMathObjects));
            return false;
        }
        ++m_objectsHandled;
        names(frame, item.get());
        item->markup = markup;
        item->linear = office::wml::equationLinear(markup);
        p->item = item;
        return true;
    }

    // A frame that holds a chart: its document is read into a chart part (the shared chart model), and the frame says where it is.
    bool chart(const NodePtr &frame, const NodePtr &object, qint64 ox, qint64 oy, Placed *p)
    {
        ++m_objectsHandled;
        {
            // (a formula object that was refused is not a chart, and is not read again as one)
            QString href = object->attrs.value(QStringLiteral("xlink:href")).trimmed();
            if (href.startsWith(QLatin1String("./"))) href.remove(0, 2);
            while (href.endsWith(QLatin1Char('/'))) href.chop(1);
            if (m_isMath.value(href, false)) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "formula objects (equations) that could not be read"));
                return false;
            }
        }
        ShapeItem box;
        double turn = 0;
        if (!placeBox(frame, ox, oy, p, &box, &turn)) return false;
        if (m_chartCount >= odschart::kMaxChartsPerSheet) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "charts past the %1 a sheet may have").arg(odschart::kMaxChartsPerSheet));
            return false;
        }
        if (m_budget && !m_budget->takeChart(odschart::kMaxChartsPerWorkbook)) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "charts past the %1 a workbook may have").arg(odschart::kMaxChartsPerWorkbook));
            return false;
        }
        ++m_chartCount;
        QString path = object->attrs.value(QStringLiteral("xlink:href"));
        if (path.startsWith(QLatin1String("./"))) path.remove(0, 2);
        while (path.endsWith(QLatin1Char('/'))) path.chop(1);
        if (path.isEmpty() || path.contains(QLatin1String("..")) || path.contains(QLatin1Char(':')) || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('#'))) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "charts the file does not hold"));
            return false;
        }
        int index = -1;
        const auto known = m_chartOfHref.constFind(path);
        if (known != m_chartOfHref.constEnd()) {
            index = known.value();
        } else {
            // (the document is read from the package and made into a chart part once; frames that name it again share the part)
            const QByteArray content = m_parts(path + QStringLiteral("/content.xml"));
            if (content.isEmpty()) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "charts the file does not hold"));
            } else {
                QByteArray part;
                QString why;
                QStringList notes;
                if (m_charts && m_charts(content, &part, &why, &notes)) {
                    for (const QString &n : std::as_const(notes)) m_notRead.insert(n);
                    index = int(m_out->charts.size());
                    m_out->charts.push_back(part);
                } else {
                    m_notRead.insert(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Ods", "charts that could not be read") : QCoreApplication::translate("jp::office::sheet::Ods", "charts that could not be read (%1)").arg(why));
                }
            }
            m_chartOfHref.insert(path, index);
        }
        if (index < 0) return false;
        p->chart = index;
        p->name = frame->attrs.value(QStringLiteral("draw:name")).left(255);
        if (const NodePtr t = childOf(frame, "svg:title")) p->title = t->texts.value(0).left(1000);
        if (const NodePtr d = childOf(frame, "svg:desc")) p->description = d->texts.value(0).left(5000);
        return true;
    }

    bool textBox(const NodePtr &frame, const NodePtr &box, qint64 ox, qint64 oy, Placed *p)
    {
        auto item = std::make_shared<TextItem>();
        double turn = 0;
        if (!placeBox(frame, ox, oy, p, item.get(), &turn)) return false;
        names(frame, item.get());
        const Props props = style(QStringLiteral("graphic"), frame->attrs.value(QStringLiteral("draw:style-name")));
        look(*item, props, false);
        item->storyId = story(box);
        padding(props, &item->insets);
        const QString v = props.value(QStringLiteral("graphic:draw:textarea-vertical-align"));
        item->valign = v == QLatin1String("middle") ? jp::VAlign::Middle : v == QLatin1String("bottom") ? jp::VAlign::Bottom : jp::VAlign::Top;
        item->noWrap = props.value(QStringLiteral("graphic:fo:wrap-option")) == QLatin1String("no-wrap");
        bodyExtras(props, &item->autofit, &item->columns, &item->columnGap);
        // (the shape's style may say it in its paragraph properties, where other programs put it, when its graphic properties do not)
        QString styleMode = props.value(QStringLiteral("graphic:style:writing-mode")), extensionMode = props.value(QStringLiteral("graphic:loext:writing-mode"));
        if (styleMode.isEmpty() && extensionMode.isEmpty()) {
            styleMode = props.value(QStringLiteral("para:style:writing-mode"));
            extensionMode = props.value(QStringLiteral("para:loext:writing-mode"));
        }
        const TextDirection direction = textDirectionFromOdf(styleMode, extensionMode);
        item->vertical = direction != TextDirection::Horizontal;
        item->turnedBack = direction == TextDirection::Rotate270;
        p->item = item;
        return true;
    }

    // Shrinking or growing, and the columns, that a graphic style says.
    static void bodyExtras(const Props &props, TextItem::Autofit *fit, int *columns, double *gapPoints)
    {
        if (props.value(QStringLiteral("graphic:style:shrink-to-fit")) == QLatin1String("true")) *fit = TextItem::ShrinkOnOverflow;
        else if (props.value(QStringLiteral("graphic:draw:auto-grow-height")) == QLatin1String("true")) *fit = TextItem::GrowBox;
        const int count = props.value(QStringLiteral("graphic:columns:count")).toInt();
        qint64 emu = 0;
        if (count > 1) {
            *columns = std::min(count, 16);
            if (lengthEmu(props.value(QStringLiteral("graphic:columns:gap")), &emu)) *gapPoints = std::clamp(double(emu) / kEmuPerPoint, 0.0, 1000.0);
        }
    }

    static void padding(const Props &props, QMarginsF *insets)
    {
        auto one = [&](const char *name, double *into) {
            qint64 emu = 0;
            const QString key = QStringLiteral("graphic:fo:padding-") + QLatin1String(name);
            if (lengthEmu(props.value(key), &emu) || lengthEmu(props.value(QStringLiteral("graphic:fo:padding")), &emu)) *into = std::clamp(double(emu) / kEmuPerPoint, 0.0, 1000.0);
        };
        double l = insets->left(), t = insets->top(), r = insets->right(), b = insets->bottom();
        one("left", &l);
        one("top", &t);
        one("right", &r);
        one("bottom", &b);
        *insets = QMarginsF(l, t, r, b);
    }

    // A custom shape: Text Art if its geometry says the words follow a path, else a preset shape (or a rectangle) with its words.
    bool customShape(const NodePtr &n, qint64 ox, qint64 oy, Placed *p)
    {
        const NodePtr geometry = childOf(n, "draw:enhanced-geometry");
        const QString type = geometry ? geometry->attrs.value(QStringLiteral("draw:type")) : QString();
        const bool art = geometry && (type.startsWith(QLatin1String("fontwork-")) || geometry->attrs.value(QStringLiteral("draw:text-path")) == QLatin1String("true"));
        const Props props = style(QStringLiteral("graphic"), n->attrs.value(QStringLiteral("draw:style-name")));
        if (art) {
            auto item = std::make_shared<TextArtItem>();
            double turn = 0;
            if (!placeBox(n, ox, oy, p, item.get(), &turn)) return false;
            names(n, item.get());
            look(*item, props, false);
            // the words, one line a paragraph, and the look of the first letters
            QStringList lines;
            QTextCharFormat first;
            bool haveFirst = false;
            const QString id = story(n);
            if (!id.isEmpty()) {
                const QTextDocument *doc = m_stories[id].get();
                for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                    lines << b.text().replace(QChar(QChar::LineSeparator), QLatin1Char('\n'));
                    if (!haveFirst) {
                        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
                            if (it.fragment().isValid() && !it.fragment().text().isEmpty()) {
                                first = it.fragment().charFormat();
                                haveFirst = true;
                                break;
                            }
                        if (!haveFirst) first = b.charFormat();
                        haveFirst = true;
                        item->align = b.blockFormat().alignment() & Qt::AlignRight ? 2 : b.blockFormat().alignment() & Qt::AlignHCenter ? 1 : b.blockFormat().alignment() & Qt::AlignJustify ? 3 : 0;
                    }
                }
                m_stories.erase(id);
            }
            item->text = lines.join(QLatin1Char('\n'));
            if (haveFirst) {
                if (!first.fontFamilies().toStringList().isEmpty()) item->font = first.fontFamilies().toStringList().value(0);
                item->bold = first.fontWeight() >= QFont::Bold;
                item->italic = first.fontItalic();
                if (first.fontPointSize() > 0) item->size = first.fontPointSize();
                // (the letters of Text Art take the shape's fill and line; the words' own color, if the shape has none)
                if (item->fill.isNone() && first.foreground().style() != Qt::NoBrush) item->fill = Fill::solid(ColorRef::rgb(first.foreground().color()));
            }
            const QString adjust = props.value(QStringLiteral("graphic:draw:fontwork-adjust"));
            if (adjust == QLatin1String("left")) item->align = 0;
            else if (adjust == QLatin1String("right")) item->align = 2;
            else if (adjust == QLatin1String("center")) item->align = 1;
            else if (adjust == QLatin1String("autosize")) item->align = 5;
            item->evenHeight = props.value(QStringLiteral("graphic:draw:fontwork-same-letter-heights")) == QLatin1String("true");
            item->vertical = false;
            const QString warp = type.startsWith(QLatin1String("fontwork-")) ? warpOfFontwork(type) : QStringLiteral("textPlain");
            const QString transform = textArtTransformOfWarp(warp);
            item->transform_ = transform.isEmpty() ? QStringLiteral("plain") : transform;
            item->flipH = geometry->attrs.value(QStringLiteral("draw:mirror-horizontal")) == QLatin1String("true");
            item->flipV = geometry->attrs.value(QStringLiteral("draw:mirror-vertical")) == QLatin1String("true");
            p->item = item;
            return true;
        }
        auto item = std::make_shared<ShapeItem>();
        double turn = 0;
        if (!placeBox(n, ox, oy, p, item.get(), &turn)) return false;
        names(n, item.get());
        look(*item, props, false);
        const QString shape = shapeForPreset(presetOfOdfType(type));
        item->shape = shape.isEmpty() ? QStringLiteral("rect") : shape;
        item->storyId = story(n);
        padding(props, &item->insets);
        const QString v = props.value(QStringLiteral("graphic:draw:textarea-vertical-align"));
        item->valign = v == QLatin1String("top") ? jp::VAlign::Top : v == QLatin1String("bottom") ? jp::VAlign::Bottom : jp::VAlign::Middle;
        item->noWrap = props.value(QStringLiteral("graphic:fo:wrap-option")) == QLatin1String("no-wrap");
        {
            TextItem::Autofit fit = TextItem::NoAutofit;
            bodyExtras(props, &fit, &item->columns, &item->columnGap);
            item->shrinks = fit == TextItem::ShrinkOnOverflow;
            item->growsBox = fit == TextItem::GrowBox;
        }
        {
            // (how the words run, read as a text box's are)
            QString styleMode = props.value(QStringLiteral("graphic:style:writing-mode")), extensionMode = props.value(QStringLiteral("graphic:loext:writing-mode"));
            if (styleMode.isEmpty() && extensionMode.isEmpty()) {
                styleMode = props.value(QStringLiteral("para:style:writing-mode"));
                extensionMode = props.value(QStringLiteral("para:loext:writing-mode"));
            }
            const TextDirection direction = textDirectionFromOdf(styleMode, extensionMode);
            item->vertical = direction != TextDirection::Horizontal;
            item->turnedBack = direction == TextDirection::Rotate270;
        }
        item->flipH = geometry && geometry->attrs.value(QStringLiteral("draw:mirror-horizontal")) == QLatin1String("true");
        item->flipV = geometry && geometry->attrs.value(QStringLiteral("draw:mirror-vertical")) == QLatin1String("true");
        p->item = item;
        return true;
    }

    // The simple shapes of the older kind: a rectangle or an ellipse with its words.
    bool simpleShape(const NodePtr &n, const QString &preset, qint64 ox, qint64 oy, Placed *p)
    {
        auto item = std::make_shared<ShapeItem>();
        double turn = 0;
        if (!placeBox(n, ox, oy, p, item.get(), &turn)) return false;
        names(n, item.get());
        look(*item, style(QStringLiteral("graphic"), n->attrs.value(QStringLiteral("draw:style-name"))), false);
        const QString shape = shapeForPreset(preset);
        item->shape = shape.isEmpty() ? QStringLiteral("rect") : shape;
        item->storyId = story(n);
        p->item = item;
        return true;
    }

    bool line(const NodePtr &n, qint64 ox, qint64 oy, Placed *p)
    {
        qint64 v[4] = {0, 0, 0, 0};
        const char *keys[4] = {"svg:x1", "svg:y1", "svg:x2", "svg:y2"};
        for (int i = 0; i < 4; ++i)
            if (!lengthEmu(n->attrs.value(QLatin1String(keys[i])), &v[i])) return false;
        for (int i = 0; i < 4; ++i) v[i] = std::clamp<qint64>(v[i] + (i % 2 ? oy : ox), 0, kMaxDrawingEmu);
        auto item = std::make_shared<LineItem>();
        item->p1 = QPointF(double(v[0]) / kEmuPerPoint, double(v[1]) / kEmuPerPoint);
        item->p2 = QPointF(double(v[2]) / kEmuPerPoint, double(v[3]) / kEmuPerPoint);
        item->syncRect();
        names(n, item.get());
        look(*item, style(QStringLiteral("graphic"), n->attrs.value(QStringLiteral("draw:style-name"))), true);
        item->fill = Fill::none();
        p->x = std::min(v[0], v[2]);
        p->y = std::min(v[1], v[3]);
        p->cx = std::abs(v[2] - v[0]);
        p->cy = std::abs(v[3] - v[1]);
        p->item = item;
        return true;
    }

    bool group(const NodePtr &n, int depth, qint64 ox, qint64 oy, Placed *p)
    {
        if (depth >= kMaxGroupDepth) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "groups nested deeper than %1").arg(kMaxGroupDepth));
            return false;
        }
        auto item = std::make_shared<GroupItem>();
        qint64 x0 = kMaxDrawingEmu, y0 = kMaxDrawingEmu, x1 = 0, y1 = 0;
        for (const NodePtr &c : n->children) {
            Placed q;
            if (!shape(c, depth + 1, ox, oy, &q)) continue;
            if (!q.item) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "charts inside groups"));
                continue;
            }
            item->children.push_back(q.item);
            x0 = std::min(x0, q.x);
            y0 = std::min(y0, q.y);
            x1 = std::max(x1, q.x + q.cx);
            y1 = std::max(y1, q.y + q.cy);
        }
        if (item->children.empty()) return false;
        names(n, item.get());
        p->x = x0;
        p->y = y0;
        p->cx = std::max<qint64>(1, x1 - x0);
        p->cy = std::max<qint64>(1, y1 - y0);
        item->rect = QRectF(double(x0) / kEmuPerPoint, double(y0) / kEmuPerPoint, double(p->cx) / kEmuPerPoint, double(p->cy) / kEmuPerPoint);
        p->item = item;
        return true;
    }

    bool shape(const NodePtr &n, int depth, qint64 ox, qint64 oy, Placed *p)
    {
        if (n && depth == 0 && n->name == QLatin1String("draw:control")) return false;   // (a form control: placed with its description, odsforms.h)
        if (!n || m_full || !take()) return false;
        bool ok = false;
        const QString &name = n->name;
        if (name == QLatin1String("draw:frame")) {
            if (const NodePtr formula = childOf(n, "draw:object"); formula && equation(n, formula, ox, oy, p)) ok = true;
            else if (const NodePtr image = childOf(n, "draw:image")) {
                ok = picture(n, image, ox, oy, p);
                if (ok) keepObject(n, p);
            }
            else if (const NodePtr box = childOf(n, "draw:text-box")) ok = textBox(n, box, ox, oy, p);
            else if (const NodePtr object = childOf(n, "draw:object")) ok = chart(n, object, ox, oy, p);
            else if (childOf(n, "draw:object-ole")) return false;   // (an object of another program: said by the reader of the document)
            else m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "frames of a kind this program does not read"));
        } else if (name == QLatin1String("draw:custom-shape")) {
            ok = customShape(n, ox, oy, p);
        } else if (name == QLatin1String("draw:rect")) {
            ok = simpleShape(n, QStringLiteral("rect"), ox, oy, p);
        } else if (name == QLatin1String("draw:ellipse") || name == QLatin1String("draw:circle")) {
            ok = simpleShape(n, QStringLiteral("ellipse"), ox, oy, p);
        } else if (name == QLatin1String("draw:line") || name == QLatin1String("draw:connector")) {
            ok = line(n, ox, oy, p);
        } else if (name == QLatin1String("draw:g")) {
            ok = group(n, depth, ox, oy, p);
        } else if (name == QLatin1String("draw:polygon") || name == QLatin1String("draw:polyline") || name == QLatin1String("draw:path") || name == QLatin1String("draw:caption")
                   || name == QLatin1String("draw:measure") || name == QLatin1String("draw:regular-polygon")) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "freehand shapes and callouts"));
        } else if (name == QLatin1String("draw:control")) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "form controls inside groups of shapes"));
        } else if (name.startsWith(QLatin1String("draw:"))) {
            m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects of a kind this program does not read"));
        }
        if (!ok) return false;
        if (depth == 0) {
            bool z = false;
            const int index = n->attrs.value(QStringLiteral("draw:z-index")).toInt(&z);
            p->hasZ = z;
            p->z = index;
            // where it is anchored: the end cell it names, or the cell it is in
            const QString end = n->attrs.value(QStringLiteral("table:end-cell-address"));
            if (!end.isEmpty()) {
                QString cell = end.mid(end.lastIndexOf(QLatin1Char('.')) + 1);
                cell.remove(QLatin1Char('$'));
                quint32 col = 0, row = 0;
                if (parseCell(cell, &col, &row)) {
                    p->hasEnd = true;
                    p->endCol = col;
                    p->endRow = row;
                    lengthEmu(n->attrs.value(QStringLiteral("table:end-x")), &p->endX);
                    lengthEmu(n->attrs.value(QStringLiteral("table:end-y")), &p->endY);
                }
            }
            p->cellAnchored = n->attrs.value(QStringLiteral("draw:anchor-type")) == QLatin1String("cell");
            p->unlocked = style(QStringLiteral("graphic"), n->attrs.value(QStringLiteral("draw:style-name"))).value(QStringLiteral("graphic:style:protect")).trimmed() == QLatin1String("none");
        }
        return true;
    }

    static bool parseCell(const QString &text, quint32 *col, quint32 *row)
    {
        int i = 0;
        quint64 c = 0;
        while (i < text.size() && text[i].isLetter() && text[i].unicode() < 128) {
            c = c * 26 + quint64(text[i].toUpper().unicode() - 'A' + 1);
            if (c > 100000) return false;
            ++i;
        }
        bool ok = false;
        const qint64 r = text.mid(i).toLongLong(&ok);
        if (i == 0 || !ok || c < 1 || r < 1) return false;
        *col = quint32(std::min<quint64>(c - 1, kMaxColumns - 1));
        *row = quint32(std::min<qint64>(r - 1, qint64(kMaxRows) - 1));
        return true;
    }

    // ---- the drawing

    DrawingAnchor anchorOf(const Placed &p) const
    {
        DrawingAnchor a;
        quint32 col = 0, row = 0;
        qint64 dx = 0, dy = 0;
        m_grid.columnAt(p.x, &col, &dx);
        m_grid.rowAt(p.y, &row, &dy);
        a.from = {col, row, dx, dy};
        a.cx = p.cx;
        a.cy = p.cy;
        a.x = p.x;
        a.y = p.y;
        if (p.hasEnd) {
            a.kind = AnchorKind::TwoCell;
            a.to = {p.endCol, p.endRow, std::max<qint64>(0, p.endX), std::max<qint64>(0, p.endY)};
            // (an end before the start is the start)
            if (a.to.col < a.from.col || (a.to.col == a.from.col && a.to.colOff < a.from.colOff)) {
                a.to.col = a.from.col;
                a.to.colOff = a.from.colOff;
            }
            if (a.to.row < a.from.row || (a.to.row == a.from.row && a.to.rowOff < a.from.rowOff)) {
                a.to.row = a.from.row;
                a.to.rowOff = a.from.rowOff;
            }
        } else if (p.inCell || p.cellAnchored) {
            a.kind = AnchorKind::OneCell;
        } else {
            a.kind = AnchorKind::Absolute;
        }
        a.editAs = a.kind == AnchorKind::Absolute ? AnchorKind::Absolute : a.kind == AnchorKind::OneCell ? AnchorKind::OneCell : AnchorKind::TwoCell;
        return a;
    }

    static QByteArray pointXml(const char *tag, const AnchorPoint &p)
    {
        return QByteArray("<xdr:") + tag + "><xdr:col>" + QByteArray::number(p.col) + "</xdr:col><xdr:colOff>" + QByteArray::number(p.colOff) + "</xdr:colOff><xdr:row>" + QByteArray::number(p.row)
               + "</xdr:row><xdr:rowOff>" + QByteArray::number(p.rowOff) + "</xdr:rowOff></xdr:" + tag + ">";
    }

    static QByteArray anchorXml(const DrawingAnchor &a, const QByteArray &element, bool unlocked = false)
    {
        const QByteArray client = unlocked ? "<xdr:clientData fLocksWithSheet=\"0\"/>" : "<xdr:clientData/>";
        const QByteArray spaces = " xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                                  "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        if (a.kind == AnchorKind::TwoCell) return "<xdr:twoCellAnchor" + spaces + ">" + pointXml("from", a.from) + pointXml("to", a.to) + element + client + "</xdr:twoCellAnchor>";
        const QByteArray ext = "<xdr:ext cx=\"" + QByteArray::number(a.cx) + "\" cy=\"" + QByteArray::number(a.cy) + "\"/>";
        if (a.kind == AnchorKind::OneCell) return "<xdr:oneCellAnchor" + spaces + ">" + pointXml("from", a.from) + ext + element + client + "</xdr:oneCellAnchor>";
        return "<xdr:absoluteAnchor" + spaces + "><xdr:pos x=\"" + QByteArray::number(a.x) + "\" y=\"" + QByteArray::number(a.y) + "\"/>" + ext + element + client + "</xdr:absoluteAnchor>";
    }

    void write(const std::vector<Placed> &placed)
    {
        if (placed.empty()) return;
        PackageWriter writer;
        const QString part = QStringLiteral("/xl/drawings/drawing1.xml");
        QHash<QString, QString> mediaParts;
        DrawingWriteContext ctx;
        ctx.package = &writer;
        ctx.part = part;
        ctx.colors = m_scheme;
        ctx.mediaParts = &mediaParts;
        ctx.imageBytes = [this](const QString &id, QString *format) {
            if (format) *format = m_imageFormats.value(id);
            return m_images.value(id);
        };
        ctx.storyDoc = [this](const QString &id) -> const QTextDocument * {
            const auto it = m_stories.find(id);
            return it == m_stories.end() ? nullptr : it->second.get();
        };
        ctx.nextShapeId = 2;
        // An equation is a shape whose text is the math (a14:m), as the spreadsheet's own form keeps one.
        ctx.rawFrame = [&ctx](const Item &item) {
            if (item.type() != ItemType::Equation) return QString();
            const auto &eq = static_cast<const EquationItem &>(item);
            const QString markup = QString::fromUtf8(eq.markup);
            const bool para = markup.trimmed().startsWith(QLatin1String("<m:oMathPara"));
            const QString math = para ? markup : QStringLiteral("<m:oMathPara xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:oMathParaPr><m:jc m:val=\"centerGroup\"/></m:oMathParaPr>") + markup + QStringLiteral("</m:oMathPara>");
            const qint64 cx = std::llround(std::max(1.0, eq.rect.width()) * kEmuPerPoint), cy = std::llround(std::max(1.0, eq.rect.height()) * kEmuPerPoint);
            return QStringLiteral("<p:sp xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><p:nvSpPr><p:cNvPr id=\"%1\" name=\"%2\" descr=\"%3\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"%4\" cy=\"%5\"/></a:xfrm>"
                                  "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/></p:spPr><p:txBody><a:bodyPr wrap=\"none\" rtlCol=\"0\" anchor=\"ctr\"/><a:lstStyle/><a:p>"
                                  "<a14:m xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\">%6</a14:m><a:endParaRPr lang=\"en-US\"/></a:p></p:txBody></p:sp>")
                .arg(ctx.nextShapeId++).arg(xmlText(eq.name), xmlText(eq.altText)).arg(cx).arg(cy).arg(math);
        };
        int chartNumber = 0;
        QVector<QString> frameEmbeds;   // the id of each frame's picture (by the place of the frame in `frames`)
        for (const Placed &p : placed) {
            if (p.chart >= 0) {
                const QString id = QStringLiteral("rIdC%1").arg(chartNumber + 1);
                const QByteArray frame = QByteArray("<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr><xdr:cNvPr id=\"") + QByteArray::number(100000 + chartNumber) + "\" name=\"" + xmlText(p.name).toUtf8()
                                         + "\" descr=\"" + xmlText(p.description).toUtf8() + "\" title=\"" + xmlText(p.title).toUtf8()
                                         + "\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
                                           "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + id.toUtf8() + "\"/></a:graphicData></a:graphic></xdr:graphicFrame>";
                m_out->anchors.push_back(anchorXml(anchorOf(p), frame, p.unlocked));
                m_out->rels.push_back({id, -1, p.chart});
                ++chartNumber;
                continue;
            }
            QByteArray element;
            QBuffer buffer(&element);
            buffer.open(QIODevice::WriteOnly);
            QXmlStreamWriter w(&buffer);
            QStringList skipped;
            jp::office::writeShape(w, *p.item, ctx, &skipped);
            buffer.close();
            if (element.isEmpty()) {
                m_notRead.insert(QCoreApplication::translate("jp::office::sheet::Ods", "drawing objects the drawing code can't write"));
                continue;
            }
            element.replace("<p:", "<xdr:").replace("</p:", "</xdr:");
            element.replace("<xdr:nvPr/>", "");
            QByteArray anchor = anchorXml(anchorOf(p), element, p.unlocked);
            if (p.object >= 0) {
                // (the object this picture stands for: named in the picture's extension list, through a relationship of the drawing)
                const QByteArray id = "rIdO" + QByteArray::number(p.object + 1);
                QByteArray mark = "<a:extLst><a:ext uri=\"" + QByteArray(kObjectUri) + "\"><jo:object xmlns:jo=\"" + QByteArray(kObjectNs) + "\" r:id=\"" + id + "\"";
                const ImportedObject &made = m_out->objects[p.object];
                if (!made.progId.isEmpty()) mark += " progId=\"" + xmlText(made.progId).toUtf8() + "\"";
                if (!made.odf.isEmpty()) mark += " odf=\"" + xmlText(made.odf).toUtf8() + "\" mediaType=\"" + xmlText(made.mediaType).toUtf8() + "\"";
                mark += "/></a:ext></a:extLst>";
                const qsizetype at = anchor.indexOf("<xdr:cNvPr");
                const qsizetype end = at < 0 ? -1 : anchor.indexOf('>', at);
                if (end > 0 && anchor[end - 1] == '/') anchor.replace(end - 1, 2, ">" + mark + "</xdr:cNvPr>");
                else if (end > 0) {
                    const qsizetype close = anchor.indexOf("</xdr:cNvPr>", end);
                    if (close > 0) anchor.insert(close, mark);
                }
                if (anchor.contains(kObjectUri)) {
                    m_out->rels.push_back({QString::fromLatin1(id), -1, -1, p.object});
                    // (and where the frame is, in cells, and the id its picture has: the object is put in a window as an object, from this)
                    const DrawingAnchor a = anchorOf(p);
                    ImportedFrame f;
                    f.object = p.object;
                    f.fromCol = a.from.col;
                    f.fromRow = a.from.row;
                    f.fromColOff = a.from.colOff;
                    f.fromRowOff = a.from.rowOff;
                    if (a.kind == AnchorKind::TwoCell) {
                        f.toCol = a.to.col;
                        f.toRow = a.to.row;
                        f.toColOff = a.to.colOff;
                        f.toRowOff = a.to.rowOff;
                    } else {
                        quint32 col = 0, row = 0;
                        qint64 dx = 0, dy = 0;
                        m_grid.columnAt(p.x + p.cx, &col, &dx);
                        m_grid.rowAt(p.y + p.cy, &row, &dy);
                        f.toCol = col;
                        f.toRow = row;
                        f.toColOff = dx;
                        f.toRowOff = dy;
                    }
                    static const QRegularExpression embed(QStringLiteral("r:embed=\"([^\"]+)\""));
                    const QRegularExpressionMatch m = embed.match(QString::fromUtf8(element));
                    frameEmbeds.push_back(m.hasMatch() ? m.captured(1) : QString());
                    m_out->frames.push_back(f);
                }
            }
            // (a shape of math is the choice of the programs that read it)
            if (p.item->type() == ItemType::Equation)
                anchor = "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\" Requires=\"a14\">" + anchor +
                         "</mc:Choice></mc:AlternateContent>";
            m_out->anchors.push_back(anchor);
        }
        if (m_out->anchors.isEmpty()) return;
        // the pictures the elements name: the writer made the relationships and parts, and they are taken from it as they are (no package is made of them and read again)
        QHash<QString, int> mediaOf;
        for (const Relationship &rel : writer.relationshipsFrom(part)) {
            if (rel.external) continue;
            const QByteArray bytes = writer.partData(rel.target);
            if (bytes.isEmpty()) continue;
            int index = mediaOf.value(rel.target, -1);
            if (index < 0) {
                index = int(m_out->media.size());
                ImportedMedia m;
                m.name = rel.target.mid(rel.target.lastIndexOf(QLatin1Char('/')) + 1);
                m.bytes = bytes;
                m_out->media.push_back(m);
                mediaOf.insert(rel.target, index);
            }
            m_out->rels.push_back({rel.id, index});
        }
        for (int i = 0; i < m_out->frames.size() && i < frameEmbeds.size(); ++i)
            for (const ImportedRel &r : std::as_const(m_out->rels))
                if (r.object < 0 && r.chart < 0 && r.media >= 0 && r.id == frameEmbeds[i]) {
                    m_out->frames[i].media = r.media;
                    break;
                }
    }
};

} // namespace

void shapesToDrawing(const QVector<SheetShape> &shapes, const Counters &counters, const Grid &grid, const StyleLookup &styles, const std::function<QByteArray(const QString &)> &parts,
                     const ChartMaker &charts, Budget *budget, ImportedDrawing *out, const PartPeek &peek, ole::OdfObjectReader *objects)
{
    *out = ImportedDrawing();
    Converter c(grid, styles, parts, charts, budget, out, peek, objects);
    c.run(shapes, counters);
}

} // namespace jp::office::sheet::odsdraw
