#include "io/pptxexport.h"
#include "io/pptximport.h"
#include "io/heldsave.h"
#include "core/items.h"
#include "core/notesmaster.h"
#include "core/printheaderfooter.h"

#include "core/animation.h"
#include "core/comments.h"
#include "core/deck.h"
#include "core/masteredit.h"
#include "core/embeddedfonts.h"
#include "core/fonts.h"
#include "core/media.h"
#include "core/sections.h"
#include "core/showsettings.h"
#include "core/themes.h"
#include "office/diagram.h"
#include "office/officecrypt.h"
#include "office/privacy.h"
#include "office/packageprops.h"
#include "render/diagramdrawing.h"
#include "io/presentationfile.h"
#include "io/pptxfonts.h"
#include "io/pptxshow.h"
#include "io/pptxview.h"
#include "io/pptxreview.h"
#include "io/pptxtablestyles.h"
#include "io/pptxtransition.h"
#include "office/chart.h"
#include "office/drawingml_table.h"
#include "office/drawingml_write.h"
#include "office/drawingml_write_util.h"
#include "office/package.h"
#include "ole/embedobj.h"
#include "office/theme.h"
#include "core/fonts.h"
#include "office/xml.h"
#include "app/equationedit.h"
#include "render/renderer.h"
#include "wml/wmlmathpath.h"
#include "text/textprops.h"
#include "core/syslocale.h"
#include "text/textengine.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDomDocument>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <limits>
#include <QSaveFile>
#include <QSet>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>
#include <QXmlStreamWriter>
#include <climits>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <tuple>

namespace jp::deck {

using office::DiagramLinks;
using office::diagramDrawingLinkId;
using office::diagramFrameLinks;
using office::isDiagramFrame;
using office::kDiagramDrawingNs;
using office::withDiagramDrawingLinkId;

namespace {

const QString kDeclaration = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
const QString kNamespaces = QStringLiteral(
    " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
    " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
    " xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"");
const QString kRelBase = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
const QString kPackageRelBase = QStringLiteral("http://schemas.openxmlformats.org/package/2006/relationships/");
const QString kTypeBase = QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.");
const QString kPresentationPart = QStringLiteral("/ppt/presentation.xml");
const QString kNotesMasterPart = QStringLiteral("/ppt/notesMasters/notesMaster1.xml");
// (for writeKeptParts: every part is written as it was read)
const QString kAllAsRead = QStringLiteral("*");
const QString kHandoutMasterPart = QStringLiteral("/ppt/handoutMasters/handoutMaster1.xml");

// The pixels of all the pictures an equation is written with, in one file (past it each is drawn smaller).
constexpr qint64 kMostEquationPixels = qint64(64) << 20;
// The ids of slide masters and layouts count up from here, in one range.
constexpr qint64 kFirstMasterId = 2147483648LL, kLastMasterId = 4294967295LL;
// A slide is numbered from here; the standard keeps these below the masters'.
constexpr qint64 kFirstSlideId = 256;
// The page notes are drawn on, and the notes master's places on it (EMU).
constexpr qint64 kNotesWidth = 6858000, kNotesHeight = 9144000;

// Text for an element or an attribute: markup escaped, and what XML 1.0
// can't hold (control characters, lone surrogates) left out.
QString esc(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        const ushort u = c.unicode();
        if (c.isHighSurrogate() && i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
            out += c;
            out += text[++i];
        } else if (u == '&') {
            out += QLatin1String("&amp;");
        } else if (u == '<') {
            out += QLatin1String("&lt;");
        } else if (u == '>') {
            out += QLatin1String("&gt;");
        } else if (u == '"') {
            out += QLatin1String("&quot;");
        } else if (u == '\t' || u == '\n' || u == '\r') {
            out += QStringLiteral("&#%1;").arg(u);
        } else if (u < 0x20 || (u >= 0xD800 && u <= 0xDFFF) || u == 0xFFFE || u == 0xFFFF) {
            continue;
        } else {
            out += c;
        }
    }
    return out;
}

// The line round the slide's picture on a notes master: the standard's black one, or none.
QString slideLineXml(bool on)
{
    return on ? QStringLiteral("<a:ln w=\"12700\"><a:solidFill><a:prstClr val=\"black\"/></a:solidFill></a:ln>") : QStringLiteral("<a:ln><a:noFill/></a:ln>");
}


QString emu(double points) { return QString::number(office::pointsToEmu(points)); }

QString hex(const QColor &c) { return c.name(QColor::HexRgb).mid(1).toUpper(); }

// What a drawing writer writes, as XML text to place in a part. The writer
// closes an empty element only when something follows it, so the last one is
// ended here.
QByteArray fragment(const std::function<void(QXmlStreamWriter &)> &write)
{
    QByteArray bytes;
    QXmlStreamWriter w(&bytes);
    write(w);
    w.writeCharacters(QString());
    return bytes;
}

// The sizes the presentation program names, by the name a slide size goes by
// here (setup.sizeName).
struct NamedSize {
    const char *name, *type;
};
const NamedSize kSizes[] = {
    {"Standard", "screen4x3"}, {"On-screen Show (4:3)", "screen4x3"}, {"On-screen Show (16:9)", "screen16x9"}, {"On-screen Show (16:10)", "screen16x10"},
    {"Letter Paper", "letter"}, {"A4 Paper", "A4"}, {"35mm Slides", "35mm"}, {"Overhead", "overhead"}, {"Banner", "banner"}, {"Ledger Paper", "ledger"},
    {"A3 Paper", "A3"}, {"B4 (ISO) Paper", "B4ISO"}, {"B5 (ISO) Paper", "B5ISO"}, {"B4 (JIS) Paper", "B4JIS"}, {"B5 (JIS) Paper", "B5JIS"}, {"Hagaki Card", "hagakiCard"}};

QString sizeType(const QString &name)
{
    for (const NamedSize &s : kSizes)
        if (name == QLatin1String(s.name)) return QString::fromLatin1(s.type);
    return QString();
}

// What a layout's "type" may say (the standard's list); another word is a custom layout.
bool isLayoutType(const QString &type)
{
    static const QSet<QString> types = {
        "title", "tx", "twoColTx", "tbl", "txAndChart", "chartAndTx", "dgm", "chart", "txAndClipArt", "clipArtAndTx", "titleOnly", "blank", "txAndObj", "objAndTx",
        "objOnly", "obj", "txAndMedia", "mediaAndTx", "objOverTx", "txOverObj", "txAndTwoObj", "twoObjAndTx", "twoObjOverTx", "fourObj", "vertTx", "clipArtAndVertTx",
        "vertTitleAndTx", "vertTitleAndTxOverChart", "twoObj", "objAndTwoObj", "twoObjAndObj", "secHead", "twoTxTwoObj", "objTx", "picTx"};
    return types.contains(type);
}

// The color map of a slide master: the usual one (the background is light 1, the text dark 1), or, for a master with a dark background, the
// one the presentation program's own dark themes have (the background is dark 1, the text light 1, and likewise for the second pair).
QString colorMapXml(bool dark)
{
    return QStringLiteral("<p:clrMap bg1=\"%1\" tx1=\"%2\" bg2=\"%3\" tx2=\"%4\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" "
                          "accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/>")
        .arg(dark ? "dk1" : "lt1", dark ? "lt1" : "dk1", dark ? "dk2" : "lt2", dark ? "lt2" : "dk2");
}

// The theme color a color is, when it is one of the theme's, named as the master's color map reads it: on a dark master the text colors
// (dark 1 and 2 are its backgrounds, light 1 and 2 its text) change places.
QString schemeName(const QColor &c, const office::Theme &theme, bool dark)
{
    static const char *const names[office::Theme::ColorCount] = {"tx1", "bg1", "tx2", "bg2", "accent1", "accent2", "accent3", "accent4", "accent5", "accent6", "hlink", "folHlink"};
    static const char *const darkNames[4] = {"bg1", "tx1", "bg2", "tx2"};
    for (int i = 0; i < office::Theme::ColorCount; ++i)
        if (theme.colors[i].isValid() && theme.colors[i].rgb() == c.rgb()) return QString::fromLatin1(dark && i < 4 ? darkNames[i] : names[i]);
    return QString();
}

QString solidFill(const QColor &c, const office::Theme &theme, bool dark)
{
    const QString scheme = schemeName(c, theme, dark);
    return scheme.isEmpty() ? QStringLiteral("<a:solidFill><a:srgbClr val=\"%1\"/></a:solidFill>").arg(hex(c))
                            : QStringLiteral("<a:solidFill><a:schemeClr val=\"%1\"/></a:solidFill>").arg(scheme);
}

// What the text of a level looks like in a master's text style.
struct Level {
    double size = 0;               // points; 0 for none said
    QString font;                  // a typeface, or "+mj-lt" or "+mn-lt" for the theme's
    bool bold = false, italic = false;
    QColor color;
    QString fx;                    // the effects of its letters (tp::TextFx), a shadow or a glow; empty for none
    QString align = QStringLiteral("l");
    double marL = -1, indent = 0;  // points; marL < 0 for none said
    double before = 0, after = 0;  // space above and below, points
    double lineHeight = 0;         // percent of a line (proportional), or points when `fixedHeight`; 0 for none said
    bool fixedHeight = false;
    bool bullet = false;
    QString bulletChar = QStringLiteral("\u2022");
    QString bulletFont;            // a typeface of its own; empty for the text's
    QColor bulletColor;            // a color of its own; invalid for the text's
    double bulletSize = 0;         // points; 0 for the text's
    QByteArray bulletPicture;      // a picture that is the bullet (PNG or JPEG); empty for a character
};

QString alignName(Qt::Alignment a)
{
    const Qt::Alignment h = a & Qt::AlignHorizontal_Mask;
    if (h.testFlag(Qt::AlignHCenter)) return QStringLiteral("ctr");
    if (h.testFlag(Qt::AlignRight)) return QStringLiteral("r");
    if (h.testFlag(Qt::AlignJustify)) return QStringLiteral("just");
    return QStringLiteral("l");
}

// The first paragraph at each level of a text, as the master's placeholder
// holds them; levels it has none for are left unset.
QVector<Level> levelsOf(const QTextDocument *doc, bool heading, const office::Theme &theme, QVector<bool> *said = nullptr)
{
    QVector<Level> levels(9);
    QVector<bool> found(9, false);
    if (said) *said = found;
    if (!doc) return levels;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const int at = std::clamp(b.blockFormat().property(tp::ListLevel).toInt(), 0, 8);
        if (found[at]) continue;
        found[at] = true;
        QTextCharFormat cf = b.charFormat();
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            cf = it.fragment().charFormat();
            break;
        }
        Level &l = levels[at];
        if (cf.hasProperty(QTextFormat::FontPointSize)) l.size = cf.fontPointSize();
        // A family the text names wins over the font scheme's (as in the window).
        QString family = cf.hasProperty(QTextFormat::FontFamilies) ? cf.fontFamilies().toStringList().value(0) : QString();
        if (family.isEmpty() && cf.hasProperty(tp::ThemeFont)) {
            l.font = cf.stringProperty(tp::ThemeFont) == QLatin1String("major") ? QStringLiteral("+mj-lt") : QStringLiteral("+mn-lt");
        } else if (family.isEmpty()) {
            l.font = QString();
        } else if (heading && family == theme.majorLatin) {
            l.font = QStringLiteral("+mj-lt");
        } else if (family == theme.minorLatin) {
            l.font = QStringLiteral("+mn-lt");
        } else if (family == theme.majorLatin) {
            l.font = QStringLiteral("+mj-lt");
        } else {
            l.font = family;
        }
        l.bold = cf.fontWeight() >= QFont::DemiBold;
        l.italic = cf.fontItalic();
        const QBrush brush = cf.foreground();
        if (brush.style() != Qt::NoBrush && brush.color().isValid()) l.color = brush.color();
        l.fx = cf.stringProperty(tp::TextFx);
        const QTextBlockFormat bf = b.blockFormat();
        l.align = alignName(bf.alignment());
        if (bf.leftMargin() > 0) l.marL = bf.leftMargin();
        l.indent = bf.textIndent();
        l.before = std::max(0.0, bf.topMargin());
        l.after = std::max(0.0, bf.bottomMargin());
        if (bf.lineHeight() > 0 && bf.lineHeightType() == QTextBlockFormat::ProportionalHeight) l.lineHeight = bf.lineHeight();
        else if (bf.lineHeight() > 0 && bf.lineHeightType() == QTextBlockFormat::FixedHeight) l.lineHeight = bf.lineHeight(), l.fixedHeight = true;
        if (const QTextList *list = b.textList()) {
            l.bullet = true;
            const QTextListFormat lf = list->format();
            const QString c = bf.stringProperty(tp::BulletChar).isEmpty() ? lf.stringProperty(tp::BulletChar) : bf.stringProperty(tp::BulletChar);
            if (!c.isEmpty()) l.bulletChar = c;
            l.bulletFont = lf.stringProperty(tp::BulletFont);
            if (const ColorRef color = ColorRef::fromString(lf.stringProperty(tp::BulletColor)); color.kind() == ColorRef::Rgb) l.bulletColor = color.rgbValue();
            l.bulletSize = lf.property(tp::BulletSize).toDouble();
            l.bulletPicture = lf.property(tp::BulletPicture).toByteArray();
        }
    }
    if (said) *said = found;
    // A level the placeholder has none of looks like the first, smaller the deeper it goes.
    static const double standard[9] = {28, 24, 20, 18, 18, 18, 18, 18, 18};
    for (int i = 1; i < 9; ++i) {
        if (found[i]) continue;
        levels[i] = levels[0];
        if (!heading && levels[0].size > 0) {
            levels[i].size = levels[0].size * standard[i] / standard[0];
            levels[i].bulletSize = levels[0].bulletSize * standard[i] / standard[0];
        }
        levels[i].marL = -1;
        // Past the fifth level of a list that ends on the usual » the marks go on as they do in a new presentation: – • – »
        static const QChar more[4] = {QChar(0x2013), QChar(0x2022), QChar(0x2013), QChar(0x00BB)};
        if (!heading && i >= 5 && found[4] && levels[4].bullet && levels[4].bulletChar == QString(QChar(0x00BB))) levels[i].bulletChar = QString(more[i - 5]);
    }
    return levels;
}

// `inList`: the level of a shape's list style, which says nothing where the paragraph had none (no margin: none, and no hanging indent).
QString levelXml(int level, const Level &l, const office::Theme &theme, bool dark, bool heading, bool body, double defaultSize, bool inList = false, bool *labelClamped = nullptr, office::DrawingWriteContext *ctx = nullptr)
{
    const double marL = l.marL >= 0 ? l.marL : inList ? 0 : body ? 18 + 36 * level : (heading ? 0 : 36 * level);
    const double indent = l.marL >= 0 || !body ? l.indent : inList ? 0 : -18;
    QString out = QStringLiteral("<a:lvl%1pPr marL=\"%2\" indent=\"%3\" algn=\"%4\" defTabSz=\"914400\" rtl=\"0\" eaLnBrk=\"1\" latinLnBrk=\"0\" hangingPunct=\"1\">")
                      .arg(level + 1).arg(emu(std::clamp(marL, 0.0, 4000.0))).arg(emu(std::clamp(indent, -4000.0, 4000.0)), l.align);
    // (a level that said none is written as 100%, which is what it means and what the placeholders' own paragraphs say: read again it is the same, so a second save is the same bytes)
    if (l.lineHeight <= 0) out += QStringLiteral("<a:lnSpc><a:spcPct val=\"100000\"/></a:lnSpc>");
    if (l.lineHeight > 0)
        out += l.fixedHeight ? QStringLiteral("<a:lnSpc><a:spcPts val=\"%1\"/></a:lnSpc>").arg(std::clamp(int(std::lround(l.lineHeight * 100)), 0, 158400))
                             : QStringLiteral("<a:lnSpc><a:spcPct val=\"%1\"/></a:lnSpc>").arg(std::clamp(int(std::lround(l.lineHeight * 1000)), 0, 13200000));
    out += QStringLiteral("<a:spcBef><a:spcPts val=\"%1\"/></a:spcBef>").arg(std::clamp(int(std::lround(l.before * 100)), 0, 158400));
    if (l.after > 0) out += QStringLiteral("<a:spcAft><a:spcPts val=\"%1\"/></a:spcAft>").arg(std::clamp(int(std::lround(l.after * 100)), 0, 158400));
    const double size = l.size > 0 ? l.size : defaultSize;
    if (body && l.bullet) {
        // The marker's own color, size (a share of the text's), and typeface, where the list has them: what a paragraph with no bullet of its own takes.
        if (l.bulletColor.isValid()) {
            const QString scheme = schemeName(l.bulletColor, theme, dark);
            out += QStringLiteral("<a:buClr>%1</a:buClr>")
                       .arg(scheme.isEmpty() ? QStringLiteral("<a:srgbClr val=\"%1\"/>").arg(hex(l.bulletColor)) : QStringLiteral("<a:schemeClr val=\"%1\"/>").arg(scheme));
        }
        if (l.bulletSize > 0) {
            const int share = int(std::lround(l.bulletSize / size * 100000));
            if (labelClamped && (share < 25000 || share > 400000)) *labelClamped = true;
            out += QStringLiteral("<a:buSzPct val=\"%1\"/>").arg(std::clamp(share, 25000, 400000));
        }
        if (l.bulletFont.isEmpty())
            out += QStringLiteral("<a:buFont typeface=\"Arial\" panose=\"020B0604020202020204\" pitchFamily=\"34\" charset=\"0\"/>");
        else if (isSymbolFont(l.bulletFont))
            out += QStringLiteral("<a:buFont typeface=\"%1\" pitchFamily=\"2\" charset=\"2\"/>").arg(esc(l.bulletFont));
        else
            out += QStringLiteral("<a:buFont typeface=\"%1\"/>").arg(esc(l.bulletFont));
        // (a picture is the bullet where it can be stored: the paragraphs' own code writes it)
        QByteArray picture;
        if (ctx && !l.bulletPicture.isEmpty()) picture = fragment([&](QXmlStreamWriter &w) { office::dmlwrite::writePictureBullet(w, *ctx, l.bulletPicture); });
        if (!picture.isEmpty()) out += QString::fromUtf8(picture);
        else out += QStringLiteral("<a:buChar char=\"%1\"/>").arg(esc(l.bulletChar));
    } else {
        out += QStringLiteral("<a:buNone/>");
    }
    out += QStringLiteral("<a:defRPr sz=\"%1\"%2%3 kern=\"1200\">").arg(std::clamp(int(std::lround(size * 100)), 100, 400000)).arg(l.bold ? QStringLiteral(" b=\"1\"") : QString(),
                                                                                                                           l.italic ? QStringLiteral(" i=\"1\"") : QString());
    out += l.color.isValid() ? solidFill(l.color, theme, dark) : QStringLiteral("<a:solidFill><a:schemeClr val=\"tx1\"/></a:solidFill>");
    if (!l.fx.isEmpty()) out += QString::fromUtf8(fragment([&](QXmlStreamWriter &w) { office::dmlwrite::writeTextEffects(w, TextEffects::fromJson(l.fx)); }));
    const QString face = l.font.isEmpty() ? (heading ? QStringLiteral("+mj-lt") : QStringLiteral("+mn-lt")) : l.font;
    if (face.startsWith(QLatin1Char('+'))) {
        const QString kind = face.mid(1, 2);
        out += QStringLiteral("<a:latin typeface=\"+%1-lt\"/><a:ea typeface=\"+%1-ea\"/><a:cs typeface=\"+%1-cs\"/>").arg(kind);
    } else {
        out += QStringLiteral("<a:latin typeface=\"%1\"/><a:ea typeface=\"+%2-ea\"/><a:cs typeface=\"+%2-cs\"/>").arg(esc(face), heading ? QStringLiteral("mj") : QStringLiteral("mn"));
    }
    out += QStringLiteral("</a:defRPr></a:lvl%1pPr>").arg(level + 1);
    return out;
}

// The levels' default look, for text no master placeholder describes.
QString plainLevels(const char *tag, double size)
{
    QString out;
    for (int i = 0; i < 9; ++i)
        out += QStringLiteral("<a:lvl%1pPr marL=\"%2\" algn=\"l\" defTabSz=\"914400\" rtl=\"0\" eaLnBrk=\"1\" latinLnBrk=\"0\" hangingPunct=\"1\"><a:defRPr sz=\"%3\" kern=\"1200\">"
                              "<a:solidFill><a:schemeClr val=\"tx1\"/></a:solidFill><a:latin typeface=\"+mn-lt\"/><a:ea typeface=\"+mn-ea\"/><a:cs typeface=\"+mn-cs\"/></a:defRPr></a:lvl%1pPr>")
                   .arg(i + 1).arg(457200 * i).arg(int(size * 100));
    return QStringLiteral("<%1>%2</%1>").arg(QLatin1String(tag), out);
}

// Whether an element, or anything in it, has an attribute of the relationships' namespace (r:id, r:embed...): a reference to another part of the file.
// `sounds`: the sounds of effects, which the reader keeps among the media as "media:<id>", are no reference to a part left behind.
bool refersToParts(const QDomElement &e, const Document *sounds = nullptr)
{
    const QDomNamedNodeMap attrs = e.attributes();
    for (int i = 0; i < attrs.length(); ++i) {
        const QDomAttr a = attrs.item(i).toAttr();
        if (!office::sameNamespace(a.namespaceURI(), office::ns::R)) continue;
        if (sounds && e.localName() == QLatin1String("sndTgt") && a.localName() == QLatin1String("embed") && a.value().startsWith(QLatin1String("media:")) && sounds->media.contains(a.value().mid(6))) continue;
        return true;
    }
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (refersToParts(c, sounds)) return true;
    return false;
}

// The XML kept from a file, as a whole element that reads by itself. Empty if it does not.
bool parsesAlone(const QString &xml, QDomDocument *dom)
{
    return !xml.isEmpty() && office::parseXml(xml.toUtf8(), dom);
}

// The hyperlinks a frame holds point at parts that are not kept; they go, and what they were on stays.
QString withoutLinks(const QString &xml)
{
    static const QRegularExpression links(QStringLiteral("<(\\w+):hlink(?:Click|Hover|MouseOver)\\b[^>]*?\\b\\w+:id=\"[^\"]*\"[^>]*?(?:/>|>.*?</\\1:hlink(?:Click|Hover|MouseOver)>)"),
                                          QRegularExpression::DotMatchesEverythingOption);
    QString out = xml;
    out.remove(links);
    return out;
}

// A theme part as it can be written here. A theme's picture fills (its
// textures) point at pictures kept beside it in the file, which are not kept,
// so each becomes a plain fill in the color the style is used with. Empty if
// the part still refers to anything else after that.
QByteArray withoutThemePictures(const QByteArray &xml)
{
    QDomDocument dom;
    if (!office::parseXml(xml, &dom)) return QByteArray();
    if (!refersToParts(dom.documentElement())) return xml;
    static const QRegularExpression pictures(QStringLiteral("<a:blipFill\\b[^>]*>.*?</a:blipFill>"), QRegularExpression::DotMatchesEverythingOption);
    QString text = QString::fromUtf8(xml);
    QString out;
    qsizetype from = 0;
    for (auto it = pictures.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += text.mid(from, m.capturedStart() - from);
        out += QStringLiteral("<a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill>");
        from = m.capturedEnd();
    }
    out += text.mid(from);
    const QByteArray fixed = out.toUtf8();
    if (!office::parseXml(fixed, &dom) || refersToParts(dom.documentElement())) return QByteArray();
    return fixed;
}

// A theme part kept from a file, as written: with its pictures taken out, or,
// when that isn't enough, made from the colors and fonts it holds.
QByteArray keptThemePart(const QByteArray &kept, office::Theme *theme)
{
    const QByteArray fixed = withoutThemePictures(kept);
    theme->xml = fixed;
    return fixed.isEmpty() ? office::writeTheme(*theme) : fixed;
}

// The presentation's theme part: the one kept from the file, while the
// presentation's colors and fonts still say what it does, else one made from them.
QByteArray presentationTheme(const Document &doc, office::Theme *out)
{
    const DeckTheme deckTheme = themeOf(doc);
    const QByteArray kept = QByteArray::fromBase64(doc.appData.value(QStringLiteral("themeXml")).toString().toLatin1());
    office::Theme theme;
    const bool have = !kept.isEmpty() && office::readTheme(kept, &theme);
    if (have) {
        bool same = (theme.majorLatin.isEmpty() || theme.majorLatin == deckTheme.headingFont) && (theme.minorLatin.isEmpty() || theme.minorLatin == deckTheme.bodyFont);
        for (int i = 0; i < office::Theme::ColorCount && same; ++i) same = theme.colors[i] == deckTheme.colors[i];
        if (same) {
            const QByteArray part = keptThemePart(kept, &theme);
            *out = theme;
            return part;
        }
    } else {
        theme.name = theme.colorSchemeName = theme.fontSchemeName = deckTheme.name;
    }
    theme.xml.clear();
    for (int i = 0; i < office::Theme::ColorCount; ++i) theme.colors[i] = deckTheme.colors[i];
    theme.majorLatin = deckTheme.headingFont;
    theme.minorLatin = deckTheme.bodyFont;
    // (The part made here has the format styles the Quick Styles are drawn from, so a shape's style reference means what the shape shows.)
    theme.xml = themePart(deckTheme);
    *out = theme;
    return theme.xml;
}

// The same XML with the relationship ids in the attributes of the relationships' namespace (r:id, r:embed...) changed as `ids` says, all at once.
QString withRenumberedLinks(const QString &xml, const QHash<QString, QString> &ids)
{
    if (ids.isEmpty()) return xml;
    // The prefixes the part binds to that namespace.
    static const QRegularExpression declared(QStringLiteral("xmlns:(\\w+)=\"http://(?:schemas\\.openxmlformats\\.org|purl\\.oclc\\.org/ooxml)/officeDocument/(?:2006/)?relationships\""));
    QStringList prefixes;
    for (auto it = declared.globalMatch(xml); it.hasNext();) prefixes << it.next().captured(1);
    if (prefixes.isEmpty()) return xml;
    const QRegularExpression attribute(QStringLiteral("\\b(?:%1):\\w+=\"([^\"]*)\"").arg(prefixes.join(QLatin1Char('|'))));
    QString out;
    qsizetype from = 0;
    for (auto it = attribute.globalMatch(xml); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const auto found = ids.constFind(m.captured(1));
        if (found == ids.cend()) continue;
        out += xml.mid(from, m.capturedStart(1) - from) + found.value();
        from = m.capturedEnd(1);
    }
    return out + xml.mid(from);
}

