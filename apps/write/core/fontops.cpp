#include "core/fontops.h"

#include "core/writeprops.h"
#include "flow/flowdocument.h"
#include "app/missingfonts.h"
#include "text/fontreplace.h"
#include "text/textengine.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QCoreApplication>
#include <QDomDocument>
#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <algorithm>

using namespace jp::office::wml;

namespace jp::write {

namespace {

bool same(const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) == 0; }

// The fonts a style or a run names for each script (a slot that follows the theme names none).
void forEachNamedFont(const Fonts &f, const std::function<void(const QString &)> &fn)
{
    if (f.asciiTheme.isEmpty() && !f.ascii.isEmpty()) fn(f.ascii);
    if (f.hAnsiTheme.isEmpty() && !f.hAnsi.isEmpty() && !same(f.hAnsi, f.ascii)) fn(f.hAnsi);
    if (f.eastAsiaTheme.isEmpty() && !f.eastAsia.isEmpty()) fn(f.eastAsia);
    if (f.csTheme.isEmpty() && !f.cs.isEmpty()) fn(f.cs);
}

bool replaceInFonts(Fonts *f, const QString &from, const QString &to)
{
    bool changed = false;
    auto one = [&](QString &name, const QString &theme) {
        if (theme.isEmpty() && same(name, from) && name != to) {
            name = to;
            changed = true;
        }
    };
    one(f->ascii, f->asciiTheme);
    one(f->hAnsi, f->hAnsiTheme);
    one(f->eastAsia, f->eastAsiaTheme);
    one(f->cs, f->csTheme);
    return changed;
}

QString unescaped(QString v)
{
    v.replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'"));
    return v.replace(QLatin1String("&amp;"), QLatin1String("&"));
}

// The fonts a piece of the file's XML names (a run's w:rFonts, a drawing's a:latin and its kin), counted (one use for each element, whatever the slots of a w:rFonts say), or put in the
// place of `from` (when `counts` is null): how many elements changed. A slot that a theme attribute overrides (w:ascii beside w:asciiTheme) names no font.
int fontsInXml(QByteArray *xml, const QString &from, const QString &to, QMap<QString, int> *counts)
{
    static const QRegularExpression element(QStringLiteral("<(?:w:rFonts|a:latin|a:ea|a:cs)\\b[^>]*>"));
    static const QRegularExpression attribute(QStringLiteral("(\\b(?:w:ascii|w:hAnsi|w:eastAsia|w:cs|typeface))=\"([^\"]*)\""));
    auto overridden = [](const QString &tag, const QString &slot) {
        if (slot == QLatin1String("w:ascii")) return tag.contains(QLatin1String("w:asciiTheme="));
        if (slot == QLatin1String("w:hAnsi")) return tag.contains(QLatin1String("w:hAnsiTheme="));
        if (slot == QLatin1String("w:eastAsia")) return tag.contains(QLatin1String("w:eastAsiaTheme="));
        if (slot == QLatin1String("w:cs")) return tag.contains(QLatin1String("w:cstheme=")) || tag.contains(QLatin1String("w:csTheme="));
        return false;
    };
    const QString text = QString::fromUtf8(*xml);
    int n = 0;
    QString out;
    qsizetype last = 0;
    auto it = element.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString tag = m.captured(0);
        QStringList named;
        QString rewritten;
        qsizetype taken = 0;
        auto slots = attribute.globalMatch(tag);
        while (slots.hasNext()) {
            const QRegularExpressionMatch a = slots.next();
            const QString name = unescaped(a.captured(2));
            if (name.isEmpty() || name.startsWith(QLatin1Char('+')) || overridden(tag, a.captured(1))) continue;
            if (!named.contains(name, Qt::CaseInsensitive)) named << name;
            if (counts || !same(name, from) || name == to) continue;
            rewritten += tag.mid(taken, a.capturedStart() - taken) + a.captured(1) + QStringLiteral("=\"") + to.toHtmlEscaped() + QLatin1Char('"');
            taken = a.capturedEnd();
        }
        if (counts) {
            for (const QString &name : std::as_const(named)) ++(*counts)[name];
            continue;
        }
        if (taken == 0) continue;
        rewritten += tag.mid(taken);
        out += text.mid(last, m.capturedStart() - last) + rewritten;
        last = m.capturedEnd();
        ++n;
    }
    if (counts) return 0;
    if (n > 0) {
        out += text.mid(last);
        *xml = out.toUtf8();
    }
    return n;
}

