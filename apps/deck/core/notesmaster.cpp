#include "core/notesmaster.h"
#include "core/printheaderfooter.h"

#include "core/color.h"
#include "core/deck.h"
#include "office/drawingml.h"
#include "text/textengine.h"
#include "text/textprops.h"

#include <QJsonArray>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <algorithm>
#include <cmath>

namespace jp::deck {

namespace {
// In points: the printed notes pages keep 0.75 inch clear on every side, a handout's header and footer sit 0.5 inch in from the page's edges (as output has always drawn them).
constexpr double kMargin = 54, kEdge = 36;
constexpr double kLeast = 0.005;
const QString kNotesKey = QStringLiteral("notesMaster"), kHandoutKey = QStringLiteral("handoutMaster"), kPerPageKey = QStringLiteral("handoutPerPage");

QRectF fitInside(const QSizeF &size, const QRectF &box)
{
    if (size.width() <= 0 || size.height() <= 0) return box;
    const double k = std::min(box.width() / size.width(), box.height() / size.height());
    const QSizeF fitted = size * k;
    return QRectF(box.center() - QPointF(fitted.width() / 2, fitted.height() / 2), fitted);
}

QRectF fraction(const QRectF &points, const QSizeF &paper) { return QRectF(points.x() / paper.width(), points.y() / paper.height(), points.width() / paper.width(), points.height() / paper.height()); }
QRectF inPoints(const QRectF &f, const QSizeF &paper) { return QRectF(f.x() * paper.width(), f.y() * paper.height(), f.width() * paper.width(), f.height() * paper.height()); }

QJsonArray toArray(const QRectF &r) { return QJsonArray{r.x(), r.y(), r.width(), r.height()}; }
QRectF fromArray(const QJsonValue &v, const QRectF &fallback)
{
    const QJsonArray a = v.toArray();
    if (a.size() != 4) return fallback;
    return sanitizedPlace(QRectF(a[0].toDouble(), a[1].toDouble(), a[2].toDouble(), a[3].toDouble()), fallback);
}
QColor colorOf(const QJsonObject &o)
{
    const QColor c(o.value(QStringLiteral("background")).toString());
    return c.isValid() ? QColor(c.red(), c.green(), c.blue()) : QColor();
}
bool sameColor(const QColor &a, const QColor &b) { return a.isValid() == b.isValid() && (!a.isValid() || a.rgb() == b.rgb()); }
bool sameRect(const QRectF &a, const QRectF &b)
{
    return std::abs(a.x() - b.x()) < 1e-9 && std::abs(a.y() - b.y()) < 1e-9 && std::abs(a.width() - b.width()) < 1e-9 && std::abs(a.height() - b.height()) < 1e-9;
}
} // namespace

QRectF sanitizedPlace(const QRectF &r, const QRectF &fallback)
{
    if (!std::isfinite(r.x()) || !std::isfinite(r.y()) || !std::isfinite(r.width()) || !std::isfinite(r.height())) return fallback;
    const double w = std::clamp(r.width(), kLeast, 1.0), h = std::clamp(r.height(), kLeast, 1.0);
    return QRectF(std::clamp(r.x(), 0.0, 1.0 - w), std::clamp(r.y(), 0.0, 1.0 - h), w, h);
}

QRectF &NotesMaster::part(NotesPart p)
{
    switch (p) {
    case NotesPart::SlideImage: return slideImage;
    case NotesPart::Body: return body;
    case NotesPart::Header: return header;
    case NotesPart::Date: return date;
    case NotesPart::Footer: return footer;
    default: return number;
    }
}
const QRectF &NotesMaster::part(NotesPart p) const { return const_cast<NotesMaster *>(this)->part(p); }

// What the file formats' own notes and handout masters have: the standard's places on the page (the proportions of a 7.5 by 10 inch notes page).
NotesMaster standardNotesMaster(const QSizeF &slide)
{
    constexpr double w = 6858000, h = 9144000;
    NotesMaster m;
    m.slideImage = QRectF(685800 / w, 1143000 / h, 5486400 / w, slide.width() > 0 ? 5486400 / w * slide.height() / slide.width() * w / h : 3086100 / h);
    m.body = QRectF(685800 / w, 4400550 / h, 5486400 / w, 3600450 / h);
    m.header = QRectF(0, 0, 2971800 / w, 458788 / h);
    m.date = QRectF(3884613 / w, 0, 2971800 / w, 458788 / h);
    m.footer = QRectF(0, 8685213 / h, 2971800 / w, 458788 / h);
    m.number = QRectF(3884613 / w, 8685213 / h, 2971800 / w, 458788 / h);
    return m;
}

HandoutMaster standardHandoutMaster()
{
    constexpr double w = 6858000, h = 9144000;
    HandoutMaster m = defaultHandoutMaster(QSizeF(w / 12700, h / 12700));
    m.header = QRectF(0, 0, 2971800 / w, 458788 / h);
    m.date = QRectF(3884613 / w, 0, 2971800 / w, 458788 / h);
    m.footer = QRectF(0, 8685213 / h, 2971800 / w, 458788 / h);
    m.number = QRectF(3884613 / w, 8685213 / h, 2971800 / w, 458788 / h);
    return m;
}

bool nearly(const QRectF &a, const QRectF &b, double tolerance)
{
    return std::abs(a.x() - b.x()) <= tolerance && std::abs(a.y() - b.y()) <= tolerance && std::abs(a.width() - b.width()) <= tolerance && std::abs(a.height() - b.height()) <= tolerance;
}

QString cleanBullet(const QString &text)
{
    QString out;
    for (int i = 0; i < text.size() && out.size() < kNotesBulletLength; ++i) {
        const QChar c = text[i];
        const ushort u = c.unicode();
        if (c.isHighSurrogate() && i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
            if (out.size() + 2 > kNotesBulletLength) break;
            out += c;
            out += text[++i];
        } else if ((u < 0x20 && u != '\t' && u != '\n' && u != '\r') || (u >= 0xD800 && u <= 0xDFFF) || u == 0xFFFE || u == 0xFFFF) {
            continue;
        } else {
            out += c;
        }
    }
    return out;
}

QString bulletCharOf(const QTextListFormat &lf)
{
    if (lf.hasProperty(tp::BulletChar) && !lf.stringProperty(tp::BulletChar).isEmpty()) return cleanBullet(lf.stringProperty(tp::BulletChar));
    switch (lf.style()) {
    case QTextListFormat::ListDisc: return QStringLiteral("\u2022");
    case QTextListFormat::ListCircle: return QStringLiteral("\u25E6");
    case QTextListFormat::ListSquare: return QStringLiteral("\u25AA");
    default: return QString();
    }
}

bool NotesLevel::operator==(const NotesLevel &o) const
{
    return std::abs(size - o.size) < 0.005 && family == o.family && sameColor(color, o.color) && std::abs(indent - o.indent) < 0.005 && bullet == o.bullet && bulletFont == o.bulletFont
           && sameColor(themeColor, o.themeColor) && themeFont == o.themeFont && numbering == o.numbering && (numbering.isEmpty() || numberStart == o.numberStart) && pictureBullet == o.pictureBullet;
}

QString cleanThemeColorRef(const QString &ref)
{
    static const QStringList names{QStringLiteral("bg1"), QStringLiteral("tx1"), QStringLiteral("bg2"), QStringLiteral("tx2"), QStringLiteral("accent1"), QStringLiteral("accent2"), QStringLiteral("accent3"),
                                   QStringLiteral("accent4"), QStringLiteral("accent5"), QStringLiteral("accent6"), QStringLiteral("hlink"), QStringLiteral("folHlink"), QStringLiteral("dk1"),
                                   QStringLiteral("lt1"), QStringLiteral("dk2"), QStringLiteral("lt2")};
    static const QStringList changes{QStringLiteral("tint"),   QStringLiteral("shade"),  QStringLiteral("alpha"),  QStringLiteral("alphaOff"), QStringLiteral("alphaMod"), QStringLiteral("hue"),
                                     QStringLiteral("hueOff"), QStringLiteral("hueMod"), QStringLiteral("sat"),    QStringLiteral("satOff"),   QStringLiteral("satMod"),   QStringLiteral("lum"),
                                     QStringLiteral("lumOff"), QStringLiteral("lumMod"), QStringLiteral("red"),    QStringLiteral("redOff"),   QStringLiteral("redMod"),   QStringLiteral("green"),
                                     QStringLiteral("greenOff"), QStringLiteral("greenMod"), QStringLiteral("blue"), QStringLiteral("blueOff"), QStringLiteral("blueMod")};
    const QStringList parts = ref.split(QLatin1Char('|'));
    if (parts.isEmpty() || !names.contains(parts[0]) || parts.size() > kNotesColorChanges + 1) return QString();
    QStringList out{parts[0]};
    for (int i = 1; i < parts.size(); ++i) {
        const QStringList kv = parts[i].split(QLatin1Char('='));
        bool ok = false;
        const int value = kv.size() == 2 ? kv[1].toInt(&ok) : 0;
        if (kv.size() == 1 && (kv[0] == QLatin1String("comp") || kv[0] == QLatin1String("inv") || kv[0] == QLatin1String("gray"))) out << kv[0];
        else if (ok && changes.contains(kv[0])) out << kv[0] + QLatin1Char('=') + QString::number(value);
        else return QString();
    }
    return out.join(QLatin1Char('|'));
}

QString themeColorXml(const QString &ref)
{
    const QStringList parts = cleanThemeColorRef(ref).split(QLatin1Char('|'), Qt::SkipEmptyParts);
    if (parts.isEmpty()) return QString();
    QString inner;
    for (int i = 1; i < parts.size(); ++i) {
        const QStringList kv = parts[i].split(QLatin1Char('='));
        inner += kv.size() == 2 ? QStringLiteral("<a:%1 val=\"%2\"/>").arg(kv[0], kv[1]) : QStringLiteral("<a:%1/>").arg(kv[0]);
    }
    return inner.isEmpty() ? QStringLiteral("<a:schemeClr val=\"%1\"/>").arg(parts[0]) : QStringLiteral("<a:schemeClr val=\"%1\">%2</a:schemeClr>").arg(parts[0], inner);
}

QString knownNumberingScheme(const QString &name)
{
    // (every scheme the standard names, so that one this program draws as plain numbers is still written as the file has it)
    static const char *const kSchemes[] = {
        "alphaLcParenBoth", "alphaUcParenBoth", "alphaLcParenR", "alphaUcParenR", "alphaLcPeriod", "alphaUcPeriod",
        "arabicParenBoth", "arabicParenR", "arabicPeriod", "arabicPlain", "romanLcParenBoth", "romanUcParenBoth",
        "romanLcParenR", "romanUcParenR", "romanLcPeriod", "romanUcPeriod", "circleNumDbPlain", "circleNumWdBlackPlain",
        "circleNumWdWhitePlain", "arabicDbPeriod", "arabicDbPlain", "ea1ChsPeriod", "ea1ChsPlain", "ea1ChtPeriod",
        "ea1ChtPlain", "ea1JpnChsDbPeriod", "ea1JpnKorPlain", "ea1JpnKorPeriod", "arabic1Minus", "arabic2Minus",
        "hebrew2Minus", "thaiAlphaPeriod", "thaiAlphaParenR", "thaiAlphaParenBoth", "thaiNumPeriod", "thaiNumParenR",
        "thaiNumParenBoth", "hindiAlphaPeriod", "hindiNumPeriod", "hindiNumParenR", "hindiAlpha1Period",
    };
    for (const char *k : kSchemes)
        if (name == QLatin1String(k)) return name;
    return QStringLiteral("arabicPeriod");
}

QColor shownColor(const NotesLevel &l) { return l.color.isValid() ? l.color : l.themeColor; }

QString shownFamily(const NotesLevel &l, const Document &d)
{
    if (!l.family.isEmpty()) return l.family;
    return l.themeFont == QLatin1String("major") ? d.fonts.heading : QString();
}

QString shownMarker(const NotesLevel &l)
{
    if (!l.bullet.isEmpty()) return l.bullet;
    if (l.numbering.isEmpty()) return QString();
    QTextDocument doc;
    QTextCursor c(&doc);
    c.insertText(QStringLiteral("x"));
    c.createList(office::numberedListFormat(l.numbering, l.numberStart));
    return listMarkerText(doc.begin());
}

bool NotesMaster::operator==(const NotesMaster &o) const
{
    return levels == o.levels && custom == o.custom && sameRect(slideImage, o.slideImage) && sameRect(body, o.body) && sameRect(header, o.header) && sameRect(date, o.date) && sameRect(footer, o.footer)
           && sameRect(number, o.number) && sameColor(background, o.background) && frame == o.frame;
}

QRectF &HandoutMaster::part(HandoutPart p)
{
    switch (p) {
    case HandoutPart::Area: return area;
    case HandoutPart::Header: return header;
    case HandoutPart::Date: return date;
    case HandoutPart::Footer: return footer;
    default: return number;
    }
}
const QRectF &HandoutMaster::part(HandoutPart p) const { return const_cast<HandoutMaster *>(this)->part(p); }

bool HandoutMaster::operator==(const HandoutMaster &o) const
{
    return custom == o.custom && perPage == o.perPage && landscape == o.landscape && sameRect(area, o.area) && sameRect(header, o.header) && sameRect(date, o.date) && sameRect(footer, o.footer)
           && sameRect(number, o.number) && sameColor(background, o.background);
}

bool isHandoutCount(int perPage) { return perPage == 1 || perPage == 2 || perPage == 3 || perPage == 4 || perPage == 6 || perPage == 9; }

NotesMaster defaultNotesMaster(const QSizeF &paper, const QSizeF &slide)
{
    NotesMaster m;
    if (paper.width() <= 0 || paper.height() <= 0) return m;
    const double w = paper.width() - 2 * kMargin, half = paper.height() / 2;
    // The slide at the top, as large as the upper half lets it be, and the notes under it.
    QRectF target = fitInside(slide, QRectF(kMargin, kMargin, w, half - kMargin - 18));
    target.moveTop(kMargin);
    const double top = target.bottom() + 24, edgeW = (paper.width() - 2 * kEdge) / 2;
    m.slideImage = fraction(target, paper);
    m.body = fraction(QRectF(kMargin, top, w, std::max(paper.height() - kMargin - 24 - top, 20.0)), paper);
    m.header = fraction(QRectF(kEdge, kEdge - 6, edgeW, 12), paper);
    m.date = fraction(QRectF(kEdge + edgeW, kEdge - 6, edgeW, 12), paper);
    m.footer = fraction(QRectF(kEdge, paper.height() - kEdge - 6, edgeW, 12), paper);
    m.number = fraction(QRectF(kEdge + edgeW, paper.height() - kEdge - 6, edgeW, 12), paper);
    return m;
}

HandoutMaster defaultHandoutMaster(const QSizeF &paper)
{
    HandoutMaster m;
    if (paper.width() <= 0 || paper.height() <= 0) return m;
    const double edgeW = (paper.width() - 2 * kEdge) / 2;
    m.area = fraction(QRectF(kEdge, 60, paper.width() - 2 * kEdge, paper.height() - 120), paper);
    m.header = fraction(QRectF(kEdge, kEdge - 6, edgeW, 12), paper);
    m.date = fraction(QRectF(kEdge + edgeW, kEdge - 6, edgeW, 12), paper);
    m.footer = fraction(QRectF(kEdge, paper.height() - kEdge - 6, edgeW, 12), paper);
    m.number = fraction(QRectF(kEdge + edgeW, paper.height() - kEdge - 6, edgeW, 12), paper);
    return m;
}

QJsonObject notesMasterJson(const NotesMaster &m)
{
    QJsonObject o{{QStringLiteral("slideImage"), toArray(m.slideImage)}, {QStringLiteral("body"), toArray(m.body)},     {QStringLiteral("header"), toArray(m.header)},
                  {QStringLiteral("date"), toArray(m.date)},             {QStringLiteral("footer"), toArray(m.footer)}, {QStringLiteral("number"), toArray(m.number)}};
    if (m.background.isValid()) o[QStringLiteral("background")] = m.background.name();
    if (!m.frame) o[QStringLiteral("frame")] = false;
    QJsonArray levels;
    for (const NotesLevel &l : m.levels) {
        QJsonObject lo;
        if (l.size > 0) lo[QStringLiteral("size")] = l.size;
        if (!l.family.isEmpty()) lo[QStringLiteral("family")] = l.family;
        if (l.color.isValid()) lo[QStringLiteral("color")] = l.color.name();
        if (l.indent >= 0) lo[QStringLiteral("indent")] = l.indent;
        if (!l.bullet.isEmpty()) lo[QStringLiteral("bullet")] = l.bullet;
        if (!l.bullet.isEmpty() && !l.bulletFont.isEmpty()) lo[QStringLiteral("bulletFont")] = l.bulletFont;
        if (l.themeColor.isValid()) lo[QStringLiteral("themeColor")] = l.themeColor.name();
        if (l.themeColor.isValid() && !l.themeColorRef.isEmpty()) lo[QStringLiteral("themeColorRef")] = l.themeColorRef;
        if (!l.themeFont.isEmpty()) lo[QStringLiteral("themeFont")] = l.themeFont;
        if (!l.numbering.isEmpty()) lo[QStringLiteral("numbering")] = l.numbering;
        if (!l.numbering.isEmpty() && l.numberStart > 1) lo[QStringLiteral("numberStart")] = l.numberStart;
        if (l.pictureBullet) lo[QStringLiteral("pictureBullet")] = true;
        levels.append(lo);
    }
    if (!levels.isEmpty()) o[QStringLiteral("levels")] = levels;
    return o;
}

NotesMaster notesMasterFromJson(const QJsonObject &o, const NotesMaster &fallback)
{
    NotesMaster m = fallback;
    m.custom = true;
    m.slideImage = fromArray(o.value(QStringLiteral("slideImage")), fallback.slideImage);
    m.body = fromArray(o.value(QStringLiteral("body")), fallback.body);
    m.header = fromArray(o.value(QStringLiteral("header")), fallback.header);
    m.date = fromArray(o.value(QStringLiteral("date")), fallback.date);
    m.footer = fromArray(o.value(QStringLiteral("footer")), fallback.footer);
    m.number = fromArray(o.value(QStringLiteral("number")), fallback.number);
    m.background = colorOf(o);
    m.frame = o.value(QStringLiteral("frame")).toBool(true);
    m.levels.clear();
    const QJsonArray levels = o.value(QStringLiteral("levels")).toArray();
    for (int i = 0; i < levels.size() && i < kNotesLevels; ++i) {
        const QJsonObject lo = levels[i].toObject();
        NotesLevel l;
        const double size = lo.value(QStringLiteral("size")).toDouble(0), indent = lo.value(QStringLiteral("indent")).toDouble(-1);
        l.size = std::isfinite(size) && size >= 1 && size <= 400 ? size : 0;   // (a size past what a page can hold is the standard's)
        l.family = lo.value(QStringLiteral("family")).toString().left(255);
        const QColor c(lo.value(QStringLiteral("color")).toString());
        if (c.isValid()) l.color = c;
        l.indent = std::isfinite(indent) && indent >= 0 && indent <= 2000 ? indent : -1;
        l.bullet = cleanBullet(lo.value(QStringLiteral("bullet")).toString());
        if (!l.bullet.isEmpty()) l.bulletFont = lo.value(QStringLiteral("bulletFont")).toString().left(255);
        if (const QColor t(lo.value(QStringLiteral("themeColor")).toString()); t.isValid()) l.themeColor = t;
        if (l.themeColor.isValid()) l.themeColorRef = cleanThemeColorRef(lo.value(QStringLiteral("themeColorRef")).toString());
        if (lo.value(QStringLiteral("themeFont")).toString() == QLatin1String("major")) l.themeFont = QStringLiteral("major");
        if (l.bullet.isEmpty()) {
            l.numbering = lo.value(QStringLiteral("numbering")).toString().left(kNotesNumberingLength);
            l.numberStart = l.numbering.isEmpty() ? 1 : std::clamp(lo.value(QStringLiteral("numberStart")).toInt(1), 1, 32767);
            l.pictureBullet = l.numbering.isEmpty() && lo.value(QStringLiteral("pictureBullet")).toBool();
        }
        m.levels.append(l);
    }
    return m;
}

QJsonObject handoutMasterJson(const HandoutMaster &m)
{
    QJsonObject o{{QStringLiteral("landscape"), m.landscape}, {QStringLiteral("area"), toArray(m.area)},     {QStringLiteral("header"), toArray(m.header)},
                  {QStringLiteral("date"), toArray(m.date)},   {QStringLiteral("footer"), toArray(m.footer)}, {QStringLiteral("number"), toArray(m.number)}};
    if (m.background.isValid()) o[QStringLiteral("background")] = m.background.name();
    return o;
}

HandoutMaster handoutMasterFromJson(const QJsonObject &o, const HandoutMaster &fallback)
{
    HandoutMaster m = fallback;
    m.custom = true;
    m.landscape = o.value(QStringLiteral("landscape")).toBool(fallback.landscape);
    m.area = fromArray(o.value(QStringLiteral("area")), fallback.area);
    m.header = fromArray(o.value(QStringLiteral("header")), fallback.header);
    m.date = fromArray(o.value(QStringLiteral("date")), fallback.date);
    m.footer = fromArray(o.value(QStringLiteral("footer")), fallback.footer);
    m.number = fromArray(o.value(QStringLiteral("number")), fallback.number);
    m.background = colorOf(o);
    return m;
}

bool hasNotesMaster(const Document &d) { return d.appData.value(kNotesKey).isObject(); }
bool hasHandoutMaster(const Document &d) { return d.appData.value(kHandoutKey).isObject(); }

NotesMaster notesMasterOf(const Document &d, const QSizeF &paper)
{
    const NotesMaster fallback = defaultNotesMaster(paper, d.pageSize());
    return hasNotesMaster(d) ? notesMasterFromJson(d.appData.value(kNotesKey).toObject(), fallback) : fallback;
}

HandoutMaster handoutMasterOf(const Document &d, const QSizeF &paper)
{
    HandoutMaster fallback = defaultHandoutMaster(paper);
    // (how many slides a page holds is kept apart from the places: a file can say it without a handout master)
    const int per = d.appData.value(kPerPageKey).toInt(fallback.perPage);
    fallback.perPage = isHandoutCount(per) ? per : fallback.perPage;
    return hasHandoutMaster(d) ? handoutMasterFromJson(d.appData.value(kHandoutKey).toObject(), fallback) : fallback;
}

void setNotesMaster(Document &d, const NotesMaster &m) { d.appData[kNotesKey] = notesMasterJson(m); }
void setHandoutMaster(Document &d, const HandoutMaster &m)
{
    d.appData[kHandoutKey] = handoutMasterJson(m);
    if (hasHandoutPerPage(d) || m.perPage != 6) setHandoutPerPage(d, m.perPage);
}
void setHandoutPerPage(Document &d, int perPage) { d.appData[kPerPageKey] = isHandoutCount(perPage) ? perPage : 6; }
bool hasHandoutPerPage(const Document &d) { return d.appData.contains(kPerPageKey); }
// (Reset puts the standard's places back: the master a file had goes too, with what it was read as, or it would only be written again and read again)
void clearNotesMaster(Document &d)
{
    d.appData.remove(kNotesKey);
    forgetMaster(d, PrintedPages::Notes);
}
void clearHandoutMaster(Document &d)
{
    d.appData.remove(kHandoutKey);
    d.appData.remove(kPerPageKey);
    forgetMaster(d, PrintedPages::Handouts);
}

NotesPageGeometry notesPageGeometry(const NotesMaster &m, const QSizeF &paper, const QSizeF &slide)
{
    NotesPageGeometry g;
    g.slideImage = fitInside(slide, inPoints(m.slideImage, paper));
    g.body = inPoints(m.body, paper);
    g.header = inPoints(m.header, paper);
    g.date = inPoints(m.date, paper);
    g.footer = inPoints(m.footer, paper);
    g.number = inPoints(m.number, paper);
    return g;
}

HandoutGeometry handoutGeometry(const HandoutMaster &m, const QSizeF &paper, int perPage, bool horizontalOrder)
{
    HandoutGeometry g;
    g.area = inPoints(m.area, paper);
    g.header = inPoints(m.header, paper);
    g.date = inPoints(m.date, paper);
    g.footer = inPoints(m.footer, paper);
    g.number = inPoints(m.number, paper);
    int columns = 1, rows = 1;
    bool lines = false;
    switch (perPage) {
    case 2: rows = 2; break;
    case 3: rows = 3; lines = true; break;
    case 4: columns = 2; rows = 2; break;
    case 6: columns = 2; rows = 3; break;
    case 9: columns = 3; rows = 3; break;
    default: break;
    }
    const double cellW = g.area.width() / columns, cellH = g.area.height() / rows;
    constexpr double gap = 10;
    for (int k = 0; k < columns * rows; ++k) {
        const int column = horizontalOrder ? k % columns : k / rows, row = horizontalOrder ? k / columns : k % rows;
        HandoutSlot s;
        s.cell = QRectF(g.area.left() + column * cellW, g.area.top() + row * cellH, cellW, cellH);
        s.room = s.cell.adjusted(gap, gap, -gap, -gap);
        s.lines = lines;
        if (lines) s.room.setWidth(s.cell.width() * 0.46 - gap);
        g.slots << s;
    }
    return g;
}

QSizeF handoutPaper(const HandoutMaster &m, const QSizeF &paper)
{
    const bool wide = paper.width() > paper.height();
    return m.landscape != wide ? paper.transposed() : paper;
}

namespace {
int noteLevelOf(const QTextBlock &b)
{
    const QTextBlockFormat bf = b.blockFormat();
    int level = bf.intProperty(tp::ListLevel);
    if (!bf.hasProperty(tp::ListLevel))
        if (const QTextList *list = b.textList()) level = list->format().intProperty(tp::ListLevel);
    return std::clamp(level, 0, kNotesLevels - 1);
}

NotesLevel levelOf(const NotesMaster &m, int level) { return level < m.levels.size() ? m.levels[level] : NotesLevel(); }

QTextCharFormat lookOf(const NotesLevel &l)
{
    QTextCharFormat f;
    if (l.size > 0) f.setFontPointSize(l.size);
    if (!l.family.isEmpty()) f.setFontFamilies(QStringList{l.family});
    else if (!l.themeFont.isEmpty()) f.setProperty(tp::ThemeFont, l.themeFont);
    if (const QColor c = shownColor(l); c.isValid()) {
        f.setForeground(QBrush(c));
        f.setProperty(tp::ColorRefP, ColorRef::rgb(c).toString());
    }
    return f;
}
// The look a note read from a file holds when its level has none: the notes style of the file gave the standard's (12 points, the theme's body font and its main color) to every run. The
// main color is the file's own, which the page keeps ("notesStyleColors", by level) where it is not the presentation's text color.
QTextCharFormat standardLookOf(const Document &d, const Page &page, int level, const NotesLevel &l)
{
    QTextCharFormat f = lookOf(l);
    if (l.size <= 0) f.setFontPointSize(12);
    if (l.family.isEmpty() && l.themeFont.isEmpty()) f.setProperty(tp::ThemeFont, QStringLiteral("minor"));
    if (!shownColor(l).isValid()) {
        QColor c = ColorRef::scheme(Main).resolve(d.colors);
        if (const QColor kept(page.props.value(QStringLiteral("notesStyleColors")).toObject().value(QString::number(level)).toString()); kept.isValid()) c = kept;
        f.setForeground(QBrush(c));
        f.setProperty(tp::ColorRefP, ColorRef::rgb(c).toString());
    }
    return f;
}

// Whether a paragraph has the mark a level's text style gives: its bullet character, its kind of number, its picture, or none (no list).
bool hasMarker(const QTextBlock &b, const NotesLevel &l)
{
    const QTextList *list = b.textList();
    if (!list) return l.bullet.isEmpty() && l.numbering.isEmpty() && !l.pictureBullet;
    const QTextListFormat lf = list->format();
    if (!l.numbering.isEmpty()) {
        const QTextListFormat n = office::numberedListFormat(l.numbering, 1);
        return bulletCharOf(lf).isEmpty() && lf.style() == n.style() && lf.numberPrefix() == n.numberPrefix() && lf.numberSuffix() == n.numberSuffix();
    }
    if (l.pictureBullet) return !lf.property(tp::BulletPicture).toByteArray().isEmpty();
    return !l.bullet.isEmpty() && bulletCharOf(lf) == l.bullet;
}

QTextListFormat bulletList(const QString &ch, const QString &font, int level)
{
    QTextListFormat lf;
    lf.setStyle(QTextListFormat::ListDisc);
    lf.setProperty(tp::BulletChar, ch);
    if (!font.isEmpty()) lf.setProperty(tp::BulletFont, font);
    lf.setProperty(tp::ListLevel, level);
    lf.setIndent(0);
    return lf;
}

// A paragraph takes the bullet `ch` ("" for none).
void giveBullet(const QTextBlock &b, const QString &ch, const QString &font, int level)
{
    if (QTextList *old = b.textList()) old->remove(b);
    QTextBlockFormat bf = b.blockFormat();   // (after the list is left: the format names the list it was in)
    if (ch.isEmpty()) {
        bf.setTextIndent(0);
        QTextCursor(b).setBlockFormat(bf);
        return;
    }
    bf.setLeftMargin(std::max(bf.leftMargin(), 18.0));
    bf.setTextIndent(-18);
    QTextCursor c(b);
    c.setBlockFormat(bf);
    c.createList(bulletList(ch, font, level));
}
// The list a numbered paragraph of `level` goes on in, or none: the file format counts a level's numbers on past the paragraphs of deeper levels (1, a deeper paragraph, 2), and starts again at
// a paragraph of a shallower level or of the level with another mark or none, as the reader of a file's text does.
QTextList *listToContinue(const QTextBlock &b, const NotesLevel &l, int level)
{
    QTextBlock before = b.previous();
    while (before.isValid() && noteLevelOf(before) > level) before = before.previous();
    if (!before.isValid() || noteLevelOf(before) != level || !hasMarker(before, l)) return nullptr;
    return before.textList();
}
// A paragraph takes the mark of a level: its bullet, or its number, which counts on from the paragraph before of the level when it is numbered the same way (a picture is not given).
void giveMarker(const QTextBlock &b, const NotesLevel &l, int level)
{
    if (l.numbering.isEmpty()) return giveBullet(b, l.bullet, l.bulletFont, level);
    if (QTextList *old = b.textList()) old->remove(b);
    QTextBlockFormat bf = b.blockFormat();
    bf.setLeftMargin(std::max(bf.leftMargin(), 18.0));
    bf.setTextIndent(-18);
    QTextCursor c(b);
    c.setBlockFormat(bf);
    QTextListFormat lf = office::numberedListFormat(l.numbering, l.numberStart);
    lf.setProperty(tp::ListLevel, level);
    lf.setIndent(0);
    if (QTextList *run = listToContinue(b, l, level)) run->add(b);
    else c.createList(lf);
}
} // namespace

bool carryNotesStyles(Document &d, const NotesMaster &was, const NotesMaster &now)
{
    if (was.levels == now.levels) return false;
    bool changed = false;
    for (const auto &page : d.pages) {
        QTextDocument *story = d.storyDoc(page->notesStoryId);
        if (!story) continue;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
            const int level = noteLevelOf(b);
            const NotesLevel was1 = levelOf(was, level), now1 = levelOf(now, level);
            if (was1 == now1) continue;
            const QTextCharFormat wasLook = lookOf(was1), wasRead = standardLookOf(d, *page, level, was1), nowLook = lookOf(now1);
            // (the runs are read first: setting a format splits and joins them)
            struct Run {
                int from, to;
                QTextCharFormat format;
            };
            QVector<Run> runs;
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                QTextCharFormat cf = f.charFormat();
                const QTextCharFormat before = cf;
                followLook(cf, wasLook, nowLook);   // (a note made here has no look of its own; one read from a file has the style's, so that is followed too)
                followLook(cf, wasRead, nowLook);
                if (cf != before) runs.append({f.position(), f.position() + f.length(), cf});
            }
            for (const Run &r : runs) {
                QTextCursor c(story);
                c.setPosition(r.from);
                c.setPosition(r.to, QTextCursor::KeepAnchor);
                c.setCharFormat(r.format);
                changed = true;
            }
            QTextBlockFormat bf = b.blockFormat();
            const bool had = was1.indent >= 0 ? std::abs(bf.leftMargin() - was1.indent) < 0.01 : (bf.leftMargin() == 0 || std::abs(bf.leftMargin() - 36.0 * level) < 0.01);
            if (had && (now1.indent >= 0 ? now1.indent : 0) != bf.leftMargin()) {
                bf.setLeftMargin(now1.indent >= 0 ? now1.indent : 0);
                QTextCursor(b).setBlockFormat(bf);
                changed = true;
            }
            // (the mark last: it moves the margin the indent above looks at; a paragraph with a mark set by hand stays)
            const bool marked = was1.bullet != now1.bullet || was1.bulletFont != now1.bulletFont || was1.numbering != now1.numbering || was1.pictureBullet != now1.pictureBullet
                                || (!now1.numbering.isEmpty() && was1.numberStart != now1.numberStart);
            if (marked && hasMarker(b, was1)) {
                giveMarker(b, now1, level);
                changed = true;
            }
        }
    }
    return changed;
}

void giveNotesTypedLook(const Document &d, QTextCursor &c)
{
    const int level = noteLevelOf(c.block());
    const NotesLevel style = levelOf(notesMasterOf(d, QSizeF(540, 720)), level);
    if (!style.isSet()) return;
    c.mergeCharFormat(lookOf(style));
    if ((!style.bullet.isEmpty() || !style.numbering.isEmpty()) && !c.block().textList()) giveMarker(c.block(), style, noteLevelOf(c.block()));
    if (style.indent >= 0) {
        QTextBlockFormat bf;
        bf.setLeftMargin(style.indent);
        c.mergeBlockFormat(bf);
    }
}

void setNotesLevel(Document &d, int level, const NotesLevel &style)
{
    if (level < 0 || level >= kNotesLevels) return;
    const NotesMaster was = notesMasterOf(d, QSizeF(540, 720));
    NotesMaster now = was;
    now.custom = true;
    while (now.levels.size() <= level) now.levels.append(NotesLevel());
    now.levels[level] = style;
    while (!now.levels.isEmpty() && !now.levels.last().isSet()) now.levels.removeLast();
    carryNotesStyles(d, was, now);
    setNotesMaster(d, now);
}

} // namespace jp::deck