// A frame's p:xfrm set to a rectangle (points).
QString withFramePlace(const QString &frame, const QRectF &rect)
{
    static const QRegularExpression place(QStringLiteral("(<(\\w+):xfrm\\b[^>]*>)(.*?)(</\\2:xfrm>)"), QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = place.match(frame);
    if (!m.hasMatch()) return frame;
    static const QRegularExpression offPrefix(QStringLiteral("<(\\w+):off\\b"));
    const QRegularExpressionMatch a = offPrefix.match(m.captured(3));
    const QString p = a.hasMatch() ? a.captured(1) : QStringLiteral("a");
    return frame.left(m.capturedStart(3)) + QStringLiteral("<%1:off x=\"%2\" y=\"%3\"/><%1:ext cx=\"%4\" cy=\"%5\"/>").arg(p, emu(rect.x()), emu(rect.y()), emu(std::max(0.0, rect.width())), emu(std::max(0.0, rect.height()))) + frame.mid(m.capturedEnd(3));
}

// A frame's name and alternative text (on its p:cNvPr) set to those of the item that stands for it.
QString withFrameNames(const QString &frame, const QString &name, const QString &descr, bool hidden = false)
{
    static const QRegularExpression tag(QStringLiteral("<(\\w+):cNvPr\\b([^>]*?)(/?>)"));
    const QRegularExpressionMatch m = tag.match(frame);
    if (!m.hasMatch()) return frame;
    static const QRegularExpression named(QStringLiteral("\\s(?:name|descr|hidden)=\"[^\"]*\""));
    QString attrs = m.captured(2);
    attrs.remove(named);
    attrs += QStringLiteral(" name=\"%1\"").arg(esc(name));
    if (!descr.isEmpty()) attrs += QStringLiteral(" descr=\"%1\"").arg(esc(descr));
    if (hidden) attrs += QStringLiteral(" hidden=\"1\"");
    return frame.left(m.capturedStart()) + QStringLiteral("<%1:cNvPr%2%3").arg(m.captured(1), attrs, m.captured(3)) + frame.mid(m.capturedEnd());
}

// A frame's turn (its xfrm's rot) set to `degrees`, when the picture is turned.
QString withFrameTurn(const QString &frame, double degrees)
{
    static const QRegularExpression place(QStringLiteral("<(\\w+):xfrm\\b([^>]*)>"));
    const QRegularExpressionMatch m = place.match(frame);
    if (!m.hasMatch()) return frame;
    static const QRegularExpression turn(QStringLiteral("\\srot=\"[^\"]*\""));
    QString attrs = m.captured(2);
    attrs.remove(turn);
    // (Sixty-thousandths of a degree, clockwise, from 0 up to a full turn; a frame that is not turned says nothing.)
    const qint64 rot = std::llround(std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0) * 60000) % 21600000;
    if (rot) attrs += QStringLiteral(" rot=\"%1\"").arg(rot);
    return frame.left(m.capturedStart()) + QStringLiteral("<%1:xfrm%2>").arg(m.captured(1), attrs) + frame.mid(m.capturedEnd());
}

// The first slide, 256 pixels across, as the file's picture of itself (it draws with the text layout and the renderer, which only the window's thread may use).
QByteArray renderThumbnail(const Document &doc)
{
    const double width = doc.pageSize().width();
    if (doc.pages.isEmpty() || width <= 0) return QByteArray();
    LayoutCache cache;
    PaintContext ctx;
    ctx.doc = &doc;
    ctx.cache = &cache;
    ctx.opt.output = true;
    const QImage image = Renderer::renderToImage(ctx, 0, 256.0 / width);
    if (image.isNull()) return QByteArray();
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.convertToFormat(QImage::Format_RGB32).save(&buffer, "JPEG", 85)) return QByteArray();
    return bytes;
}

class Exporter {
public:
    Exporter(const Document &doc, PresentationKind kind, QStringList *skipped, bool embedFonts, bool macros = false)
        : m_doc(doc), m_kind(kind), m_macros(macros), m_callerSkipped(skipped), m_embedFonts(embedFonts), m_keptFonts(EmbeddedFonts::facesOf(&doc)) {}
    // For a presentation made again from a snapshot (exportSnapshot): the fonts its file carried and the picture of its first slide are what the window had when the snapshot was taken.
    Exporter(const Document &doc, PresentationKind kind, bool embedFonts, const QVector<EmbeddedFace> &keptFonts, const QByteArray &thumbnail, bool macros = false)
        : m_doc(doc), m_kind(kind), m_macros(macros), m_callerSkipped(nullptr), m_embedFonts(embedFonts), m_keptFonts(keptFonts), m_thumbnail(thumbnail), m_thumbnailGiven(true) {}
    QByteArray run(QString *error);
    // Not nothing when the last run found more parts than a package is read with (it gave no bytes): how many it made.
    int partsOver() const { return m_partsOver; }
    // With the names out (Remove personal information) an Author field is written with no text.
    void setNamesOut(bool out) { m_namesOut = out; }

private:
    bool m_namesOut = false;
    std::shared_ptr<FieldWork> m_fieldWork = std::make_shared<FieldWork>();   // (the fields of one file take one budget together)
    struct MasterOut {
        const MasterPage *page = nullptr;
        QVector<int> layouts;     // in m_layouts
        QString part, themePart;
        qint64 id = 0;
        QByteArray themeXml;
        office::Theme theme;
        QString rel;              // its link in the presentation
    };
    struct LayoutOut {
        const MasterPage *page = nullptr;
        int master = 0;           // in m_masters
        QString part;
        qint64 id = 0;
    };

    void plan();
    const MasterPage *synthesized(bool master, const MasterPage *base);
    int layoutOf(const Page &slide) const;
    void prepareThemes();
    office::DrawingWriteContext context(const QString &part);
    QString tree(const PageBase &page, const QString &part, const QString &where, QSet<qint64> *frameIds, QSet<qint64> *mediaIds = nullptr);
    QString keptFrame(const QString &xml, const QString &where);
    QString chartFrame(const QJsonObject &kept, const Item &item, const QString &slidePart, const QString &where);
    QString diagramFrame(const QJsonObject &kept, const Item &item, const QString &slidePart, const QString &where);
    QString objectFrame(const QJsonObject &kept, const Item &item, const QString &slidePart, office::DrawingWriteContext &ctx, const QString &where, QSet<qint64> *frameIds);
    QString equationPair(const EquationItem &eq, office::DrawingWriteContext &ctx, const QString &where);
    QString equationBlock(const QJsonObject &kept, const Item &item, office::DrawingWriteContext &ctx, const QString &where);
    QHash<QString, QString> keptNames(const QJsonObject &parts, const QString &folder, bool keepMedia = false);
    QString keptNotesShapes(const Page &page, const QString &notesPart);
    void writeKeptParts(const QJsonObject &parts, const QHash<QString, QString> &names, const std::function<QByteArray(const QString &, const QByteArray &)> &rewrite = nullptr, const QString &asRead = QString());
    QString keptPartName(const QString &original, const QString &folder, bool keepMedia = false);
    QString keptSlideXml(const Page &slide, const char *key, const QString &what, const QString &where, const QSet<qint64> &frameIds,
                         const QSet<qint64> &mediaIds, const QString *xmlGiven = nullptr);
    QString withSoundParts(const QString &timing, const QString &part);
    QString background(const PageBase &page, const QString &part, bool required, const QString &where);
    QString textStyles(const MasterOut &master);
    QString withLevelStyles(const QString &xml, const MasterPage &page, const MasterOut &master, const QString &part);
    QString titleOf(const Page &slide, int number) const;
    QByteArray thumbnail() const;
    void note(const QString &text) { m_skipped << text; }
    bool m_clickSoundLost = false;   // a click's sound had no bytes and was left out
    bool m_labelClamped = false;   // a bullet or number was written at the file's size limit
    int m_droppedLinks = 0;   // links to slides that are gone (see DrawingWriteContext::droppedLinks)

    void writeMaster(int i);
    void writeLayout(int i);
    void writeSlide(int i);
    void writeNotesSlide(int slide, int number);
    void writeNotesMaster();
    bool writeMasterParts(const QString &master, PrintedPages pages);
    QByteArray masterToKeep(PrintedPages pages) const;
    void addMaster(const QString &part, const QString &type, const QString &xml, const QByteArray &asRead);
    void writeHandoutMaster();
    void writeProperties();
    void writePresentation();
    void planComments();
    void writeCommentAuthors();
    void writeComments(int slide, const QString &slidePart);
    void add(const QString &part, const QString &type, const QString &xml);
    void scanFonts(const QString &part, const QByteArray &xml);

    const Document &m_doc;
    PresentationKind m_kind;
    bool m_macros;                               // written as a macro-enabled kind: the macro project the file had is kept, as it was
    QStringList *m_callerSkipped;
    bool m_embedFonts;                           // the program's own fonts that the text uses go in the file
    QVector<EmbeddedFace> m_keptFonts;           // the fonts the file this came from carried
    FontUse m_fontUse;                           // what the parts written use
    QHash<QString, int> m_partMaster;            // part -> the slide master (in m_masters) it follows: its theme and color map are the part's
    QHash<QString, QPair<QString, QString>> m_partFonts;   // part -> the heading and body font of the theme it follows (others follow the presentation's)
    FontsWritten m_fonts;
    QStringList m_skipped;
    int m_partsOver = 0;
    office::PackageWriter m_pkg;
    QHash<QString, QString> m_media;
    QHash<QString, QByteArray> m_equationPictures;   // the pictures equations are written with, by "equation:" and a fingerprint of the math, color, and pixel size (what imageBytes gives for them)
    office::ole::ObjectBudget m_objects;             // the embedded objects written so far, against what a file may hold; past it an object is written as its picture
    bool m_objectsPastCap = false;
    bool m_odfObjectsNoted = false;
    qint64 m_equationPixels = 0;                     // the pixels of all of them so far, held to kMostEquationPixels
    std::deque<MasterPage> m_synthesized;
    std::vector<MasterOut> m_masters;
    std::vector<LayoutOut> m_layouts;
    QVector<int> m_slideLayout, m_notesNumber;   // per slide: its layout; the number of its notes page (0 for none)
    QVector<QString> m_slideRel;
    QString m_notesMasterRel, m_handoutMasterRel;   // (the handout master only where the presentation chose its header and footer)
    office::Theme m_theme;                       // the presentation's, for drawings
    QByteArray m_themeXml;
    QString m_notesThemePart, m_handoutThemePart;
    QSet<QString> m_keptNames;                   // the names of kept chart parts written so far, lower-cased
    QByteArray m_thumbnail;
    bool m_thumbnailGiven = false;
    // The comments, as the file numbers them: authors by first appearance, and an index counting up for each author.
    struct CommentOut {
        int author = 0;
        int idx = 0;
        int parentAuthor = -1, parentIdx = 0;   // a reply names the comment it answers
        QString text;
        QDateTime date;
        QPointF at;
        bool done = false;
    };
    QVector<QPair<QString, QString>> m_commentAuthors;   // name, initials
    QVector<int> m_commentLastIdx;                       // per author
    QVector<QVector<CommentOut>> m_slideComments;        // per slide, each comment followed by its replies
    int m_commentParts = 0;
    QSizeF m_notesSize{kNotesWidth / 12700.0, kNotesHeight / 12700.0};
};

const MasterPage *Exporter::synthesized(bool master, const MasterPage *base)
{
    m_synthesized.emplace_back();
    MasterPage &m = m_synthesized.back();
    if (master) {
        m.id = QStringLiteral("SM1");
        m.name = QStringLiteral("Slide Master");
        m.abbr = QStringLiteral("SM");
        m.props[QStringLiteral("kind")] = QStringLiteral("master");
        m.background = Fill::solid(ColorRef::rgb(Qt::white));
    } else {
        m.id = QStringLiteral("L%1").arg(m_synthesized.size());
        m.name = QStringLiteral("Blank");
        m.abbr = QStringLiteral("1");
        m.baseId = base->id;
        m.props[QStringLiteral("kind")] = QStringLiteral("layout");
        m.props[QStringLiteral("type")] = QStringLiteral("blank");
    }
    return &m;
}

void Exporter::plan()
{
    // The slide masters, and under each the layouts that stand on it. A
    // layout whose master is gone stands on the first; a master with no
    // layout gets a blank one, as every slide needs a layout to stand on.
    for (const auto &m : m_doc.masters) {
        if (!isSlideMaster(*m)) continue;
        MasterOut o;
        o.page = m.get();
        m_masters.push_back(o);
    }
    if (m_masters.empty()) {
        MasterOut o;
        o.page = synthesized(true, nullptr);
        m_masters.push_back(o);
    }
    QVector<QVector<const MasterPage *>> under(int(m_masters.size()));
    for (const auto &m : m_doc.masters) {
        if (!isLayout(*m)) continue;
        int at = 0;
        for (int i = 0; i < int(m_masters.size()); ++i)
            if (m_masters[i].page->id == m->baseId) {
                at = i;
                break;
            }
        under[at] << m.get();
    }
    qint64 id = kFirstMasterId;
    for (int i = 0; i < int(m_masters.size()); ++i) {
        MasterOut &master = m_masters[i];
        master.id = id++;
        master.part = QStringLiteral("/ppt/slideMasters/slideMaster%1.xml").arg(i + 1);
        master.themePart = QStringLiteral("/ppt/theme/theme%1.xml").arg(i + 1);
        if (under[i].isEmpty()) under[i] << synthesized(false, master.page);
        for (const MasterPage *page : std::as_const(under[i])) {
            LayoutOut l;
            l.page = page;
            l.master = i;
            l.id = id++;
            l.part = QStringLiteral("/ppt/slideLayouts/slideLayout%1.xml").arg(m_layouts.size() + 1);
            master.layouts << int(m_layouts.size());
            m_layouts.push_back(l);
        }
    }
    m_notesThemePart = QStringLiteral("/ppt/theme/theme%1.xml").arg(m_masters.size() + 1);
    m_handoutThemePart = QStringLiteral("/ppt/theme/theme%1.xml").arg(m_masters.size() + 2);

    int notes = 0;
    for (const auto &page : m_doc.pages) {
        m_slideLayout << layoutOf(*page);
        const QTextDocument *sd = m_doc.storyDoc(page->notesStoryId);
        m_notesNumber << ((sd && !sd->isEmpty() && !sd->toPlainText().isEmpty()) || page->props.contains(notesKeptKey()) ? ++notes : 0);
    }
    const QJsonObject size = m_doc.appData.value(QStringLiteral("notesSize")).toObject();
    if (size.value(QStringLiteral("w")).toDouble() > 0 && size.value(QStringLiteral("h")).toDouble() > 0)
        m_notesSize = QSizeF(size.value(QStringLiteral("w")).toDouble(), size.value(QStringLiteral("h")).toDouble());
}

int Exporter::layoutOf(const Page &slide) const
{
    const MasterPage *m = m_doc.masterFor(slide);
    for (int i = 0; i < int(m_layouts.size()); ++i)
        if (m_layouts[i].page == m) return i;
    // A slide that stands on a slide master directly takes that master's first layout.
    for (const MasterOut &master : m_masters)
        if (master.page == m && !master.layouts.isEmpty()) return master.layouts.first();
    return 0;
}

void Exporter::prepareThemes()
{
    m_themeXml = presentationTheme(m_doc, &m_theme);
    for (size_t i = 0; i < m_masters.size(); ++i) {
        MasterOut &master = m_masters[i];
        master.themeXml = m_themeXml;
        master.theme = m_theme;
        if (i == 0) continue;
        // Each master has a theme of its own; one kept from the file is used as it was.
        const QByteArray kept = QByteArray::fromBase64(master.page->props.value(QStringLiteral("themeXml")).toString().toLatin1());
        office::Theme theme;
        if (!kept.isEmpty() && office::readTheme(kept, &theme)) {
            master.themeXml = keptThemePart(kept, &theme);
            master.theme = theme;
        }
    }
    // Which master each master, layout, and slide follows (its theme and color map are what their drawings are written against).
    for (size_t i = 0; i < m_masters.size(); ++i) m_partMaster.insert(m_masters[i].part, int(i));
    for (const LayoutOut &layout : m_layouts) m_partMaster.insert(layout.part, layout.master);
    for (int i = 0; i < int(m_doc.pages.size()); ++i) m_partMaster.insert(QStringLiteral("/ppt/slides/slide%1.xml").arg(i + 1), m_layouts[m_slideLayout[i]].master);
    // The fonts of each theme, and which theme each master, layout, and slide follows.
    if (!m_embedFonts && m_keptFonts.isEmpty()) return;
    m_fontUse.addThemeFonts(m_theme.majorLatin, m_theme.minorLatin);
    for (const MasterOut &master : m_masters) {
        m_fontUse.addThemeFonts(master.theme.majorLatin, master.theme.minorLatin);
        m_partFonts.insert(master.part, qMakePair(master.theme.majorLatin, master.theme.minorLatin));
    }
    for (const LayoutOut &layout : m_layouts) {
        const office::Theme &theme = m_masters[layout.master].theme;
        m_partFonts.insert(layout.part, qMakePair(theme.majorLatin, theme.minorLatin));
    }
    for (int i = 0; i < int(m_doc.pages.size()); ++i) {
        const office::Theme &theme = m_masters[m_layouts[m_slideLayout[i]].master].theme;
        m_partFonts.insert(QStringLiteral("/ppt/slides/slide%1.xml").arg(i + 1), qMakePair(theme.majorLatin, theme.minorLatin));
    }
}

office::DrawingWriteContext Exporter::context(const QString &part)
{
    office::DrawingWriteContext ctx;
    ctx.package = &m_pkg;
    ctx.part = part;
    ctx.inheritedKern = 12;   // (the presentation's and the masters' text styles all say kern="1200")
    ctx.theme = m_theme;
    // The master the part follows: its theme, and its color map (the one colorMapXml writes: a dark master has the background as dark 1).
    if (const auto at = m_partMaster.constFind(part); at != m_partMaster.cend() && *at < int(m_masters.size())) {
        const MasterOut &master = m_masters[*at];
        ctx.theme = master.theme;
        if (isDarkBackground(master.page->background)) {
            ctx.colorMap.bg1 = office::Theme::Dark1;
            ctx.colorMap.tx1 = office::Theme::Light1;
            ctx.colorMap.bg2 = office::Theme::Dark2;
            ctx.colorMap.tx2 = office::Theme::Light2;
        }
    }
    ctx.imageBytes = [this](const QString &imageId, QString *format) {
        if (const auto made = m_equationPictures.constFind(imageId); made != m_equationPictures.cend()) {
            if (format) *format = QStringLiteral("png");
            return *made;
        }
        const auto it = m_doc.images.constFind(imageId);
        if (it == m_doc.images.cend()) return QByteArray();
        if (format) *format = it->format;
        return it->bytes;
    };
    ctx.storyDoc = [this](const QString &storyId) { return m_doc.storyDoc(storyId); };
    ctx.slideCount = int(m_doc.pages.size());
    ctx.fieldText = [this](const QString &code) {
        if (m_namesOut && code == QLatin1String("fld:AUTHOR")) return QString();
        FieldContext fc;
        fc.doc = &m_doc;
        fc.pageCount = int(m_doc.pages.size());
        fc.work = m_fieldWork;
        return fc.resolve(code);
    };
    ctx.droppedLinks = &m_droppedLinks;
    ctx.labelClamped = &m_labelClamped;
    ctx.clickSoundLost = &m_clickSoundLost;
    ctx.mediaBytes = [this](const QString &mediaId, QString *contentType, QString *extension) {
        const auto it = m_doc.media.constFind(mediaId);
        if (it == m_doc.media.cend()) return QByteArray();
        if (contentType) *contentType = it->contentType;
        if (extension) *extension = it->extension;
        return it->bytes;
    };
    ctx.mediaParts = &m_media;
    ctx.colors = m_doc.colors;
    return ctx;
}

// A frame the reader could not read, for writing back. Left out, with a
// note, if it points at parts of the file that were not kept (a chart's
// data, an embedded object); the hyperlinks in it are the one thing taken out
// of what stays.
QString Exporter::keptFrame(const QString &xml, const QString &where)
{
    QDomDocument dom;
    QString alone = withoutLinks(xml);
    if (!parsesAlone(alone, &dom)) {
        note(QCoreApplication::translate("PptxExport", "%1: a table, chart, or other frame that can't be read was left out.").arg(where));
        return QString();
    }
    if (refersToParts(dom.documentElement())) {
        note(QCoreApplication::translate("PptxExport", "%1: a chart, embedded object, or other frame that refers to parts of the file that aren't kept was left out.").arg(where));
        return QString();
    }
    return alone;
}

// Whether every movie or sound the timing plays, pauses, or stops (p:video,
// p:audio, p:cmd) is aimed at a shape that has one. The presentation program
// refuses a file whose timing plays the media of a shape that has none.
bool playsOnlyMedia(const QDomElement &e, const QSet<qint64> &mediaIds, bool aimsAtMedia = false)
{
    const QString name = e.localName();
    aimsAtMedia = aimsAtMedia || name == QLatin1String("video") || name == QLatin1String("audio") || name == QLatin1String("cmd");
    if (aimsAtMedia && name == QLatin1String("spTgt") && !mediaIds.contains(e.attribute(QStringLiteral("spid")).toLongLong())) return false;
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (!playsOnlyMedia(c, mediaIds, aimsAtMedia)) return false;
    return true;
}

// A slide's transition or timing as the reader kept it. Left out, with a note,
// when it names parts that were not kept (a sound), aims an animation at
// shapes by numbers that no longer stand for the same shapes, or plays a
// movie or sound on a shape that no longer has one.
QString Exporter::keptSlideXml(const Page &slide, const char *key, const QString &what, const QString &where, const QSet<qint64> &frameIds,
                               const QSet<qint64> &mediaIds, const QString *xmlGiven)
{
    const QString given = xmlGiven ? *xmlGiven : slide.props.value(QLatin1String(key)).toString();
    // The movie or sound of a picture that was deleted is taken out of the timing; the rest of it stays.
    QString xml = !given.isEmpty() && std::strcmp(key, "timingXml") == 0 ? deck::mediaTimingForShapes(given, frameIds) : given;
    if (xml.isEmpty()) return QString();
    // What names a shape that is gone (an effect, or a sequence that waits for a click on it) is taken out; the rest of the timing stays.
    if (std::strcmp(key, "timingXml") == 0) {
        int removed = 0;
        xml = deck::timingWithoutShapes(xml, frameIds, &removed);
        if (removed > 0) note(QCoreApplication::translate("PptxExport", "%1: parts of the %2 that name shapes that are gone were left out.").arg(where, what));
        if (xml.isEmpty()) return QString();
    }
    QDomDocument dom;
    if (!parsesAlone(xml, &dom)) {
        note(QCoreApplication::translate("PptxExport", "%1: the %2 can't be read and was left out.").arg(where, what));
        return QString();
    }
    if (refersToParts(dom.documentElement(), std::strcmp(key, "timingXml") == 0 ? &m_doc : nullptr)) {
        note(QCoreApplication::translate("PptxExport", "%1: the %2 uses a sound or other part of the file that isn't kept, and was left out.").arg(where, what));
        return QString();
    }
    static const QRegularExpression targets(QStringLiteral("\\bspid=\"(\\d+)\""));
    for (auto it = targets.globalMatch(xml); it.hasNext();) {
        // Shapes are numbered afresh in the file, but a frame keeps the number it had.
        if (!frameIds.contains(it.next().captured(1).toLongLong())) {
            note(QCoreApplication::translate("PptxExport", "%1: the %2 aims at shapes by their numbers in the old file, and was left out.").arg(where, what));
            return QString();
        }
    }
    if (!playsOnlyMedia(dom.documentElement(), mediaIds)) {
        note(QCoreApplication::translate("PptxExport", "%1: the %2 plays a movie or sound that wasn't kept, and was left out.").arg(where, what));
        return QString();
    }
    return xml;
}

// The sounds a slide's timing plays, named "media:<id>" while the presentation is open: each is stored once among the media (a sound a picture plays is the
// same part), and the slide gets one relationship for it.
QString Exporter::withSoundParts(const QString &timing, const QString &part)
{
    if (!timing.contains(QLatin1String("embed=\"media:"))) return timing;
    static const QRegularExpression named(QStringLiteral("(\\b[\\w.-]+:embed=\")media:([^\"]*)\""));
    QHash<QString, QString> related;
    QString out;
    qsizetype from = 0;
    for (auto it = named.globalMatch(timing); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString mediaId = m.captured(2);
        const auto data = m_doc.media.constFind(mediaId);
        QString id = related.value(mediaId);
        if (id.isEmpty() && data != m_doc.media.cend() && !data->bytes.isEmpty()) {
            const QString key = QStringLiteral("media:") + mediaId;
            QString name = m_media.value(key);
            if (name.isEmpty()) {
                static const QRegularExpression plain(QStringLiteral("^[a-z0-9]{1,8}$"));
                const QString extension = plain.match(data->extension.toLower()).hasMatch() ? data->extension.toLower() : QStringLiteral("bin");
                const QStringList taken = m_media.values();
                int n = 1;
                do {
                    name = QStringLiteral("/ppt/media/media%1.%2").arg(n++).arg(extension);
                } while (taken.contains(name));
                m_pkg.addPart(name, data->bytes, data->contentType.isEmpty() ? QStringLiteral("audio/unknown") : data->contentType);
                m_media.insert(key, name);
            }
            id = m_pkg.addRelationship(part, QString(office::ns::R) + QStringLiteral("/audio"), name);
            related.insert(mediaId, id);
        }
        out += timing.mid(from, m.capturedStart() - from);
        out += id.isEmpty() ? m.captured(0) : m.captured(1) + id + QLatin1Char('"');
        from = m.capturedEnd();
    }
    return out + timing.mid(from);
}

// A part name for a kept part of a chart or diagram: the one it had when that is free and in a folder only they write to, else a free one in `folder`.
// `keepMedia`: a picture keeps its place among the pictures too (the pictures the slides show are written under names that leave it alone).
QString Exporter::keptPartName(const QString &original, const QString &folder, bool keepMedia)
{
    const QString lower = original.toLower();
    const bool media = keepMedia && lower.startsWith(QLatin1String("/ppt/media/"));
    const bool own = lower.startsWith(QLatin1String("/ppt/charts/")) || lower.startsWith(QLatin1String("/ppt/embeddings/")) || lower.startsWith(QLatin1String("/ppt/drawings/"))
                     || lower.startsWith(QLatin1String("/ppt/diagrams/")) || lower.startsWith(QLatin1String("/ppt/theme/themeoverride")) || media;
    const QString file = original.mid(original.lastIndexOf(QLatin1Char('/')) + 1);
    const QString name = own ? original : folder + file;
    // Free: no kept part has it, and no picture of a slide was written under it.
    auto free = [&](const QString &candidate) {
        if (m_keptNames.contains(candidate.toLower())) return false;
        for (const QString &taken : std::as_const(m_media))
            if (taken.compare(candidate, Qt::CaseInsensitive) == 0) return false;
        return true;
    };
    auto take = [&](const QString &chosen) {
        m_keptNames.insert(chosen.toLower());
        // The pictures a slide shows are written after this one's: they leave its name alone.
        if (media) m_media.insert(QStringLiteral("kept:") + chosen.toLower(), chosen);
        return chosen;
    };
    if (free(name)) return take(name);
    // Another has it: the same name with the next number.
    const QString dir = name.left(name.lastIndexOf(QLatin1Char('/')) + 1);
    const int dot = int(file.lastIndexOf(QLatin1Char('.')));
    QString stem = dot < 0 ? file : file.left(dot);
    const QString extension = dot < 0 ? QString() : file.mid(dot);
    while (!stem.isEmpty() && stem.back().isDigit()) stem.chop(1);
    for (int n = 1;; ++n) {
        const QString candidate = dir + stem + QString::number(n) + extension;
        if (free(candidate)) return take(candidate);
    }
}