// The drawings of a story (shapes and text boxes keep their words as XML inside the character that stands for them).
struct Drawing {
    int position;
    Inline atom;
    QTextCharFormat format;
};

QVector<Drawing> drawingsOf(QTextDocument *story)
{
    QVector<Drawing> out;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
            if (a.kind != Inline::RunAtom || !a.raw.contains("<w:drawing")) continue;
            out.push_back({it.fragment().position(), a, cf});
        }
    }
    return out;
}

// What the runs of a story name for East Asian and complex scripts (a packed string of a run).
void otherFontsOf(const QTextDocument *story, const std::function<void(const QString &)> &fn)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (cf.hasProperty(prop::FontsOther)) forEachNamedFont(unpackOtherFonts(cf.stringProperty(prop::FontsOther)), fn);
        }
}

int replaceOtherFonts(QTextDocument *story, const QString &from, const QString &to)
{
    struct Change {
        int begin, end;
        QString packed;
    };
    QVector<Change> changes;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            const QTextCharFormat cf = fragment.charFormat();
            if (!cf.hasProperty(prop::FontsOther)) continue;
            Fonts o = unpackOtherFonts(cf.stringProperty(prop::FontsOther));
            if (replaceInFonts(&o, from, to)) changes.push_back({fragment.position(), fragment.position() + fragment.length(), packOtherFonts(o)});
        }
    if (changes.isEmpty()) return 0;
    QTextCursor edit(story);
    edit.beginEditBlock();
    for (const Change &c : std::as_const(changes)) {
        QTextCursor cursor(story);
        cursor.setPosition(c.begin);
        cursor.setPosition(c.end, QTextCursor::KeepAnchor);
        QTextCharFormat f;
        f.setProperty(prop::FontsOther, c.packed);
        cursor.mergeCharFormat(f);
    }
    edit.endEditBlock();
    return int(changes.size());
}

int replaceInDrawings(WriteDoc &doc, QTextDocument *story, const QString &from, const QString &to)
{
    int done = 0;
    QTextCursor t(story);
    for (const Drawing &d : drawingsOf(story)) {
        Inline made = d.atom;
        const int n = fontsInXml(&made.raw, from, to, nullptr);
        if (n == 0) continue;
        QTextCharFormat f = d.format;
        f.clearProperty(flow::fp::AnchorId);
        f.clearProperty(tp::InlineObject);
        setStored(f, prop::Atom, packAtom(made));
        if (!doc.makeDrawnFormat(made, &f)) continue;
        t.setPosition(d.position);
        t.setPosition(d.position + 1, QTextCursor::KeepAnchor);
        t.setCharFormat(f);
        done += n;
    }
    if (done) doc.keepObjectsForTheHistory();
    return done;
}

int replaceInStory(WriteDoc &doc, QTextDocument *story, const QString &from, const QString &to)
{
    int n = replaceFontFamily(story, from, to);
    n += replaceOtherFonts(story, from, to);
    n += replaceInDrawings(doc, story, from, to);
    return n;
}

// The font a level of a list names for its number (a bullet's font), in each of the document's definitions and in the levels an id writes out itself.
template <typename Fn>
void eachLevelRun(Numbering &numbering, Fn &&fn)
{
    for (AbstractNum &a : numbering.abstracts)
        for (Level &l : a.levels)
            if (l.present) fn(l.rPr, &a);
    for (Num &n : numbering.nums)
        for (Level &l : n.levelOverrides) fn(l.rPr, static_cast<AbstractNum *>(nullptr));
}

// The theme part with the latin typeface of its heading font (`major`) or body font set to `to`; empty when the part can't be read or has no such font.
QByteArray themePartWithFont(const QByteArray &part, bool major, const QString &to)
{
    static const QString drawing = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");
    QDomDocument xml;
    if (!xml.setContent(part, true)) return {};
    const QDomNodeList fonts = xml.elementsByTagNameNS(drawing, major ? QStringLiteral("majorFont") : QStringLiteral("minorFont"));
    if (fonts.isEmpty()) return {};
    for (QDomElement e = fonts.at(0).firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        if (e.namespaceURI() == drawing && e.localName() == QLatin1String("latin")) {
            e.setAttribute(QStringLiteral("typeface"), to);
            return xml.toByteArray(-1);
        }
    return {};
}

bool isScheme(const QString &key) { return key == QLatin1String("+Heading") || key == QLatin1String("+Body"); }

} // namespace

