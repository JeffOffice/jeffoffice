#include "core/wordformat.h"

#include "core/color.h"
#include "fields/fieldcode.h"
#include "core/themeops.h"
#include "core/writeprops.h"
#include "text/highlightcolors.h"
#include "text/numbersystems.h"
#include "text/opentype.h"
#include "text/textprops.h"

#include <QDataStream>
#include <QFont>
#include <QIODevice>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

using namespace jp::office;
using namespace jp::office::wml;

namespace jp::write {

namespace {

QString hex(const QColor &c) { return c.name(QColor::HexRgb).mid(1).toUpper(); }

QColor themed(const Color &c, const Theme *theme)
{
    Theme::Color slot;
    if (!theme || !themeColorFromName(c.theme, &slot)) return QColor();
    return tintedThemeColor(theme->colors[slot], c.tint, c.shade);
}

QString themeSlotOfFonts(const Fonts &f, bool *major)
{
    const QString t = !f.asciiTheme.isEmpty() ? f.asciiTheme : f.hAnsiTheme;
    *major = t.startsWith(QLatin1String("major"));
    return t;
}

} // namespace

// ---- packing

QByteArray packAtom(const Inline &a)
{
    QByteArray out;
    QDataStream s(&out, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << qint8(a.kind) << qint8(a.role) << a.tag << a.key << a.display << a.raw << a.look;
    return out;
}

Inline unpackAtom(const QByteArray &packed)
{
    Inline a;
    QDataStream s(packed);
    s.setVersion(QDataStream::Qt_6_0);
    qint8 kind = 0, role = 0;
    s >> kind >> role >> a.tag >> a.key >> a.display >> a.raw >> a.look;
    if (s.status() != QDataStream::Ok) a.look.clear();   // (an atom packed before the look was kept)
    a.kind = kind == Inline::RunAtom ? Inline::RunAtom : Inline::ParaAtom;
    a.role = role == Inline::Open ? Inline::Open : role == Inline::Close ? Inline::Close : Inline::Single;
    return a;
}

std::optional<double> advanceTopOf(const Inline &atom)
{
    if (atom.kind != Inline::RunAtom || atom.tag != QLatin1String("instrText")) return std::nullopt;
    static const QRegularExpression advance(QStringLiteral("^\\s*ADVANCE\\b.*?\\\\y\\s*(-?[0-9]+(?:\\.[0-9]+)?)"), QRegularExpression::CaseInsensitiveOption);
    QString text = QString::fromUtf8(atom.raw);
    text.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    const QRegularExpressionMatch m = advance.match(text);
    if (!m.hasMatch()) return std::nullopt;
    return std::clamp(m.captured(1).toDouble(), 0.0, 1584.0);   // (no page is taller than 22 inches)
}

QByteArray packBlocks(const QVector<Block> &blocks)
{
    QByteArray out;
    QDataStream s(&out, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << qint32(blocks.size());
    for (const Block &b : blocks) s << qint8(b.role) << b.tag << b.key << b.display << b.raw;
    return out;
}

QVector<Block> unpackBlocks(const QByteArray &packed)
{
    QVector<Block> out;
    QDataStream s(packed);
    s.setVersion(QDataStream::Qt_6_0);
    qint32 n = 0;
    s >> n;
    for (qint32 i = 0; i < n && s.status() == QDataStream::Ok && i < 1000000; ++i) {
        Block b;
        qint8 role = 0;
        s >> role >> b.tag >> b.key >> b.display >> b.raw;
        b.isRaw = true;
        b.role = role == Inline::Open ? Inline::Open : role == Inline::Close ? Inline::Close : Inline::Single;
        if (s.status() == QDataStream::Ok) out.push_back(b);
    }
    return out;
}

namespace {
struct ByteStore {
    QVector<QByteArray> items;
    QHash<QByteArray, int> index;
    quint64 generation = 1;
    int pins = 0;   // the copies that hold what their formats refer to
};

// (Never destroyed: a copy kept in a static is let go after a static of this file would be, and its pin says so to the store.)
ByteStore &byteStore()
{
    static ByteStore &s = *new ByteStore;
    return s;
}
} // namespace

int storeBytes(const QByteArray &bytes)
{
    ByteStore &s = byteStore();
    const auto it = s.index.constFind(bytes);
    if (it != s.index.constEnd()) return it.value();
    const int key = int(s.items.size()) + 1;   // (0 is no key)
    s.items.push_back(bytes);
    s.index.insert(bytes, key);
    return key;
}

QByteArray storedBytesOf(int key)
{
    const ByteStore &s = byteStore();
    return key >= 1 && key <= s.items.size() ? s.items[key - 1] : QByteArray();
}

void setStored(QTextFormat &format, int property, const QByteArray &bytes) { format.setProperty(property, storeBytes(bytes)); }

QByteArray storedBytes(const QTextFormat &format, int property) { return format.hasProperty(property) ? storedBytesOf(format.intProperty(property)) : QByteArray(); }

void clearByteStore()
{
    ByteStore &s = byteStore();
    s.items.clear();
    s.index.clear();
    ++s.generation;
}

quint64 byteStoreGeneration() { return byteStore().generation; }

bool byteStoreIsPinned() { return byteStore().pins > 0; }

std::shared_ptr<void> pinByteStore()
{
    static int token = 0;
    ++byteStore().pins;
    return std::shared_ptr<void>(&token, [](void *) {
        ByteStore &s = byteStore();
        // (The last copy let go of with no document open: the store is emptied then, as it would have been when the last document closed.)
        if (--s.pins == 0 && !anyDocumentIsOpen()) clearByteStore();
    });
}

QByteArray packFormat(const QTextCharFormat &format)
{
    QByteArray out;
    QDataStream s(&out, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << static_cast<const QTextFormat &>(format);
    return out;
}

QTextCharFormat unpackFormat(const QByteArray &packed)
{
    QDataStream s(packed);
    s.setVersion(QDataStream::Qt_6_0);
    QTextFormat f;
    s >> f;
    return s.status() == QDataStream::Ok ? f.toCharFormat() : QTextCharFormat();
}

QString packOtherFonts(const Fonts &f)
{
    const QChar sep(0x1f);
    return f.eastAsia + sep + f.cs + sep + f.eastAsiaTheme + sep + f.csTheme + sep + f.hint;
}

Fonts unpackOtherFonts(const QString &packed)
{
    Fonts f;
    const QStringList parts = packed.split(QChar(0x1f));
    if (parts.size() >= 5) {
        f.eastAsia = parts[0];
        f.cs = parts[1];
        f.eastAsiaTheme = parts[2];
        f.csTheme = parts[3];
        f.hint = parts[4];
    }
    return f;
}

QByteArray packTabs(const QVector<TabStop> &tabs)
{
    QByteArray out;
    QDataStream s(&out, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << qint32(tabs.size());
    for (const TabStop &t : tabs) s << qint32(t.pos) << t.val << t.leader;
    return out;
}

QVector<TabStop> unpackTabs(const QByteArray &packed)
{
    QVector<TabStop> out;
    QDataStream s(packed);
    s.setVersion(QDataStream::Qt_6_0);
    qint32 n = 0;
    s >> n;
    for (qint32 i = 0; i < n && s.status() == QDataStream::Ok && i < 1000; ++i) {
        qint32 pos = 0;
        TabStop t;
        s >> pos >> t.val >> t.leader;
        t.pos = pos;
        if (s.status() == QDataStream::Ok) out.push_back(t);
    }
    return out;
}

QByteArray packRaw(const QVector<RawChild> &children)
{
    QByteArray out;
    QDataStream s(&out, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << qint32(children.size());
    for (const RawChild &c : children) s << qint32(c.rank) << c.xml;
    return out;
}

QVector<RawChild> unpackRaw(const QByteArray &packed)
{
    QVector<RawChild> out;
    QDataStream s(packed);
    s.setVersion(QDataStream::Qt_6_0);
    qint32 n = 0;
    s >> n;
    for (qint32 i = 0; i < n && s.status() == QDataStream::Ok && i < 100000; ++i) {
        qint32 rank = 0;
        QByteArray xml;
        s >> rank >> xml;
        if (s.status() == QDataStream::Ok) out.push_back({rank, xml});
    }
    return out;
}

QColor highlightColor(const QString &name)
{
    int n = 0;
    const tp::HighlightColor *all = tp::highlightColors(&n);
    for (int i = 0; i < n; ++i)
        if (name == QLatin1String(all[i].name)) return QColor::fromRgb(all[i].rgb);
    return QColor();
}

QString highlightName(const QColor &c)
{
    // The nearest of the fifteen.
    int best = 0, bestDistance = 1 << 30, n = 0;
    const tp::HighlightColor *all = tp::highlightColors(&n);
    for (int i = 0; i < n; ++i) {
        const QColor k = QColor::fromRgb(all[i].rgb);
        const int d = (k.red() - c.red()) * (k.red() - c.red()) + (k.green() - c.green()) * (k.green() - c.green()) + (k.blue() - c.blue()) * (k.blue() - c.blue());
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return QString::fromLatin1(all[best].name);
}

QStringList highlightNames()
{
    QStringList out;
    int n = 0;
    const tp::HighlightColor *all = tp::highlightColors(&n);
    for (int i = 0; i < n; ++i) out << QString::fromLatin1(all[i].name);
    return out;
}

bool isDeletedAway(const Paragraph &paragraph)
{
    const ParaProps &p = paragraph.props;
    if (!p.markRun) return false;
    static const QRegularExpression deleted(QStringLiteral("^<[^\\s:>/]+:(del|moveFrom)[\\s/>]"));
    bool markDeleted = false;
    for (const RawChild &ch : p.markRun->extra)
        markDeleted = markDeleted || deleted.match(QString::fromUtf8(ch.xml.left(60))).hasMatch();
    if (!markDeleted) return false;
    // What the paragraph shows once what the tracked changes deleted is left out.
    int inDeletion = 0;
    for (const Inline &in : paragraph.content) {
        if (in.kind == Inline::ParaAtom) {
            if (in.tag == QLatin1String("del") || in.tag == QLatin1String("moveFrom")) inDeletion += in.role == Inline::Open ? 1 : in.role == Inline::Close ? -1 : 0;
            continue;
        }
        if (inDeletion > 0) continue;
        if (in.kind == Inline::Text) {
            if (!in.text.isEmpty()) return false;
        } else if (in.tag == QLatin1String("drawing") || in.tag == QLatin1String("pict") || in.tag == QLatin1String("object") || in.tag == QLatin1String("footnoteReference") ||
                   in.tag == QLatin1String("endnoteReference") || in.tag == QLatin1String("sym") || in.tag == QLatin1String("br") || in.tag == QLatin1String("cr") || in.tag == QLatin1String("ptab")) {
            return false;
        }
    }
    return true;
}

bool isAtom(const QTextCharFormat &format) { return format.hasProperty(prop::Atom); }

QTextCharFormat withoutAtom(QTextCharFormat f)
{
    f.clearProperty(prop::Atom);
    f.clearProperty(tp::Field);
    return f;
}

// ---- runs

QString languageOf(const QVector<RawChild> &extra)
{
    static const QRegularExpression element(QStringLiteral("^<(?:\\w+:)?lang[\\s/>]")), value(QStringLiteral("\\s(?:\\w+:)?val=\"([^\"]*)\""));
    for (const RawChild &child : extra) {
        const QString xml = QString::fromUtf8(child.xml.left(400));
        if (!element.match(xml).hasMatch()) continue;
        return value.match(xml).captured(1).trimmed();
    }
    return QString();
}

namespace {

// The underlines a file names (w:u's val), as Qt's line style and the tp::UnderlineKind flags beside it (1 double, 2 words only, 4 heavy, 8 long dashes),
// so that each is read as what it is and written as it was.
struct UnderlineVal {
    const char *val;
    QTextCharFormat::UnderlineStyle style;
    int kind;
};
const UnderlineVal kUnderlineVals[] = {
    {"single", QTextCharFormat::SingleUnderline, 0},          {"words", QTextCharFormat::SingleUnderline, 2},        {"double", QTextCharFormat::SingleUnderline, 1},
    {"thick", QTextCharFormat::SingleUnderline, 4},           {"dotted", QTextCharFormat::DotLine, 0},               {"dottedHeavy", QTextCharFormat::DotLine, 4},
    {"dash", QTextCharFormat::DashUnderline, 0},              {"dashedHeavy", QTextCharFormat::DashUnderline, 4},    {"dashLong", QTextCharFormat::DashUnderline, 8},
    {"dashLongHeavy", QTextCharFormat::DashUnderline, 12},    {"dotDash", QTextCharFormat::DashDotLine, 0},          {"dashDotHeavy", QTextCharFormat::DashDotLine, 4},
    {"dotDotDash", QTextCharFormat::DashDotDotLine, 0},       {"dashDotDotHeavy", QTextCharFormat::DashDotDotLine, 4}, {"wave", QTextCharFormat::WaveUnderline, 0},
    {"wavyHeavy", QTextCharFormat::WaveUnderline, 4},         {"wavyDouble", QTextCharFormat::WaveUnderline, 1},
};

} // namespace

namespace {

// An element of a run's properties that holds an OpenType choice, kept as written: the choice's property and the number it comes to (0: the default; -1: it says
// nothing that can be used). Only the start of an element is read, and no more than twenty sets of a list.
struct OpenTypeElement {
    int property = 0;
    int value = -1;
};

constexpr int kMostOpenTypeBytes = 4000;

bool onOff(const QString &val, bool none)
{
    if (val.isEmpty()) return none;
    return val == QLatin1String("1") || val == QLatin1String("true") || val == QLatin1String("on");
}

// Which choice an element is of (an index into the five of reconcileOpenType, in the order of the schema), or -1: only the element's name is looked at, so that
// the elements of a run that are not these cost no more than that.
int openTypeKind(const QByteArray &xml)
{
    if (xml.size() < 4 || xml[0] != '<') return -1;
    qsizetype end = 1, local = 1;
    while (end < xml.size() && xml[end] != ' ' && xml[end] != '>' && xml[end] != '/' && xml[end] != '\t' && xml[end] != '\n' && xml[end] != '\r') {
        if (xml[end] == ':') local = end + 1;
        ++end;
    }
    const QByteArrayView name = QByteArrayView(xml).mid(local, end - local);
    static const char *const names[] = {"ligatures", "numForm", "numSpacing", "stylisticSets", "cntxtAlts"};
    for (int i = 0; i < 5; ++i)
        if (name == QByteArrayView(names[i])) return i;
    return -1;
}

OpenTypeElement openTypeElement(const RawChild &ch)
{
    if (openTypeKind(ch.xml) < 0) return OpenTypeElement();
    static const QRegularExpression head(QStringLiteral("^<(?:[^\\s:>/]+:)?(ligatures|numForm|numSpacing|stylisticSets|cntxtAlts)(?=[\\s/>])"));
    static const QRegularExpression valueOf(QStringLiteral("\\bval=\"(\\w{0,64})\""));
    static const QRegularExpression setOf(QStringLiteral("<(?:[^\\s:>/]+:)?styleSet(?=[\\s/>])([^>]*)>"));
    static const QRegularExpression idOf(QStringLiteral("\\bid=\"(\\d{1,4})\""));
    OpenTypeElement out;
    const QString xml = QString::fromUtf8(ch.xml.left(kMostOpenTypeBytes));
    const QRegularExpressionMatch m = head.match(xml);
    if (!m.hasMatch()) return out;
    const QString name = m.captured(1);
    const qsizetype end = xml.indexOf(QLatin1Char('>'));
    const QRegularExpressionMatch v = valueOf.match(xml.left(end < 0 ? xml.size() : end));
    const QString val = v.hasMatch() ? v.captured(1) : QString();
    if (name == QLatin1String("ligatures")) {
        out.property = tp::Ligatures;
        if (const int kinds = tp::ot::ligatureKindsOfName(val); kinds >= 0) out.value = tp::ot::ligatureValueOfKinds(kinds);
    } else if (name == QLatin1String("numForm")) {
        out.property = tp::NumberStyle;
        out.value = val == QLatin1String("lining") ? 1 : val == QLatin1String("oldStyle") ? 2 : val == QLatin1String("default") ? 0 : -1;
    } else if (name == QLatin1String("numSpacing")) {
        out.property = tp::NumberSpacing;
        out.value = val == QLatin1String("proportional") ? 1 : val == QLatin1String("tabular") ? 2 : val == QLatin1String("default") ? 0 : -1;
    } else if (name == QLatin1String("cntxtAlts")) {
        out.property = tp::ContextualAlts;
        out.value = onOff(val, true) ? 1 : 2;
    } else {
        // (the first set that is on, of at most twenty listed)
        out.property = tp::StylisticSet;
        out.value = 0;
        int seen = 0;
        for (QRegularExpressionMatchIterator it = setOf.globalMatch(xml); it.hasNext() && seen < tp::ot::kMostStylisticSet; ++seen) {
            const QString attrs = it.next().captured(1);
            const QRegularExpressionMatch id = idOf.match(attrs), on = valueOf.match(attrs);
            const int n = id.hasMatch() ? id.captured(1).toInt() : 0;
            if (n >= 1 && n <= tp::ot::kMostStylisticSet && onOff(on.hasMatch() ? on.captured(1) : QString(), true)) {
                out.value = n;
                break;
            }
        }
    }
    return out;
}

// The element that says a choice, in a prefix the file's root declares (the w14 of the file is where they are put).
QByteArray openTypeXml(int property, int value)
{
    switch (property) {
    case tp::Ligatures: {
        return "<w14:ligatures w14:val=\"" + tp::ot::ligatureNameOfKinds(tp::ot::ligatureKindsOf(value)) + "\"/>";
    }
    case tp::NumberStyle: return value == 1 ? "<w14:numForm w14:val=\"lining\"/>" : "<w14:numForm w14:val=\"oldStyle\"/>";
    case tp::NumberSpacing: return value == 1 ? "<w14:numSpacing w14:val=\"proportional\"/>" : "<w14:numSpacing w14:val=\"tabular\"/>";
    case tp::StylisticSet: return "<w14:stylisticSets><w14:styleSet w14:id=\"" + QByteArray::number(value) + "\" w14:val=\"1\"/></w14:stylisticSets>";
    default: return value == 1 ? "<w14:cntxtAlts/>" : "<w14:cntxtAlts w14:val=\"0\"/>";
    }
}

// Whether a property's number is one the file can say.
bool openTypeValueIsSayable(int property, int value)
{
    switch (property) {
    case tp::Ligatures: return value == tp::ot::kLigNone || value == tp::ot::kLigAllOlder || (value >= tp::ot::kLigBase + 1 && value < tp::ot::kLigBase + 16);
    case tp::StylisticSet: return value >= 1 && value <= tp::ot::kMostStylisticSet;
    default: return value == 1 || value == 2;
    }
}

// Makes a run's kept elements say what its format says: an element the file wrote that still says it stays as written; one whose choice was changed or cleared goes,
// and a choice the file had no element for is written.
void reconcileOpenType(QVector<RawChild> *extra, const QTextCharFormat &f)
{
    static const int properties[] = {tp::Ligatures, tp::NumberStyle, tp::NumberSpacing, tp::StylisticSet, tp::ContextualAlts};
    int now[5];
    bool kept[5] = {};
    for (int k = 0; k < 5; ++k) now[k] = f.hasProperty(properties[k]) ? f.intProperty(properties[k]) : 0;
    // (Each element is looked at once. The ones that stay are given the places of the schema among the w14 elements, after the others the file has.)
    for (int i = 0; i < extra->size();) {
        const int k = openTypeKind(extra->at(i).xml);
        if (k < 0) {
            ++i;
            continue;
        }
        const OpenTypeElement e = openTypeElement(extra->at(i));
        if (e.value < 0) {   // (one that says nothing usable: left as it is)
            ++i;
        } else if (e.value == now[k]) {
            kept[k] = true;
            (*extra)[i].rank = office::wml::runChildRank("ligatures") + 1 + k;
            ++i;
        } else {
            extra->removeAt(i);
        }
    }
    for (int k = 0; k < 5; ++k) {
        if (kept[k] || !openTypeValueIsSayable(properties[k], now[k])) continue;
        RawChild c;
        c.rank = office::wml::runChildRank("ligatures") + 1 + k;
        c.xml = openTypeXml(properties[k], now[k]);
        int at = 0;
        while (at < extra->size() && extra->at(at).rank <= c.rank) ++at;
        extra->insert(at, c);
    }
}

} // namespace

QTextCharFormat charFormatOf(const RunProps &r, const Theme *theme, const RunProps *direct)
{
    QTextCharFormat cf;
    cf.setFontPointSize(r.size.value_or(20) / 2.0);
    if (r.bold.value_or(false)) cf.setFontWeight(QFont::Bold);
    if (r.italic.value_or(false)) cf.setFontItalic(true);

    // The underline's line is Qt's style; double, words only, and thick are the engine's own kinds beside it.
    if (r.underline && r.underline->val != QLatin1String("none") && !r.underline->val.isEmpty()) {
        const QString u = r.underline->val;
        int kind = 0;
        QTextCharFormat::UnderlineStyle style = QTextCharFormat::SingleUnderline;
        for (const UnderlineVal &v : kUnderlineVals)
            if (u == QLatin1String(v.val)) {
                style = v.style;
                kind = v.kind;
            }
        cf.setUnderlineStyle(style);
        if (kind) cf.setProperty(tp::UnderlineKind, kind);
        const QString uc = r.underline->color;
        if (uc.size() == 6) cf.setUnderlineColor(QColor(QLatin1Char('#') + uc));
        if (!r.underline->attrs.isEmpty()) cf.setProperty(prop::UnderlineAttrs, QString::fromUtf8(r.underline->attrs));
    }
    if (r.strike.value_or(false) || r.dstrike.value_or(false)) cf.setFontStrikeOut(true);
    if (r.dstrike.value_or(false)) cf.setProperty(prop::DoubleStrike, true);
    if (r.caps.value_or(false)) cf.setFontCapitalization(QFont::AllUppercase);
    else if (r.smallCaps.value_or(false)) cf.setFontCapitalization(QFont::SmallCaps);
    if (r.vertAlign == QLatin1String("superscript")) cf.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
    else if (r.vertAlign == QLatin1String("subscript")) cf.setVerticalAlignment(QTextCharFormat::AlignSubScript);
    if (r.spacing && *r.spacing != 0) {
        cf.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        cf.setFontLetterSpacing(*r.spacing / 20.0);
    }
    if (r.scale && *r.scale != 100) cf.setFontStretch(std::clamp(*r.scale, 1, 600));
    if (r.position && *r.position != 0) cf.setProperty(prop::Raised, *r.position);
    if (r.kern && *r.kern > 0) cf.setProperty(tp::KernAbove, *r.kern / 2.0);   // (a run that says none isn't kerned: the engine's word processor lines keep to the file)
    if (r.vanish.value_or(false)) cf.setProperty(tp::HiddenText, true);
    if (r.noProof.value_or(false)) cf.setProperty(tp::NoProof, true);
    if (const QString language = languageOf(r.extra); !language.isEmpty()) cf.setProperty(tp::Language, language);   // (spelling follows it)
    if (!r.style.isEmpty()) cf.setProperty(tp::CharStyle, r.style);

    // The typefaces: a theme font names no family (the engine takes the document's font scheme).
    if (r.fonts) {
        bool major = false;
        const QString themeName = themeSlotOfFonts(*r.fonts, &major);
        const QString family = !r.fonts->ascii.isEmpty() ? r.fonts->ascii : r.fonts->hAnsi;
        if (!themeName.isEmpty()) cf.setProperty(tp::ThemeFont, major ? QStringLiteral("major") : QStringLiteral("minor"));
        else if (!family.isEmpty()) cf.setFontFamilies({family});
    }
    if (!cf.hasProperty(QTextFormat::FontFamilies) && !cf.hasProperty(tp::ThemeFont)) cf.setProperty(tp::ThemeFont, QStringLiteral("minor"));

    if (r.color && r.color->val != QLatin1String("auto")) {
        QColor c;
        if (r.color->val.size() == 6) c = QColor(QLatin1Char('#') + r.color->val);
        if (!c.isValid()) c = themed(*r.color, theme);
        if (c.isValid()) {
            cf.setForeground(QBrush(c));
            cf.setProperty(tp::ColorRefP, ColorRef::rgb(c).toString());
            if (!r.color->theme.isEmpty() || !r.color->tint.isEmpty() || !r.color->shade.isEmpty()) {
                cf.setProperty(prop::ColorAttrs, r.color->theme + QLatin1Char(';') + r.color->tint + QLatin1Char(';') + r.color->shade);
                cf.setProperty(prop::ColorAttrsRgb, hex(c));
            }
        }
    }
    if (!r.highlight.isEmpty() && r.highlight != QLatin1String("none")) {
        const QColor h = highlightColor(r.highlight);
        if (h.isValid()) cf.setProperty(tp::HighlightRefP, ColorRef::rgb(h).toString());
    }
    // The shading the run states (w:shd, a plain fill): drawn as the color behind the letters, as a highlight is (a highlight, which is over it, stays the color shown).
    for (const RawChild &ch : r.extra) {
        static const QRegularExpression shade(QStringLiteral("^<w:shd\\b[^>]*?\\bw:fill=\"([0-9A-Fa-f]{6})\""));
        static const QRegularExpression pattern(QStringLiteral("\\bw:val=\"(\\w+)\""));
        if (!ch.xml.startsWith("<w:shd")) continue;
        const QString head = QString::fromUtf8(ch.xml.left(400));
        const QRegularExpressionMatch m = shade.match(head), v = pattern.match(head);
        if (!m.hasMatch() || (v.hasMatch() && v.captured(1) != QLatin1String("clear"))) continue;   // (a pattern is not a plain fill)
        const QString fill = m.captured(1).toUpper();
        cf.setProperty(prop::CharShade, fill);
        if (!cf.hasProperty(tp::HighlightRefP)) cf.setProperty(tp::HighlightRefP, ColorRef::rgb(QColor(QLatin1Char('#') + fill)).toString());
    }
    // The OpenType choices the run asks for (w14:ligatures, numForm, numSpacing, stylisticSets, and cntxtAlts, kept as written); a run that says nothing has what
    // the text engine gives a word processor's text (no ligatures).
    for (const RawChild &ch : r.extra) {
        const OpenTypeElement e = openTypeElement(ch);
        if (e.property && e.value > 0) cf.setProperty(e.property, e.value);
    }
    if (!r.extra.isEmpty()) setStored(cf, prop::RawRPr, packRaw(r.extra));
    if (direct && direct->fonts && direct->fonts->hasOtherScripts()) cf.setProperty(prop::FontsOther, packOtherFonts(*direct->fonts));
    return cf;
}

RunProps runPropsOf(const QTextCharFormat &f)
{
    RunProps r;
    Fonts fonts;
    if (f.hasProperty(QTextFormat::FontFamilies) && !f.fontFamilies().toStringList().isEmpty()) {
        fonts.ascii = fonts.hAnsi = f.fontFamilies().toStringList().first();
    } else {
        const QString p = f.stringProperty(tp::ThemeFont) == QLatin1String("major") ? QStringLiteral("major") : QStringLiteral("minor");
        fonts.asciiTheme = fonts.hAnsiTheme = p + QStringLiteral("HAnsi");
    }
    // (The other scripts' fonts are those the run said, if it said any.)
    if (f.hasProperty(prop::FontsOther)) {
        const Fonts other = unpackOtherFonts(f.stringProperty(prop::FontsOther));
        fonts.eastAsia = other.eastAsia;
        fonts.cs = other.cs;
        fonts.eastAsiaTheme = other.eastAsiaTheme;
        fonts.csTheme = other.csTheme;
        fonts.hint = other.hint;
    }
    r.fonts = fonts;
    r.bold = f.fontWeight() >= QFont::DemiBold;
    r.italic = f.fontItalic();
    const QTextCharFormat::UnderlineStyle us = f.underlineStyle();
    Underline u;
    const int kind = f.intProperty(tp::UnderlineKind);
    if (us == QTextCharFormat::NoUnderline) {
        u.val = QStringLiteral("none");
    } else {
        // The one with this line and these flags; with flags that no name has together (JeffPub's double and thick, kind 5), the one that has most of them, and of
        // equal ones the first of double, words only, and thick; else the plain line.
        const UnderlineVal *best = nullptr;
        auto bits = [](int n) { return (n & 1) + ((n >> 1) & 1) + ((n >> 2) & 1) + ((n >> 3) & 1); };
        for (const UnderlineVal &v : kUnderlineVals) {
            if (v.style != us || (v.kind & ~kind) != 0) continue;
            if (!best || bits(v.kind) > bits(best->kind) || (bits(v.kind) == bits(best->kind) && v.kind < best->kind)) best = &v;
        }
        u.val = QString::fromLatin1(best ? best->val : "single");
    }
    if (us != QTextCharFormat::NoUnderline && f.hasProperty(QTextFormat::TextUnderlineColor)) u.color = hex(f.underlineColor());
    if (us != QTextCharFormat::NoUnderline && f.hasProperty(prop::UnderlineAttrs)) u.attrs = f.stringProperty(prop::UnderlineAttrs).toUtf8();
    r.underline = u;
    const bool strike = f.fontStrikeOut(), dstrike = f.boolProperty(prop::DoubleStrike);
    r.strike = strike && !dstrike;
    r.dstrike = strike && dstrike;
    r.caps = f.fontCapitalization() == QFont::AllUppercase;
    r.smallCaps = f.fontCapitalization() == QFont::SmallCaps;
    r.vanish = f.boolProperty(tp::HiddenText) && f.intProperty(prop::TrackedDeleted) != prop::HiddenByDeletion;   // (hidden only because a change deleted it: the run doesn't say so)
    r.noProof = f.boolProperty(tp::NoProof);
    r.vertAlign = f.verticalAlignment() == QTextCharFormat::AlignSuperScript ? QStringLiteral("superscript")
                  : f.verticalAlignment() == QTextCharFormat::AlignSubScript ? QStringLiteral("subscript")
                                                                             : QStringLiteral("baseline");
    if (f.hasProperty(QTextFormat::FontPointSize)) r.size = std::clamp(int(std::lround(f.fontPointSize() * 2)), 1, 4000);
    r.spacing = f.hasProperty(QTextFormat::FontLetterSpacing) && f.fontLetterSpacingType() == QFont::AbsoluteSpacing ? int(std::lround(f.fontLetterSpacing() * 20)) : 0;
    if (f.hasProperty(QTextFormat::FontStretch) && f.fontStretch() != 100) r.scale = std::clamp(f.fontStretch(), 1, 600);
    r.position = f.intProperty(prop::Raised);
    r.kern = f.hasProperty(tp::KernAbove) ? std::max(0, int(std::lround(f.property(tp::KernAbove).toDouble() * 2))) : 0;
    Color color{QStringLiteral("auto"), QString(), QString(), QString()};
    if (f.hasProperty(QTextFormat::ForegroundBrush) && f.foreground().style() != Qt::NoBrush) {
        const QColor c = f.foreground().color();
        color.val = hex(c);
        const QString attrs = f.stringProperty(prop::ColorAttrs);
        if (!attrs.isEmpty() && f.stringProperty(prop::ColorAttrsRgb) == color.val) {
            const QStringList parts = attrs.split(QLatin1Char(';'));
            color.theme = parts.value(0);
            color.tint = parts.value(1);
            color.shade = parts.value(2);
        }
    }
    r.color = color;
    const QString h = f.stringProperty(tp::HighlightRefP);
    r.highlight = h.isEmpty() ? QStringLiteral("none") : highlightName(ColorRef::fromString(h).rgbValue());
    r.style = f.stringProperty(tp::CharStyle);
    if (f.hasProperty(prop::RawRPr)) r.extra = unpackRaw(storedBytes(f, prop::RawRPr));
    reconcileOpenType(&r.extra, f);
    // The shading and the border a person gave the text, when the run keeps none as the file wrote it (the color behind the letters is the shading's, not a highlight).
    {
        const QString shade = f.stringProperty(prop::CharShade);
        const bool shadeColor = !shade.isEmpty() && h == ColorRef::rgb(QColor(QLatin1Char('#') + shade)).toString();
        if (shadeColor) r.highlight = QStringLiteral("none");
        bool keptShade = false, keptBorder = false;
        for (const RawChild &ch : std::as_const(r.extra)) {
            keptShade = keptShade || ch.xml.startsWith("<w:shd");
            keptBorder = keptBorder || ch.xml.startsWith("<w:bdr");
        }
        auto put = [&r](const QByteArray &xml, const char *name) {
            RawChild c;
            c.rank = office::wml::runChildRank(name);
            c.xml = xml;
            int at = 0;
            while (at < r.extra.size() && r.extra.at(at).rank <= c.rank) ++at;
            r.extra.insert(at, c);
        };
        const QStringList border = f.stringProperty(prop::CharBorder).split(QLatin1Char(';'));
        if (!keptBorder && border.size() == 4 && f.hasProperty(tp::RunBorder))
            put("<w:bdr w:val=\"" + border[0].toUtf8() + "\" w:sz=\"" + border[1].toUtf8() + "\" w:space=\"" + border[2].toUtf8() + "\" w:color=\"" + (border[3].isEmpty() ? QByteArray("auto") : border[3].toUtf8()) + "\"/>", "bdr");
        if (!keptShade && !shade.isEmpty()) put("<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"" + shade.toUtf8() + "\"/>", "shd");
    }
    return r;
}

// ---- paragraphs

namespace {

// A color the file writes as six hexadecimal digits; invalid for "auto" and anything else.
QColor hexColor(const QString &v)
{
    static const QRegularExpression six(QStringLiteral("^[0-9A-Fa-f]{6}$"));
    return six.match(v).hasMatch() ? QColor(QLatin1Char('#') + v) : QColor();
}

// One side of a paragraph's borders as the text engine draws it: the style, as one of the few it has.
tp::BoxSide sideOf(const std::optional<Border> &b)
{
    tp::BoxSide s;
    if (!b || !b->visible()) return s;
    const QString v = b->val;
    s.style = v == QLatin1String("double") || v == QLatin1String("triple") || v.startsWith(QLatin1String("thinThick")) || v.startsWith(QLatin1String("thickThin")) ? QStringLiteral("double")
              : v == QLatin1String("dotted") ? QStringLiteral("dotted")
              : v == QLatin1String("dotDash") || v == QLatin1String("dotDotDash") || v == QLatin1String("dashSmallGap") ? v   // (the dash-dot forms the text engine draws as they are)
              : v.startsWith(QLatin1String("dash")) || v.startsWith(QLatin1String("dot")) ? QStringLiteral("dashed")
                                                                                         : QStringLiteral("single");
    s.eighths = std::clamp(b->size, 1, 96);
    s.space = std::clamp(b->space, 0, 31);
    s.color = hexColor(b->color);
    return s;
}

// The color a paragraph is filled with by its shading (a pattern's two colors blended by its share), invalid for none.
QColor fillOf(const std::optional<Shading> &shd)
{
    if (!shd) return QColor();
    const QString v = shd->val;
    const QColor fore = hexColor(shd->color).isValid() ? hexColor(shd->color) : QColor(Qt::black), back = hexColor(shd->fill).isValid() ? hexColor(shd->fill) : QColor(Qt::white);
    if (v == QLatin1String("solid")) return fore;
    if (v == QLatin1String("clear") || v.isEmpty() || v == QLatin1String("nil")) return hexColor(shd->fill);
    if (v.startsWith(QLatin1String("pct"))) {
        bool ok = false;
        const int share = v.mid(3).toInt(&ok);
        if (!ok || share <= 0 || share >= 100) return QColor();
        auto mix = [&](int a, int b) { return int(std::lround(b + (a - b) * share / 100.0)); };
        return QColor(mix(fore.red(), back.red()), mix(fore.green(), back.green()), mix(fore.blue(), back.blue()));
    }
    return QColor();
}

} // namespace

QTextBlockFormat blockFormatOf(const ParaProps &p)
{
    QTextBlockFormat bf;
    const QString jc = p.jc;
    if (jc == QLatin1String("center")) bf.setAlignment(Qt::AlignHCenter);
    else if (jc == QLatin1String("right") || jc == QLatin1String("end")) bf.setAlignment(Qt::AlignRight);
    else if (jc == QLatin1String("both") || jc == QLatin1String("distribute") || jc == QLatin1String("highKashida") || jc == QLatin1String("lowKashida") || jc == QLatin1String("mediumKashida") || jc == QLatin1String("thaiDistribute"))
        bf.setAlignment(Qt::AlignJustify);
    else bf.setAlignment(Qt::AlignLeft);
    if (jc == QLatin1String("distribute") || jc == QLatin1String("thaiDistribute") || jc.endsWith(QLatin1String("Kashida"))) bf.setProperty(prop::JcRaw, jc);
    bf.setTopMargin(p.before.value_or(0) / 20.0);
    bf.setBottomMargin(p.after.value_or(0) / 20.0);
    if (p.beforeAuto.value_or(false)) bf.setProperty(tp::SpaceBeforeAuto, true);
    if (p.afterAuto.value_or(false)) bf.setProperty(tp::SpaceAfterAuto, true);
    bf.setLeftMargin(p.indLeft.value_or(0) / 20.0);
    bf.setRightMargin(p.indRight.value_or(0) / 20.0);
    bf.setTextIndent(p.indFirst.value_or(0) / 20.0);
    const int line = p.line.value_or(240);
    if (p.lineRule == QLatin1String("exact")) bf.setLineHeight(std::max(1, line) / 20.0, QTextBlockFormat::FixedHeight);
    else if (p.lineRule == QLatin1String("atLeast")) bf.setLineHeight(std::max(1, line) / 20.0, QTextBlockFormat::MinimumHeight);
    // (A multiple written as a negative number is read as its size: a file converted from an older format has them.)
    else if (std::abs(line) != 240) bf.setLineHeight(std::max(1, std::abs(line)) * 100.0 / 240.0, QTextBlockFormat::ProportionalHeight);
    if (p.keepNext.value_or(false)) bf.setProperty(tp::KeepWithNext, true);
    if (p.keepLines.value_or(false)) bf.setProperty(tp::KeepTogether, true);
    if (p.widowControl.value_or(true)) bf.setProperty(tp::WidowControl, true);
    if (p.pageBreakBefore.value_or(false)) bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
    if (p.contextualSpacing.value_or(false)) bf.setProperty(tp::ContextualSpacing, true);
    if (p.suppressAutoHyphens.value_or(false)) bf.setProperty(tp::NoAutoHyphen, true);
    if (!p.overflowPunct.value_or(true)) bf.setProperty(tp::NoHangPunct, true);
    {
        const tp::ParaBox box = boxOf(p);
        if (box.any()) bf.setProperty(tp::Borders, box.spec());
    }
    if (p.outlineLvl) bf.setProperty(prop::Outline, *p.outlineLvl);
    if (!p.style.isEmpty()) bf.setProperty(tp::StyleName, p.style);
    if (p.numId && *p.numId > 0) {
        bf.setProperty(prop::NumId, *p.numId);
        bf.setProperty(prop::NumLevel, p.ilvl.value_or(0));
    }
    if (p.tabs && !p.tabs->isEmpty()) {
        QList<QTextOption::Tab> tabs;
        QString leaders, bars;
        int barCount = 0;
        for (const TabStop &t : *p.tabs) {
            QTextOption::Tab tab;
            tab.position = t.pos / 20.0;
            if (t.val == QLatin1String("right") || t.val == QLatin1String("end")) tab.type = QTextOption::RightTab;
            else if (t.val == QLatin1String("center")) tab.type = QTextOption::CenterTab;
            else if (t.val == QLatin1String("decimal")) {
                tab.type = QTextOption::DelimiterTab;
                tab.delimiter = QLatin1Char('.');
            } else if (t.val == QLatin1String("num")) {
                bf.setProperty(tp::NumberTab, t.pos / 20.0);   // (the stop of the number's tab: the engine has it for that tab alone)
                continue;
            } else if (t.val == QLatin1String("bar")) {
                if (barCount < 64 && ++barCount) bars += (bars.isEmpty() ? QString() : QStringLiteral(" ")) + QString::number(t.pos / 20.0, 'f', 2);   // (a vertical line, no room: the layout draws it)
                continue;
            }
            else tab.type = QTextOption::LeftTab;
            tabs << tab;
            leaders += t.leader == QLatin1String("dot") ? QLatin1Char('.')
                       : t.leader == QLatin1String("hyphen") ? QLatin1Char('-')
                       : (t.leader == QLatin1String("underscore") || t.leader == QLatin1String("heavy")) ? QLatin1Char('_')
                       : t.leader == QLatin1String("middleDot") ? QChar(0x00B7)
                                                                : QLatin1Char(' ');
        }
        if (!tabs.isEmpty()) bf.setTabPositions(tabs);   // (none is none, whether the paragraph says so or says nothing)
        if (!bars.isEmpty()) bf.setProperty(tp::BarTabs, bars);
        if (leaders.contains(QRegularExpression(QStringLiteral("[^ ]")))) bf.setProperty(tp::TabLeaders, leaders);
    }
    if (!p.extra.isEmpty()) setStored(bf, prop::RawPPr, packRaw(p.extra));
    if (!p.spacingAttrs.isEmpty()) setStored(bf, prop::SpacingAttrs, p.spacingAttrs);
    if (!p.indAttrs.isEmpty()) setStored(bf, prop::IndAttrs, p.indAttrs);
    if (!p.numExtra.isEmpty()) setStored(bf, prop::NumExtra, p.numExtra);
    return bf;
}

// The box (borders and fill) a paragraph's properties give.
tp::ParaBox boxOf(const ParaProps &p)
{
    tp::ParaBox box;
    if (p.borders) {
        box.top = sideOf(p.borders->top);
        box.left = sideOf(p.borders->left);
        box.bottom = sideOf(p.borders->bottom);
        box.right = sideOf(p.borders->right);
        box.between = sideOf(p.borders->between);
    }
    box.fill = fillOf(p.shading);
    return box;
}

// One side of w:pBdr as the program writes it: a line, or nil where the line is taken off (a style's).
QByteArray boxSideXml(const char *name, const tp::BoxSide &b)
{
    if (!b.visible()) return "<w:" + QByteArray(name) + " w:val=\"nil\"/>";
    return "<w:" + QByteArray(name) + " w:val=\"" + b.style.toUtf8() + "\" w:sz=\"" + QByteArray::number(b.eighths) + "\" w:space=\"" + QByteArray::number(b.space) + "\" w:color=\"" +
           (b.color.isValid() ? b.color.name().mid(1).toUpper().toLatin1() : QByteArray("auto")) + "\"/>";
}

ParaProps paraPropsOf(const QTextBlockFormat &f)
{
    ParaProps p;
    p.style = f.stringProperty(tp::StyleName);
    const Qt::Alignment al = f.alignment() & Qt::AlignHorizontal_Mask;
    p.jc = al == Qt::AlignHCenter ? QStringLiteral("center")
           : (al == Qt::AlignRight || al == Qt::AlignTrailing) ? QStringLiteral("right")
           : al == Qt::AlignJustify ? QStringLiteral("both")
                                    : QStringLiteral("left");
    // (An alignment that is a kind of justified keeps the kind it was, while it is still justified.)
    if (al == Qt::AlignJustify && f.hasProperty(prop::JcRaw)) p.jc = f.stringProperty(prop::JcRaw);
    p.before = int(std::lround(f.topMargin() * 20));
    p.after = int(std::lround(f.bottomMargin() * 20));
    p.indLeft = int(std::lround(f.leftMargin() * 20));
    p.indRight = int(std::lround(f.rightMargin() * 20));
    p.indFirst = int(std::lround(f.textIndent() * 20));
    switch (f.lineHeightType()) {
    case QTextBlockFormat::FixedHeight:
        p.line = int(std::lround(f.lineHeight() * 20));
        p.lineRule = QStringLiteral("exact");
        break;
    case QTextBlockFormat::MinimumHeight:
        p.line = int(std::lround(f.lineHeight() * 20));
        p.lineRule = QStringLiteral("atLeast");
        break;
    case QTextBlockFormat::ProportionalHeight:
        p.line = int(std::lround(f.lineHeight() * 240 / 100));
        p.lineRule = QStringLiteral("auto");
        break;
    default:
        p.line = 240;
        p.lineRule = QStringLiteral("auto");
    }
    p.keepNext = f.boolProperty(tp::KeepWithNext);
    p.keepLines = f.boolProperty(tp::KeepTogether);
    p.widowControl = f.boolProperty(tp::WidowControl);
    p.pageBreakBefore = (f.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) != 0;
    p.contextualSpacing = f.boolProperty(tp::ContextualSpacing);
    p.suppressAutoHyphens = f.boolProperty(tp::NoAutoHyphen);
    if (f.hasProperty(prop::Outline)) p.outlineLvl = f.intProperty(prop::Outline);
    if (f.hasProperty(prop::NumId)) {
        p.numId = f.intProperty(prop::NumId);
        p.ilvl = f.intProperty(prop::NumLevel);
    } else {
        p.numId = 0;
    }
    QVector<TabStop> tabs;
    const QString leaders = f.stringProperty(tp::TabLeaders);
    const QList<QTextOption::Tab> qtabs = f.tabPositions();
    for (int i = 0; i < qtabs.size(); ++i) {
        TabStop t;
        t.pos = int(std::lround(qtabs[i].position * 20));
        t.val = qtabs[i].type == QTextOption::RightTab ? QStringLiteral("right")
                : qtabs[i].type == QTextOption::CenterTab ? QStringLiteral("center")
                : qtabs[i].type == QTextOption::DelimiterTab ? QStringLiteral("decimal")
                                                              : QStringLiteral("left");
        const QChar leader = i < leaders.size() ? leaders[i] : QLatin1Char(' ');
        t.leader = leader == QLatin1Char('.') ? QStringLiteral("dot")
                   : leader == QLatin1Char('-') ? QStringLiteral("hyphen")
                   : leader == QLatin1Char('_') ? QStringLiteral("underscore")
                   : leader == QChar(0x00B7) ? QStringLiteral("middleDot")
                                              : QString();
        tabs.push_back(t);
    }
    for (const QString &at : f.stringProperty(tp::BarTabs).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        TabStop t;
        t.pos = int(std::lround(at.toDouble() * 20));
        t.val = QStringLiteral("bar");
        tabs.push_back(t);
    }
    std::stable_sort(tabs.begin(), tabs.end(), [](const TabStop &a, const TabStop &b) { return a.pos < b.pos; });
    p.tabs = tabs;
    if (f.hasProperty(prop::RawPPr)) p.extra = unpackRaw(storedBytes(f, prop::RawPPr));
    // Borders the program made (a horizontal line, a command's): written as w:pBdr, in the place the schema has it, for the sides that are the paragraph's own (prop::BoxOwn): a side a style
    // gives is the style's, and stays there. Those a file had stay as it wrote them, among the kept properties.
    const int own = f.intProperty(prop::BoxOwn);
    if (own & boxpart::Lines) {
        bool kept = false;
        for (const RawChild &c : std::as_const(p.extra)) kept = kept || c.xml.startsWith("<w:pBdr");
        const tp::ParaBox box = tp::ParaBox::parse(f.stringProperty(tp::Borders));
        if (!kept) {
            QByteArray x = "<w:pBdr>";
            auto side = [&](const char *name, int part, const tp::BoxSide &b) {
                if (own & part) x += boxSideXml(name, b);
            };
            side("top", boxpart::Top, box.top);
            side("left", boxpart::Left, box.left);
            side("bottom", boxpart::Bottom, box.bottom);
            side("right", boxpart::Right, box.right);
            side("between", boxpart::Between, box.between);
            x += "</w:pBdr>";
            RawChild c;
            c.rank = office::wml::paraChildRank("pBdr");
            c.xml = x;
            int at = 0;
            while (at < p.extra.size() && p.extra.at(at).rank <= c.rank) ++at;
            p.extra.insert(at, c);
        }
    }
    // The fill the program gave, when it is the paragraph's own and the file kept no w:shd of its own: a plain fill (ECMA-376 Part 1 section 17.3.1.31).
    if (own & boxpart::Fill) {
        bool keptShd = false;
        for (const RawChild &c : std::as_const(p.extra)) keptShd = keptShd || c.xml.startsWith("<w:shd");
        const tp::ParaBox box = tp::ParaBox::parse(f.stringProperty(tp::Borders));
        if (!keptShd) {
            RawChild c;
            c.rank = office::wml::paraChildRank("shd");
            c.xml = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"" + (box.fill.isValid() ? box.fill.name().mid(1).toUpper().toLatin1() : QByteArray("auto")) + "\"/>";
            int at = 0;
            while (at < p.extra.size() && p.extra.at(at).rank <= c.rank) ++at;
            p.extra.insert(at, c);
        }
    }
    if (f.hasProperty(prop::SpacingAttrs)) p.spacingAttrs = storedBytes(f, prop::SpacingAttrs);
    if (f.hasProperty(prop::IndAttrs)) p.indAttrs = storedBytes(f, prop::IndAttrs);
    if (f.hasProperty(prop::NumExtra)) p.numExtra = storedBytes(f, prop::NumExtra);
    return p;
}

// ---- the text of a list's numbers

QString romanNumeral(int n, bool upper) { return numsys::romanNumeral(n, upper); }

// (Every format of w:numFmt is counted in libs/base/text/numbersystems: the letters and Roman numerals of a list, the words, and the formats of other scripts.)
QString listNumberText(const QString &format, int n) { return numsys::numberIn(format, n); }

QString noteNumberText(const QString &format, int n)
{
    if (format == QLatin1String("none")) return QString();
    if (format == QLatin1String("chicago")) {
        static const QChar marks[] = {QLatin1Char('*'), QChar(0x2020), QChar(0x2021), QChar(0x00A7)};
        const int at = std::max(n, 1) - 1;
        return QString(std::min(at / 4 + 1, 8), marks[at % 4]);
    }
    return listNumberText(format, n);
}

} // namespace jp::write