// Whether every link of the kept parts leads to a part that is kept too.
bool keptPartsAreWhole(const QJsonObject &parts)
{
    for (auto it = parts.begin(); it != parts.end(); ++it)
        for (const QJsonValue &link : it.value().toObject().value(QStringLiteral("rels")).toArray())
            if (!link.toObject().value(QStringLiteral("external")).toBool() && !parts.contains(link.toObject().value(QStringLiteral("target")).toString())) return false;
    return true;
}

// The names the kept parts are written under: free ones, in `folder` for any that had none of their own kind of place.
QHash<QString, QString> Exporter::keptNames(const QJsonObject &parts, const QString &folder, bool keepMedia)
{
    QHash<QString, QString> names;
    for (const QString &key : parts.keys()) names.insert(key, keptPartName(key, folder, keepMedia));
    return names;
}

// The kept parts, written under their new names and linked as they were: a part's links in the order of their ids so that they keep them (rId1,
// rId2...); any that don't are changed in the part. `rewrite` may change a part's bytes before it is written.
void Exporter::writeKeptParts(const QJsonObject &parts, const QHash<QString, QString> &names, const std::function<QByteArray(const QString &, const QByteArray &)> &rewrite, const QString &asRead)
{
    for (const QString &key : parts.keys()) {
        const QJsonObject part = parts.value(key).toObject();
        const QString name = names.value(key);
        QByteArray data = QByteArray::fromBase64(part.value(QStringLiteral("data")).toString().toLatin1());
        QVector<QJsonObject> links;
        for (const QJsonValue &link : part.value(QStringLiteral("rels")).toArray()) links << link.toObject();
        auto number = [](const QJsonObject &l) { return l.value(QStringLiteral("id")).toString().mid(3).toLongLong(); };
        std::stable_sort(links.begin(), links.end(), [&](const QJsonObject &a, const QJsonObject &b) { return number(a) < number(b); });
        QHash<QString, QString> renumbered;
        for (const QJsonObject &link : std::as_const(links)) {
            const bool external = link.value(QStringLiteral("external")).toBool();
            const QString target = link.value(QStringLiteral("target")).toString();
            const QString id = m_pkg.addRelationship(name, link.value(QStringLiteral("type")).toString(), external ? target : names.value(target), external);
            const QString was = link.value(QStringLiteral("id")).toString();
            if (id != was) renumbered.insert(was, id);
        }
        if (!renumbered.isEmpty()) data = withRenumberedLinks(QString::fromUtf8(data), renumbered).toUtf8();
        if (rewrite) data = rewrite(key, data);
        const QString type = part.value(QStringLiteral("type")).toString();
        if (type.endsWith(QLatin1String("xml"))) {
            if (key != asRead && asRead != kAllAsRead) data = withStandardFontNames(data);   // (a part that was not changed is written as it was read)
            scanFonts(name, data);
        }
        m_pkg.addPart(name, data, type.isEmpty() ? QStringLiteral("application/octet-stream") : type);
    }
}

// The frame for a picture that stands for a chart, and the chart's parts in the package: what the reader kept, under names that are free, linked
// as they were, with the frame placed where the picture is. Empty, with a note, if what was kept can't be written.
QString Exporter::chartFrame(const QJsonObject &kept, const Item &item, const QString &slidePart, const QString &where)
{
    const QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
    const QString main = kept.value(QStringLiteral("main")).toString();
    QString frame = kept.value(QStringLiteral("frameXml")).toString();
    QDomDocument dom;
    const bool sound = parts.contains(main) && parsesAlone(frame, &dom) && office::isChartFrame(dom.documentElement()) && keptPartsAreWhole(parts);
    if (!sound) {
        note(QCoreApplication::translate("PptxExport", "%1: a chart's parts can't be written, so it was left out.").arg(where));
        return QString();
    }
    const QHash<QString, QString> names = keptNames(parts, QStringLiteral("/ppt/charts/"));
    writeKeptParts(parts, names, nullptr, kept.value(QStringLiteral("unchanged")).toBool() ? main : QString());
    // The slide's link to the chart, which the frame names, and the frame where the picture is.
    const QString id = m_pkg.addRelationship(slidePart, kRelBase + QStringLiteral("chart"), names.value(main));
    static const QRegularExpression chartTag(QStringLiteral("(<(\\w+):chart\\b[^>]*?\\b\\w+:id=\")[^\"]*(\")"));
    frame.replace(chartTag, QStringLiteral("\\1") + id + QStringLiteral("\\3"));
    frame = withFramePlace(frame, item.rect);
    frame = withFrameTurn(frame, item.rotation);
    return withFrameNames(frame, item.name, item.altText, item.hidden);
}

// The oleObj element a reader kept (`xml`, as the file had it), with its link and its picture's link and number set and the picture put where the frame is; empty if it is not a whole
// oleObj with one picture and no link but those two (then the frame is written from what is known of the object).
QString keptObjectElement(const QString &xml, const QString &link, const QString &image, int pictureId, const QString &place)
{
    if (xml.isEmpty()) return QString();
    QDomDocument dom;
    if (!parsesAlone(xml, &dom)) return QString();
    QDomElement root = dom.documentElement();
    const QString kR = office::ns::R;
    if (!office::isElement(root, office::ns::P, QStringLiteral("oleObj"))) return QString();
    QDomAttr own = root.attributeNodeNS(kR, QStringLiteral("id"));
    QDomElement blip, pic;
    int pictures = 0;
    bool sound = !own.isNull();
    QVector<QDomElement> stack{root};
    while (!stack.isEmpty() && sound) {
        const QDomElement e = stack.takeLast();
        const QDomNamedNodeMap attrs = e.attributes();
        for (int i = 0; i < attrs.size(); ++i) {
            const QDomAttr a = attrs.item(i).toAttr();
            if (a.namespaceURI() == kR && !(e == root && a.localName() == QLatin1String("id")) && !(office::isElement(e, office::ns::A, QStringLiteral("blip")) && a.localName() == QLatin1String("embed"))) sound = false;
        }
        if (office::isElement(e, office::ns::P, QStringLiteral("pic"))) {
            pic = e;
            ++pictures;
        } else if (office::isElement(e, office::ns::A, QStringLiteral("blip"))) {
            blip = e;
        }
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
    }
    QDomAttr embed = blip.isNull() ? QDomAttr() : blip.attributeNodeNS(kR, QStringLiteral("embed"));
    if (!sound || pictures != 1 || embed.isNull()) return QString();
    own.setValue(link);
    embed.setValue(image);
    const QDomElement nv = office::child(pic, office::ns::P, QStringLiteral("nvPicPr"));
    if (QDomElement cNvPr = office::child(nv, office::ns::P, QStringLiteral("cNvPr")); !cNvPr.isNull()) cNvPr.setAttribute(QStringLiteral("id"), pictureId);
    // The picture stands where the frame does.
    QDomElement xfrm = office::child(office::child(pic, office::ns::P, QStringLiteral("spPr")), office::ns::A, QStringLiteral("xfrm"));
    if (!xfrm.isNull()) {
        QDomDocument parts;
        if (office::parseXml(QStringLiteral("<a:xfrm xmlns:a=\"%1\">%2</a:xfrm>").arg(office::ns::A, place).toUtf8(), &parts)) {
            QDomElement fresh = dom.importNode(parts.documentElement(), true).toElement();
            for (QDomNode c = xfrm.firstChild(); !c.isNull(); c = xfrm.firstChild()) xfrm.removeChild(c);
            for (QDomNode c = fresh.firstChild(); !c.isNull(); c = fresh.firstChild()) xfrm.appendChild(c);
        }
    }
    return office::standaloneXml(root);
}

// The frame for a picture that stands for an embedded object, and the object's package in the package: its bytes exactly as the reader kept them (or as they were put on the page),
// under their own name where it is free, linked from the slide as the kept entry says; the picture is the one the item shows. The frame has the number the object's frame had, when it is
// free. Empty, with a note, if the package can't be written.
QString Exporter::objectFrame(const QJsonObject &kept, const Item &item, const QString &slidePart, office::DrawingWriteContext &ctx, const QString &where, QSet<qint64> *frameIds)
{
    const QByteArray data = QByteArray::fromBase64(kept.value(QStringLiteral("data")).toString().toLatin1());
    const QString image = item.type() == ItemType::Picture ? office::dmlwrite::relatePicture(ctx, static_cast<const PictureItem &>(item).imageId) : QString();
    if (data.isEmpty() || image.isEmpty()) {
        note(QCoreApplication::translate("PptxExport", "%1: an embedded object's package can't be written, so it was left out.").arg(where));
        return QString();
    }
    auto fresh = [&ctx]() {
        int next = std::max(ctx.nextShapeId, 2);
        while (next < INT_MAX && (ctx.usedIds.contains(next) || ctx.reservedIds.contains(next))) ++next;
        ctx.usedIds.insert(next);
        ctx.nextShapeId = next + 1;
        return next;
    };
    int id = 0;
    if (item.sourceId >= 2 && item.sourceId <= INT_MAX && !ctx.usedIds.contains(int(item.sourceId))) {
        id = int(item.sourceId);
        ctx.usedIds.insert(id);
    } else {
        id = fresh();
    }
    const int pictureId = fresh();
    if (frameIds) frameIds->insert(id);
    const QString progId = kept.value(QStringLiteral("progId")).toString();
    const QString original = kept.value(QStringLiteral("part")).toString();
    const QString name = keptPartName(original.isEmpty() ? QStringLiteral("/ppt/embeddings/object1.") + kept.value(QStringLiteral("ext")).toString() : original, QStringLiteral("/ppt/embeddings/"));
    const QString type = kept.value(QStringLiteral("type")).toString();
    m_pkg.addPart(name, data, type.isEmpty() ? QStringLiteral("application/octet-stream") : type);
    const QString link = m_pkg.addRelationship(slidePart, kept.value(QStringLiteral("relType")).toString(), name);
    const double w = std::max(0.0, item.rect.width()), h = std::max(0.0, item.rect.height());
    QString turn;
    if (const qint64 t = std::llround(item.rotation * 60000); t != 0) turn += QStringLiteral(" rot=\"%1\"").arg(t);
    if (item.flipH) turn += QStringLiteral(" flipH=\"1\"");
    if (item.flipV) turn += QStringLiteral(" flipV=\"1\"");
    const QString descr = item.altText.isEmpty() ? QString() : QStringLiteral(" descr=\"%1\"").arg(esc(item.altText));
    const QString hidden = item.hidden ? QStringLiteral(" hidden=\"1\"") : QString();
    const QString title = esc(kept.value(QStringLiteral("name")).toString().isEmpty() ? item.name : kept.value(QStringLiteral("name")).toString());
    const QString place = QStringLiteral("<a:off x=\"%1\" y=\"%2\"/><a:ext cx=\"%3\" cy=\"%4\"/>").arg(emu(item.rect.x()), emu(item.rect.y()), emu(w), emu(h));
    // The element the file had, with its attributes and children (how it is shown, its picture's crop and effects), when it is whole; else one made here.
    QString element = keptObjectElement(kept.value(QStringLiteral("oleXml")).toString(), link, image, pictureId, place);
    if (element.isEmpty())
        element = QStringLiteral("<p:oleObj name=\"%1\" r:id=\"%2\" imgW=\"%3\" imgH=\"%4\" progId=\"%5\"><p:embed/>"
                                 "<p:pic><p:nvPicPr><p:cNvPr id=\"%6\" name=\"\"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed=\"%7\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>"
                                 "<p:spPr><a:xfrm>%8</a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic></p:oleObj>")
                      .arg(title, link, emu(w), emu(h), esc(progId)).arg(pictureId).arg(image, place);
    return QStringLiteral("<p:graphicFrame xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                          "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:nvGraphicFramePr><p:cNvPr id=\"%1\" name=\"%2\"%3%4/><p:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></p:cNvGraphicFramePr><p:nvPr/></p:nvGraphicFramePr>"
                          "<p:xfrm%5>%6</p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/presentationml/2006/ole\">%7</a:graphicData></a:graphic></p:graphicFrame>")
        .arg(id).arg(esc(item.name), descr, hidden, turn, place, element);
}

// The frame for a picture that stands for a diagram, and the diagram's parts in the package: what the reader kept, under their own names where they
// are free, linked as they were, the slide's links to them numbered as the file numbered them where that can be. What names a link, the frame
// (r:dm, r:lo, r:qs, r:cs) and the data part (the drawing's), says the number it has now. The frame is as it was but for its place, when the
// picture was moved or resized, and its name, when that was changed. The hyperlinks in it are the one thing taken out. Empty, with a note, if what
// was kept can't be written.
QString Exporter::diagramFrame(const QJsonObject &kept, const Item &item, const QString &slidePart, const QString &where)
{
    const QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
    QString frame = withoutLinks(kept.value(QStringLiteral("frameXml")).toString());
    QVector<QJsonObject> links;
    for (const QJsonValue &v : kept.value(QStringLiteral("links")).toArray()) links << v.toObject();
    QDomDocument dom;
    bool sound = !links.isEmpty() && parsesAlone(frame, &dom) && isDiagramFrame(dom.documentElement()) && keptPartsAreWhole(parts);
    QString dataPart;
    for (const QJsonObject &l : std::as_const(links)) {
        sound = sound && parts.contains(l.value(QStringLiteral("target")).toString());
        if (l.value(QStringLiteral("type")).toString().endsWith(QLatin1String("/diagramData"))) dataPart = l.value(QStringLiteral("target")).toString();
    }
    if (!sound || dataPart.isEmpty()) {
        note(QCoreApplication::translate("PptxExport", "%1: a diagram's parts can't be written, so it was left out.").arg(where));
        return QString();
    }
    const QHash<QString, QString> names = keptNames(parts, QStringLiteral("/ppt/diagrams/"), true);
    auto number = [](const QJsonObject &l) { return l.value(QStringLiteral("id")).toString().mid(3).toLongLong(); };
    std::stable_sort(links.begin(), links.end(), [&](const QJsonObject &a, const QJsonObject &b) { return number(a) < number(b); });
    QHash<QString, QString> renumbered;
    QString drawingWas, drawingNow;
    for (const QJsonObject &l : std::as_const(links)) {
        const QString was = l.value(QStringLiteral("id")).toString();
        const QString type = l.value(QStringLiteral("type")).toString();
        const QString id = m_pkg.addRelationship(slidePart, type, names.value(l.value(QStringLiteral("target")).toString()));
        if (id != was) renumbered.insert(was, id);
        if (type.endsWith(QLatin1String("/diagramDrawing"))) {
            drawingWas = was;
            drawingNow = id;
        }
    }
    writeKeptParts(parts, names, [&](const QString &key, const QByteArray &data) {
        // The data part names the drawing's link, which may be numbered otherwise now.
        if (key != dataPart || drawingWas == drawingNow || diagramDrawingLinkId(data) != drawingWas) return data;
        return withDiagramDrawingLinkId(data, drawingNow);
    });
    frame = withRenumberedLinks(frame, renumbered);
    // As it was, unless it was moved or resized, or named otherwise.
    auto same = [](double a, double b) { return std::abs(a - b) < 1e-6; };
    const QRectF was(kept.value(QStringLiteral("x")).toDouble(), kept.value(QStringLiteral("y")).toDouble(), kept.value(QStringLiteral("w")).toDouble(), kept.value(QStringLiteral("h")).toDouble());
    if (!same(was.x(), item.rect.x()) || !same(was.y(), item.rect.y()) || !same(was.width(), item.rect.width()) || !same(was.height(), item.rect.height())) frame = withFramePlace(frame, item.rect);
    if (item.name != kept.value(QStringLiteral("name")).toString() || item.altText != kept.value(QStringLiteral("descr")).toString() || item.hidden) frame = withFrameNames(frame, item.name, item.altText, item.hidden);
    return frame;
}