namespace {

// The longest chain of "based on" followed from one style (real files have chains under 10; a style may name itself or a ring).
constexpr int kMostStyleChain = 100;

// What a style's fonts count as: each slot that names a font (a slot a theme attribute overrides names none; one that follows the theme counts as the theme's heading or body font).
// (the East Asian and complex-script slots count only where the text that uses the style has a character of that script: `eastAsian`, `complex`)
void addStyleFontSlots(const Fonts &f, jp::FontUsage &usage, const jp::FontUsage::ThemeFonts &theme, const QString &place, bool eastAsian, bool complex)
{
    auto named = [&](const QString &family) {
        QTextCharFormat cf;
        cf.setFontFamilies(QStringList{family});
        usage.addFormat(cf, place, theme);
    };
    auto follows = [&](const QString &slot) {
        QTextCharFormat cf;
        cf.setProperty(tp::ThemeFont, slot.startsWith(QLatin1String("major")) ? QStringLiteral("major") : QStringLiteral("minor"));
        usage.addFormat(cf, place, theme);
    };
    if (!f.asciiTheme.isEmpty()) follows(f.asciiTheme);
    else if (!f.ascii.isEmpty()) named(f.ascii);
    if (!f.hAnsiTheme.isEmpty()) {
        if (f.hAnsiTheme != f.asciiTheme) follows(f.hAnsiTheme);
    } else if (!f.hAnsi.isEmpty() && !same(f.hAnsi, f.ascii)) {
        named(f.hAnsi);
    }
    if (eastAsian && f.eastAsiaTheme.isEmpty() && !f.eastAsia.isEmpty()) named(f.eastAsia);
    if (complex && f.csTheme.isEmpty() && !f.cs.isEmpty()) named(f.cs);
}

// Whether a text has a character of East Asian script, and whether it has one of a complex script (Arabic, Hebrew, Thai, the Indian scripts, and the like: a letter that is
// none of Latin, Greek, Cyrillic, Armenian, Georgian, or East Asian), by the script Qt gives each character.
void scriptsOf(const QString &text, bool *eastAsian, bool *complex)
{
    for (qsizetype at = 0; at < text.size() && !(*eastAsian && *complex); ++at) {
        uint code = text[at].unicode();
        if (QChar::isHighSurrogate(code) && at + 1 < text.size() && QChar::isLowSurrogate(text[at + 1].unicode())) code = QChar::surrogateToUcs4(code, text[++at].unicode());
        if (jp::isEastAsianCharacter(code)) {
            *eastAsian = true;
            continue;
        }
        if (*complex || !QChar::isLetter(code)) continue;
        switch (QChar::script(code)) {
        case QChar::Script_Latin: case QChar::Script_Greek: case QChar::Script_Cyrillic: case QChar::Script_Armenian: case QChar::Script_Georgian: case QChar::Script_Common:
        case QChar::Script_Inherited: case QChar::Script_Unknown: case QChar::Script_Han: case QChar::Script_Hiragana: case QChar::Script_Katakana: case QChar::Script_Hangul:
        case QChar::Script_Bopomofo:
            break;
        default: *complex = true; break;
        }
    }
}

} // namespace