// An xfrm of the first shape of `xml` (its a:xfrm, in the shape's properties), set as `item` is turned and placed. As the frame's, but with a turn.
QString withShapePlace(const QString &xml, const Item &item)
{
    static const QRegularExpression place(QStringLiteral("<(\\w+):xfrm\\b[^>]*>.*?</\\1:xfrm>"), QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = place.match(xml);
    if (!m.hasMatch()) return xml;
    const QString p = m.captured(1);
    QString attrs;
    if (const qint64 turn = std::llround(item.rotation * 60000); turn != 0) attrs += QStringLiteral(" rot=\"%1\"").arg(turn);
    if (item.flipH) attrs += QStringLiteral(" flipH=\"1\"");
    if (item.flipV) attrs += QStringLiteral(" flipV=\"1\"");
    const QString xfrm = QStringLiteral("<%1:xfrm%2><%1:off x=\"%3\" y=\"%4\"/><%1:ext cx=\"%5\" cy=\"%6\"/></%1:xfrm>")
                             .arg(p, attrs, emu(item.rect.x()), emu(item.rect.y()), emu(std::max(0.0, item.rect.width())), emu(std::max(0.0, item.rect.height())));
    return xml.left(m.capturedStart()) + xfrm + xml.mid(m.capturedEnd());
}

// The pair of alternatives of an equation made here, or read from a file as one: the shape whose text is the math (a14:m, for the programs that know it), and a
// picture of it for the others, drawn as JeffDeck draws the equation, with the frame's own proportions (twice as many pixels as points across, and at most 4,000).
// Both are placed alike and have the equation's name; the shape has its number, the picture the next free one. Empty, with a note, if no picture can be made.
QString Exporter::equationPair(const EquationItem &shown, office::DrawingWriteContext &ctx, const QString &where)
{
    // (A file has no Linear form: the math is saved built up, in a frame of the built-up layout's proportions.)
    const auto builtUp = builtUpEquation(shown);
    const EquationItem &eq = *builtUp;
    const double w = eq.rect.width(), h = eq.rect.height();
    const QColor color = eq.fill.isNone() ? QColor(Qt::black) : eq.fill.color.resolve(m_doc.colors);
    // The picture is three pixels to the point, at most 4,000 a side; the pictures of a whole file come to at most kMostEquationPixels, and past that each is drawn smaller
    // (never to nothing). One with no size (a frame with no width or no height) has a picture of one clear pixel. Equal math, color, and size share one picture.
    const double px = std::min({3.0, 4000.0 / std::max(1.0, w), 4000.0 / std::max(1.0, h)});
    int pw = 1, ph = 1;
    if (w > 0 && h > 0) {
        pw = std::max(1, int(std::lround(w * px)));
        ph = std::max(1, int(std::lround(h * px)));
        const qint64 room = std::max<qint64>(kMostEquationPixels - m_equationPixels, 4096);
        if (qint64(pw) * ph > room) {
            const double k = std::sqrt(double(room) / (double(pw) * ph));
            pw = std::max(1, int(pw * k));
            ph = std::max(1, int(ph * k));
        }
    }
    const QString key = QStringLiteral("equation:") + QString::fromLatin1(QCryptographicHash::hash(eq.markup + QByteArray::number(color.rgba()) + ':' + QByteArray::number(pw) + 'x' + QByteArray::number(ph), QCryptographicHash::Sha1).toHex());
    if (!m_equationPictures.contains(key)) {
        QByteArray png;
        if (w > 0 && h > 0) {
            png = office::wml::equationPng(eq.markup, pw, ph, color);
            m_equationPixels += qint64(pw) * ph;
        } else {
            QImage clear(1, 1, QImage::Format_ARGB32);
            clear.fill(Qt::transparent);
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            clear.save(&buffer, "PNG");
        }
        if (png.isEmpty()) {
            note(QCoreApplication::translate("PptxExport", "%1: an equation that can't be drawn was left out.").arg(where));
            return QString();
        }
        m_equationPictures.insert(key, png);
    }
    const QString link = office::dmlwrite::relatePicture(ctx, key);
    if (link.isEmpty()) {
        note(QCoreApplication::translate("PptxExport", "%1: an equation's picture can't be written, so it was left out.").arg(where));
        return QString();
    }
    const int id = office::shapeNumber(ctx, eq);
    int next = std::max(ctx.nextShapeId, 2);
    while (next < INT_MAX && (ctx.usedIds.contains(next) || ctx.reservedIds.contains(next))) ++next;
    ctx.usedIds.insert(next);
    ctx.nextShapeId = next + 1;
    // (What a file may not hold is taken out of the text: a control character in a name or the math would make the whole slide unreadable.)
    auto legal = [](const QString &text) {
        QString out;
        out.reserve(text.size());
        for (const QChar c : text) {
            const ushort u = c.unicode();
            if ((u < 0x20 && u != 9 && u != 10 && u != 13) || u == 0xFFFE || u == 0xFFFF) continue;
            out += c;
        }
        return out;
    };
    auto attribute = [&legal](const QString &text) { return legal(text).toHtmlEscaped().replace(QLatin1Char('"'), QStringLiteral("&quot;")); };
    const QString name = attribute(eq.name.isEmpty() ? QCoreApplication::translate("PptxExport", "Equation") : eq.name);
    // (The math's own markup, as a paragraph of its own: a made one is an m:oMath, put in a paragraph of math; one read from a file is the paragraph it was.)
    QString math = legal(QString::fromUtf8(eq.markup));
    const int open = int(math.indexOf(QLatin1Char('<')));
    if (!math.mid(open, 14).startsWith(QStringLiteral("<m:oMathPara")))
        math = QStringLiteral("<m:oMathPara xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:oMathParaPr><m:jc m:val=\"centerGroup\"/></m:oMathParaPr>") + math + QStringLiteral("</m:oMathPara>");
    // The letters' height as they are drawn: the layout's, at the scale of the frame.
    const auto laid = office::wml::equationShapeCached(eq.markup, eq.size);
    const double scale = laid && laid->valid() ? std::min(w / laid->box.width(), h / laid->box.height()) : 1.0;
    const int size = std::clamp(int(std::lround(eq.size * scale * 100)), 100, 400000);
    QString turn;
    if (const qint64 t = std::llround(eq.rotation * 60000); t != 0) turn += QStringLiteral(" rot=\"%1\"").arg(t);
    if (eq.flipH) turn += QStringLiteral(" flipH=\"1\"");
    if (eq.flipV) turn += QStringLiteral(" flipV=\"1\"");
    const QString place = QStringLiteral("<a:xfrm%1><a:off x=\"%2\" y=\"%3\"/><a:ext cx=\"%4\" cy=\"%5\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>")
                              .arg(turn, emu(eq.rect.x()), emu(eq.rect.y()), emu(std::max(0.0, w)), emu(std::max(0.0, h)));
    // The color of the letters as the equation has it: a theme color (with no lightening or darkening) stays the theme's; the picture is drawn in what it resolves to.
    static const char *const themeNames[SlotCount] = {"tx1", "accent1", "accent2", "accent3", "accent4", "accent5", "hlink", "folHlink"};
    QString paint;
    if (eq.fill.type == Fill::Solid) {
        if (eq.fill.color.kind() == ColorRef::Scheme && eq.fill.color.lighten() == 0 && eq.fill.color.darken() == 0 && eq.fill.color.slot() >= 0 && eq.fill.color.slot() < SlotCount)
            paint = QStringLiteral("<a:solidFill><a:schemeClr val=\"%1\"/></a:solidFill>").arg(QLatin1String(themeNames[eq.fill.color.slot()]));
        else
            paint = QString::fromUtf8(fragment([&](QXmlStreamWriter &out) { office::writeFill(out, eq.fill, ctx); }));
    }
    const QString descr = eq.altText.isEmpty() ? QString() : QStringLiteral(" descr=\"%1\"").arg(attribute(eq.altText));
    const QString picDescr = QStringLiteral(" descr=\"%1\"").arg(attribute(eq.altText.isEmpty() ? eq.linear : eq.altText));
    const QString hidden = eq.hidden ? QStringLiteral(" hidden=\"1\"") : QString();
    // (Joined, not filled in with arg(): the math is a file's text, and a %1 in it must stay as it is.)
    const QString ids = QStringLiteral(" id=\"%1\" name=\"").arg(id);
    return QStringLiteral("<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\" "
                          "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                          "<mc:Choice xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\" Requires=\"a14\"><p:sp><p:nvSpPr><p:cNvPr")
           + ids + name + QStringLiteral("\"") + descr + hidden + QStringLiteral("/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr>") + place
           + QStringLiteral("<a:noFill/></p:spPr><p:txBody><a:bodyPr wrap=\"none\" rtlCol=\"0\" anchor=\"ctr\"/><a:lstStyle/><a:p><a14:m>") + math
           + QStringLiteral("</a14:m><a:endParaRPr lang=\"en-US\" sz=\"%1\">").arg(size) + paint
           + QStringLiteral("</a:endParaRPr></a:p></p:txBody></p:sp></mc:Choice><mc:Fallback><p:pic><p:nvPicPr><p:cNvPr id=\"%1\" name=\"").arg(next) + name + QStringLiteral("\"") + picDescr + hidden
           + QStringLiteral("/><p:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></p:cNvPicPr><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed=\"") + link
           + QStringLiteral("\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>") + place + QStringLiteral("</p:spPr></p:pic></mc:Fallback></mc:AlternateContent>");
}

// The pair of alternatives of an equation, for a picture that stands for it: as the reader kept it, with the picture's link (its image written
// into the package as pictures are, and the link to it numbered as the slide has it), and the place of both shapes set to the picture's if
// it was moved, resized, or turned. The hyperlinks in it are the one thing taken out. Empty, with a note, if what was kept can't be written.
QString Exporter::equationBlock(const QJsonObject &kept, const Item &item, office::DrawingWriteContext &ctx, const QString &where)
{
    QString xml = withoutLinks(kept.value(QStringLiteral("xml")).toString());
    QDomDocument dom;
    // What the pair links to: the picture, by one id wherever it is used.
    QSet<QString> used;
    QVector<QDomElement> stack;
    if (parsesAlone(xml, &dom)) stack << dom.documentElement();
    while (!stack.isEmpty()) {
        const QDomElement e = stack.takeLast();
        const QDomNamedNodeMap attrs = e.attributes();
        for (int i = 0; i < attrs.length(); ++i)
            if (office::sameNamespace(attrs.item(i).namespaceURI(), office::ns::R)) used << attrs.item(i).nodeValue();
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
    }
    const QString image = item.type() == ItemType::Picture ? office::dmlwrite::relatePicture(ctx, static_cast<const PictureItem &>(item).imageId) : QString();
    if (dom.documentElement().isNull() || used.size() > 1 || (used.size() == 1 && image.isEmpty())) {
        note(QCoreApplication::translate("PptxExport", "%1: an equation's picture can't be written, so it was left out.").arg(where));
        return QString();
    }
    if (used.size() == 1) xml = withRenumberedLinks(xml, {{*used.begin(), image}});
    auto same = [](double a, double b) { return std::abs(a - b) < 1e-6; };
    const QRectF was(kept.value(QStringLiteral("x")).toDouble(), kept.value(QStringLiteral("y")).toDouble(), kept.value(QStringLiteral("w")).toDouble(), kept.value(QStringLiteral("h")).toDouble());
    const bool placed = same(was.x(), item.rect.x()) && same(was.y(), item.rect.y()) && same(was.width(), item.rect.width()) && same(was.height(), item.rect.height())
                        && same(kept.value(QStringLiteral("rotation")).toDouble(), item.rotation) && kept.value(QStringLiteral("flipH")).toBool() == item.flipH
                        && kept.value(QStringLiteral("flipV")).toBool() == item.flipV;
    if (placed) return xml;
    // Both alternatives are placed: the second starts at the fallback.
    static const QRegularExpression fallback(QStringLiteral("<\\w+:Fallback\\b"));
    const QRegularExpressionMatch f = fallback.match(xml);
    if (!f.hasMatch()) return withShapePlace(xml, item);
    return withShapePlace(xml.left(f.capturedStart()), item) + withShapePlace(xml.mid(f.capturedStart()), item);
}

// A frame (p:graphicFrame) for a chart made here, to be placed and named as a frame the reader kept is; `number` is its shape number.
QString newChartFrame(qint64 number)
{
    return QStringLiteral("<p:graphicFrame xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                          "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:nvGraphicFramePr><p:cNvPr id=\"%1\" name=\"\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>"
                          "<p:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
                          "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"rId1\"/></a:graphicData></a:graphic></p:graphicFrame>").arg(number);
}

// The kept chart for a picture that holds a chart (PictureItem::chartXml) as the page's "charts" keep one: what the reader kept with the chart part the picture now holds in place of
// its own; or, for a chart made here, a part of its own and a frame numbered `number`.
QJsonObject chartEntryOf(const PictureItem &pic, const QJsonObject &was, qint64 number)
{
    QJsonObject kept = was;
    // A chart with no kept parts of its own (a copy pasted from another slide, say) does not name the workbook and shapes of the chart it came from: nothing would be there.
    QByteArray chartXml = pic.chartXml;
    if (kept.isEmpty()) {
        static const QRegularExpression external(QStringLiteral("<(\\w+:)?externalData\\b[^>]*?(/>|>.*?</(\\w+:)?externalData>)"), QRegularExpression::DotMatchesEverythingOption);
        static const QRegularExpression shapes(QStringLiteral("<(\\w+:)?userShapes\\b[^>]*?(/>|>.*?</(\\w+:)?userShapes>)"), QRegularExpression::DotMatchesEverythingOption);
        QString text = QString::fromUtf8(chartXml);
        text.remove(external);
        text.remove(shapes);
        chartXml = text.toUtf8();
    }
    const QString type = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");
    if (kept.isEmpty()) {
        const QString main = QStringLiteral("/ppt/charts/chart1.xml");
        kept = QJsonObject{{"item", pic.id}, {"main", main}, {"frameXml", newChartFrame(number)}, {"parts", QJsonObject{{main, QJsonObject{{"type", type}, {"rels", QJsonArray()}}}}}};
    }
    QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
    const QString main = kept.value(QStringLiteral("main")).toString();
    QJsonObject part = parts.value(main).toObject();
    const QString now = QString::fromLatin1(chartXml.toBase64());
    // (A chart the person did not change is written as it was read.)
    if (part.value(QStringLiteral("data")).toString() != now) {
        part[QStringLiteral("data")] = now;
        parts[main] = part;
        kept[QStringLiteral("parts")] = parts;
    } else {
        kept[QStringLiteral("unchanged")] = true;
    }
    return kept;
}

QString Exporter::tree(const PageBase &page, const QString &part, const QString &where, QSet<qint64> *frameIds, QSet<qint64> *mediaIds)
{
    // The frames to write back first: their shape numbers are theirs, and the shapes are numbered above them.
    QStringList frames;
    QSet<qint64> frameNumbers;
    qint64 highest = 1;
    static const QRegularExpression numbers(QStringLiteral("<\\w+:cNvPr\\b[^>]*?\\bid=\"(\\d+)\""));
    auto take = [&](const QString &xml) {
        for (auto it = numbers.globalMatch(xml); it.hasNext();) {
            const qint64 n = it.next().captured(1).toLongLong();
            highest = std::max(highest, n);
            frameNumbers.insert(n);
            if (frameIds) frameIds->insert(n);
        }
    };
    for (const QJsonValue &v : page.props.value(QStringLiteral("unread")).toArray()) {
        const QString xml = keptFrame(v.toObject().value(QStringLiteral("xml")).toString(), where);
        if (xml.isEmpty()) continue;
        frames << xml;
        take(xml);
    }
    // The charts, diagrams, and equations: each picture the reader made of one that is still on the page is written as its frame (or the pair of
    // alternatives), in its place among the shapes.
    office::DrawingWriteContext ctx = context(part);
    QHash<QString, QJsonObject> charts;
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray()) charts.insert(v.toObject().value(QStringLiteral("item")).toString(), v.toObject());
    // A picture that holds a chart (one made here, or one the reader read as a chart), at any depth, is written as a chart with the numbers it holds now.
    QSet<QString> topLevel;
    for (const ItemPtr &it : page.items) topLevel.insert(it->id);
    {
        qint64 number = highest;
        walkItems(page.items, [&](const ItemPtr &it) { number = std::max<qint64>(number, it->sourceId); });
        walkItems(page.items, [&](const ItemPtr &it) {
            if (it->type() != ItemType::Picture) return;
            const auto &pic = static_cast<const PictureItem &>(*it);
            if (pic.chartXml.isEmpty()) return;
            const QJsonObject was = charts.value(it->id);
            if (!was.isEmpty() && !was.value(QStringLiteral("kind")).toString().isEmpty()) return;
            charts.insert(it->id, chartEntryOf(pic, was, ++number));
        });
    }
    QHash<QString, QString> chartFrames;
    walkItems(page.items, [&](const ItemPtr &it) {
        if (it->type() != ItemType::Picture || !charts.contains(it->id)) return;
        const QJsonObject kept = charts.value(it->id);
        const QString kind = kept.value(QStringLiteral("kind")).toString();
        // (A diagram or an equation inside a group is written as the picture it shows; only a chart is a frame at any depth.)
        if (!topLevel.contains(it->id) && !kind.isEmpty()) return;
        // (An object's frame is written after the shapes are numbered, as it takes a number of its own and one for its picture.)
        if (kind == QLatin1String("object")) {
            // (an object an OpenDocument file held that is not one of ours has no form here: it is written as its picture, and the person is told once)
            if (!kept.value(QStringLiteral("odf")).toString().isEmpty()) {
                if (!m_odfObjectsNoted) {
                    m_odfObjectsNoted = true;
                    note(QCoreApplication::translate("PptxExport", "Some objects are saved as pictures: a .pptx file can't hold them. Save as an .odp file to keep them."));
                }
                return;
            }
            if (it->type() == ItemType::Picture && topLevel.contains(it->id) && !kept.value(QStringLiteral("data")).toString().isEmpty() && !office::dmlwrite::relatePicture(ctx, static_cast<const PictureItem &>(*it).imageId).isEmpty()) {
                const auto image = m_doc.images.constFind(static_cast<const PictureItem &>(*it).imageId);
                if (m_objects.admit(kept.value(QStringLiteral("data")).toString().size() / 4 * 3, image == m_doc.images.cend() ? 0 : image->bytes.size())) {
                    chartFrames.insert(it->id, QString());
                } else if (!m_objectsPastCap) {
                    // (The picture is written as a picture, as any is.)
                    m_objectsPastCap = true;
                    note(QCoreApplication::translate("PptxExport", "%1: the presentation holds more embedded objects than a file can keep, so the rest are saved as their pictures.").arg(where));
                }
            }
            return;
        }
        const QString xml = kind == QLatin1String("diagram") ? diagramFrame(kept, *it, part, where)
                          : kind == QLatin1String("equation") ? equationBlock(kept, *it, ctx, where)
                                                              : chartFrame(kept, *it, part, where);
        if (xml.isEmpty()) return;
        chartFrames.insert(it->id, xml);
        take(xml);
    });
    // (The frames of the charts inside groups are written where the group writes the picture.)
    ctx.rawFrame = [&](const Item &item) {
        if (item.type() == ItemType::Equation) return equationPair(static_cast<const EquationItem &>(item), ctx, where);
        return topLevel.contains(item.id) ? QString() : chartFrames.value(item.id);
    };
    ctx.emptyParagraphsInherit = frameIds != nullptr;   // a slide's (asked for the numbers of its frames), not a layout's or a master's
    ctx.nextShapeId = int(std::min<qint64>(highest + 1, 2000000000));
    // The tree's own number and the frames' are taken; the shapes read from a file keep theirs, which new ones leave alone.
    ctx.usedIds.insert(1);
    for (const qint64 n : std::as_const(frameNumbers))
        if (n <= INT_MAX) ctx.usedIds.insert(int(n));
    walkItems(page.items, [&](const ItemPtr &it) {
        if (it->sourceId >= 2 && (!chartFrames.contains(it->id) || charts.value(it->id).value(QStringLiteral("kind")).toString() == QLatin1String("object"))) ctx.reservedIds.insert(it->sourceId);
    });
    // A picture that stands for a chart is written as the chart's frame, with the frame's number.
    ItemList drawn;
    for (const ItemPtr &it : page.items)
        if (!chartFrames.contains(it->id)) drawn.push_back(it);
    office::assignShapeIds(drawn, ctx);
    walkItems(page.items, [&](const ItemPtr &it) {
        if (chartFrames.contains(it->id) && chartFrames.value(it->id).isEmpty() && charts.value(it->id).value(QStringLiteral("kind")).toString() == QLatin1String("object"))
            chartFrames[it->id] = objectFrame(charts.value(it->id), *it, part, ctx, where, frameIds);
    });
    QStringList left;
    // (a chart's frame has a place for the mode, but the chart's own part is written by another path: the save says so)
    walkItems(page.items, [&](const ItemPtr &it) {
        if (chartFrames.contains(it->id) && it->bwMode != BwMode::Auto) left << QCoreApplication::translate("PptxExport", "How a chart is shown in the Grayscale and Black and White views can't be saved in this kind of file.");
    });
    auto write = [&](const ItemList &list, size_t from, size_t to) {
        return QString::fromUtf8(fragment([&](QXmlStreamWriter &w) {
            for (size_t i = from; i < to; ++i) {
                const ItemPtr &it = list[i];
                // A table keeps the style it names (writeTable); the drawing writer's own form has none.
                if (it->type() == ItemType::Table) office::writeTable(w, static_cast<const TableItem &>(*it), ctx);
                else office::writeShape(w, *it, ctx, &left);
            }
        }));
    };
    QString shapes;
    size_t from = 0;
    for (size_t i = 0; i < page.items.size(); ++i) {
        if (!chartFrames.contains(page.items[i]->id)) continue;
        shapes += write(page.items, from, i) + chartFrames.value(page.items[i]->id);
        from = i + 1;
    }
    shapes += write(page.items, from, page.items.size());
    for (const QString &text : std::as_const(left)) note(QStringLiteral("%1: %2").arg(where, text));
    // A shape written with the number it came with is still what an animation aims at.
    if (frameIds)
        walkItems(drawn, [&](const ItemPtr &it) {
            if (it->sourceId >= 2 && ctx.shapeIds.value(it->id) == it->sourceId) frameIds->insert(it->sourceId);
        });
    // The pictures written with the movie or sound they play.
    if (mediaIds)
        walkItems(drawn, [&](const ItemPtr &it) {
            if (it->type() != ItemType::Picture || !ctx.shapeIds.contains(it->id)) return;
            const auto &p = static_cast<const PictureItem &>(*it);
            if (!p.imageId.isEmpty() && !p.mediaKind.isEmpty() && (m_doc.media.contains(p.mediaId) || !p.mediaLink.isEmpty()))
                mediaIds->insert(ctx.shapeIds.value(it->id));
        });
    return QStringLiteral("<p:spTree><p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>"
                          "<p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>")
           + shapes + frames.join(QString()) + QStringLiteral("</p:spTree>");
}

// The background of a page: its fill, or (a master has to have one) the theme's first.
QString Exporter::background(const PageBase &page, const QString &part, bool required, const QString &where)
{
    // (the mode of a background for the Grayscale and Black and White views is an attribute of the element, white when it has none)
    auto moded = [&](QString xml) {
        if (page.bgBwMode != BwMode::White && xml.startsWith(QLatin1String("<p:bg>"))) xml.replace(0, 6, QStringLiteral("<p:bg bwMode=\"%1\">").arg(bwModeName(page.bgBwMode)));
        return xml;
    };
    const QString themed = required ? moded(QStringLiteral("<p:bg><p:bgRef idx=\"1001\"><a:schemeClr val=\"bg1\"/></p:bgRef></p:bg>")) : QString();
    // A background nobody changed is written as the file had it (its theme colors and references to the theme's styles stay what they were; a page that had none has none).
    // One that names a part of the file (a picture) is written again, as it holds relationship numbers of the old file.
    const QJsonObject kept = page.props.value(QStringLiteral("bgKept")).toObject();
    if (kept.value(QStringLiteral("none")).toBool() && page.background.isNone()) return QString();
    if (const QString xml = kept.value(QStringLiteral("xml")).toString();
        !xml.isEmpty() && xml.startsWith(QLatin1String("<p:bg")) && !xml.contains(QLatin1String("r:embed")) && !xml.contains(QLatin1String("r:link")) && !xml.contains(QLatin1String("r:id")) &&
        page.background.toJson() == kept.value(QStringLiteral("fill")).toObject()) {
        static const QRegularExpression modeAttr(QStringLiteral("^<p:bg\\s[^>]*\\bbwMode=\"(\\w+)\""));
        const QRegularExpressionMatch m = modeAttr.match(xml);
        if ((m.hasMatch() ? bwModeFromName(m.captured(1)) : BwMode::White) == page.bgBwMode) return xml;
    }
    if (page.background.isNone()) return themed;
    office::DrawingWriteContext ctx = context(part);
    QByteArray fill = fragment([&](QXmlStreamWriter &w) { office::writeFill(w, page.background, ctx); });
    if (fill.isEmpty() && page.background.type == Fill::Solid) {
        // The drawing writer has no form for it yet: a plain color is still written.
        const QColor c = page.background.color.kind() == ColorRef::Rgb ? page.background.color.rgbValue() : page.background.color.resolve(m_doc.colors);
        if (c.isValid()) fill = QStringLiteral("<a:solidFill><a:srgbClr val=\"%1\"/></a:solidFill>").arg(hex(c)).toUtf8();
    }
    if (fill.isEmpty()) {
        note(QCoreApplication::translate("PptxExport", "%1: the background can't be saved yet.").arg(where));
        return themed;
    }
    return moded(QStringLiteral("<p:bg><p:bgPr>") + QString::fromUtf8(fill) + QStringLiteral("<a:effectLst/></p:bgPr></p:bg>"));
}

// A master's text styles, from what its title and text placeholders look like.
QString Exporter::textStyles(const MasterOut &master)
{
    const QTextDocument *titleDoc = nullptr, *bodyDoc = nullptr;
    for (const ItemPtr &it : master.page->items) {
        if (it->type() != ItemType::Text) continue;
        const QString type = placeholderType(*it);
        const QTextDocument *sd = m_doc.storyDoc(static_cast<const TextItem &>(*it).storyId);
        if (!titleDoc && (type == QLatin1String("title") || type == QLatin1String("ctrTitle"))) titleDoc = sd;
        else if (!bodyDoc && (type == QLatin1String("body") || type == QLatin1String("obj"))) bodyDoc = sd;
    }
    office::DrawingWriteContext ctx = context(master.part);
    const QVector<Level> title = levelsOf(titleDoc, true, master.theme), body = levelsOf(bodyDoc, false, master.theme);
    static const double bodySizes[9] = {28, 24, 20, 18, 18, 18, 18, 18, 18};
    const bool dark = isDarkBackground(master.page->background);
    QString out = QStringLiteral("<p:txStyles><p:titleStyle>") + levelXml(0, title[0], master.theme, dark, true, false, 44) + QStringLiteral("</p:titleStyle><p:bodyStyle>");
    for (int i = 0; i < 9; ++i) out += levelXml(i, body[i], master.theme, dark, false, true, bodySizes[i], false, &m_labelClamped, &ctx);
    return out + QStringLiteral("</p:bodyStyle>") + plainLevels("p:otherStyle", 18) + QStringLiteral("</p:txStyles>");
}

QString Exporter::titleOf(const Page &slide, int number) const
{
    for (const ItemPtr &it : slide.items) {
        const QString type = placeholderType(*it);
        if ((type != QLatin1String("title") && type != QLatin1String("ctrTitle")) || it->type() != ItemType::Text) continue;
        const QTextDocument *sd = m_doc.storyDoc(static_cast<const TextItem &>(*it).storyId);
        const QString text = sd ? sd->toPlainText().section(QChar(QChar::LineSeparator), 0, 0).section(QLatin1Char('\n'), 0, 0).trimmed() : QString();
        if (!text.isEmpty()) return text;
    }
    return slide.title.isEmpty() ? QStringLiteral("Slide %1").arg(number) : slide.title;
}

QByteArray Exporter::thumbnail() const { return renderThumbnail(m_doc); }

void Exporter::add(const QString &part, const QString &type, const QString &xml)
{
    const QByteArray bytes = (kDeclaration + withStandardFontNames(xml)).toUtf8();
    scanFonts(part, bytes);
    m_pkg.addPart(part, bytes, type);
}

// What a part's text is set in, for the fonts the file will carry: only when something is to be carried.
void Exporter::scanFonts(const QString &part, const QByteArray &xml)
{
    if (!m_embedFonts && m_keptFonts.isEmpty()) return;
    const auto fonts = m_partFonts.value(part, qMakePair(m_theme.majorLatin, m_theme.minorLatin));
    m_fontUse.scan(xml, fonts.first, fonts.second);
}

void Exporter::writeMaster(int i)
{
    MasterOut &master = m_masters[i];
    const MasterPage &page = *master.page;
    const QString where = QCoreApplication::translate("PptxExport", "Slide master %1").arg(i + 1);
    // Its links come first: the layouts it lists, and its theme.
    QString layoutIds;
    for (int l : std::as_const(master.layouts)) {
        const QString rel = m_pkg.addRelationship(master.part, kRelBase + QStringLiteral("slideLayout"), m_layouts[l].part);
        layoutIds += QStringLiteral("<p:sldLayoutId id=\"%1\" r:id=\"%2\"/>").arg(m_layouts[l].id).arg(rel);
    }
    m_pkg.addRelationship(master.part, kRelBase + QStringLiteral("theme"), master.themePart);
    m_pkg.addPart(master.themePart, withStandardFontNames(master.themeXml), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));

    QString xml = QStringLiteral("<p:sldMaster%1 preserve=\"%2\"><p:cSld%3>").arg(kNamespaces, isPreserved(page) ? QStringLiteral("1") : QStringLiteral("0"), page.name.isEmpty() ? QString() : QStringLiteral(" name=\"%1\"").arg(esc(page.name)));
    const QString fill = background(page, master.part, true, where);
    xml += fill + tree(page, master.part, where, nullptr) + QStringLiteral("</p:cSld>");
    xml += colorMapXml(isDarkBackground(page.background));
    xml += QStringLiteral("<p:sldLayoutIdLst>") + layoutIds + QStringLiteral("</p:sldLayoutIdLst>");
    xml += textStyles(master) + QStringLiteral("</p:sldMaster>");
    add(master.part, kTypeBase + QStringLiteral("slideMaster+xml"), xml);
}

// A layout's text placeholders say how each level of their text looks (the list style of the shape), so the slides on the layout take what was set for a level here
// where the layout's text styles differ from the master's: a level the placeholder has a paragraph for is written, from that paragraph. Shapes are matched to the layout's
// placeholders in order; if their numbers differ, the file is left as it is.
QString Exporter::withLevelStyles(const QString &xml, const MasterPage &page, const MasterOut &master, const QString &part)
{
    QVector<const TextItem *> bodies;
    for (const ItemPtr &it : page.items) {
        const QString type = placeholderType(*it);
        if (it->type() == ItemType::Text && (type == QLatin1String("body") || type == QLatin1String("obj"))) bodies << static_cast<const TextItem *>(it.get());
    }
    if (bodies.isEmpty()) return xml;
    // (The text is changed where it stands, not read and written again: the rest of the layout stays as it was written.)
    struct Spot {
        qsizetype at;
        QString idx;
    };
    QVector<Spot> lists;
    for (qsizetype from = 0;;) {
        const qsizetype open = xml.indexOf(QLatin1String("<p:sp>"), from);
        if (open < 0) break;
        const qsizetype close = xml.indexOf(QLatin1String("</p:sp>"), open);
        if (close < 0) return xml;
        from = close;
        const qsizetype ph = xml.indexOf(QLatin1String("<p:ph"), open);
        if (ph < 0 || ph > close) continue;
        const qsizetype phEnd = xml.indexOf(QLatin1Char('>'), ph);
        const QString tag = xml.mid(ph, phEnd - ph);
        static const QRegularExpression typeAttr(QStringLiteral("\\btype=\"([^\"]*)\""));
        const QRegularExpressionMatch m = typeAttr.match(tag);
        const QString type = m.hasMatch() ? m.captured(1) : QString();
        if (!type.isEmpty() && type != QLatin1String("body") && type != QLatin1String("obj")) continue;
        const qsizetype lst = xml.indexOf(QLatin1String("<a:lstStyle/>"), ph);
        if (lst < 0 || lst > close) return xml;
        static const QRegularExpression idxAttr(QStringLiteral("\\bidx=\"([^\"]*)\""));
        const QRegularExpressionMatch im = idxAttr.match(tag);
        lists << Spot{lst, im.hasMatch() ? im.captured(1) : QStringLiteral("0")};
    }
    const bool dark = isDarkBackground(page.background);
    static const double bodySizes[9] = {28, 24, 20, 18, 18, 18, 18, 18, 18};
    office::DrawingWriteContext ctx = context(part);
    QString out = xml;
    for (int k = int(lists.size()) - 1; k >= 0; --k) {   // (from the last, so that the places found stay where they are)
        // The shape's text is the layout's placeholder with the same number (idx), whatever else the layout has.
        const TextItem *body = nullptr;
        for (const TextItem *b : std::as_const(bodies)) {
            const QStringList parts = b->role.split(QLatin1Char(':'));
            if ((parts.size() > 2 && !parts[2].isEmpty() ? parts[2] : QStringLiteral("0")) == lists[k].idx) body = b;
        }
        if (!body) continue;
        QVector<bool> said;
        const QVector<Level> levels = levelsOf(m_doc.storyDoc(body->storyId), false, master.theme, &said);
        QString inner;
        for (int i = 0; i < 9; ++i)
            if (said[i] && (levels[i].bullet || levels[i].marL >= 0)) inner += levelXml(i, levels[i], master.theme, dark, false, true, bodySizes[i], true, &m_labelClamped, &ctx);
        if (!inner.isEmpty()) out.replace(lists[k].at, int(QLatin1String("<a:lstStyle/>").size()), QStringLiteral("<a:lstStyle>") + inner + QStringLiteral("</a:lstStyle>"));
    }
    return out;
}

void Exporter::writeLayout(int i)
{
    const LayoutOut &layout = m_layouts[i];
    const MasterPage &page = *layout.page;
    const QString where = QCoreApplication::translate("PptxExport", "Layout \"%1\"").arg(page.name);
    m_pkg.addRelationship(layout.part, kRelBase + QStringLiteral("slideMaster"), m_masters[layout.master].part);
    const QString type = page.props.value(QStringLiteral("type")).toString();
    const bool custom = !isLayoutType(type);
    QString xml = QStringLiteral("<p:sldLayout%1").arg(kNamespaces);
    if (!custom) xml += QStringLiteral(" type=\"%1\"").arg(type);
    if (!page.showMasterItems) xml += QStringLiteral(" showMasterSp=\"0\"");
    xml += isPreserved(page) ? QStringLiteral(" preserve=\"1\"") : QStringLiteral(" preserve=\"0\"");
    if (custom) xml += QStringLiteral(" userDrawn=\"1\"");
    xml += QStringLiteral("><p:cSld name=\"%1\">").arg(esc(page.name));
    const QString fill = background(page, layout.part, false, where);
    xml += fill + tree(page, layout.part, where, nullptr) + QStringLiteral("</p:cSld>");
    xml += QStringLiteral("<p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sldLayout>");
    xml = withLevelStyles(xml, page, m_masters[layout.master], layout.part);
    add(layout.part, kTypeBase + QStringLiteral("slideLayout+xml"), xml);
}

void Exporter::writeSlide(int i)
{
    const Page &page = *m_doc.pages[i];
    const QString part = QStringLiteral("/ppt/slides/slide%1.xml").arg(i + 1);
    const QString where = QCoreApplication::translate("PptxExport", "Slide %1").arg(i + 1);
    m_pkg.addRelationship(part, kRelBase + QStringLiteral("slideLayout"), m_layouts[m_slideLayout[i]].part);
    if (m_notesNumber[i]) m_pkg.addRelationship(part, kRelBase + QStringLiteral("notesSlide"), QStringLiteral("/ppt/notesSlides/notesSlide%1.xml").arg(m_notesNumber[i]));

    QString xml = QStringLiteral("<p:sld%1").arg(kNamespaces);
    if (!page.showMasterItems) xml += QStringLiteral(" showMasterSp=\"0\"");
    if (page.hidden) xml += QStringLiteral(" show=\"0\"");
    xml += QStringLiteral("><p:cSld>");
    QSet<qint64> frameIds, mediaIds;
    const QString fill = background(page, part, false, where);
    xml += fill + tree(page, part, where, &frameIds, &mediaIds) + QStringLiteral("</p:cSld>");
    xml += QStringLiteral("<p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>");
    // The transition as read when it is still that one (the XML keeps what the show has no form for, a sound
    // included); else as it is now, made from the show's settings.
    const deck::Transition transition = deck::transitionOf(page);
    const QString readXml = page.props.value(QStringLiteral("transitionXml")).toString();
    QString transitionOut = deck::transitionXml(transition);
    if (!readXml.isEmpty() && deck::transitionFromXml(readXml) == transition) {
        QDomDocument dom;
        if (parsesAlone(readXml, &dom) && refersToParts(dom.documentElement())) {
            note(QCoreApplication::translate("PptxExport", "%1: the transition's sound isn't kept; the transition is saved without it.").arg(where));
        } else if (const QString kept = keptSlideXml(page, "transitionXml", QCoreApplication::translate("PptxExport", "transition"), where, frameIds, mediaIds); !kept.isEmpty()) {
            transitionOut = kept;
        }
    }
    xml += transitionOut;
    // The animation, but for the effects of shapes that are gone: the ones on the other shapes stay, as the animation pane writes them.
    int dropped = 0;
    const QString timing = deck::timingForSave(m_doc, page, [&](int shape) { return frameIds.contains(shape); }, &dropped);
    if (dropped > 0) note(QCoreApplication::translate("PptxExport", "%1: animation effects of shapes that are gone were left out.").arg(where));
    xml += withSoundParts(keptSlideXml(page, "timingXml", QCoreApplication::translate("PptxExport", "animation"), where, frameIds, mediaIds, &timing), part);
    xml += QStringLiteral("</p:sld>");
    add(part, kTypeBase + QStringLiteral("slide+xml"), xml);
    writeComments(i, part);
}

// The shapes of a notes page numbered from 4 on (the page's own places are 1, 2, and 3), each number once; a connector's ends follow the shapes they were joined to.
QString withNotesShapeNumbers(const QString &xml)
{
    static const QRegularExpression named(QStringLiteral("(<\\w+:cNvPr\\b[^>]*?\\bid=\")(\\d+)(\")"));
    QHash<QString, QString> mapped;
    QString out;
    qsizetype from = 0;
    int next = 4;
    for (auto it = named.globalMatch(xml); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString fresh = QString::number(next++);
        if (!mapped.contains(m.captured(2))) mapped.insert(m.captured(2), fresh);
        out += xml.mid(from, m.capturedStart(2) - from) + fresh;
        from = m.capturedEnd(2);
    }
    out += xml.mid(from);
    static const QRegularExpression ends(QStringLiteral("(<\\w+:(?:stCxn|endCxn)\\b[^>]*?\\bid=\")(\\d+)(\")"));
    QString done;
    from = 0;
    for (auto it = ends.globalMatch(out); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        done += out.mid(from, m.capturedStart(2) - from) + mapped.value(m.captured(2), m.captured(2));
        from = m.capturedEnd(2);
    }
    return done + out.mid(from);
}

// The shapes a notes page carried when the file was read (its pictures, say), as written then, with their parts under free names and linked from the notes part in the order of their
// ids; the shapes' ids for the links changed to the new ones. Empty if the page has none, or a part is not whole (then said).
QString Exporter::keptNotesShapes(const Page &page, const QString &notesPart)
{
    const QJsonObject kept = page.props.value(notesKeptKey()).toObject();
    if (kept.isEmpty()) return QString();
    const QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
    QVector<QJsonObject> links;
    for (const QJsonValue &l : kept.value(QStringLiteral("links")).toArray()) links << l.toObject();
    bool sound = keptPartsAreWhole(parts);
    for (const QJsonObject &link : std::as_const(links)) sound = sound && (link.value(QStringLiteral("external")).toBool() || parts.contains(link.value(QStringLiteral("target")).toString()));
    QString xml;
    for (const QJsonValue &v : kept.value(QStringLiteral("shapes")).toArray()) {
        QDomDocument dom;
        if (!parsesAlone(v.toString(), &dom)) sound = false;
        xml += v.toString();
    }
    if (!sound) {
        note(QCoreApplication::translate("PptxExport", "Pictures and other shapes on a notes page can't be written, so they were left out."));
        return QString();
    }
    // (a picture goes among the pictures, anything else a chart owns among the charts' parts, whatever place the file had it in)
    QHash<QString, QString> names;
    for (const QString &key : parts.keys()) {
        const bool picture = parts.value(key).toObject().value(QStringLiteral("type")).toString().startsWith(QLatin1String("image/"), Qt::CaseInsensitive);
        names.insert(key, keptPartName(key, picture ? QStringLiteral("/ppt/media/") : QStringLiteral("/ppt/charts/"), picture));
    }
    writeKeptParts(parts, names);
    QHash<QString, QString> renumbered;
    for (const QJsonObject &link : std::as_const(links)) {
        const bool external = link.value(QStringLiteral("external")).toBool();
        const QString target = link.value(QStringLiteral("target")).toString();
        const QString id = m_pkg.addRelationship(notesPart, link.value(QStringLiteral("type")).toString(), external ? target : names.value(target), external);
        if (id != link.value(QStringLiteral("id")).toString()) renumbered.insert(link.value(QStringLiteral("id")).toString(), id);
    }
    return withNotesShapeNumbers(withRenumberedLinks(xml, renumbered));
}

void Exporter::writeNotesSlide(int slide, int number)
{
    const Page &page = *m_doc.pages[slide];
    const QString part = QStringLiteral("/ppt/notesSlides/notesSlide%1.xml").arg(number);
    m_pkg.addRelationship(part, kRelBase + QStringLiteral("notesMaster"), kNotesMasterPart);
    m_pkg.addRelationship(part, kRelBase + QStringLiteral("slide"), QStringLiteral("/ppt/slides/slide%1.xml").arg(slide + 1));
    // The notes are a text body; one with no paragraph at all is not valid, so an empty one is written.
    office::DrawingWriteContext ctx = context(part);
    ctx.notesText = true;
    QByteArray paragraphs = fragment([&](QXmlStreamWriter &w) { office::writeParagraphs(w, m_doc.storyDoc(page.notesStoryId), ctx); });
    if (paragraphs.isEmpty()) paragraphs = "<a:p><a:endParaRPr lang=\"en-US\"/></a:p>";
    const QString carried = keptNotesShapes(page, part);
    QString xml = QStringLiteral("<p:notes%1><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>"
                                 "<p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>"
                                 "<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"Slide Image Placeholder 1\"/><p:cNvSpPr><a:spLocks noGrp=\"1\" noRot=\"1\" noChangeAspect=\"1\"/></p:cNvSpPr>"
                                 "<p:nvPr><p:ph type=\"sldImg\"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp>"
                                 "<p:sp><p:nvSpPr><p:cNvPr id=\"3\" name=\"Notes Placeholder 2\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr>"
                                 "<p:nvPr><p:ph type=\"body\" idx=\"1\"/></p:nvPr></p:nvSpPr><p:spPr/><p:txBody><a:bodyPr/><a:lstStyle/>")
                      .arg(kNamespaces);
    xml += QString::fromUtf8(paragraphs);
    xml += QStringLiteral("</p:txBody></p:sp>") + carried + QStringLiteral("</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:notes>");
    add(part, kTypeBase + QStringLiteral("notesSlide+xml"), xml);
}

// The page's background: its own color, or the theme's.
static QString backgroundXml(const QColor &color)
{
    if (!color.isValid()) return QStringLiteral("<p:bg><p:bgRef idx=\"1001\"><a:schemeClr val=\"bg1\"/></p:bgRef></p:bg>");
    return QStringLiteral("<p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"%1\"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>").arg(color.name().mid(1).toUpper());
}

// The namespace and extension of the handout master's own settings: whether the handouts lie across, and where their slides go (the standard has no place for either).
static const QString kDeckNs = QStringLiteral("http://jeffoffice.com/ns/deck"), kHandoutExtUri = QStringLiteral("{7B0F4F1E-5E7A-4C55-9D3B-2F6E1A9C0D11}");
// The extension in the notes master's slide picture line that keeps the fill the line had while the frame is off.
static const QString kFrameLineExtUri = QStringLiteral("{3D5A1C7E-9B24-4E6F-8A10-5C2E7B9D4F63}");

static QString handoutExtensionXml(const HandoutMaster &m, const HandoutMaster &standard)
{
    if (!m.landscape && m.area == standard.area) return QString();
    return QStringLiteral("<p:extLst><p:ext uri=\"%1\"><jo:handout xmlns:jo=\"%2\" landscape=\"%3\" area=\"%4 %5 %6 %7\"/></p:ext></p:extLst>")
        .arg(kHandoutExtUri, kDeckNs).arg(m.landscape ? 1 : 0).arg(m.area.x(), 0, 'f', 6).arg(m.area.y(), 0, 'f', 6).arg(m.area.width(), 0, 'f', 6).arg(m.area.height(), 0, 'f', 6);
}

// A notes master or handout master the file had, being changed: each change is made in place, and all else stays as it was. A place the master has not is copied from `fresh`, the master as
// it would be written new, when a change needs it.
class MasterEdit {
public:
    MasterEdit(const QByteArray &kept, const QString &fresh) : m_kept(QString::fromUtf8(kept))
    {
        QString why;
        m_ok = office::parseXml(kept, &m_dom, &why) && office::parseXml(fresh.toUtf8(), &m_fresh, &why);
    }
    QDomElement root() const { return m_dom.documentElement(); }
    QDomDocument &dom() { return m_dom; }

    // Which of the header, footer, date, and number are on, and the texts that changed.
    void setChoice(const PrintHeaderFooter &was, const PrintHeaderFooter &now)
    {
        if (!m_ok) return;
        m_changed = true;
        // The hf element: in place, else after the color map.
        QDomElement hf = office::child(root(), kP, QStringLiteral("hf"));
        if (hf.isNull()) {
            hf = m_dom.createElementNS(kP, QStringLiteral("p:hf"));
            const QDomElement after = office::child(root(), kP, QStringLiteral("clrMap"));
            if (after.isNull()) root().appendChild(hf);
            else root().insertAfter(hf, after);
        }
        set(hf, "hdr", now.header ? QStringLiteral("1") : QStringLiteral("0"));
        set(hf, "ftr", now.footer ? QStringLiteral("1") : QStringLiteral("0"));
        set(hf, "dt", now.date ? QStringLiteral("1") : QStringLiteral("0"));
        set(hf, "sldNum", now.pageNumber ? QStringLiteral("1") : QStringLiteral("0"));
        if (now.headerText != was.headerText) setText("hdr", now.headerText, false);
        if (now.footerText != was.footerText) setText("ftr", now.footerText, false);
        if (now.dateText != was.dateText) setText("dt", now.dateText, true);
        // (one turned on that the master has no place for)
        if (now.header && !was.header) placeOf(m_dom, "hdr", true);
        if (now.footer && !was.footer) placeOf(m_dom, "ftr", true);
        if (now.date && !was.date) placeOf(m_dom, "dt", true);
        if (now.pageNumber && !was.pageNumber) placeOf(m_dom, "sldNum", true);
    }

    // Where a place is, in points on the page. `make`: it is made when the master has it not.
    void setPlace(const char *type, const QRectF &rect, bool make)
    {
        if (!m_ok) return;
        const QDomElement sp = placeOf(m_dom, type, make);
        QDomElement props = office::child(sp, kP, QStringLiteral("spPr"));
        if (props.isNull()) return;
        m_changed = true;
        const QRectF own = inGroupsOf(sp, rect);
        QDomElement xfrm = office::child(props, kA, QStringLiteral("xfrm"));
        if (xfrm.isNull()) {
            xfrm = m_dom.createElementNS(kA, QStringLiteral("a:xfrm"));
            props.insertBefore(xfrm, props.firstChild());
        }
        while (!xfrm.firstChild().isNull()) xfrm.removeChild(xfrm.firstChild());
        QDomElement off = m_dom.createElementNS(kA, QStringLiteral("a:off")), ext = m_dom.createElementNS(kA, QStringLiteral("a:ext"));
        set(off, "x", QString::number(office::pointsToEmu(own.x())));
        set(off, "y", QString::number(office::pointsToEmu(own.y())));
        set(ext, "cx", QString::number(office::pointsToEmu(own.width())));
        set(ext, "cy", QString::number(office::pointsToEmu(own.height())));
        xfrm.appendChild(off);
        xfrm.appendChild(ext);
    }

    // Whether a place is in a group (it then stands where the group has it, which is not read).
    bool isGrouped(const char *type) { return m_ok && !groupsOf(placeOf(m_dom, type, false)).isEmpty(); }

    // The line round the slide's picture, on or off: only that line changes, and only its fill: its width, dash, and the like stay. Turned off, the fill it had is kept in the line's own extension
    // list (which other programs pass over), so that turned on again it is the same line; with none kept, the standard's black one.
    void setSlideFrame(bool on)
    {
        if (!m_ok) return;
        QDomElement props = office::child(placeOf(m_dom, "sldImg", true), kP, QStringLiteral("spPr"));
        if (props.isNull()) return;
        m_changed = true;
        QDomElement line = office::child(props, kA, QStringLiteral("ln"));
        if (line.isNull()) {
            QDomDocument piece;
            piece.setContent(QStringLiteral("<r xmlns:a=\"%1\">%2</r>").arg(kA, slideLineXml(on)), QDomDocument::ParseOption::UseNamespaceProcessing);
            const QDomNode made = m_dom.importNode(piece.documentElement().firstChildElement(), true);
            QDomElement before;
            for (const char *n : {"effectLst", "effectDag", "scene3d", "sp3d", "extLst"})
                if (before.isNull()) before = office::child(props, kA, QLatin1String(n));
            if (before.isNull()) props.appendChild(made);
            else props.insertBefore(made, before);
            return;
        }
        static const char *const fills[] = {"noFill", "solidFill", "gradFill", "pattFill"};
        QDomElement fill;
        for (const char *f : fills)
            if (fill.isNull()) fill = office::child(line, kA, QLatin1String(f));
        QDomElement list = office::child(line, kA, QStringLiteral("extLst")), kept;
        for (QDomElement e = list.firstChildElement(); !e.isNull() && kept.isNull(); e = e.nextSiblingElement())
            if (e.localName() == QLatin1String("ext") && e.attribute(QStringLiteral("uri")) == kFrameLineExtUri) kept = e;
        if (!on) {
            if (!fill.isNull() && fill.localName() == QLatin1String("noFill")) return;
            if (!fill.isNull() && kept.isNull()) {
                if (list.isNull()) {
                    list = m_dom.createElementNS(kA, QStringLiteral("a:extLst"));
                    line.appendChild(list);
                }
                kept = m_dom.createElementNS(kA, QStringLiteral("a:ext"));
                set(kept, "uri", kFrameLineExtUri);
                QDomElement holder = m_dom.createElementNS(kDeckNs, QStringLiteral("jo:fill"));
                holder.appendChild(fill.cloneNode(true));
                kept.appendChild(holder);
                list.appendChild(kept);
            }
            QDomElement none = m_dom.createElementNS(kA, QStringLiteral("a:noFill"));
            if (fill.isNull()) line.insertBefore(none, line.firstChild());
            else line.replaceChild(none, fill);
            return;
        }
        if (!fill.isNull() && fill.localName() != QLatin1String("noFill")) return;
        QDomElement back;
        if (!kept.isNull()) {
            const QDomElement holder = office::child(kept, kDeckNs, QStringLiteral("fill"));
            for (QDomElement e = holder.firstChildElement(); !e.isNull() && back.isNull(); e = e.nextSiblingElement())
                for (const char *f : fills)
                    if (e.localName() == QLatin1String(f) && e.localName() != QLatin1String("noFill")) back = e;
            if (!back.isNull()) back = back.cloneNode(true).toElement();
            list.removeChild(kept);
            if (!list.hasChildNodes()) line.removeChild(list);
        }
        if (back.isNull()) {
            QDomDocument piece;
            piece.setContent(QStringLiteral("<r xmlns:a=\"%1\"><a:solidFill><a:prstClr val=\"black\"/></a:solidFill></r>").arg(kA), QDomDocument::ParseOption::UseNamespaceProcessing);
            back = m_dom.importNode(piece.documentElement().firstChildElement(), true).toElement();
            if (!line.hasAttribute(QStringLiteral("w"))) set(line, "w", QStringLiteral("12700"));
        }
        if (fill.isNull()) line.insertBefore(back, line.firstChild());
        else line.replaceChild(back, fill);
    }

    void setBackground(const QColor &color)
    {
        if (!m_ok) return;
        QDomElement slide = office::child(root(), kP, QStringLiteral("cSld"));
        if (slide.isNull()) return;
        m_changed = true;
        QDomDocument piece;
        piece.setContent(QStringLiteral("<r xmlns:p=\"%1\" xmlns:a=\"%2\">%3</r>").arg(kP, kA, backgroundXml(color)), QDomDocument::ParseOption::UseNamespaceProcessing);
        const QDomNode made = m_dom.importNode(piece.documentElement().firstChildElement(), true);
        const QDomElement bg = office::child(slide, kP, QStringLiteral("bg"));
        if (bg.isNull()) slide.insertBefore(made, slide.firstChild());
        else slide.replaceChild(made, bg);
    }

    // The text styles the notes master now has, in the notes style the file has: only what changed of a level (its size, indent, font, or color) is written, on that level, and all else of the
    // style (bullets, spacing, alignment, language, theme colors and fonts, the levels past what is held) stays as it was. A file with no notes style gets the one as it would be written new.
    void setNotesStyle(const QVector<NotesLevel> &was, const QVector<NotesLevel> &now)
    {
        if (!m_ok) return;
        const QDomElement made = office::child(m_fresh.documentElement(), kP, QStringLiteral("notesStyle"));
        if (made.isNull()) return;
        m_changed = true;
        QDomElement style = office::child(root(), kP, QStringLiteral("notesStyle"));
        if (style.isNull()) {
            const QDomNode copy = m_dom.importNode(made, true);
            const QDomElement later = office::child(root(), kP, QStringLiteral("extLst"));
            if (later.isNull()) root().appendChild(copy);
            else root().insertBefore(copy, later);
            return;
        }
        auto at = [](const QVector<NotesLevel> &v, int i) { return i < v.size() ? v[i] : NotesLevel(); };
        for (int i = 0; i < kNotesLevels; ++i) {
            const NotesLevel was1 = at(was, i), now1 = at(now, i);
            if (was1 == now1) continue;
            const QString name = QStringLiteral("lvl%1pPr").arg(i + 1);
            QDomElement lvl = office::child(style, kA, name);
            if (lvl.isNull()) {
                // (a level the file has not: it is the one as written new)
                QDomElement before;
                for (QDomElement c = style.firstChildElement(); c.isNull() == false && before.isNull(); c = c.nextSiblingElement())
                    if (c.localName() == QLatin1String("extLst") || (c.localName().startsWith(QLatin1String("lvl")) && c.localName().mid(3).toInt() > i + 1)) before = c;
                const QDomNode copy = m_dom.importNode(office::child(made, kA, name), true);
                if (before.isNull()) style.appendChild(copy);
                else style.insertBefore(copy, before);
                continue;
            }
            QDomElement run = ensure(lvl, "defRPr", {"extLst"});
            if (now1.size != was1.size) set(run, "sz", QString::number(now1.size > 0 ? qRound(now1.size * 100) : 1200));
            if (now1.indent != was1.indent) set(lvl, "marL", QString::number(now1.indent >= 0 ? office::pointsToEmu(now1.indent) : qint64(457200) * i));
            if (now1.family != was1.family)
                set(ensure(run, "latin", {"ea", "cs", "sym", "hlinkClick", "hlinkMouseOver", "rtl", "extLst"}), "typeface", now1.family.isEmpty() ? QStringLiteral("+mn-lt") : now1.family);
            if (now1.bullet != was1.bullet || now1.bulletFont != was1.bulletFont || now1.numbering != was1.numbering || now1.pictureBullet != was1.pictureBullet
                || (!now1.numbering.isEmpty() && now1.numberStart != was1.numberStart)) {
                // (the bullet's own elements: all that name one go, and the new one stands where the schema puts it, after the bullet's font)
                // (the font follows the text, or is a font of its own: one of the two; a bullet with a character is given its own font)
                for (const char *n : {"buNone", "buAutoNum", "buChar", "buBlip", "buFontTx"}) {
                    if (!now1.bullet.isEmpty() || QLatin1String(n) != QLatin1String("buFontTx"))
                        for (QDomElement old = office::child(lvl, kA, QLatin1String(n)); !old.isNull(); old = office::child(lvl, kA, QLatin1String(n))) lvl.removeChild(old);
                }
                QDomElement mark = m_dom.createElementNS(kA, !now1.numbering.isEmpty() ? QStringLiteral("a:buAutoNum") : now1.bullet.isEmpty() ? QStringLiteral("a:buNone") : QStringLiteral("a:buChar"));
                if (!now1.numbering.isEmpty()) {
                    set(mark, "type", knownNumberingScheme(now1.numbering));
                    if (now1.numberStart > 1) set(mark, "startAt", QString::number(now1.numberStart));
                }
                if (!now1.bullet.isEmpty()) {
                    set(mark, "char", now1.bullet);
                    QDomElement font = ensure(lvl, "buFont", {"buNone", "buAutoNum", "buChar", "buBlip", "tabLst", "defRPr", "extLst"});
                    for (const char *a : {"panose", "pitchFamily", "charset"}) font.removeAttribute(QLatin1String(a));   // (those of a symbol font)
                    set(font, "typeface", now1.bulletFont.isEmpty() ? QStringLiteral("Arial") : now1.bulletFont);
                    if (isSymbolFont(now1.bulletFont)) {
                        set(font, "pitchFamily", QStringLiteral("2"));
                        set(font, "charset", QStringLiteral("2"));
                    }
                }
                QDomElement before;
                for (const char *n : {"tabLst", "defRPr", "extLst"})
                    if (before.isNull()) before = office::child(lvl, kA, QLatin1String(n));
                if (before.isNull()) lvl.appendChild(mark);
                else lvl.insertBefore(mark, before);
            }
            if (now1.color.isValid() != was1.color.isValid() || (now1.color.isValid() && now1.color.rgb() != was1.color.rgb())) {
                static const char *const fills[] = {"noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill"};
                for (const char *f : fills)
                    if (const QDomElement old = office::child(run, kA, QLatin1String(f)); !old.isNull()) run.removeChild(old);
                QDomElement fill = m_dom.createElementNS(kA, QStringLiteral("a:solidFill"));
                QDomElement color = m_dom.createElementNS(kA, now1.color.isValid() ? QStringLiteral("a:srgbClr") : QStringLiteral("a:schemeClr"));
                set(color, "val", now1.color.isValid() ? now1.color.name().mid(1).toUpper() : QStringLiteral("tx1"));
                fill.appendChild(color);
                QDomElement before;
                for (const char *n : {"effectLst", "effectDag", "highlight", "uLnTx", "uLn", "uFillTx", "uFill", "latin", "ea", "cs", "sym", "hlinkClick", "hlinkMouseOver", "rtl", "extLst"})
                    if (before.isNull()) before = office::child(run, kA, QLatin1String(n));
                if (before.isNull()) run.appendChild(fill);
                else run.insertBefore(fill, before);
            }
        }
    }

    void changed() { m_changed = m_ok; }
    bool isChanged() const { return m_changed; }

    // The master now, without an XML declaration (the part is written with one of its own); as it was read when nothing changed.
    QString xml() const
    {
        QString out = m_kept;
        if (m_changed) {
            out = office::standaloneXml(root());
            // (only the declarations an element or attribute uses are written, and one may be named in a value: mc:Ignorable="x", Requires="x")
            static const QRegularExpression rootTag(QStringLiteral("<[A-Za-z_][^>]*>")), declared(QStringLiteral("\\sxmlns:([\\w.-]+)=(\"[^\"]*\"|'[^']*')"));
            const QString had = rootTag.match(m_kept).captured(0), has = rootTag.match(out).captured(0);
            QString missing;
            for (auto it = declared.globalMatch(had); it.hasNext();) {
                const QRegularExpressionMatch m = it.next();
                if (!has.contains(QStringLiteral(" xmlns:%1=").arg(m.captured(1)))) missing += m.captured(0);
            }
            const qsizetype at = out.indexOf(QRegularExpression(QStringLiteral("[\\s/>]")), 1);
            out.insert(at, missing);
        }
        if (out.startsWith(QChar(0xFEFF))) out.remove(0, 1);
        if (out.startsWith(QLatin1String("<?xml"))) out = out.mid(out.indexOf(QLatin1String("?>")) + 2).trimmed();
        return out;
    }

private:
    // The child `name` of an element, made when it has none: before the first of the children `later`, which come after it, else last.
    QDomElement ensure(QDomElement parent, const char *name, const std::initializer_list<const char *> &later)
    {
        if (QDomElement had = office::child(parent, kA, QLatin1String(name)); !had.isNull()) return had;
        QDomElement made = m_dom.createElementNS(kA, QStringLiteral("a:") + QLatin1String(name)), before;
        for (const char *n : later)
            if (before.isNull()) before = office::child(parent, kA, QLatin1String(n));
        if (before.isNull()) parent.appendChild(made);
        else parent.insertBefore(made, before);
        return made;
    }
    // (one set without its namespace has no local name, and would be written without a name)
    static void set(QDomElement e, const char *name, const QString &value)
    {
        e.removeAttribute(QLatin1String(name));   // (one that was read is not found by the next line, and would be there twice)
        e.setAttributeNS(QString(), QLatin1String(name), value);
    }

    // The groups a shape is in, the outermost first.
    static QVector<QDomElement> groupsOf(const QDomElement &sp)
    {
        QVector<QDomElement> out;
        for (QDomElement e = sp.parentNode().toElement(); !e.isNull(); e = e.parentNode().toElement())
            if (e.localName() == QLatin1String("grpSp")) out.prepend(e);
        return out;
    }
    // A rectangle of the page as a shape in groups has it: each group maps a space of its own (chOff, chExt) on the place it has (off, ext).
    static QRectF inGroupsOf(const QDomElement &sp, QRectF r)
    {
        for (const QDomElement &group : groupsOf(sp)) {
            const QDomElement xfrm = office::child(office::child(group, kP, QStringLiteral("grpSpPr")), kA, QStringLiteral("xfrm"));
            auto pair = [&](const char *name, const char *a, const char *b) {
                const QDomElement e = office::child(xfrm, kA, QLatin1String(name));
                return QPointF(office::emuToPoints(office::parseInt(e.attribute(QLatin1String(a)))), office::emuToPoints(office::parseInt(e.attribute(QLatin1String(b)))));
            };
            const QPointF off = pair("off", "x", "y"), ext = pair("ext", "cx", "cy"), childOff = pair("chOff", "x", "y"), childExt = pair("chExt", "cx", "cy");
            if (ext.x() <= 0 || ext.y() <= 0 || childExt.x() <= 0 || childExt.y() <= 0) continue;   // (a group with no size maps nothing)
            const double sx = childExt.x() / ext.x(), sy = childExt.y() / ext.y();
            r = QRectF(childOff.x() + (r.x() - off.x()) * sx, childOff.y() + (r.y() - off.y()) * sy, r.width() * sx, r.height() * sy);
        }
        return r;
    }

    // The first shape that is the place `type`.
    QDomElement placeOf(QDomDocument &dom, const char *type, bool make)
    {
        const QDomNodeList shapes = dom.elementsByTagNameNS(kP, QStringLiteral("sp"));
        for (int i = 0; i < shapes.size(); ++i) {
            const QDomElement sp = shapes.at(i).toElement();
            const QDomNodeList phs = sp.elementsByTagNameNS(kP, QStringLiteral("ph"));
            if (!phs.isEmpty() && phs.at(0).toElement().attribute(QStringLiteral("type")) == QLatin1String(type)) return sp;
        }
        if (!make) return {};
        const QDomElement model = placeOf(m_fresh, type, false);
        QDomElement tree = office::child(office::child(root(), kP, QStringLiteral("cSld")), kP, QStringLiteral("spTree"));
        if (model.isNull() || tree.isNull()) return {};
        qint64 last = 0;
        for (const QDomNodeList named = m_dom.elementsByTagNameNS(kP, QStringLiteral("cNvPr")); const QDomNode &n : listOf(named)) last = std::max(last, office::parseInt(n.toElement().attribute(QStringLiteral("id"))));
        QDomElement made = m_dom.importNode(model, true).toElement();
        const QDomNodeList own = made.elementsByTagNameNS(kP, QStringLiteral("cNvPr"));
        if (!own.isEmpty()) set(own.at(0).toElement(), "id", QString::number(last + 1));
        const QDomElement extensions = office::child(tree, kP, QStringLiteral("extLst"));
        if (extensions.isNull()) tree.appendChild(made);
        else tree.insertBefore(made, extensions);
        m_changed = true;
        return made;
    }
    static QList<QDomNode> listOf(const QDomNodeList &nodes)
    {
        QList<QDomNode> out;
        for (int i = 0; i < nodes.size(); ++i) out << nodes.at(i);
        return out;
    }