int addStyleFonts(WriteDoc &doc, jp::FontUsage &usage, const jp::FontUsage::ThemeFonts &theme, const QString &place)
{
    // The styles the text uses (paragraph and character styles of the text, the headers and footers, and the notes) and what the tables' styles give their cells, each with whether
    // some of its text is East Asian (bit 2) or of a complex script (bit 4): one pass over the text, and a document-wide question is not asked of each style.
    enum : int { Any = 1, EastAsian = 2, Complex = 4 };
    QHash<QString, int> used;
    QHash<const TableLayer *, int> layers;
    used[doc.defaultParagraphStyle()] |= Any;
    auto scan = [&](const QTextDocument *story) {
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
            const QTextBlockFormat bf = b.blockFormat();
            QString own = bf.hasProperty(prop::EndnoteBlock) ? bf.stringProperty(prop::EndnoteStyle) : bf.stringProperty(tp::StyleName);
            if (own.isEmpty()) own = doc.defaultParagraphStyle();
            const TableLayer *layer = bf.hasProperty(flow::fp::Cell) ? doc.tableLayerOf(bf.intProperty(flow::fp::Cell)) : nullptr;
            if (layer) layers[layer] |= Any;
            used[own] |= Any;
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fragment = it.fragment();
                const QString character = fragment.charFormat().stringProperty(tp::CharStyle);
                bool ea = false, cs = false;
                scriptsOf(fragment.text(), &ea, &cs);
                const int bits = Any | (ea ? EastAsian : 0) | (cs ? Complex : 0);
                if (!character.isEmpty()) used[character] |= bits;
                used[own] |= bits;
                if (layer) layers[layer] |= bits;
            }
        }
    };
    scan(doc.story());
    for (const QTextDocument *story : doc.storiesWithChanges(true)) scan(story);
    int looked = 0;
    for (auto it = layers.constBegin(); it != layers.constEnd(); ++it) {
        ++looked;
        if (it.key()->r.fonts) addStyleFontSlots(*it.key()->r.fonts, usage, theme, place, it.value() & EastAsian, it.value() & Complex);
    }
    // Each used style, then the styles it is based on (each style once for each of the three kinds of use, and a chain no longer than kMostStyleChain).
    const StyleSheet &sheet = doc.styleSheet();
    QHash<QString, int> done;
    for (auto start = used.constBegin(); start != used.constEnd(); ++start) {
        QString id = start.key();
        const int bits = start.value();
        for (int depth = 0; !id.isEmpty() && depth < kMostStyleChain && (bits & ~done.value(id)); ++depth) {
            done[id] |= bits;
            ++looked;
            Style builtin;
            const Style *s = sheet.find(id);
            if (!s) {
                builtin = builtinStyle(id);   // (a built-in style the text uses that the file does not define is the one we would add)
                if (builtin.id.isEmpty()) break;
                s = &builtin;
            }
            if (s->rPr.fonts) addStyleFontSlots(*s->rPr.fonts, usage, theme, place, bits & EastAsian, bits & Complex);
            id = s->basedOn;
        }
    }
    return looked;
}

QVector<FontUse> fontsUsed(WriteDoc &doc)
{
    QMap<QString, int> content, styles;
    int major = 0, minor = 0;
    auto fromStory = [&](QTextDocument *story) {
        collectFontFamilies(story, &content, &major, &minor);
        otherFontsOf(story, [&](const QString &n) { ++content[n]; });
        for (const Drawing &d : drawingsOf(story)) {
            QByteArray raw = d.atom.raw;
            fontsInXml(&raw, QString(), QString(), &content);
        }
    };
    fromStory(doc.story());
    for (QTextDocument *story : doc.storiesWithChanges(true)) fromStory(story);
    // What only styles (and the defaults and the list definitions) name is not content: it is listed as styles only.
    int themeInStyles = 0;
    auto fromRun = [&](const RunProps &r) {
        if (!r.fonts) return;
        forEachNamedFont(*r.fonts, [&](const QString &n) { ++styles[n]; });
        if (!r.fonts->asciiTheme.isEmpty() || !r.fonts->hAnsiTheme.isEmpty()) ++themeInStyles;
    };
    for (const Style &s : doc.styleSheet().styles) {
        fromRun(s.rPr);
        if (!s.tail.isEmpty()) {
            QByteArray raw = s.tail;
            fontsInXml(&raw, QString(), QString(), &styles);
        }
    }
    fromRun(doc.styleSheet().defaultRun);
    {
        QByteArray raw = doc.styleSheet().docDefaults;
        fontsInXml(&raw, QString(), QString(), &styles);
    }
    {
        Numbering numbering = doc.numbering();
        eachLevelRun(numbering, [&](RunProps &r, AbstractNum *) { fromRun(r); });
    }
    QVector<FontUse> out = fontUsesOf(content, styles);
    // The theme's two fonts, when the document has a theme: offered, and changed only when picked.
    if (const office::Theme *theme = doc.theme()) {
        if (!theme->majorLatin.isEmpty() && (major > 0 || themeInStyles > 0))
            out.push_back({QStringLiteral("+Heading"), QCoreApplication::translate("jp::ReplaceFonts", "%1 (Headings)").arg(theme->majorLatin), major, true});
        if (!theme->minorLatin.isEmpty() && (minor > 0 || themeInStyles > 0))
            out.push_back({QStringLiteral("+Body"), QCoreApplication::translate("jp::ReplaceFonts", "%1 (Body)").arg(theme->minorLatin), minor, true});
    }
    return out;
}