    // The words of a place: one paragraph, with the look its first words had. An empty date is the one that updates.
    void setText(const char *type, const QString &text, bool isDate)
    {
        QDomElement sp = placeOf(m_dom, type, !text.isEmpty());
        if (sp.isNull()) return;
        QDomElement body = office::child(sp, kP, QStringLiteral("txBody"));
        if (body.isNull()) {
            body = m_dom.importNode(office::child(placeOf(m_fresh, type, false), kP, QStringLiteral("txBody")), true).toElement();
            if (body.isNull()) return;
            const QDomElement extensions = office::child(sp, kP, QStringLiteral("extLst"));
            if (extensions.isNull()) sp.appendChild(body);
            else sp.insertBefore(body, extensions);
        }
        const QVector<QDomElement> paragraphs = office::children(body, kA, QStringLiteral("p"));
        QDomElement look, paragraphLook;
        if (!paragraphs.isEmpty()) paragraphLook = office::child(paragraphs.first(), kA, QStringLiteral("pPr")).cloneNode(true).toElement();
        for (const QDomElement &p : paragraphs)
            for (const QDomElement &run : office::children(p))
                if (look.isNull()) look = office::child(run, kA, QStringLiteral("rPr")).cloneNode(true).toElement();
        for (const QDomElement &p : paragraphs) body.removeChild(p);
        if (look.isNull()) {
            look = m_dom.createElementNS(kA, QStringLiteral("a:rPr"));
            set(look, "lang", QStringLiteral("en-US"));
        }
        QDomElement p = m_dom.createElementNS(kA, QStringLiteral("a:p"));
        if (!paragraphLook.isNull()) p.appendChild(paragraphLook);
        if (text.isEmpty() && !isDate) {
            p.appendChild(m_dom.createElementNS(kA, QStringLiteral("a:endParaRPr")));
        } else {
            QDomElement run = m_dom.createElementNS(kA, text.isEmpty() ? QStringLiteral("a:fld") : QStringLiteral("a:r")), t = m_dom.createElementNS(kA, QStringLiteral("a:t"));
            if (text.isEmpty()) {
                set(run, "id", QStringLiteral("{9A1B2C3D-0000-4000-8000-000000000004}"));
                set(run, "type", QStringLiteral("datetimeFigureOut"));
            }
            t.appendChild(m_dom.createTextNode(text.isEmpty() ? QDate::currentDate().toString(Qt::ISODate) : text));
            run.appendChild(look);
            run.appendChild(t);
            p.appendChild(run);
        }
        body.appendChild(p);
    }

    static inline const QString kP = QString(office::ns::P), kA = QString(office::ns::A);
    QString m_kept;
    QDomDocument m_dom, m_fresh;
    bool m_ok = false, m_changed = false;
};

// The size kept with the layout of a master when it was read; `now` when there is none.
static QSizeF keptSize(const QJsonObject &layout, const char *key, const QSizeF &now)
{
    const QJsonArray a = layout.value(QLatin1String(key)).toArray();
    return a.size() == 2 ? QSizeF(a[0].toDouble(), a[1].toDouble()) : now;
}
static bool sameSize(const QSizeF &a, const QSizeF &b) { return std::abs(a.width() - b.width()) < 0.01 && std::abs(a.height() - b.height()) < 0.01; }
static bool sameBackground(const QColor &a, const QColor &b) { return a.isValid() == b.isValid() && (!a.isValid() || a.rgb() == b.rgb()); }

// The settings of our own in a handout master the file had: the extension is replaced where there, else made (the extension list is the last child).
static void setHandoutExtension(MasterEdit *edit, const HandoutMaster &now, const HandoutMaster &standard)
{
    QDomElement root = edit->root();
    if (root.isNull()) return;
    edit->changed();
    const QString pns = QString(office::ns::P);
    QDomElement list = office::child(root, pns, QStringLiteral("extLst"));
    if (list.isNull()) {
        list = edit->dom().createElementNS(pns, QStringLiteral("p:extLst"));
        root.appendChild(list);
    }
    for (const QDomElement &ext : office::children(list))
        if (ext.attribute(QStringLiteral("uri")) == kHandoutExtUri) list.removeChild(ext);
    if (const QString extXml = handoutExtensionXml(now, standard); !extXml.isEmpty()) {
        QDomDocument piece;
        piece.setContent(QStringLiteral("<r xmlns:p=\"%1\">%2</r>").arg(pns, extXml), QDomDocument::ParseOption::UseNamespaceProcessing);
        list.appendChild(edit->dom().importNode(piece.documentElement().firstChildElement().firstChildElement(), true));
    }
    if (list.firstChildElement().isNull()) root.removeChild(list);
}

static QSet<QString> linkIds(const QJsonArray &links)
{
    QSet<QString> ids;
    for (const QJsonValue &v : links) ids.insert(v.toObject().value(QStringLiteral("id")).toString());
    return ids;
}

// The master the file had, to be written back; empty when there is none, or when it names a link that was not kept with it (it is written new then: with a link that leads nowhere the file would be damaged).
QByteArray Exporter::masterToKeep(PrintedPages pages) const
{
    const QByteArray kept = keptMaster(m_doc, pages);
    return kept.isEmpty() || !partLinksAreThere(kept, linkIds(keptMasterParts(m_doc, pages).value(QStringLiteral("links")).toArray())) ? QByteArray() : kept;
}

// A master of the file is written to the byte when nothing in it was changed.
void Exporter::addMaster(const QString &part, const QString &type, const QString &xml, const QByteArray &asRead)
{
    if (asRead.isEmpty()) {
        add(part, type, xml);
        return;
    }
    scanFonts(part, asRead);
    m_pkg.addPart(part, asRead, type);
}

// The links a master of the file had, with the same ids, and the parts they lead to (its own theme, its pictures), under a free name where theirs is taken. Whether it has a theme.
bool Exporter::writeMasterParts(const QString &master, PrintedPages pages)
{
    if (masterToKeep(pages).isEmpty()) return false;
    const QJsonObject kept = keptMasterParts(m_doc, pages);
    QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
    QJsonArray links = kept.value(QStringLiteral("links")).toArray();
    // The presentation's own theme is written as it is now, and so is one that came without the pictures it names (a presentation saved up to version 0.61 kept a handout master's theme without them).
    for (int i = int(links.size()) - 1; i >= 0; --i) {
        const QJsonObject o = links[i].toObject();
        const QString target = o.value(QStringLiteral("target")).toString();
        if (!o.value(QStringLiteral("type")).toString().endsWith(QLatin1String("/theme")) || !parts.contains(target)) continue;
        const QJsonObject theme = parts.value(target).toObject();
        if (kept.value(QStringLiteral("deckTheme")).toBool() || !partLinksAreThere(QByteArray::fromBase64(theme.value(QStringLiteral("data")).toString().toLatin1()), linkIds(theme.value(QStringLiteral("rels")).toArray()))) {
            parts.remove(target);
            links.removeAt(i);
        }
    }
    // (the theme takes the name set aside for the theme of this master)
    QHash<QString, QString> names;
    QSet<QString> taken{m_notesThemePart.toLower(), m_handoutThemePart.toLower()};
    for (const QJsonValue &v : std::as_const(links))
        if (const QJsonObject o = v.toObject(); names.isEmpty() && o.value(QStringLiteral("type")).toString().endsWith(QLatin1String("/theme")) && parts.contains(o.value(QStringLiteral("target")).toString()))
            names.insert(o.value(QStringLiteral("target")).toString(), pages == PrintedPages::Notes ? m_notesThemePart : m_handoutThemePart);
    for (const QString &key : parts.keys()) {
        if (names.contains(key)) continue;
        const qsizetype dot = key.lastIndexOf(QLatin1Char('.'));
        QString name = key;
        for (int n = 2; taken.contains(name.toLower()) || m_keptNames.contains(name.toLower()) || m_pkg.hasPart(name); ++n)
            name = (dot > 0 ? key.left(dot) : key) + QStringLiteral("-h%1").arg(n) + (dot > 0 ? key.mid(dot) : QString());
        taken.insert(name.toLower());
        names.insert(key, name);
    }
    writeKeptParts(parts, names, nullptr, kAllAsRead);
    bool hasTheme = false;
    for (const QJsonValue &v : std::as_const(links)) {
        const QJsonObject o = v.toObject();
        const QString type = o.value(QStringLiteral("type")).toString(), target = o.value(QStringLiteral("target")).toString();
        const bool external = o.value(QStringLiteral("external")).toBool();
        m_pkg.addRelationshipWithId(master, o.value(QStringLiteral("id")).toString(), type, external ? target : names.value(target), external);
        hasTheme |= type.endsWith(QLatin1String("/theme"));
    }
    return hasTheme;
}

// The hf element of a notes master or handout master: which of its header, footer, date, and number are on.
static QString hfElement(const PrintHeaderFooter &hf)
{
    return QStringLiteral("<p:hf hdr=\"%1\" ftr=\"%2\" dt=\"%3\" sldNum=\"%4\"/>").arg(hf.header ? 1 : 0).arg(hf.footer ? 1 : 0).arg(hf.date ? 1 : 0).arg(hf.pageNumber ? 1 : 0);
}

void Exporter::writeNotesMaster()
{
    if (!writeMasterParts(kNotesMasterPart, PrintedPages::Notes)) {
        m_pkg.addRelationship(kNotesMasterPart, kRelBase + QStringLiteral("theme"), m_notesThemePart);
        m_pkg.addPart(m_notesThemePart, withStandardFontNames(m_themeXml), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));
    }
    // The places on the notes page, in the standard's proportions for the page's size.
    const qint64 nw = office::pointsToEmu(m_notesSize.width()), nh = office::pointsToEmu(m_notesSize.height());
    auto x = [&](qint64 v) { return v * nw / kNotesWidth; };
    auto y = [&](qint64 v) { return v * nh / kNotesHeight; };
    const QSizeF slide = m_doc.pageSize();
    const qint64 imageW = x(5486400), imageH = slide.width() > 0 ? qint64(imageW * slide.height() / slide.width()) : y(3086100);
    auto place = [&](qint64 px, qint64 py, qint64 cx, qint64 cy) {
        return QStringLiteral("<a:xfrm><a:off x=\"%1\" y=\"%2\"/><a:ext cx=\"%3\" cy=\"%4\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>").arg(px).arg(py).arg(cx).arg(cy);
    };
    // The places: the standard's proportions, or the layout the presentation has (the master's fractions of the page).
    struct Box {
        qint64 x, y, cx, cy;
    };
    Box stdImage{x(685800), y(1143000), imageW, imageH}, stdBody{x(685800), y(4400550), x(5486400), y(3600450)}, stdHeader{0, 0, x(2971800), y(458788)}, stdDate{x(3884613), 0, x(2971800), y(458788)},
        stdFooter{0, y(8685213), x(2971800), y(458788)}, stdNumber{x(3884613), y(8685213), x(2971800), y(458788)};
    const bool own = hasNotesMaster(m_doc);
    const NotesMaster layout = notesMasterOf(m_doc, m_notesSize);
    const NotesPageGeometry geo = notesPageGeometry(layout, m_notesSize, slide);
    auto boxOf = [&](const QRectF &r, const Box &standard) { return own ? Box{office::pointsToEmu(r.x()), office::pointsToEmu(r.y()), office::pointsToEmu(r.width()), office::pointsToEmu(r.height())} : standard; };
    const Box boxImage = boxOf(geo.slideImage, stdImage), boxBody = boxOf(geo.body, stdBody), boxHeader = boxOf(geo.header, stdHeader), boxDate = boxOf(geo.date, stdDate),
              boxFooter = boxOf(geo.footer, stdFooter), boxNumber = boxOf(geo.number, stdNumber);
    auto small = [&](int id, const QString &name, const QString &ph, const Box &b, const QString &align, const QString &anchor, const QString &text) {
        return QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"%2\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph %3/></p:nvPr></p:nvSpPr><p:spPr>%4</p:spPr>"
                              "<p:txBody><a:bodyPr vert=\"horz\" lIns=\"91440\" tIns=\"45720\" rIns=\"91440\" bIns=\"45720\" rtlCol=\"0\"%5/><a:lstStyle><a:lvl1pPr algn=\"%6\"><a:defRPr sz=\"1200\"/></a:lvl1pPr></a:lstStyle>"
                              "%7</p:txBody></p:sp>")
            .arg(id).arg(name, ph, place(b.x, b.y, b.cx, b.cy), anchor.isEmpty() ? QString() : QStringLiteral(" anchor=\"%1\"").arg(anchor), align, text);
    };
    // The header and footer the presentation chose for its notes pages: their texts sit in the master's own places, and the hf element says which are on. With no choice, the texts are
    // those the file's own notes master had, and there is no hf element.
    const bool chose = hasPrintHeaderFooter(m_doc, PrintedPages::Notes);
    const PrintHeaderFooter hf = printHeaderFooter(m_doc, PrintedPages::Notes);
    auto typed = [](const QString &text) {
        return text.isEmpty() ? QStringLiteral("<a:p><a:endParaRPr lang=\"en-US\"/></a:p>") : QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\"/><a:t>%1</a:t></a:r></a:p>").arg(esc(text));
    };
    const QString empty = typed(hf.headerText);
    const QString footerParagraph = typed(hf.footerText);
    const QString number = QStringLiteral("<a:p><a:fld id=\"{9A1B2C3D-0000-4000-8000-000000000001}\" type=\"slidenum\"><a:rPr lang=\"en-US\"/><a:t>\u2039#\u203A</a:t></a:fld><a:endParaRPr lang=\"en-US\"/></a:p>");
    const QString date = QStringLiteral("<a:p><a:fld id=\"{9A1B2C3D-0000-4000-8000-000000000002}\" type=\"datetimeFigureOut\"><a:rPr lang=\"en-US\"/><a:t>%1</a:t></a:fld><a:endParaRPr lang=\"en-US\"/></a:p>")
                             .arg(esc(m_doc.props.modified.date().toString(Qt::ISODate)));
    const QString dateParagraph = hf.dateText.isEmpty() ? date : typed(hf.dateText);
    static const char *const samples[5] = {"Notes text: change its look here", "Level 2 text", "Level 3 text", "Level 4 text", "Level 5 text"};
    QString texts;
    for (int level = 0; level < 5; ++level)
        texts += QStringLiteral("<a:p><a:pPr lvl=\"%1\"/><a:r><a:rPr lang=\"en-US\"/><a:t>%2</a:t></a:r></a:p>").arg(level).arg(QLatin1String(samples[level]));

    QString xml = QStringLiteral("<p:notesMaster%1><p:cSld>").arg(kNamespaces) + backgroundXml(own ? layout.background : QColor()) + QStringLiteral("<p:spTree>"
                                 "<p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>"
                                 "<p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>");
    xml += small(2, QStringLiteral("Header Placeholder 1"), QStringLiteral("type=\"hdr\" sz=\"quarter\""), boxHeader, QStringLiteral("l"), QString(), empty);
    xml += small(3, QStringLiteral("Date Placeholder 2"), QStringLiteral("type=\"dt\" idx=\"1\""), boxDate, QStringLiteral("r"), QString(), dateParagraph);
    xml += QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"4\" name=\"Slide Image Placeholder 3\"/><p:cNvSpPr><a:spLocks noGrp=\"1\" noRot=\"1\" noChangeAspect=\"1\"/></p:cNvSpPr>"
                          "<p:nvPr><p:ph type=\"sldImg\" idx=\"2\"/></p:nvPr></p:nvSpPr><p:spPr>%1<a:noFill/>%2</p:spPr></p:sp>")
               .arg(place(boxImage.x, boxImage.y, boxImage.cx, boxImage.cy), slideLineXml(!own || layout.frame));
    xml += QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"5\" name=\"Notes Placeholder 4\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph type=\"body\" sz=\"quarter\" idx=\"3\"/></p:nvPr></p:nvSpPr>"
                          "<p:spPr>%1</p:spPr><p:txBody><a:bodyPr vert=\"horz\" lIns=\"91440\" tIns=\"45720\" rIns=\"91440\" bIns=\"45720\" rtlCol=\"0\"/><a:lstStyle/>%2</p:txBody></p:sp>")
               .arg(place(boxBody.x, boxBody.y, boxBody.cx, boxBody.cy), texts);
    xml += small(6, QStringLiteral("Footer Placeholder 5"), QStringLiteral("type=\"ftr\" sz=\"quarter\" idx=\"4\""), boxFooter, QStringLiteral("l"), QStringLiteral("b"), footerParagraph);
    xml += small(7, QStringLiteral("Slide Number Placeholder 6"), QStringLiteral("type=\"sldNum\" sz=\"quarter\" idx=\"5\""), boxNumber, QStringLiteral("r"), QStringLiteral("b"), number);
    xml += QStringLiteral("</p:spTree></p:cSld><p:clrMap bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" "
                          "accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/>");
    if (chose) xml += hfElement(hf);
    xml += QStringLiteral("<p:notesStyle>");
    for (int i = 0; i < 9; ++i) {
        const NotesLevel level = own && i < layout.levels.size() ? layout.levels[i] : NotesLevel();
        const QColor shown = shownColor(level);   // (a theme color the file named is written as the color it has, where the file's own style is not kept)
        // (a color of the theme goes as the reference the file had, with what it did to the color, while the level has no color of its own)
        const QString reference = !level.color.isValid() && level.themeColor.isValid() ? themeColorXml(level.themeColorRef) : QString();
        const QString color = !reference.isEmpty() ? reference : shown.isValid() ? QStringLiteral("<a:srgbClr val=\"%1\"/>").arg(shown.name().mid(1).toUpper()) : QStringLiteral("<a:schemeClr val=\"tx1\"/>");
        const QString face = level.family.isEmpty() ? (level.themeFont == QLatin1String("major") ? QStringLiteral("+mj-lt") : QStringLiteral("+mn-lt")) : esc(level.family);
        xml += QStringLiteral("<a:lvl%1pPr marL=\"%2\" algn=\"l\" defTabSz=\"914400\" rtl=\"0\" eaLnBrk=\"1\" latinLnBrk=\"0\" hangingPunct=\"1\"><a:defRPr sz=\"%3\" kern=\"1200\">"
                              "<a:solidFill>%4</a:solidFill><a:latin typeface=\"%5\"/><a:ea typeface=\"+mn-ea\"/><a:cs typeface=\"+mn-cs\"/></a:defRPr></a:lvl%1pPr>")
                   .arg(i + 1).arg(level.indent >= 0 ? office::pointsToEmu(level.indent) : qint64(457200) * i).arg(level.size > 0 ? qRound(level.size * 100) : 1200).arg(color, face);
        if (!level.numbering.isEmpty()) {
            xml.insert(xml.lastIndexOf(QLatin1String("<a:defRPr")), QStringLiteral("<a:buAutoNum type=\"%1\"%2/>").arg(knownNumberingScheme(level.numbering), level.numberStart > 1 ? QStringLiteral(" startAt=\"%1\"").arg(level.numberStart) : QString()));
        } else if (!level.bullet.isEmpty()) {
            const QString font = level.bulletFont.isEmpty() ? QStringLiteral("Arial") : esc(level.bulletFont);
            xml.insert(xml.lastIndexOf(QLatin1String("<a:defRPr")), QStringLiteral("<a:buFont typeface=\"%1\"%2/><a:buChar char=\"%3\"/>").arg(font, isSymbolFont(level.bulletFont) ? QStringLiteral(" pitchFamily=\"2\" charset=\"2\"") : QString(), esc(level.bullet)));
        }
    }
    xml += QStringLiteral("</p:notesStyle></p:notesMaster>");
    // (a picture bullet's picture is a part of the file's own master, which is not kept here: the level is written without it, and the person is told)
    if (own && masterToKeep(PrintedPages::Notes).isEmpty() && std::any_of(layout.levels.cbegin(), layout.levels.cend(), [](const NotesLevel &l) { return l.pictureBullet; }))
        note(QCoreApplication::translate("PptxExport", "The picture bullets of the notes master can't be saved with it here, so the levels that had them are saved without a bullet."));
    // The master the file had is written back as it was, with only what changed since changed in it.
    QByteArray asRead;
    if (const QByteArray kept = masterToKeep(PrintedPages::Notes); !kept.isEmpty()) {
        MasterEdit edit(kept, xml);
        if (masterEdited(m_doc, PrintedPages::Notes)) edit.setChoice(masterRead(m_doc, PrintedPages::Notes), hf);
        const QJsonObject read = keptMasterLayout(m_doc, PrintedPages::Notes);
        const NotesMaster was = notesMasterFromJson(read, layout), now = own ? layout : was;
        // (the places are kept as shares of the page: on a page of another size, each is put where its share is)
        const bool pageChanged = !sameSize(keptSize(read, "page", m_notesSize), m_notesSize), slideChanged = !sameSize(keptSize(read, "slide", slide), slide);
        const NotesPageGeometry places = notesPageGeometry(now, m_notesSize, slide);
        const std::tuple<NotesPart, const char *, QRectF> each[] = {{NotesPart::Header, "hdr", places.header}, {NotesPart::Date, "dt", places.date}, {NotesPart::SlideImage, "sldImg", places.slideImage},
                                                                    {NotesPart::Body, "body", places.body}, {NotesPart::Footer, "ftr", places.footer}, {NotesPart::Number, "sldNum", places.number}};
        for (const auto &[part, type, rect] : each) {
            const bool moved = now.part(part) != was.part(part);
            if (moved || ((pageChanged || (slideChanged && part == NotesPart::SlideImage)) && !edit.isGrouped(type))) edit.setPlace(type, rect, moved);
        }
        if (!sameBackground(now.background, was.background)) edit.setBackground(now.background);
        if (now.frame != was.frame) edit.setSlideFrame(now.frame);
        if (own && now.levels != was.levels) edit.setNotesStyle(was.levels, now.levels);
        if (!edit.isChanged()) asRead = kept;
        xml = edit.xml();
    }
    addMaster(kNotesMasterPart, kTypeBase + QStringLiteral("notesMaster+xml"), xml, asRead);
}

// The handout master: only where the presentation chose the header and footer of its handouts (the places are the standard's, for a page of the notes' size).
void Exporter::writeHandoutMaster()
{
    if (m_handoutMasterRel.isEmpty()) return;
    // (a master the file had keeps all it had)
    if (!writeMasterParts(kHandoutMasterPart, PrintedPages::Handouts)) {
        m_pkg.addRelationship(kHandoutMasterPart, kRelBase + QStringLiteral("theme"), m_handoutThemePart);
        m_pkg.addPart(m_handoutThemePart, withStandardFontNames(m_themeXml), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));
    }
    const PrintHeaderFooter hf = printHeaderFooter(m_doc, PrintedPages::Handouts);
    const bool own = hasHandoutMaster(m_doc);
    const HandoutMaster layout = handoutMasterOf(m_doc, m_notesSize);
    auto typed = [](const QString &text) {
        return text.isEmpty() ? QStringLiteral("<a:p><a:endParaRPr lang=\"en-US\"/></a:p>") : QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\"/><a:t>%1</a:t></a:r></a:p>").arg(esc(text));
    };
    const QString number = QStringLiteral("<a:p><a:fld id=\"{9A1B2C3D-0000-4000-8000-000000000003}\" type=\"slidenum\"><a:rPr lang=\"en-US\"/><a:t>\u2039#\u203A</a:t></a:fld><a:endParaRPr lang=\"en-US\"/></a:p>");
    const QString date = QStringLiteral("<a:p><a:fld id=\"{9A1B2C3D-0000-4000-8000-000000000004}\" type=\"datetimeFigureOut\"><a:rPr lang=\"en-US\"/><a:t>%1</a:t></a:fld><a:endParaRPr lang=\"en-US\"/></a:p>")
                             .arg(esc(m_doc.props.modified.date().toString(Qt::ISODate)));
    auto place = [&](int id, const QString &name, const QString &ph, const QRectF &box, const QString &align, const QString &anchor, const QString &text) {
        return QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"%2\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph %3/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"%4\" y=\"%5\"/>"
                              "<a:ext cx=\"%6\" cy=\"%7\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr><p:txBody><a:bodyPr vert=\"horz\" lIns=\"91440\" tIns=\"45720\" rIns=\"91440\" bIns=\"45720\" rtlCol=\"0\"%8/>"
                              "<a:lstStyle><a:lvl1pPr algn=\"%9\"><a:defRPr sz=\"1200\"/></a:lvl1pPr></a:lstStyle>%10</p:txBody></p:sp>")
            .arg(id).arg(name, ph).arg(office::pointsToEmu(box.x())).arg(office::pointsToEmu(box.y())).arg(office::pointsToEmu(box.width())).arg(office::pointsToEmu(box.height())).arg(anchor.isEmpty() ? QString() : QStringLiteral(" anchor=\"%1\"").arg(anchor), align, text);
    };
    QString xml = QStringLiteral("<p:handoutMaster%1><p:cSld>").arg(kNamespaces) + backgroundXml(own ? layout.background : QColor()) + QStringLiteral("<p:spTree>"
                                 "<p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>"
                                 "<p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>");
    // (the standard's places, or the layout the presentation has)
    const QSizeF notes = m_notesSize;
    const double sw = notes.width() / kNotesWidth * 12700, sh = notes.height() / kNotesHeight * 12700;
    auto standard = [&](qint64 x, qint64 y) { return QRectF(x * sw / 12700 * 1.0, y * sh / 12700 * 1.0, 2971800 * sw / 12700, 458788 * sh / 12700); };
    auto rect = [&](const QRectF &fraction, const QRectF &standardPlace) { return own ? QRectF(fraction.x() * notes.width(), fraction.y() * notes.height(), fraction.width() * notes.width(), fraction.height() * notes.height()) : standardPlace; };
    xml += place(2, QStringLiteral("Header Placeholder 1"), QStringLiteral("type=\"hdr\" sz=\"quarter\""), rect(layout.header, standard(0, 0)), QStringLiteral("l"), QString(), typed(hf.headerText));
    xml += place(3, QStringLiteral("Date Placeholder 2"), QStringLiteral("type=\"dt\" sz=\"quarter\" idx=\"1\""), rect(layout.date, standard(3884613, 0)), QStringLiteral("r"), QString(), hf.dateText.isEmpty() ? date : typed(hf.dateText));
    xml += place(4, QStringLiteral("Footer Placeholder 3"), QStringLiteral("type=\"ftr\" sz=\"quarter\" idx=\"2\""), rect(layout.footer, standard(0, 8685213)), QStringLiteral("l"), QStringLiteral("b"), typed(hf.footerText));
    xml += place(5, QStringLiteral("Slide Number Placeholder 4"), QStringLiteral("type=\"sldNum\" sz=\"quarter\" idx=\"3\""), rect(layout.number, standard(3884613, 8685213)), QStringLiteral("r"), QStringLiteral("b"), number);
    xml += QStringLiteral("</p:spTree></p:cSld><p:clrMap bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" "
                          "accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/>");
    xml += hfElement(hf);
    if (own) xml += handoutExtensionXml(layout, defaultHandoutMaster(notes));
    xml += QStringLiteral("</p:handoutMaster>");
    // The master the file had is written back as it was, with only what changed since changed in it.
    QByteArray asRead;
    if (const QByteArray kept = masterToKeep(PrintedPages::Handouts); !kept.isEmpty()) {
        MasterEdit edit(kept, xml);
        if (masterEdited(m_doc, PrintedPages::Handouts)) edit.setChoice(masterRead(m_doc, PrintedPages::Handouts), hf);
        const QJsonObject read = keptMasterLayout(m_doc, PrintedPages::Handouts);
        const HandoutMaster was = handoutMasterFromJson(read, defaultHandoutMaster(notes)), now = own ? layout : was;
        const bool pageChanged = !sameSize(keptSize(read, "page", notes), notes);
        for (const auto &[part, type] : {std::pair{HandoutPart::Header, "hdr"}, std::pair{HandoutPart::Date, "dt"}, std::pair{HandoutPart::Footer, "ftr"}, std::pair{HandoutPart::Number, "sldNum"}}) {
            const bool moved = now.part(part) != was.part(part);
            if (moved || (pageChanged && !edit.isGrouped(type))) {
                const QRectF &f = now.part(part);
                edit.setPlace(type, QRectF(f.x() * notes.width(), f.y() * notes.height(), f.width() * notes.width(), f.height() * notes.height()), moved);
            }
        }
        if (!sameBackground(now.background, was.background)) edit.setBackground(now.background);
        if (now.landscape != was.landscape || now.area != was.area) setHandoutExtension(&edit, now, defaultHandoutMaster(notes));
        if (!edit.isChanged()) asRead = kept;
        xml = edit.xml();
    }
    addMaster(kHandoutMasterPart, kTypeBase + QStringLiteral("handoutMaster+xml"), xml, asRead);
}

void Exporter::writeProperties()
{
    const QString presProps = QStringLiteral("/ppt/presProps.xml"), viewProps = QStringLiteral("/ppt/viewProps.xml"), tableStyles = QStringLiteral("/ppt/tableStyles.xml");
    add(presProps, kTypeBase + QStringLiteral("presProps+xml"), deck::presentationPropertiesXml(m_doc, kNamespaces));
    add(viewProps, kTypeBase + QStringLiteral("viewProps+xml"), deck::viewPropertiesXml(m_doc, kNamespaces));
    // The styles the file defined are written back as they were (a table that names one is drawn and edited with them).
    add(tableStyles, kTypeBase + QStringLiteral("tableStyles+xml"), deck::tableStylesPartXml(m_doc));

    const DocProps &props = m_doc.props;
    auto element = [](const char *name, const QString &text) { return text.isEmpty() ? QString() : QStringLiteral("<%1>%2</%1>").arg(QLatin1String(name), esc(text)); };
    const QDateTime modified = props.modified.isValid() ? props.modified : QDateTime::currentDateTime();
    const QDateTime created = props.created.isValid() ? props.created : modified;
    auto date = [](const char *name, const QDateTime &t) {
        return QStringLiteral("<%1 xsi:type=\"dcterms:W3CDTF\">%2</%1>").arg(QLatin1String(name), jp::fixedText(t.toUTC(), QStringLiteral("yyyy-MM-dd'T'HH:mm:ss'Z'")));
    };
    QString core = QStringLiteral("<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" "
                                  "xmlns:dcterms=\"http://purl.org/dc/terms/\" xmlns:dcmitype=\"http://purl.org/dc/dcmitype/\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">");
    core += element("dc:title", props.title) + element("dc:subject", props.subject) + element("dc:creator", props.author) + element("cp:keywords", props.keywords)
            + element("dc:description", props.comments) + element("cp:lastModifiedBy", props.lastModifiedBy.isEmpty() ? props.author : props.lastModifiedBy) + QStringLiteral("<cp:revision>1</cp:revision>")
            + date("dcterms:created", created)
            + date("dcterms:modified", modified) + element("cp:category", props.category)
            + (props.printed.isValid() ? date("cp:lastPrinted", props.printed) : QString()) + QStringLiteral("</cp:coreProperties>");
    add(QStringLiteral("/docProps/core.xml"), QStringLiteral("application/vnd.openxmlformats-package.core-properties+xml"), core);

    // The program's own properties: what the presentation holds, counted and listed.
    QStringList fonts, themes, titles;
    for (const MasterOut &m : m_masters) {
        for (const QString &f : {interchangeFontName(m.theme.minorLatin), interchangeFontName(m.theme.majorLatin)})
            if (!f.isEmpty() && !fonts.contains(f)) fonts << f;
        themes << (m.theme.name.isEmpty() ? QStringLiteral("Theme") : m.theme.name);
    }
    int hidden = 0, notes = 0;
    for (int i = 0; i < int(m_doc.pages.size()); ++i) {
        titles << titleOf(*m_doc.pages[i], i + 1);
        hidden += m_doc.pages[i]->hidden;
        notes += m_notesNumber[i] > 0;
    }
    const QString names = m_doc.setup.sizeName == QLatin1String("Standard") ? QStringLiteral("On-screen Show (4:3)") : m_doc.setup.sizeName;
    auto pair = [](const QString &label, int count) { return QStringLiteral("<vt:variant><vt:lpstr>%1</vt:lpstr></vt:variant><vt:variant><vt:i4>%2</vt:i4></vt:variant>").arg(esc(label)).arg(count); };
    QString heading, parts;
    int vectors = 0;
    auto group = [&](const QString &label, const QStringList &list) {
        if (list.isEmpty()) return;
        heading += pair(label, int(list.size()));
        for (const QString &s : list) parts += QStringLiteral("<vt:lpstr>%1</vt:lpstr>").arg(esc(s));
        vectors += int(list.size());
    };
    group(QStringLiteral("Fonts Used"), fonts);
    group(QStringLiteral("Theme"), themes);
    group(QStringLiteral("Slide Titles"), titles);
    int groups = int(!fonts.isEmpty()) + int(!themes.isEmpty()) + int(!titles.isEmpty());
    QString app = QStringLiteral("<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\" xmlns:vt=\"http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes\">");
    app += QStringLiteral("<TotalTime>0</TotalTime><Application>JeffOffice</Application><PresentationFormat>%1</PresentationFormat>").arg(esc(names));
    app += QStringLiteral("<Slides>%1</Slides><Notes>%2</Notes><HiddenSlides>%3</HiddenSlides><MMClips>0</MMClips><ScaleCrop>false</ScaleCrop>").arg(m_doc.pages.size()).arg(notes).arg(hidden);
    app += QStringLiteral("<HeadingPairs><vt:vector size=\"%1\" baseType=\"variant\">%2</vt:vector></HeadingPairs><TitlesOfParts><vt:vector size=\"%3\" baseType=\"lpstr\">%4</vt:vector></TitlesOfParts>")
               .arg(groups * 2).arg(heading).arg(vectors).arg(parts);
    app += element("Manager", props.manager) + element("Company", props.company);
    app += QStringLiteral("<LinksUpToDate>false</LinksUpToDate><SharedDoc>false</SharedDoc><HyperlinksChanged>false</HyperlinksChanged></Properties>");
    add(QStringLiteral("/docProps/app.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.extended-properties+xml"), app);

    // The properties of a person's own (the mark of a file that is final is one).
    if (!props.custom.isEmpty()) m_pkg.addPart(QStringLiteral("/docProps/custom.xml"), office::writeCustomProps(QByteArray(), props.toPackageProps()), QLatin1String(office::kCustomPartType));
    if (!m_thumbnail.isEmpty()) m_pkg.addPart(QStringLiteral("/docProps/thumbnail.jpeg"), m_thumbnail, QStringLiteral("image/jpeg"));
}

// The sections, as the extension that lists each one's slides by their numbers in the slide list; nothing for a presentation without sections.
QString sectionListXml(const Document &doc)
{
    const QVector<Section> sections = sectionsOf(doc);
    if (sections.isEmpty()) return QString();
    static const QRegularExpression guid(QStringLiteral("^\\{[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}\\}$"));
    QString xml = QStringLiteral("<p:extLst><p:ext uri=\"{521415D9-36F7-43E2-AB2F-B90AF26B5E84}\"><p14:sectionLst xmlns:p14=\"http://schemas.microsoft.com/office/powerpoint/2010/main\">");
    int slide = 0;
    for (const Section &s : sections) {
        xml += QStringLiteral("<p14:section name=\"%1\" id=\"%2\">").arg(esc(s.name), guid.match(s.id).hasMatch() ? s.id : newSectionId());
        if (s.count == 0) xml += QStringLiteral("<p14:sldIdLst/>");
        else {
            xml += QStringLiteral("<p14:sldIdLst>");
            for (int i = 0; i < s.count; ++i) xml += QStringLiteral("<p14:sldId id=\"%1\"/>").arg(kFirstSlideId + slide++);
            xml += QStringLiteral("</p14:sldIdLst>");
        }
        xml += QStringLiteral("</p14:section>");
    }
    return xml + QStringLiteral("</p14:sectionLst></p:ext></p:extLst>");
}

void Exporter::writePresentation()
{
    const QSizeF size = m_doc.pageSize();
    const FooterOptions footers = footerOptions(m_doc);
    QString xml = QStringLiteral("<p:presentation%1").arg(kNamespaces);
    if (footers.skipTitleSlide) xml += QStringLiteral(" showSpecialPlsOnTitleSld=\"0\"");
    if (m_doc.setup.firstPageNumber != 1) xml += QStringLiteral(" firstSlideNum=\"%1\"").arg(m_doc.setup.firstPageNumber);
    // Without this the presentation program does not look at the fonts the file carries.
    if (!m_fonts.listXml.isEmpty()) xml += QStringLiteral(" embedTrueTypeFonts=\"1\"");
    xml += QStringLiteral("><p:sldMasterIdLst>");
    for (const MasterOut &m : m_masters) xml += QStringLiteral("<p:sldMasterId id=\"%1\" r:id=\"%2\"/>").arg(m.id).arg(m.rel);
    xml += QStringLiteral("</p:sldMasterIdLst><p:notesMasterIdLst><p:notesMasterId r:id=\"%1\"/></p:notesMasterIdLst>").arg(m_notesMasterRel);
    if (!m_handoutMasterRel.isEmpty()) xml += QStringLiteral("<p:handoutMasterIdLst><p:handoutMasterId r:id=\"%1\"/></p:handoutMasterIdLst>").arg(m_handoutMasterRel);
    if (!m_slideRel.isEmpty()) {
        xml += QStringLiteral("<p:sldIdLst>");
        for (int i = 0; i < m_slideRel.size(); ++i) xml += QStringLiteral("<p:sldId id=\"%1\" r:id=\"%2\"/>").arg(kFirstSlideId + i).arg(m_slideRel[i]);
        xml += QStringLiteral("</p:sldIdLst>");
    }
    const QString type = sizeType(m_doc.setup.sizeName);
    xml += QStringLiteral("<p:sldSz cx=\"%1\" cy=\"%2\"%3/>").arg(emu(size.width()), emu(size.height()), type.isEmpty() ? QString() : QStringLiteral(" type=\"%1\"").arg(type));
    xml += QStringLiteral("<p:notesSz cx=\"%1\" cy=\"%2\"/>").arg(emu(m_notesSize.width()), emu(m_notesSize.height()));
    xml += m_fonts.listXml;
    xml += deck::customShowListXml(m_doc, m_slideRel);
    xml += QStringLiteral("<p:defaultTextStyle><a:defPPr><a:defRPr lang=\"en-US\"/></a:defPPr>");
    for (int i = 0; i < 9; ++i)
        xml += QStringLiteral("<a:lvl%1pPr marL=\"%2\" algn=\"l\" defTabSz=\"914400\" rtl=\"0\" eaLnBrk=\"1\" latinLnBrk=\"0\" hangingPunct=\"1\"><a:defRPr sz=\"1800\" kern=\"1200\">"
                              "<a:solidFill><a:schemeClr val=\"tx1\"/></a:solidFill><a:latin typeface=\"+mn-lt\"/><a:ea typeface=\"+mn-ea\"/><a:cs typeface=\"+mn-cs\"/></a:defRPr></a:lvl%1pPr>")
                   .arg(i + 1).arg(457200 * i);
    xml += QStringLiteral("</p:defaultTextStyle>") + sectionListXml(m_doc) + QStringLiteral("</p:presentation>");
    add(kPresentationPart, office::macroMainType(office::MacroProgram::Presentation, m_kind == PresentationKind::Template ? office::MacroKind::Template : m_kind == PresentationKind::Show ? office::MacroKind::Show : office::MacroKind::Plain, m_macros), xml);
}

// The comments are written in the older form, the one every version of the
// program opens (ECMA-376 Part 1, 19.4): the authors in one part, which the
// presentation relates to (".../commentAuthors"), and a part of comments for
// each slide that has some (".../comments"). A comment has the author's id and
// an index that counts up for that author across the presentation, then its
// place (p:pos, in 576ths of an inch), then its text. A reply is a comment of
// its own, in the place of the comment it answers, and says which that is in
// the threading extension (p15:parentCm). The time is the author's own, with
// the offset from UTC in minutes the extension gives (timeZoneBias: UTC is the
// time plus the bias). The standard has no mark for a comment that is done, so
// it goes in an extension of JeffDeck's own, which other programs pass over.
void Exporter::planComments()
{
    m_slideComments.resize(m_doc.pages.size());
    for (int i = 0; i < int(m_doc.pages.size()); ++i) {
        const QVector<comments::Comment> list = comments::commentsOf(*m_doc.pages[i]);
        auto author = [&](const QString &name, const QString &initials) {
            const QPair<QString, QString> who(name, initials);
            int id = int(m_commentAuthors.indexOf(who));
            if (id < 0) {
                id = int(m_commentAuthors.size());
                m_commentAuthors << who;
                m_commentLastIdx << 0;
            }
            return id;
        };
        for (const comments::Comment &c : list) {
            CommentOut top;
            top.author = author(c.author, c.initials);
            top.idx = ++m_commentLastIdx[top.author];
            top.text = c.text;
            top.date = c.date;
            top.at = c.at;
            top.done = c.done;
            m_slideComments[i] << top;
            for (const comments::CommentReply &r : c.replies) {
                CommentOut reply;
                reply.author = author(r.author, r.initials);
                reply.idx = ++m_commentLastIdx[reply.author];
                reply.parentAuthor = top.author;
                reply.parentIdx = top.idx;
                reply.text = r.text;
                reply.date = r.date;
                reply.at = c.at;
                m_slideComments[i] << reply;
            }
        }
    }
}

void Exporter::writeCommentAuthors()
{
    if (m_commentAuthors.isEmpty()) return;
    const QString part = QStringLiteral("/ppt/commentAuthors.xml");
    m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("commentAuthors"), part);
    QString xml = QStringLiteral("<p:cmAuthorLst%1>").arg(kNamespaces);
    for (int i = 0; i < int(m_commentAuthors.size()); ++i)
        xml += QStringLiteral("<p:cmAuthor id=\"%1\" name=\"%2\" initials=\"%3\" lastIdx=\"%4\" clrIdx=\"%1\"/>")
                   .arg(i).arg(esc(m_commentAuthors[i].first), esc(m_commentAuthors[i].second)).arg(m_commentLastIdx[i]);
    xml += QStringLiteral("</p:cmAuthorLst>");
    add(part, kTypeBase + QStringLiteral("commentAuthors+xml"), xml);
}

void Exporter::writeComments(int slide, const QString &slidePart)
{
    if (slide >= m_slideComments.size() || m_slideComments[slide].isEmpty()) return;
    const QString part = QStringLiteral("/ppt/comments/comment%1.xml").arg(++m_commentParts);
    m_pkg.addRelationship(slidePart, kRelBase + QStringLiteral("comments"), part);
    QString xml = QStringLiteral("<p:cmLst%1>").arg(kNamespaces);
    for (const CommentOut &c : std::as_const(m_slideComments[slide])) {
        xml += QStringLiteral("<p:cm authorId=\"%1\"").arg(c.author);
        int bias = 0;
        if (c.date.isValid()) {
            const QDateTime own = c.date.toLocalTime();
            bias = -own.offsetFromUtc() / 60;
            xml += QStringLiteral(" dt=\"%1\"").arg(jp::fixedText(own, QStringLiteral("yyyy-MM-dd'T'HH:mm:ss.zzz")));
        }
        xml += QStringLiteral(" idx=\"%1\"><p:pos x=\"%2\" y=\"%3\"/><p:text>%4</p:text>").arg(c.idx).arg(std::lround(c.at.x() * 8)).arg(std::lround(c.at.y() * 8)).arg(esc(c.text));
        xml += QStringLiteral("<p:extLst><p:ext uri=\"{C676402C-5697-4E1C-873F-D02D1690AC5C}\"><p15:threadingInfo xmlns:p15=\"http://schemas.microsoft.com/office/powerpoint/2012/main\" timeZoneBias=\"%1\"")
                   .arg(bias);
        if (c.parentAuthor >= 0) xml += QStringLiteral("><p15:parentCm authorId=\"%1\" idx=\"%2\"/></p15:threadingInfo>").arg(c.parentAuthor).arg(c.parentIdx);
        else xml += QStringLiteral("/>");
        xml += QStringLiteral("</p:ext>");
        if (c.done) xml += QStringLiteral("<p:ext uri=\"{7C0E3E5B-5A0B-4B52-9D6E-2F1A8E4C9B21}\"><jo:done xmlns:jo=\"http://jeffoffice.com/ns/deck/comments\" val=\"1\"/></p:ext>");
        xml += QStringLiteral("</p:extLst></p:cm>");
    }
    xml += QStringLiteral("</p:cmLst>");
    add(part, kTypeBase + QStringLiteral("comments+xml"), xml);
}

QByteArray Exporter::run(QString *error)
{
    plan();
    planComments();
    prepareThemes();
    if (!m_thumbnailGiven) m_thumbnail = thumbnail();

    // The presentation part leads the file; its text is written last, when the links it names are known.
    m_pkg.addPart(kPresentationPart, QByteArray(), kTypeBase + QStringLiteral("presentation.main+xml"));
    m_pkg.addDefault(QStringLiteral("jpeg"), QStringLiteral("image/jpeg"));
    for (const auto &image : m_doc.images) {
        const QString format = image.format.toLower();
        if (format == QLatin1String("png")) m_pkg.addDefault(QStringLiteral("png"), QStringLiteral("image/png"));
        else if (format == QLatin1String("jpg") || format == QLatin1String("jpeg")) m_pkg.addDefault(QStringLiteral("jpg"), QStringLiteral("image/jpeg"));
        else if (format == QLatin1String("gif")) m_pkg.addDefault(QStringLiteral("gif"), QStringLiteral("image/gif"));
        else if (format == QLatin1String("bmp")) m_pkg.addDefault(QStringLiteral("bmp"), QStringLiteral("image/bmp"));
        else if (format == QLatin1String("tif") || format == QLatin1String("tiff")) m_pkg.addDefault(QStringLiteral("tiff"), QStringLiteral("image/tiff"));
        else if (format == QLatin1String("emf")) m_pkg.addDefault(QStringLiteral("emf"), QStringLiteral("image/x-emf"));
        else if (format == QLatin1String("wmf")) m_pkg.addDefault(QStringLiteral("wmf"), QStringLiteral("image/x-wmf"));
        else if (format == QLatin1String("svg")) m_pkg.addDefault(QStringLiteral("svg"), QStringLiteral("image/svg+xml"));
    }
    m_pkg.addRelationship(QStringLiteral("/"), kRelBase + QStringLiteral("officeDocument"), kPresentationPart);
    m_pkg.addRelationship(QStringLiteral("/"), kPackageRelBase + QStringLiteral("metadata/core-properties"), QStringLiteral("/docProps/core.xml"));
    m_pkg.addRelationship(QStringLiteral("/"), kRelBase + QStringLiteral("extended-properties"), QStringLiteral("/docProps/app.xml"));
    if (!m_doc.props.custom.isEmpty()) m_pkg.addRelationship(QStringLiteral("/"), QLatin1String(office::kCustomRelationship), QStringLiteral("/docProps/custom.xml"));
    if (!m_thumbnail.isEmpty()) m_pkg.addRelationship(QStringLiteral("/"), kPackageRelBase + QStringLiteral("metadata/thumbnail"), QStringLiteral("/docProps/thumbnail.jpeg"));
    // The changes Compare found that nobody has decided yet (a part other programs do not know and leave alone).
    if (const QByteArray review = reviewPartOf(m_doc); !review.isEmpty()) {
        m_pkg.addPart(reviewPartName(), review, QStringLiteral("application/json"));
        m_pkg.addRelationship(QStringLiteral("/"), QStringLiteral("http://jeffoffice.com/relationships/review"), reviewPartName());
    }

    for (MasterOut &m : m_masters) m.rel = m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("slideMaster"), m.part);
    for (int i = 0; i < int(m_doc.pages.size()); ++i)
        m_slideRel << m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("slide"), QStringLiteral("/ppt/slides/slide%1.xml").arg(i + 1));
    m_notesMasterRel = m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("notesMaster"), kNotesMasterPart);
    // (a handout master the file had is written back; one is made only when the file had none and the person chose a header and footer)
    if (hasPrintHeaderFooter(m_doc, PrintedPages::Handouts) || hasHandoutMaster(m_doc) || !keptMaster(m_doc, PrintedPages::Handouts).isEmpty()) m_handoutMasterRel = m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("handoutMaster"), kHandoutMasterPart);
    m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("presProps"), QStringLiteral("/ppt/presProps.xml"));
    m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("viewProps"), QStringLiteral("/ppt/viewProps.xml"));
    m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("theme"), m_masters.front().themePart);
    m_pkg.addRelationship(kPresentationPart, kRelBase + QStringLiteral("tableStyles"), QStringLiteral("/ppt/tableStyles.xml"));
    writeCommentAuthors();

    if (m_masters.size() + m_layouts.size() + 1 > size_t(kLastMasterId - kFirstMasterId)) {
        if (error) *error = QCoreApplication::translate("PptxExport", "The presentation has more slide masters and layouts than a file can number.");
        return QByteArray();
    }
    for (int i = 0; i < int(m_masters.size()); ++i) writeMaster(i);
    for (int i = 0; i < int(m_layouts.size()); ++i) writeLayout(i);
    if (m_doc.appData.value(notesPicturesKey()).toBool()) note(QCoreApplication::translate("PptxExport", "The pictures and shapes that the notes pages of the file this came from held were not read, so they are not saved."));
    for (int i = 0; i < int(m_doc.pages.size()); ++i) {
        writeSlide(i);
        if (m_notesNumber[i]) writeNotesSlide(i, m_notesNumber[i]);
    }
    writeNotesMaster();
    writeHandoutMaster();
    writeProperties();
    if (m_embedFonts || !m_keptFonts.isEmpty()) {
        m_fonts = writeEmbeddedFonts(m_pkg, kPresentationPart, m_fontUse, m_keptFonts, m_embedFonts);
    }
    writePresentation();
    // The macro project is kept only in a macro-enabled kind, as it was and never run; in any other kind it is left out.
    if (m_macros) office::writeMacroProject(&m_pkg, kPresentationPart, presentationMacros(m_doc), QStringLiteral("/ppt/"));
    if (m_labelClamped)
        note(QCoreApplication::translate("PptxExport", "A bullet or number more than four times as large as its text, or less than a quarter of its size, is saved at that limit in this kind of file."));
    if (m_clickSoundLost)
        note(QCoreApplication::translate("PptxExport", "A sound that a click plays could not be read, so that click is saved without it."));
    if (m_droppedLinks > 0)
        note(droppedLinksTold(m_droppedLinks));

    // (the reader refuses a package with more parts than it takes, a few over for the ones it counts and this does not)
    if (m_pkg.partCount() + 8 > pptxLimits().parts) {
        m_partsOver = m_pkg.partCount();
        return QByteArray();
    }
    const QByteArray bytes = m_pkg.finish();
    if (bytes.isEmpty()) {
        if (error) *error = QCoreApplication::translate("PptxExport", "The presentation file could not be put together.");
        return QByteArray();
    }
    if (showHoldsChoicesOnlyOdpKeeps(m_doc)) note(QCoreApplication::translate("PptxExport", "The show's choices that only an OpenDocument presentation keeps (a kiosk in a window, or the logo, pointer, pen, navigator, and stay-on-top choices) can't be saved in this kind of file."));
    if (m_callerSkipped) *m_callerSkipped += m_skipped;
    return bytes;
}

} // namespace

PresentationKind kindOfFileName(const QString &path)
{
    if (path.endsWith(QLatin1String(".potx"), Qt::CaseInsensitive) || path.endsWith(QLatin1String(".pot"), Qt::CaseInsensitive) || path.endsWith(QLatin1String(".potm"), Qt::CaseInsensitive)) return PresentationKind::Template;
    if (path.endsWith(QLatin1String(".ppsx"), Qt::CaseInsensitive) || path.endsWith(QLatin1String(".pps"), Qt::CaseInsensitive) || path.endsWith(QLatin1String(".ppsm"), Qt::CaseInsensitive)) return PresentationKind::Show;
    return PresentationKind::Presentation;
}

bool isMacroEnabledFileName(const QString &path)
{
    for (const char *ending : {".pptm", ".ppsm", ".potm"})
        if (path.endsWith(QLatin1String(ending), Qt::CaseInsensitive)) return true;
    return false;
}

QString copyEnding(const Document &doc, const QString &filePath)
{
    const PresentationKind kind = kindOfFileName(filePath);
    if (!presentationMacros(doc).isEmpty())
        return office::macroFileEnding(office::MacroProgram::Presentation, kind == PresentationKind::Template ? office::MacroKind::Template : kind == PresentationKind::Show ? office::MacroKind::Show : office::MacroKind::Plain);
    return kind == PresentationKind::Template ? QStringLiteral("potx") : kind == PresentationKind::Show ? QStringLiteral("ppsx") : QStringLiteral("pptx");
}

office::MacroProject presentationMacros(const Document &doc) { return office::macroProjectFromJson(doc.appData.value(QStringLiteral("macros")).toObject()); }

// Text that shrinks on overflow is saved at the fit it has now (fontScale and lnSpcReduction), so that the file opens the same in other programs;
// text a file shrank keeps what the file said until it is edited.
static bool shrinksLive(const Item &it)
{
    if (it.type() == ItemType::Shape) return static_cast<const ShapeItem &>(it).shrinks && !static_cast<const ShapeItem &>(it).fitAsStored;
    return it.type() == ItemType::Text && static_cast<const TextItem &>(it).autofit == TextItem::ShrinkOnOverflow && !static_cast<const TextItem &>(it).fitAsStored;
}

static void settleFits(Document &doc)
{
    LayoutCache cache;
    for (int i = 0; i < doc.pages.size(); ++i)
        for (const auto &it : doc.pages[i]->items)
            if (shrinksLive(*it) && it->type() == ItemType::Shape) {
                auto &sh = static_cast<ShapeItem &>(*it);
                PaintContext ctx;
                ctx.doc = &doc;
                ctx.cache = &cache;
                ctx.pageNumber = i + 1;
                ctx.pageCount = int(doc.pages.size());
                Renderer::shapeTextLayout(ctx, sh, nullptr, &sh.fitScale, &sh.fitLineCut);
            } else if (shrinksLive(*it)) {
                auto &t = static_cast<TextItem &>(*it);
                const auto fl = cache.textFrame(doc, t, i + 1, RenderOptions());
                t.fitScale = fl.fitScale;
                t.fitLineCut = fl.fitCut;
            }
}