int replaceFont(WriteDoc &doc, const QString &from, const QString &to)
{
    if (from.isEmpty() || to.trimmed().isEmpty()) return 0;
    const WriteDoc::StepGroup together(doc);
    int n = 0;
    QTextDocument *body = doc.story();
    {
        // The styles, the defaults, the list definitions, and the theme are steps of the text's history: they change in the edit that changes the text.
        QTextCursor edit(body);
        edit.beginEditBlock();
        bool styled = false;
        if (isScheme(from)) {
            // The theme's own font (not the runs that follow it, which stay on it).
            WriteDoc::FontParts parts = doc.fontParts();
            const bool major = from == QLatin1String("+Heading");
            QString &name = major ? parts.theme.majorLatin : parts.theme.minorLatin;
            if (doc.theme() && !name.isEmpty() && name != to) {
                // (The theme part is changed by reading it, so a file that writes it another way, with other prefixes or the attributes in another order, is changed too; one
                // that can't be read has the theme written again from what the document holds, with the new name.)
                const QByteArray changed = themePartWithFont(parts.themePart, major, to);
                parts.themePart = changed;
                parts.theme.xml.clear();
                name = to;
                if (parts.themePart.isEmpty()) parts.themePart = parts.theme.xml = office::writeTheme(parts.theme);
                // (every run that follows the theme's font is a use)
                int followed = 0, other = 0;
                QMap<QString, int> ignored;
                collectFontFamilies(body, &ignored, major ? &followed : &other, major ? &other : &followed);
                for (QTextDocument *story : doc.storiesWithChanges(true)) collectFontFamilies(story, &ignored, major ? &followed : &other, major ? &other : &followed);
                doc.putFontParts(parts);
                styled = true;
                n = std::max(followed, 1);
            }
        } else {
            for (const Style &s : doc.styleSheet().styles) {
                Style changed = s;
                bool did = false;
                if (changed.rPr.fonts) did = replaceInFonts(&*changed.rPr.fonts, from, to);
                if (!changed.tail.isEmpty()) did = fontsInXml(&changed.tail, from, to, nullptr) > 0 || did;
                if (!did) continue;
                changed.raw.clear();
                doc.putStyle(changed);
                styled = true;
                ++n;
            }
            // The defaults of the style sheet, and the fonts of the lists' numbers.
            WriteDoc::FontParts parts = doc.fontParts();
            int parted = 0;
            if (parts.defaultRun.fonts && replaceInFonts(&*parts.defaultRun.fonts, from, to)) ++parted;
            parted += fontsInXml(&parts.docDefaults, from, to, nullptr);
            eachLevelRun(parts.numbering, [&](RunProps &r, AbstractNum *a) {
                if (r.fonts && replaceInFonts(&*r.fonts, from, to)) {
                    ++parted;
                    if (a) a->raw.clear();
                }
            });
            if (parted > 0) {
                for (Num &num : parts.numbering.nums) num.raw.clear();
                parts.numbering.modified = true;
                doc.putFontParts(parts);
                styled = true;
                n += parted;
            }
        }
        if (styled) doc.markStyleStep();
        if (!isScheme(from)) n += replaceInStory(doc, body, from, to);
        edit.endEditBlock();
        doc.settleStyleEdit();
    }
    if (!isScheme(from))
        for (QTextDocument *story : doc.storiesWithChanges(true)) n += replaceInStory(doc, story, from, to);
    return n;
}

int replaceMissingFont(WriteDoc &doc, const QString &from, const QString &to)
{
    const WriteDoc::StepGroup together(doc);
    int n = replaceFont(doc, from, to);
    if (const office::Theme *theme = doc.theme()) {
        const bool major = !theme->majorLatin.isEmpty() && theme->majorLatin.compare(from, Qt::CaseInsensitive) == 0;
        const bool minor = !theme->minorLatin.isEmpty() && theme->minorLatin.compare(from, Qt::CaseInsensitive) == 0;
        // (Each is read before the swap: the first changes the theme the second looks at.)
        if (major) n += replaceFont(doc, QStringLiteral("+Heading"), to);
        if (minor) n += replaceFont(doc, QStringLiteral("+Body"), to);
    }
    return n;
}

} // namespace jp::write