// What the reader of this format draws from its budgets for one item (a group's children are items of their own): its objects, and the cells of a table with what it costs.
static qint64 readerObjects(const Item &it) { return it.type() == ItemType::Equation ? 2 : 1; }
static qint64 readerCells(const Item &it)
{
    return it.type() == ItemType::Table ? qint64(static_cast<const TableItem &>(it).rows) * static_cast<const TableItem &>(it).cols + office::kTableCellsCost : 0;
}

// A table with more rows or columns than the reader takes (the most a presentation holds) is read as nothing.
static bool tooBigForReader(const Item &it)
{
    return it.type() == ItemType::Table && (static_cast<const TableItem &>(it).rows > kMaxTableRowsOrColumns || static_cast<const TableItem &>(it).cols > kMaxTableRowsOrColumns);
}

// What the reader of this format has left to take of text: the shapes with text, and the paragraphs, runs, and letters of their bodies (office/drawingml.h).
struct TextLeft {
    qint64 stories = 0;
    office::WrittenTextLeft body;
};

static TextLeft pageTextCaps(const PptxLimits &lim) { return {lim.pageStories, {lim.pageParagraphs, lim.pageRuns, lim.pageLetters}}; }
static TextLeft fileTextCaps(const PptxLimits &lim) { return {lim.stories, {lim.paragraphs, lim.runs, lim.letters}}; }
static TextLeft smaller(const TextLeft &a, const TextLeft &b)
{
    return {std::min(a.stories, b.stories), {std::min(a.body.paragraphs, b.body.paragraphs), std::min(a.body.runs, b.body.runs), std::min(a.body.letters, b.body.letters)}};
}
static void spend(TextLeft &from, const TextLeft &before, const TextLeft &after)
{
    from.stories -= before.stories - after.stories;
    from.body.paragraphs -= before.body.paragraphs - after.body.paragraphs;
    from.body.runs -= before.body.runs - after.body.runs;
    from.body.letters -= before.body.letters - after.body.letters;
}

// Takes what the reader reads of the text of an item (and of the items a group holds) from `left`, in the reader's order: false at the first thing it would leave out.
// A text box is a shape with text whatever its text is; a shape is when it is a placeholder or has a letter or a field; the cells of a table are not (they are counted as cells).
// A shape the reader keeps whatever its text (it only cuts the text) never fails: its story's id is put in `bare`, to be written empty, and it takes nothing from `left` but the room an empty body takes.
// Text art and equations are read with no story, paragraph, run, or letter of the budget, so they take nothing.
static bool takeItemText(const Document &doc, const Item &it, TextLeft &left, QStringList *bare = nullptr)
{
    // (a picture placeholder is read as a picture, and has no text)
    if ((it.type() == ItemType::Text || it.type() == ItemType::Shape) && (it.role == QLatin1String("ph:pic") || it.role.startsWith(QLatin1String("ph:pic:")))) return true;
    switch (it.type()) {
    case ItemType::Text: {
        if (left.stories <= 0) return false;
        --left.stories;
        return office::takeWrittenText(doc.storyDoc(static_cast<const TextItem &>(it).storyId), left.body);
    }
    case ItemType::Shape: {
        const auto &sh = static_cast<const ShapeItem &>(it);
        const QTextDocument *sd = sh.storyId.isEmpty() ? nullptr : doc.storyDoc(sh.storyId);
        if (!sd) return true;
        // (what the reader makes of a body with no text and no placeholder is nothing: no story, and no paragraphs)
        TextLeft trial = left;
        bool has = false;
        const bool fits = office::takeWrittenText(sd, trial.body, &has);
        if (!fits && !has) {
            // (it stopped before any text: the whole body says whether it has some)
            office::WrittenTextLeft all = {std::numeric_limits<qint64>::max(), std::numeric_limits<qint64>::max(), std::numeric_limits<qint64>::max()};
            office::takeWrittenText(sd, all, &has);
        }
        const bool placeholder = it.role.startsWith(QLatin1String("ph:"));
        if (!has && !placeholder) return true;
        if (fits && left.stories > 0) {
            trial.stories = left.stories - 1;
            left = trial;
            return true;
        }
        if (!bare) return false;
        // (the shape stays, as the reader keeps it, and its text is left out: a placeholder written empty still has its story and a paragraph)
        bare->push_back(sh.storyId);
        if (placeholder && left.stories > 0) {
            TextLeft empty = left;
            --empty.stories;
            if (office::takeWrittenText(nullptr, empty.body)) left = empty;
        }
        return true;
    }
    case ItemType::Table: {
        const auto &t = static_cast<const TableItem &>(it);
        for (int r = 0; r < t.rows; ++r)
            for (int c = 0; c < t.cols; ++c) {
                const TableCell &cell = t.cell(r, c);
                const QTextDocument *first = cell.covered || cell.storyId.isEmpty() ? nullptr : doc.storyDoc(cell.storyId);
                if (!office::takeWrittenText(first, left.body)) return false;
                const QTextDocument *second = cell.covered || !cell.divided() || cell.storyId2.isEmpty() ? nullptr : doc.storyDoc(cell.storyId2);
                if (second && !second->isEmpty() && !office::takeWrittenText(second, left.body)) return false;
            }
        return true;
    }
    case ItemType::Group:
        for (const ItemPtr &child : static_cast<const GroupItem &>(it).children)
            if (!takeItemText(doc, *child, left, bare)) return false;
        return true;
    default:
        return true;
    }
}

// Whether the text of a presentation could come near what the reader takes: counted from what is already known of each story (its letters and paragraphs), without going through it. A run
// is at least a letter, so a slide with fewer letters than it may have runs is far from all of them. Only a presentation this says "perhaps" of is gone through exactly.
static bool textMayReachReader(const Document &doc, const PptxLimits &lim)
{
    qint64 stories = 0, blocks = 0, chars = 0;
    auto story = [&](const QString &id) {
        if (const QTextDocument *sd = id.isEmpty() ? nullptr : doc.storyDoc(id)) {
            blocks += sd->blockCount();
            chars += sd->characterCount();
        } else {
            ++blocks;
        }
    };
    auto count = [&](const ItemList &list) {
        walkItems(list, [&](const ItemPtr &it) {
            switch (it->type()) {
            case ItemType::Text: ++stories; story(static_cast<const TextItem &>(*it).storyId); break;
            case ItemType::Shape: ++stories; story(static_cast<const ShapeItem &>(*it).storyId); break;
            case ItemType::TextArt: ++stories; chars += static_cast<const TextArtItem &>(*it).text.size() + 1; blocks += 1 + static_cast<const TextArtItem &>(*it).text.count(QLatin1Char('\n')); break;
            case ItemType::Equation: ++stories; ++blocks; break;
            case ItemType::Table: {
                const auto &t = static_cast<const TableItem &>(*it);
                for (int r = 0; r < t.rows; ++r)
                    for (int c = 0; c < t.cols; ++c) {
                        story(t.cell(r, c).storyId);
                        if (t.cell(r, c).divided()) story(t.cell(r, c).storyId2);
                    }
                break;
            }
            default: break;
            }
        });
    };
    qint64 fileStories = 0, fileBlocks = 0, fileChars = 0;
    auto page = [&](const ItemList &list, const Page *pg = nullptr) {
        stories = blocks = chars = 0;
        count(list);
        fileStories += stories;
        fileBlocks += blocks;
        fileChars += chars;
        const bool over = stories >= lim.pageStories || blocks >= lim.pageParagraphs || chars >= std::min(lim.pageRuns, lim.pageLetters);
        // (the notes of a slide are read from the file's budget too)
        if (pg) {
            const QTextDocument *notes = doc.storyDoc(pg->notesStoryId);
            if (notes) {
                fileBlocks += notes->blockCount();
                fileChars += notes->characterCount();
            }
        }
        return over;
    };
    for (const auto &master : doc.masters)
        if (page(master->items)) return true;
    for (const auto &p : doc.pages)
        if (page(p->items, p.get())) return true;
    return fileStories >= lim.stories || fileBlocks >= lim.paragraphs || fileChars >= std::min(lim.runs, lim.letters);
}

// What the reader of this format takes of a slide is held to: its objects and its table cells, and those of the whole file (pptxLimits). A slide's objects past what is
// left are not written, and the save says so; a table that would take it past the cells is not written either. Returns the entries for the save's list.
static QStringList holdToReader(Document &doc, const PptxLimits &lim, const QSet<QString> &tooBig)
{
    QStringList told;
    qint64 objectsLeft = lim.objects, cellsLeft = lim.cells;
    // (the reader draws the layouts and masters from the same file budget; they are written whole)
    for (const auto &master : doc.masters)
        walkItems(master->items, [&](const ItemPtr &it) {
            objectsLeft -= readerObjects(*it);
            cellsLeft -= readerCells(*it);
        });
    objectsLeft = std::max<qint64>(0, objectsLeft);
    cellsLeft = std::max<qint64>(0, cellsLeft);
    // (and the text of the layouts and masters, which the reader reads first from the file's)
    TextLeft textLeft = fileTextCaps(lim);
    for (const auto &master : doc.masters)
        for (const ItemPtr &it : master->items) takeItemText(doc, *it, textLeft);
    textLeft = {std::max<qint64>(0, textLeft.stories), {std::max<qint64>(0, textLeft.body.paragraphs), std::max<qint64>(0, textLeft.body.runs), std::max<qint64>(0, textLeft.body.letters)}};
    for (int i = 0; i < int(doc.pages.size()); ++i) {
        Page &page = *doc.pages[i];
        const qint64 pageObjects = std::min(lim.pageObjects, objectsLeft), pageCells = std::min(lim.pageCells, cellsLeft);
        qint64 objects = 0, cells = 0;
        qint64 leftOutObjects = 0, leftOutTables = 0, leftOutBig = 0, leftOutPageText = 0, leftOutFileText = 0, barePageText = 0, bareFileText = 0, leftOutNotes = 0;
        TextLeft pageText = pageTextCaps(lim);
        // (the weight of an item: what the reader draws for it, what a group holds, and the cells of its tables; and how many objects it is to the person)
        bool big = false;
        std::function<void(const ItemPtr &, qint64 &, qint64 &, qint64 &)> weigh = [&](const ItemPtr &it, qint64 &o, qint64 &c, qint64 &own) {
            big = big || tooBig.contains(it->id);
            o += readerObjects(*it);
            c += readerCells(*it);
            ++own;
            if (it->type() == ItemType::Group)
                for (const ItemPtr &child : static_cast<const GroupItem &>(*it).children) weigh(child, o, c, own);
        };
        ItemList kept;
        for (const ItemPtr &it : page.items) {
            qint64 o = 0, c = 0, own = 0;
            big = false;
            weigh(it, o, c, own);
            if (big) {
                ++leftOutBig;
            } else if (objects + o <= pageObjects && cells + c <= pageCells) {
                // (the text it holds, from what the slide and the file have left: both at once, as the reader's budget is the smaller)
                TextLeft both = smaller(pageText, textLeft);
                const TextLeft before = both;
                QStringList bare;
                if (takeItemText(doc, *it, both, &bare)) {
                    // (a shape the reader keeps without its text is kept, and written with none: told by the limit it passed, the slide's before the file's)
                    for (const QString &id : bare) {
                        TextLeft alone = pageText;
                        const QTextDocument *sd = doc.storyDoc(id);
                        const bool fitsSlide = alone.stories > 0 && office::takeWrittenText(sd, alone.body);
                        ++(fitsSlide ? bareFileText : barePageText);
                        if (QTextDocument *own = doc.storyDoc(id)) own->clear();
                    }
                    spend(pageText, before, both);
                    spend(textLeft, before, both);
                    objects += o;
                    cells += c;
                    kept.push_back(it);
                } else {
                    TextLeft alone = pageText;
                    (takeItemText(doc, *it, alone) ? leftOutFileText : leftOutPageText) += own;
                }
            } else {
                if (c > 0 && objects + o <= pageObjects) ++leftOutTables;
                else leftOutObjects += own;
            }
        }
        // (the notes are read after the slide, from the file's budget alone: whole, or left out, which takes none of it from the slides after)
        if (QTextDocument *notes = doc.storyDoc(page.notesStoryId); notes && !notes->isEmpty() && !notes->toPlainText().isEmpty()) {
            TextLeft trial = textLeft;
            if (office::takeWrittenText(notes, trial.body)) {
                textLeft = trial;
            } else {
                notes->clear();
                leftOutNotes = 1;
            }
        }
        if (leftOutObjects > 0 || leftOutTables > 0 || leftOutBig > 0 || leftOutPageText > 0 || leftOutFileText > 0 || barePageText > 0 || bareFileText > 0 || leftOutNotes > 0) {
            page.items = kept;
            if (leftOutObjects > 0)
                told << QCoreApplication::translate("PptxExport", "Slide %1 holds more objects than this kind of file keeps (%2 on a slide, %3 in all). Objects left out of it: %4.")
                            .arg(i + 1).arg(countText(lim.pageObjects), countText(lim.objects), countText(leftOutObjects));
            if (leftOutBig > 0)
                told << QCoreApplication::translate("PptxExport", "Slide %1 holds a table with more rows or columns than this kind of file keeps (%2 of each). Tables left out of it: %3.")
                            .arg(i + 1).arg(countText(kMaxTableRowsOrColumns), countText(leftOutBig));
            if (leftOutTables > 0)
                told << QCoreApplication::translate("PptxExport", "Slide %1 holds more table cells than this kind of file keeps (%2 on a slide, %3 in all). Tables left out of it: %4.")
                            .arg(i + 1).arg(countText(lim.pageCells), countText(lim.cells), countText(leftOutTables));
            if (leftOutPageText > 0)
                told << QCoreApplication::translate("PptxExport", "Slide %1 holds more text than this kind of file keeps (%2 shapes with text, %3 paragraphs, %4 pieces of text, and %5 letters on a slide). Objects left out of it: %6.")
                            .arg(i + 1).arg(countText(lim.pageStories), countText(lim.pageParagraphs), countText(lim.pageRuns), countText(lim.pageLetters), countText(leftOutPageText));
            if (leftOutFileText > 0)
                told << QCoreApplication::translate("PptxExport", "The presentation holds more text than this kind of file keeps (%1 shapes with text, %2 paragraphs, %3 pieces of text, and %4 letters in all). Objects left out of slide %5: %6.")
                            .arg(countText(lim.stories), countText(lim.paragraphs), countText(lim.runs), countText(lim.letters)).arg(i + 1).arg(countText(leftOutFileText));
            if (barePageText > 0)
                told << QCoreApplication::translate("PptxExport", "Slide %1 holds more text than this kind of file keeps (%2 shapes with text, %3 paragraphs, %4 pieces of text, and %5 letters on a slide). Shapes saved without their text: %6.")
                            .arg(i + 1).arg(countText(lim.pageStories), countText(lim.pageParagraphs), countText(lim.pageRuns), countText(lim.pageLetters), countText(barePageText));
            if (bareFileText > 0)
                told << QCoreApplication::translate("PptxExport", "The presentation holds more text than this kind of file keeps (%1 shapes with text, %2 paragraphs, %3 pieces of text, and %4 letters in all). Shapes saved without their text on slide %5: %6.")
                            .arg(countText(lim.stories), countText(lim.paragraphs), countText(lim.runs), countText(lim.letters)).arg(i + 1).arg(countText(bareFileText));
            if (leftOutNotes > 0)
                told << QCoreApplication::translate("PptxExport", "The presentation holds more text than this kind of file keeps (%1 shapes with text, %2 paragraphs, %3 pieces of text, and %4 letters in all). The notes of slide %5 are saved without their text.")
                            .arg(countText(lim.stories), countText(lim.paragraphs), countText(lim.runs), countText(lim.letters)).arg(i + 1);
        }
        objectsLeft -= objects;
        cellsLeft -= cells;
    }
    return told;
}

// What a save and a recovery copy have in common: the presentation held to what the reader of the format takes (the text that shrinks settled, the objects and cells of a slide and of the
// file, the parts of the package), the writer run by `run` on the copy this makes, and the save's list of what was left out. Never empty without an error.
// `run` makes the bytes of the presentation it is given, adds its own notes to `own`, and says in `partsOver` how many parts a package it would not give was to have.
using HeldRun = std::function<QByteArray(const Document &source, QStringList *own, int *partsOver, QString *error)>;

static QByteArray exportHeld(const Document &doc, QString *error, QStringList *skipped, const HeldRun &run)
{
    bool live = false;
    for (const auto &page : doc.pages)
        for (const auto &it : page->items) live = live || shrinksLive(*it);
    const PptxLimits lim = pptxLimits();
    // (a copy of the presentation, made when the save changes something of it: the text that shrinks is settled, or what the reader would not take is left out)
    std::unique_ptr<Document> copy;
    QStringList told;
    auto makeCopy = [&] {
        if (copy) return;
        copy = heldCopyOf(doc);
    };
    if (live && doc.slideText) {
        makeCopy();
        settleFits(*copy);
    }
    {
        qint64 objects = 0, cells = 0;
        bool over = false;
        // (a table with more rows or columns than a presentation holds is made smaller in the copy, so what is too big is known here, by its number)
        QSet<QString> tooBig;
        for (const auto &master : doc.masters)
            walkItems(master->items, [&](const ItemPtr &it) {
                objects += readerObjects(*it);
                cells += readerCells(*it);
            });
        for (const auto &page : doc.pages) {
            qint64 pageObjects = 0, pageCells = 0;
            walkItems(page->items, [&](const ItemPtr &it) {
                pageObjects += readerObjects(*it);
                pageCells += readerCells(*it);
                if (tooBigForReader(*it)) tooBig.insert(it->id);
            });
            objects += pageObjects;
            cells += pageCells;
            over = over || pageObjects > lim.pageObjects || pageCells > lim.pageCells;
        }
        if (over || !tooBig.isEmpty() || objects > lim.objects || cells > lim.cells || textMayReachReader(doc, lim)) {
            makeCopy();
            told += holdToReader(*copy, lim, tooBig);
        }
    }
    int savedSlides = -1;
    QByteArray bytes;
    for (int attempt = 0;; ++attempt) {
        const Document &source = copy ? *copy : doc;
        QStringList own;
        int partsOver = 0;
        bytes = run(source, &own, &partsOver, error);
        if (partsOver == 0 || attempt >= 6) {
            if (partsOver > 0 && error) *error = QCoreApplication::translate("PptxExport", "The presentation file could not be put together.");
            told += own;
            break;
        }
        // More parts than a package is read with: slides are left off the end, in proportion, and the save says so.
        const int slides = int(source.pages.size());
        const int keep = std::max(1, int(qint64(slides) * std::max(1, lim.parts - 16) / partsOver) - attempt);
        if (keep >= slides) {
            if (error) *error = QCoreApplication::translate("PptxExport", "The presentation file could not be put together.");
            return QByteArray();
        }
        makeCopy();
        copy->pages.resize(keep);
        savedSlides = keep;
    }
    if (savedSlides >= 0 && !bytes.isEmpty()) {
        told << QCoreApplication::translate("PptxExport", "This kind of file keeps up to %1 parts (slides, notes, pictures, and the like), so the slides after slide %2 are left out.").arg(countText(lim.parts)).arg(savedSlides);
        told += showsTold(doc, *copy);
    }
    if (bytes.isEmpty() && error && error->isEmpty()) *error = QCoreApplication::translate("PptxExport", "The presentation file could not be put together.");
    if (copy && copy->equationsLeftOut > 0 && !bytes.isEmpty())
        told << QCoreApplication::translate("PptxExport", "This presentation holds more equations than a saved presentation keeps (%1, or %2 MB of them in all). Equations left out: %3.")
                    .arg(countText(Document::kMaxEquations), countText(Document::kMaxEquationMarkupBytes >> 20), countText(copy->equationsLeftOut));
    if (skipped) *skipped += told;
    return bytes;
}

QByteArray exportPresentation(const Document &doc, QString *error, QStringList *skipped, PresentationKind kind, bool embedFonts, bool macros, bool namesOut)
{
    return exportHeld(doc, error, skipped, [&](const Document &source, QStringList *own, int *partsOver, QString *err) {
        Exporter withList(source, kind, own, embedFonts, macros);
        withList.setNamesOut(namesOut);
        const QByteArray bytes = withList.run(err);
        *partsOver = withList.partsOver();
        return bytes;
    });
}

ExportSnapshot snapshotForExport(const Document &doc)
{
    ExportSnapshot s;
    s.doc = doc.snapshot();
    s.thumbnail = renderThumbnail(doc);
    s.keptFonts = EmbeddedFonts::facesOf(&doc);
    s.filePath = doc.fieldFilePath;
    return s;
}

QByteArray exportSnapshot(const ExportSnapshot &snapshot, QString *error, PresentationKind kind, bool embedFonts, bool macros)
{
    const std::unique_ptr<Document> doc = Document::fromSnapshot(snapshot.doc);
    doc->fieldFilePath = snapshot.filePath;
    // (a recovery copy is held to what the reader takes as a save is, so that what it reopens with is what a save would have kept; there is no list to say it in)
    return exportHeld(*doc, error, nullptr, [&](const Document &source, QStringList *, int *partsOver, QString *err) {
        Exporter exporter(source, kind, embedFonts, snapshot.keptFonts, snapshot.thumbnail, macros);
        const QByteArray bytes = exporter.run(err);
        *partsOver = exporter.partsOver();
        return bytes;
    });
}

bool savePresentationFile(const Document &doc, const QString &path, QString *error, QStringList *skipped, bool embedFonts, const QString &password, bool removePersonal, QStringList *personalProblems)
{
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    QByteArray bytes = exportPresentation(doc, error, skipped, kindOfFileName(path), embedFonts, isMacroEnabledFileName(path), removePersonal);
    if (bytes.isEmpty()) return false;
    if (removePersonal) bytes = office::removePersonalFromPackage(bytes, nullptr, personalProblems);
    if (!password.isEmpty()) {
        bytes = office::encryptPackage(bytes, password);
        if (bytes.isEmpty()) return fail(QCoreApplication::translate("PptxExport", "The password couldn't be put on the file."));
    }
    if (path.isEmpty()) return fail(QCoreApplication::translate("PptxExport", "There's no file name to save to."));
    // The old file stays whole until the new one is complete.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return fail(file.errorString());
    if (file.write(bytes) != bytes.size()) {
        const QString why = file.errorString();
        file.cancelWriting();
        return fail(why);
    }
    if (!file.commit()) return fail(file.errorString());
    return true;
}

namespace {

// The entry of the page's "charts" for an object, by the picture's id: its place in the list, or -1.
int objectEntryOf(const PageBase &page, const QString &itemId)
{
    const QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    for (int i = 0; i < charts.size(); ++i) {
        const QJsonObject e = charts[i].toObject();
        if (e.value(QStringLiteral("item")).toString() == itemId && e.value(QStringLiteral("kind")).toString() == QLatin1String("object")) return i;
    }
    return -1;
}

ItemPtr itemOfPage(const PageBase &page, const QString &itemId)
{
    ItemPtr found;
    walkItems(page.items, [&](const ItemPtr &it) {
        if (!found && it->id == itemId) found = it;
    });
    return found;
}

// The entry for an object of ours put on a page: all of its fields are the object's.
QJsonObject newObjectEntry(const QString &itemId, const office::ole::EmbeddedObject &object)
{
    const QString type = object.kind() == office::ole::Kind::Sheet ? QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet") : QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document");
    return QJsonObject{{"item", itemId}, {"kind", "object"}, {"progId", object.progId}, {"ext", office::ole::extensionOf(object.kind())}, {"type", type},
                       {"relType", kRelBase + QStringLiteral("package")}, {"data", QString::fromLatin1(object.partBytes.toBase64())}};
}

} // namespace

ItemPtr addPageObject(Document &doc, PageBase &page, const office::ole::EmbeddedObject &object, const QRectF &rect)
{
    if (!object.isOurs || object.previewPng.isEmpty() || object.partBytes.isEmpty() || rect.isEmpty()) return nullptr;
    office::ole::ObjectBudget budget;
    if (!objectBudgetOf(doc, QString(), &budget) || !budget.admit(object.partBytes.size(), object.previewPng.size())) return nullptr;
    const QString image = doc.addImage(object.previewPng, QStringLiteral("png"));
    if (image.isEmpty()) return nullptr;
    auto pic = std::make_shared<PictureItem>();
    pic->rect = rect;
    pic->imgRect = QRectF(QPointF(0, 0), rect.size());
    pic->wrap.mode = Wrap::None;
    pic->imageId = image;
    page.items.push_back(pic);
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    charts.append(newObjectEntry(pic->id, object));
    page.props[QStringLiteral("charts")] = charts;
    return pic;
}

std::optional<office::ole::EmbeddedObject> pageObjectOf(const Document &doc, const PageBase &page, const QString &itemId)
{
    const int at = objectEntryOf(page, itemId);
    const ItemPtr item = itemOfPage(page, itemId);
    if (at < 0 || !item || item->type() != ItemType::Picture) return std::nullopt;
    const QJsonObject e = page.props.value(QStringLiteral("charts")).toArray()[at].toObject();
    const auto image = doc.images.constFind(static_cast<const PictureItem &>(*item).imageId);
    office::ole::ObjectBudget budget;
    std::optional<office::ole::EmbeddedObject> object = office::ole::keepObject(e.value(QStringLiteral("progId")).toString(), QByteArray::fromBase64(e.value(QStringLiteral("data")).toString().toLatin1()),
                                                                                image != doc.images.cend() && image->format == QLatin1String("png") ? image->bytes : QByteArray(),
                                                                                std::llround(item->rect.width() * office::ole::kEmuPerPoint), std::llround(item->rect.height() * office::ole::kEmuPerPoint), budget,
                                                                                e.value(QStringLiteral("part")).toString());
    return object;
}

bool setPageObject(Document &doc, PageBase &page, const QString &itemId, const office::ole::EmbeddedObject &object)
{
    const int at = objectEntryOf(page, itemId);
    const ItemPtr item = itemOfPage(page, itemId);
    if (at < 0 || !item || item->type() != ItemType::Picture || !object.isOurs || object.previewPng.isEmpty() || object.partBytes.isEmpty()) return false;
    // (Only an object of ours is changed: another program's is kept as it is.)
    if (const auto now = pageObjectOf(doc, page, itemId); !now || !now->isOurs) return false;
    office::ole::ObjectBudget budget;
    if (!objectBudgetOf(doc, itemId, &budget) || !budget.admit(object.partBytes.size(), object.previewPng.size())) return false;
    const QString image = doc.addImage(object.previewPng, QStringLiteral("png"));
    if (image.isEmpty()) return false;
    static_cast<PictureItem &>(*item).imageId = image;
    // (The entry is the new object's in every field: its program, kind of package, and name in the file are not the old one's.)
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    charts[at] = newObjectEntry(itemId, object);
    page.props[QStringLiteral("charts")] = charts;
    return true;
}

} // namespace jp::deck
