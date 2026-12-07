#include "core/styleops.h"
#include "core/contentcontrolops.h"

#include "core/editops.h"
#include "core/tableops.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "flow/flowdocument.h"
#include "text/textprops.h"

#include <QCoreApplication>
#include <QHash>
#include <QSaveFile>
#include <QSet>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>
#include <functional>
#include <memory>

using namespace jp::office;
using namespace jp::office::wml;

namespace jp::write {

namespace {

QString capitalized(QString name)
{
    if (!name.isEmpty() && name[0].isLower()) name[0] = name[0].toUpper();
    return name;
}

QString shownName(const Style &s) { return capitalized((s.name.isEmpty() ? s.id : s.name).left(kMostStyleNameLength)); }

QString styleOfBlock(const QTextBlockFormat &bf) { return bf.hasProperty(prop::EndnoteBlock) ? bf.stringProperty(prop::EndnoteStyle) : bf.stringProperty(tp::StyleName); }

// The ids of the styles of the same kind that are `id` or based, however far, on it (every style is looked at once; a chain that names itself is followed no further than once).
QSet<QString> descendantsOf(const StyleSheet &sheet, const QString &id, const QString &type)
{
    QHash<QString, QStringList> kids;
    for (const Style &s : sheet.styles)
        if (!s.basedOn.isEmpty() && s.type == type) kids[s.basedOn].push_back(s.id);
    QSet<QString> out{id};
    QStringList work{id};
    while (!work.isEmpty()) {
        const QString at = work.takeLast();
        for (const QString &kid : kids.value(at))
            if (!out.contains(kid)) {
                out.insert(kid);
                work.push_back(kid);
            }
    }
    return out;
}

// What a style is, in the bytes it is written as (the same bytes: the same style).
QByteArray bytesOf(Style s)
{
    s.raw.clear();
    return styleXml(s);
}

// The format with what `was` gave it (and it still has) taken for what `now` gives.
QTextBlockFormat restyledBlock(const QTextBlockFormat &bf, const QTextBlockFormat &was, const QTextBlockFormat &now)
{
    QTextBlockFormat out = bf;
    QSet<int> keys;
    const QMap<int, QVariant> before = was.properties(), after = now.properties();
    for (auto it = before.cbegin(); it != before.cend(); ++it) keys.insert(it.key());
    for (auto it = after.cbegin(); it != after.cend(); ++it) keys.insert(it.key());
    for (int key : keys) {
        if (paragraphKeepsOwn(key) || bf.property(key) != was.property(key)) continue;   // (the paragraph says this itself)
        if (now.hasProperty(key)) out.setProperty(key, now.property(key));
        else out.clearProperty(key);
    }
    return out;
}

// Makes a change to the styles a step of the history of the text, whatever paragraphs it restyles: the first paragraph's count of changes goes up.
void touchStyles(WriteDoc &doc)
{
    doc.markStyleStep();
}

// The formats the styles gave before and after a change, looked up once for the text and every story besides it.
struct RestyleFormats {
    QHash<QString, QTextBlockFormat> blockWas, blockNow;
    QHash<QString, QTextCharFormat> charWas, charNow;
};

// Every paragraph and run of a story whose look the old style gave it follows the new one. `old` is the style sheet as it was, and is the document's own again when this returns.
void restyleStory(WriteDoc &doc, QTextDocument *story, StyleSheet &old, RestyleFormats &formats, const QSet<QString> &paragraphStyles, const QSet<QString> &characterStyles)
{
    QHash<QString, QTextBlockFormat> &blockWas = formats.blockWas, &blockNow = formats.blockNow;
    QHash<QString, QTextCharFormat> &charWas = formats.charWas, &charNow = formats.charNow;
    struct Forget {
        WriteDoc &doc;
        ~Forget() { doc.forgetSwappedScratch(); }
    } forget{doc};
    doc.forgetSwappedScratch();
    const QString normal = doc.defaultParagraphStyle();
    auto blockFormat = [&](const QString &style, bool was) {
        QHash<QString, QTextBlockFormat> &cache = was ? blockWas : blockNow;
        const auto found = cache.constFind(style);
        if (found != cache.constEnd()) return found.value();
        if (was) doc.swapStyleSheet(old);
        const QTextBlockFormat bf = doc.styleBlockFormat(style);
        if (was) doc.swapStyleSheet(old);
        cache.insert(style, bf);
        return bf;
    };
    auto charFormat = [&](const QString &style, const QString &character, bool was) {
        QHash<QString, QTextCharFormat> &cache = was ? charWas : charNow;
        const QString key = style + QLatin1Char('\n') + character;
        const auto found = cache.constFind(key);
        if (found != cache.constEnd()) return found.value();
        if (was) doc.swapStyleSheet(old);
        const QTextCharFormat cf = doc.styleCharFormat(style, character);
        if (was) doc.swapStyleSheet(old);
        cache.insert(key, cf);
        return cf;
    };
    struct Edit {
        int from, to;
        QTextCharFormat format;
    };
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        if (isLocked(b)) continue;
        const QTextBlockFormat bf = b.blockFormat();
        QString style = styleOfBlock(bf);
        if (style.isEmpty()) style = normal;
        const bool whole = paragraphStyles.contains(style);
        if (whole) {
            QTextBlockFormat nf = restyledBlock(bf, blockFormat(style, true), blockFormat(style, false));
            if (nf != bf) {
                nf.setObjectIndex(bf.objectIndex());
                QTextCursor(b).setBlockFormat(nf);
            }
        }
        QVector<Edit> edits;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QString character = f.charFormat().stringProperty(tp::CharStyle);
            if (!whole && !(characterStyles.contains(character) && !character.isEmpty())) continue;
            const QTextCharFormat nfmt = restyleCharFormat(f.charFormat(), charFormat(style, character, true), charFormat(style, character, false));
            if (nfmt != f.charFormat()) edits.push_back({f.position(), f.position() + f.length(), nfmt});
        }
        for (const Edit &e : std::as_const(edits)) {
            QTextCursor t(b);
            t.setPosition(e.from);
            t.setPosition(e.to, QTextCursor::KeepAnchor);
            t.setCharFormat(e.format);
        }
        if (whole) setMarkFormat(b, restyleCharFormat(markFormat(b), charFormat(style, QString(), true), charFormat(style, QString(), false)));
    }
}

// The text, and the headers, footers, and notes that were made (the others are made from the new styles when they are first opened); all of it is one step of the history.
void restyleText(WriteDoc &doc, StyleSheet &old, const QSet<QString> &paragraphStyles, const QSet<QString> &characterStyles)
{
    RestyleFormats formats;
    restyleStory(doc, doc.story(), old, formats, paragraphStyles, characterStyles);
    for (QTextDocument *side : doc.sideStories()) {
        QTextCursor edit(side);
        edit.beginEditBlock();   // (one step in the story's own history, and one of the group's)
        restyleStory(doc, side, old, formats, paragraphStyles, characterStyles);
        edit.endEditBlock();
    }
}

// Puts a built-in style the document lacks (and the built-in styles it names) in the style sheet, as part of the edit being made.
void addBuiltinInStep(WriteDoc &doc, const QString &id, int depth = 0)
{
    if (id.isEmpty() || depth > 8 || doc.styleSheet().find(id)) return;
    const Style b = builtinStyle(id);
    if (b.id.isEmpty() || b.type == QLatin1String("table") || b.type == QLatin1String("numbering")) return;
    addBuiltinInStep(doc, b.basedOn, depth + 1);
    addBuiltinInStep(doc, b.next, depth + 1);
    if (!doc.styleSheet().find(id)) doc.putStyle(b);
}

QString newStyleId(const WriteDoc &doc, const QString &name)
{
    QString base;
    for (const QChar ch : name)
        if (ch.isLetterOrNumber()) base += ch;
    base = base.left(40);
    if (base.isEmpty() || base[0].isDigit()) base.prepend(QStringLiteral("Style"));
    QString id = base;
    for (int n = 2; (doc.styleSheet().find(id) || !builtinStyle(id).id.isEmpty()) && n < kMostStylesMade + 100; ++n) id = base + QString::number(n);
    return id;
}

// What a paragraph says itself, as a paragraph style would say it.
ParaProps paragraphSaid(WriteDoc &doc, const QTextBlock &b, const QString &style)
{
    const QTextBlockFormat bf = b.blockFormat();
    ParaProps full = paraPropsOf(bf);
    full.style.clear();
    const int numId = full.numId.value_or(0), level = full.ilvl.value_or(0);
    ParaProps said = full.differences(doc.baselineParagraph(style, numId, level, bf.boolProperty(prop::NumDirect)));
    said.numId.reset();
    said.ilvl.reset();
    said.section.reset();
    said.markRun.reset();
    said.extra.clear();
    said.style.clear();
    return said;
}

RunProps runSaid(WriteDoc &doc, const QTextCursor &c, const QString &style)
{
    QTextCursor at(c);
    if (c.hasSelection()) at.setPosition(c.selectionStart() + 1);
    RunProps said = doc.writtenRunProps(at.charFormat(), style);
    said.style.clear();
    said.extra.clear();
    return said;
}

} // namespace

// The properties of a paragraph's format that are the paragraph's own (the file's pieces, its place, its list), not what its style gives it.
bool paragraphKeepsOwn(int key)
{
    static const QSet<int> own = {int(QTextFormat::ObjectIndex), int(prop::MarkFormat), int(prop::LastSection), int(prop::RawBefore), int(prop::RawAfter), int(prop::RawBlock), int(prop::ParaAttrs),
                                  int(prop::RawPPr), int(prop::SpacingAttrs), int(prop::IndAttrs), int(prop::NumExtra), int(prop::OddTabs), int(flow::fp::SectionBreakAfter), int(prop::SectionData), int(flow::fp::Cell),
                                  int(flow::fp::Frame), int(tp::OutOfLayout), int(flow::fp::AdvanceTop), int(tp::StyleName), int(prop::NumId), int(prop::NumLevel), int(tp::BulletChar),
                                  int(prop::NumDirect), int(prop::EndnoteBlock), int(prop::EndnoteNote), int(prop::EndnoteStyle), int(prop::StylesRev)};
    return own.contains(key);
}

QSet<int> listDefinitionsInUse(WriteDoc &doc)
{
    QSet<int> used;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        if (b.blockFormat().hasProperty(prop::NumId)) used.insert(doc.numbering().definitionOf(b.blockFormat().intProperty(prop::NumId)));
    return used;
}

QVector<ListedStyle> listStyles(WriteDoc &doc, StyleFilter filter, const QString &caretStyle, StyleSort sort)
{
    const StyleSheet &sheet = doc.styleSheet();
    const QSet<QString> used = doc.stylesInUse();
    QVector<ListedStyle> out;
    QVector<int> priority;
    QSet<QString> added;
    bool firstPass = true;
    // The list styles, and which of them a paragraph has (its numbering id is of the style's definition).
    QHash<QString, int> listIds;
    for (const WriteDoc::ListStyleEntry &e : doc.listStyleEntries()) listIds.insert(e.id, e.abstractId);
    const QSet<int> listUsed = listIds.isEmpty() ? QSet<int>() : listDefinitionsInUse(doc);
    auto consider = [&](const Style &s, bool inDocument) {
        const bool isList = s.type == QLatin1String("numbering") && listIds.contains(s.id);
        if (s.type != QLatin1String("paragraph") && s.type != QLatin1String("character") && !isList) return;
        if (added.contains(s.id)) return;
        const bool inUse = isList ? listUsed.contains(listIds.value(s.id)) : used.contains(s.id);
        if (firstPass && !inUse && s.id != caretStyle) return;
        // A style is recommended unless it is hidden, or half hidden until it is used; and it is either in the gallery, has a priority, or is used.
        const bool shownByDefault = s.qFormat || s.uiPriority.value_or(99) < 99 || inUse;
        const bool recommended = !s.hidden && (!s.semiHidden || (s.unhideWhenUsed && inUse)) && shownByDefault;
        if (filter == StyleFilter::InUse && !inUse) return;
        if (filter == StyleFilter::Recommended && !recommended && s.id != caretStyle) return;
        added.insert(s.id);
        ListedStyle e;
        e.id = s.id;
        e.name = shownName(s);
        e.basedOn = s.basedOn;
        e.character = s.type == QLatin1String("character");
        e.list = isList;
        e.linked = !e.character && !isList && !s.link.isEmpty();
        e.inUse = inUse;
        e.recommended = recommended;
        e.inDocument = inDocument;
        out.push_back(e);
        priority.push_back(s.isDefault && !e.character ? -1 : s.uiPriority.value_or(99));
    };
    // (The styles the text uses and the caret's first, so that the cut at the most listed never takes them; then the rest in the order of the file.)
    for (bool pass : {true, false}) {
        firstPass = pass;
        for (const Style &s : sheet.styles) {
            if (out.size() >= kMostStylesListed) break;
            consider(s, true);
        }
    }
    firstPass = false;
    // The built-in styles the document does not have yet are offered as well (they are added when first used); they are in use only once they are.
    if (filter != StyleFilter::InUse)
        for (const QString &id : builtinStyleIds()) {
            if (out.size() >= kMostStylesListed) break;
            if (sheet.find(id)) continue;
            const Style s = builtinStyle(id);
            if (s.id.isEmpty() || s.type == QLatin1String("table") || s.type == QLatin1String("numbering")) continue;
            if (filter == StyleFilter::Recommended && !s.qFormat) continue;
            consider(s, false);
        }
    QVector<int> order(out.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    auto byName = [&](int a, int b) { return QString::compare(out[a].name, out[b].name, Qt::CaseInsensitive) < 0; };
    auto byPriority = [&](int a, int b) {
        if (priority[a] != priority[b]) return priority[a] < priority[b];
        return byName(a, b);
    };
    auto kind = [&](int i) { return out[i].character ? 2 : out[i].linked ? 1 : 0; };
    switch (sort) {
    case StyleSort::Alphabetical: std::stable_sort(order.begin(), order.end(), byName); break;
    case StyleSort::AsRecommended: std::stable_sort(order.begin(), order.end(), byPriority); break;
    case StyleSort::ByType:
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return kind(a) != kind(b) ? kind(a) < kind(b) : byName(a, b); });
        break;
    case StyleSort::BasedOn:
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const int c = QString::compare(out[a].basedOn, out[b].basedOn, Qt::CaseInsensitive);
            return c != 0 ? c < 0 : byName(a, b);
        });
        break;
    default:
        if (filter == StyleFilter::Recommended) std::stable_sort(order.begin(), order.end(), byPriority);
        else std::stable_sort(order.begin(), order.end(), byName);
    }
    QVector<ListedStyle> sorted;
    sorted.reserve(out.size());
    for (int i : order) sorted.push_back(out[i]);
    return sorted;
}

bool setStyleListing(WriteDoc &doc, const QString &id, bool inGallery, bool hidden, int priority, QString *problem)
{
    const std::optional<Style> found = styleOfDocument(doc, id);
    if (!found) {
        if (problem) *problem = QCoreApplication::translate("jp::write::Styles", "The document has no such style.");
        return false;
    }
    Style def = *found;
    def.qFormat = inGallery;
    def.hidden = hidden;
    if (!hidden && found->hidden) def.semiHidden = false;
    if (priority >= 0) def.uiPriority = std::clamp(priority, 0, 99);
    QTextCursor none;
    return modifyStyle(doc, none, id, def, problem);
}

bool styleLocked(const WriteDoc &doc, const QString &id)
{
    const Style *s = doc.styleSheet().find(id);
    return s && office::wml::styleLateLocked(s->late);
}

bool setStyleLocked(WriteDoc &doc, const QString &id, bool locked, QString *problem)
{
    const std::optional<Style> found = styleOfDocument(doc, id);
    if (!found) {
        if (problem) *problem = QCoreApplication::translate("jp::write::Styles", "The document has no such style.");
        return false;
    }
    if (office::wml::styleLateLocked(found->late) == locked) return true;
    Style def = *found;
    def.late = office::wml::styleLateWithLock(def.late, locked);
    QTextCursor none;
    return modifyStyle(doc, none, id, def, problem);
}

bool exportStyles(const WriteDoc &doc, const QStringList &ids, const QString &path, QString *problem)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return false;
    };
    std::unique_ptr<WriteDoc> target = WriteDoc::blank();
    QString why;
    if (importStyles(*target, doc, ids, true, &why) <= 0 && !why.isEmpty()) return fail(why);
    QString err;
    const QByteArray bytes = target->toDocx(&err, true);
    if (bytes.isEmpty()) return fail(err.isEmpty() ? QCoreApplication::translate("jp::write::Styles", "The styles can't be written to a file.") : err);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) return fail(QCoreApplication::translate("jp::write::Styles", "The file can't be written."));
    return true;
}

std::optional<Style> styleOfDocument(const WriteDoc &doc, const QString &id)
{
    if (const Style *s = doc.styleSheet().find(id)) return *s;
    const Style b = builtinStyle(id);
    if (b.id.isEmpty() || (b.type != QLatin1String("paragraph") && b.type != QLatin1String("character"))) return std::nullopt;
    return b;
}

QString styleNameProblem(const WriteDoc &doc, const QString &name, const QString &exceptId)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return QCoreApplication::translate("jp::write::Styles", "Type a name for the style.");
    if (trimmed.size() > kMostStyleNameLength) return QCoreApplication::translate("jp::write::Styles", "A style's name can be no longer than 255 characters.");
    for (const Style &s : doc.styleSheet().styles)
        if (s.id != exceptId && (QString::compare(s.name, trimmed, Qt::CaseInsensitive) == 0 || (s.name.isEmpty() && QString::compare(s.id, trimmed, Qt::CaseInsensitive) == 0)))
            return QCoreApplication::translate("jp::write::Styles", "There is already a style with that name.");
    for (const QString &id : builtinStyleIds()) {
        const Style b = builtinStyle(id);
        if (id != exceptId && !doc.styleSheet().find(id) && QString::compare(b.name, trimmed, Qt::CaseInsensitive) == 0) return QCoreApplication::translate("jp::write::Styles", "There is already a style with that name.");
    }
    return QString();
}

QString styleBasedOnProblem(const WriteDoc &doc, const QString &id, const QString &basedOn, const QString &type)
{
    if (basedOn.isEmpty()) return QString();
    const StyleSheet &sheet = doc.styleSheet();
    const Style *base = sheet.find(basedOn);
    Style builtin;
    if (!base) {
        builtin = builtinStyle(basedOn);
        if (!builtin.id.isEmpty()) base = &builtin;   // (a built-in style the document lacks is added with the change)
    }
    if (!base) return QCoreApplication::translate("jp::write::Styles", "The style it is based on is not in the document.");
    if (base->type != type) return QCoreApplication::translate("jp::write::Styles", "A style can only be based on a style of its own kind.");
    // Walks up from the style it would be based on; a style that comes back to itself (or to the style being changed) is a loop. The walk ends at the first style it has met.
    QSet<QString> seen;
    for (const Style *at = base; at; at = at->basedOn.isEmpty() ? nullptr : sheet.find(at->basedOn)) {
        if (!id.isEmpty() && at->id == id) return QCoreApplication::translate("jp::write::Styles", "A style can't be based on itself, or on a style that is based on it.");
        if (seen.contains(at->id)) break;
        seen.insert(at->id);
    }
    return QString();
}

Style styleFromSelection(WriteDoc &doc, const QTextCursor &c, const QString &name, bool character)
{
    Style s;
    s.name = name.trimmed();
    s.type = character ? QStringLiteral("character") : QStringLiteral("paragraph");
    s.customStyle = true;
    s.qFormat = true;
    QTextBlock b = c.document()->findBlock(c.selectionStart());
    if (!b.isValid()) b = c.block();
    QString paragraph = styleOfBlock(b.blockFormat());
    if (paragraph.isEmpty()) paragraph = doc.defaultParagraphStyle();
    if (!character) {
        s.basedOn = doc.styleSheet().find(paragraph) ? paragraph : QString();
        s.pPr = paragraphSaid(doc, b, paragraph);
    }
    s.rPr = runSaid(doc, c, paragraph);
    return s;
}

QString createStyle(WriteDoc &doc, QTextCursor &c, const Style &def, QString *problem, bool apply)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return QString();
    };
    if (doc.styleSheet().styles.size() >= kMostStylesMade) return fail(QCoreApplication::translate("jp::write::Styles", "The document has the most styles it can hold."));
    const QString name = def.name.trimmed();
    if (const QString why = styleNameProblem(doc, name); !why.isEmpty()) return fail(why);
    Style s = def;
    // A linked style is a paragraph style with a character style of the same look beside it (named for it, with " Char"), each naming the other (w:link; ECMA-376 Part 1 section 17.7.4.6).
    const bool linked = def.type == QLatin1String("linked");
    s.type = def.type == QLatin1String("character") ? QStringLiteral("character") : QStringLiteral("paragraph");
    if (!s.basedOn.isEmpty())
        if (const QString why = styleBasedOnProblem(doc, QString(), s.basedOn, s.type); !why.isEmpty()) return fail(why);
    if (s.type == QLatin1String("character") || (!s.next.isEmpty() && !styleOfDocument(doc, s.next))) s.next.clear();
    s.id = newStyleId(doc, name);
    s.name = name;
    s.customStyle = true;
    s.isDefault = false;
    s.link.clear();
    s.raw.clear();
    Style twin;
    if (linked) {
        const QString twinName = name + QStringLiteral(" Char");
        if (const QString why = styleNameProblem(doc, twinName); !why.isEmpty()) return fail(why);
        twin.name = twinName;
        twin.id = newStyleId(doc, twinName);
        twin.type = QStringLiteral("character");
        twin.customStyle = true;
        twin.qFormat = s.qFormat;
        twin.rPr = s.rPr;
        twin.link = s.id;
        s.link = twin.id;
    }
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    addBuiltinInStep(doc, s.basedOn);
    addBuiltinInStep(doc, s.next);
    doc.putStyle(s);
    if (linked) doc.putStyle(twin);
    touchStyles(doc);
    if (apply) {
        if (s.type == QLatin1String("character")) applyCharacterStyle(doc, c, s.id);
        else applyParagraphStyle(doc, c, s.id);
    }
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return fail(QCoreApplication::translate("jp::write::Styles", "The document keeps no history, so the style was not made."));
    return s.id;
}

// Only the properties the edit changed go to the linked character style; what it had of its own stays.
static void carryRunChanges(RunProps &target, const RunProps &from, const RunProps &to)
{
#define CARRY(f) if (!(from.f == to.f)) target.f = to.f;
    CARRY(fonts) CARRY(bold) CARRY(italic) CARRY(caps) CARRY(smallCaps) CARRY(strike) CARRY(dstrike) CARRY(vanish) CARRY(noProof)
    CARRY(color) CARRY(spacing) CARRY(scale) CARRY(position) CARRY(kern) CARRY(size) CARRY(highlight) CARRY(underline) CARRY(vertAlign)
    CARRY(extra)
#undef CARRY
}

bool modifyStyle(WriteDoc &doc, QTextCursor &c, const QString &id, const Style &def, QString *problem)
{
    Q_UNUSED(c);
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return false;
    };
    const std::optional<Style> found = styleOfDocument(doc, id);
    if (!found) return fail(QCoreApplication::translate("jp::write::Styles", "The document has no such style."));
    const Style old = *found;
    Style s = def;
    s.id = old.id;
    s.type = old.type;
    s.isDefault = old.isDefault;
    s.customStyle = old.customStyle;
    s.link = old.link;
    s.raw.clear();
    // A built-in style keeps its name; a style of the person's can be renamed, to a name no other style has.
    const QString name = def.name.trimmed();
    if (!old.customStyle || name == old.name || name.isEmpty()) {
        s.name = old.name;
        if (old.customStyle && name.isEmpty() && !def.name.isEmpty()) return fail(QCoreApplication::translate("jp::write::Styles", "Type a name for the style."));
    } else {
        if (const QString why = styleNameProblem(doc, name, old.id); !why.isEmpty()) return fail(why);
        s.name = name;
    }
    if (s.basedOn != old.basedOn && !s.basedOn.isEmpty()) {
        if (const QString why = styleBasedOnProblem(doc, old.id, s.basedOn, old.type); !why.isEmpty()) return fail(why);
    }
    if (s.type == QLatin1String("character")) s.next.clear();
    else if (s.next != old.next && !s.next.isEmpty() && !styleOfDocument(doc, s.next)) s.next = old.next;
    // A definition that comes to the style as it is changes nothing (the file is written as it was).
    if (bytesOf(old) == bytesOf(s)) return true;
    StyleSheet before = doc.styleSheet();
    const QSet<QString> paragraphs = old.type == QLatin1String("paragraph") ? descendantsOf(before, old.id, old.type) : QSet<QString>();
    const QSet<QString> characters = old.type == QLatin1String("character") ? descendantsOf(before, old.id, old.type) : QSet<QString>();
    // A linked style's character style takes the paragraph style's look when that changes (the file's pair stays as it is otherwise).
    std::optional<Style> twin;
    QSet<QString> twinRuns;
    if (s.type == QLatin1String("paragraph") && !s.link.isEmpty() && !(s.rPr == old.rPr && s.qFormat == old.qFormat))
        if (const Style *t = before.find(s.link); t && t->type == QLatin1String("character") && t->link == s.id) {
            Style changed = *t;
            carryRunChanges(changed.rPr, old.rPr, s.rPr);
            changed.qFormat = s.qFormat;
            changed.raw.clear();
            twin = changed;
            twinRuns = descendantsOf(before, t->id, t->type);
        }
    const WriteDoc::StepGroup group(doc);
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    addBuiltinInStep(doc, s.basedOn);
    addBuiltinInStep(doc, s.next);
    doc.putStyle(s);
    if (twin) doc.putStyle(*twin);
    restyleText(doc, before, paragraphs, characters | twinRuns);
    touchStyles(doc);
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return fail(QCoreApplication::translate("jp::write::Styles", "The document keeps no history, so the style was not changed."));
    return true;
}

QString copyStyleToDocument(const WriteDoc &source, WriteDoc &target, const QString &id, bool changed)
{
    const std::optional<Style> from = styleOfDocument(source, id);
    if (!from) return QCoreApplication::translate("jp::write::Styles", "The document has no such style.");
    QString problem;
    QTextCursor at(target.story());
    // The styles it is based on that the target lacks come first, topmost first (a built-in style is added by the change itself); each is made with the target's own id for it.
    QHash<QString, QString> made;
    QStringList chain;
    for (QString up = from->basedOn; !up.isEmpty() && !chain.contains(up) && !styleOfDocument(target, up) && builtinStyle(up).id.isEmpty();) {
        const std::optional<Style> a = styleOfDocument(source, up);
        if (!a) break;
        chain.prepend(up);
        up = a->basedOn;
    }
    auto base = [&](const QString &was) { return made.value(was, was); };
    for (const QString &up : chain) {
        Style def = *styleOfDocument(source, up);
        def.basedOn = base(def.basedOn);
        def.next.clear();
        if (def.type == QLatin1String("paragraph") && !def.link.isEmpty()) def.type = QStringLiteral("linked");
        const QString newId = createStyle(target, at, def, &problem, false);
        if (newId.isEmpty()) return problem;
        made.insert(up, newId);
    }
    Style def = *from;
    def.basedOn = base(def.basedOn);
    // (A style that is only changed in the document is changed in the template when it has it; one that was made is made there, and a name that is taken there is a problem.)
    if (changed && styleOfDocument(target, id)) {
        if (!modifyStyle(target, at, id, def, &problem)) return problem;
        return QString();
    }
    if (def.type == QLatin1String("paragraph") && !def.link.isEmpty()) def.type = QStringLiteral("linked");
    return createStyle(target, at, def, &problem, false).isEmpty() ? problem : QString();
}

bool deleteStyle(WriteDoc &doc, const QString &id, QString *problem)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return false;
    };
    const Style *found = doc.styleSheet().find(id);
    if (!found) return fail(QCoreApplication::translate("jp::write::Styles", "The document has no such style."));
    if (!found->customStyle || found->isDefault || (found->type != QLatin1String("paragraph") && found->type != QLatin1String("character")))
        return fail(QCoreApplication::translate("jp::write::Styles", "Only a style you made can be deleted."));
    const Style old = *found;
    const bool paragraphKind = old.type == QLatin1String("paragraph");
    StyleSheet before = doc.styleSheet();
    const QString normal = doc.defaultParagraphStyle();
    QSet<QString> kids = descendantsOf(before, id, old.type);
    kids.remove(id);
    const WriteDoc::StepGroup group(doc);
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    // The styles based on it are based on what it was based on; those that name it as the next style or as their linked style let go of it.
    for (Style s : before.styles) {
        if (s.id == id) continue;
        bool changed = false;
        if (s.basedOn == id && s.type == old.type) {
            s.basedOn = old.basedOn;
            changed = true;
        }
        if (s.next == id) {
            s.next.clear();
            changed = true;
        }
        if (s.link == id) {
            s.link.clear();
            changed = true;
        }
        if (changed) {
            s.raw.clear();
            doc.putStyle(s);
        }
    }
    doc.removeStyle(id);
    restyleText(doc, before, paragraphKind ? kids : QSet<QString>(), paragraphKind ? QSet<QString>() : kids);
    // The text that had the style: what the style gave it is taken off, what it says itself stays.
    struct Forget {
        WriteDoc &doc;
        ~Forget() { doc.forgetSwappedScratch(); }
    } forget{doc};
    doc.forgetSwappedScratch();
    auto blockLook = [&](const QString &style, bool was) {
        if (was) doc.swapStyleSheet(before);
        const QTextBlockFormat bf = doc.styleBlockFormat(style);
        if (was) doc.swapStyleSheet(before);
        return bf;
    };
    auto charLook = [&](const QString &style, const QString &character, bool was) {
        if (was) doc.swapStyleSheet(before);
        const QTextCharFormat cf = doc.styleCharFormat(style, character);
        if (was) doc.swapStyleSheet(before);
        return cf;
    };
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
        if (isLocked(b)) continue;
        const QTextBlockFormat bf = b.blockFormat();
        const QString style = styleOfBlock(bf);
        const bool whole = paragraphKind && style == id;
        struct Edit {
            int from, to;
            QTextCharFormat format;
        };
        QVector<Edit> edits;
        const QString paragraphStyle = style.isEmpty() ? normal : style;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QString character = f.charFormat().stringProperty(tp::CharStyle);
            QTextCharFormat nfmt = f.charFormat();
            if (whole) {
                nfmt = restyleCharFormat(nfmt, charLook(id, character, true), charLook(normal, character, false));
            } else if (!paragraphKind && character == id) {
                nfmt = restyleCharFormat(nfmt, charLook(paragraphStyle, id, true), charLook(paragraphStyle, QString(), false));
                nfmt.clearProperty(tp::CharStyle);
            }
            if (nfmt != f.charFormat()) edits.push_back({f.position(), f.position() + f.length(), nfmt});
        }
        for (const Edit &e : std::as_const(edits)) {
            QTextCursor t(b);
            t.setPosition(e.from);
            t.setPosition(e.to, QTextCursor::KeepAnchor);
            t.setCharFormat(e.format);
        }
        if (whole) {
            QTextBlockFormat nf = restyledBlock(bf, blockLook(id, true), blockLook(normal, false));
            nf.clearProperty(tp::StyleName);
            nf.setObjectIndex(bf.objectIndex());
            QTextCursor(b).setBlockFormat(nf);
            setMarkFormat(b, restyleCharFormat(markFormat(b), charLook(id, QString(), true), charLook(normal, QString(), false)));
        }
    }
    touchStyles(doc);
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return fail(QCoreApplication::translate("jp::write::Styles", "The document keeps no history, so the style was not deleted."));
    return true;
}

int importStyles(WriteDoc &doc, const WriteDoc &from, const QStringList &ids, bool replace, QString *problem)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return 0;
    };
    // The styles asked for and the styles they are based on, the bases first; a style that is no paragraph or character style, or that the other document lacks, is no style to import.
    QVector<Style> wanted;
    QSet<QString> seen;
    std::function<void(const QString &, int)> collect = [&](const QString &id, int depth) {
        if (id.isEmpty() || seen.contains(id) || depth > 32 || wanted.size() >= kMostStylesMade) return;
        seen.insert(id);
        const Style *s = from.styleSheet().find(id);
        if (!s || (s->type != QLatin1String("paragraph") && s->type != QLatin1String("character"))) return;
        collect(s->basedOn, depth + 1);
        wanted.push_back(*s);
    };
    const QSet<QString> asked(ids.begin(), ids.end());
    for (const QString &id : ids) collect(id, 0);
    StyleSheet before = doc.styleSheet();
    QVector<Style> put;
    QSet<QString> paragraphs, characters;
    for (Style s : std::as_const(wanted)) {
        const Style *have = doc.styleSheet().find(s.id);
        if (have && (!replace || !asked.contains(s.id) || have->type != s.type)) continue;   // (a base the style needs is not replaced unless it was asked for)
        if (!have && doc.styleSheet().styles.size() + put.size() >= kMostStylesMade) break;
        // (What the style says of the other document's numbering has no meaning here: its list is not carried.)
        s.raw.clear();
        s.pPr.numId.reset();
        s.pPr.ilvl.reset();
        s.isDefault = false;
        // A name that another style of this document has is not taken twice.
        if (!have && !styleNameProblem(doc, s.name.isEmpty() ? s.id : s.name, QString()).isEmpty()) continue;
        if (have) (s.type == QLatin1String("paragraph") ? paragraphs : characters).unite(descendantsOf(before, s.id, s.type));
        put.push_back(s);
    }
    if (put.isEmpty()) return 0;
    const WriteDoc::StepGroup group(doc);
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    for (const Style &s : std::as_const(put)) {
        // (A style based on one this document lacks is based on none.)
        Style t = s;
        if (!t.basedOn.isEmpty() && !doc.styleSheet().find(t.basedOn) && std::none_of(put.begin(), put.end(), [&](const Style &p) { return p.id == t.basedOn; })) t.basedOn.clear();
        if (!t.next.isEmpty() && !doc.styleSheet().find(t.next) && std::none_of(put.begin(), put.end(), [&](const Style &p) { return p.id == t.next; })) t.next.clear();
        t.link.clear();
        doc.putStyle(t);
    }
    restyleText(doc, before, paragraphs, characters);
    touchStyles(doc);
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return fail(QCoreApplication::translate("jp::write::Styles", "The document keeps no history, so the styles were not imported."));
    return int(put.size());
}

int importTableStyles(WriteDoc &doc, const QVector<Style> &styles, const QStringList &used, QHash<QString, QString> *renamed)
{
    int put = 0;
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    // What a style is, as its definition says (not as the file it came from spelled it).
    auto definition = [](Style s) {
        s.isDefault = false;
        s.link.clear();
        s.raw.clear();
        s.attrs.clear();
        return styleXml(s);
    };
    auto same = [&](Style a, const Style &b) {
        a.id = b.id;
        a.name = b.name;
        a.customStyle = b.customStyle;
        return definition(a) == definition(b);
    };
    QHash<QString, QString> into;   // a style of the copy whose id here is another style's: the id it was put in under
    // (Bases first. A style the document has under that id is not changed: when it is the same style the table uses it, and when it is another it is brought in under a new name.
    // One whose name another style has is not taken twice.)
    for (const Style &s : styles) {
        if (doc.styleSheet().styles.size() >= kMostStylesMade) continue;
        Style t = s;
        t.isDefault = false;
        t.link.clear();
        if (into.contains(t.basedOn)) t.basedOn = into.value(t.basedOn);
        if (const Style *have = doc.styleSheet().find(s.id)) {
            if (same(t, *have)) continue;
            // (One put in under a new name by an earlier copy, of the same definition, is the one to use again.)
            QString id, name;
            bool reused = false;
            const QString base = s.name.isEmpty() ? s.id : s.name;
            for (int n = 2; n < 1000 && id.isEmpty() && !reused; ++n) {
                const QString tryId = s.id + QString::number(n), tryName = base + QLatin1Char(' ') + QString::number(n);
                if (const Style *other = doc.styleSheet().find(tryId)) {
                    if (same(t, *other)) {
                        into.insert(s.id, tryId);
                        reused = true;
                    }
                } else if (styleNameProblem(doc, tryName, QString()).isEmpty()) {
                    id = tryId;
                    name = tryName;
                }
            }
            if (reused || id.isEmpty()) continue;
            t.id = id;
            t.name = name;
            t.raw.clear();
            t.customStyle = true;
            into.insert(s.id, id);
        } else if (!styleNameProblem(doc, s.name.isEmpty() ? s.id : s.name, QString()).isEmpty()) {
            continue;
        }
        if (!t.basedOn.isEmpty() && !doc.styleSheet().find(t.basedOn) && !doc.ensureTableStyle(t.basedOn)) t.basedOn.clear();
        doc.putStyle(t);
        ++put;
    }
    for (const QString &id : used)
        if (!into.contains(id)) doc.ensureTableStyle(id);   // (a built-in table style the document lacks is made as a table made there would)
    if (put > 0) touchStyles(doc);
    edit.endEditBlock();
    if (put > 0 && !doc.settleStyleEdit()) return 0;
    if (renamed) *renamed = into;
    return put;
}

namespace {

void addBuiltinTableStyleInStep(WriteDoc &doc, const QString &id, int depth = 0)
{
    if (id.isEmpty() || depth > 8 || doc.styleSheet().find(id)) return;
    const Style b = builtinStyle(id);
    if (b.id.isEmpty() || b.type != QLatin1String("table")) return;
    addBuiltinTableStyleInStep(doc, b.basedOn, depth + 1);
    if (!doc.styleSheet().find(id)) doc.putStyle(b);
}

} // namespace

bool tableStyleNameIsEditable(const WriteDoc &doc, const QString &id)
{
    const bool builtIn = !builtinStyle(id).id.isEmpty() && builtinStyle(id).type == QLatin1String("table");
    if (!builtIn) return doc.styleSheet().find(id) != nullptr;
    return doc.styleSheet().find(id) && !doc.builtInTableStylesAdded.contains(id);
}

QString createTableStyle(WriteDoc &doc, const TableStyleSpec &spec, QString *problem)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return QString();
    };
    if (doc.styleSheet().styles.size() >= kMostStylesMade) return fail(QCoreApplication::translate("jp::write::Styles", "The document has the most styles it can hold."));
    const QString name = spec.name.trimmed();
    if (const QString why = styleNameProblem(doc, name); !why.isEmpty()) return fail(why);
    if (const QString why = styleBasedOnProblem(doc, QString(), spec.basedOn, QStringLiteral("table")); !why.isEmpty()) return fail(why);
    Style s = tableStyleFromSpec(spec);
    s.id = newStyleId(doc, name);
    s.name = name;
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    addBuiltinTableStyleInStep(doc, s.basedOn);
    doc.putStyle(s);
    touchStyles(doc);
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return fail(QCoreApplication::translate("jp::write::Styles", "The document keeps no history, so the style was not made."));
    return s.id;
}

bool modifyTableStyle(WriteDoc &doc, const QString &id, const TableStyleSpec &spec, QString *problem)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return false;
    };
    Style old;
    if (const Style *found = doc.styleSheet().find(id)) old = *found;
    else old = builtinStyle(id);
    if (old.id.isEmpty() || old.type != QLatin1String("table")) return fail(QCoreApplication::translate("jp::write::Styles", "The document has no such style."));
    TableStyleSpec now = spec;
    const QString name = spec.name.trimmed();
    if (!tableStyleNameIsEditable(doc, id) || name.isEmpty() || name == old.name) now.name = old.name;
    else if (const QString why = styleNameProblem(doc, name, old.id); !why.isEmpty()) return fail(why);
    else now.name = name;
    if (now.basedOn != (old.basedOn.isEmpty() ? QStringLiteral("TableNormal") : old.basedOn)) {
        if (const QString why = styleBasedOnProblem(doc, old.id, now.basedOn, QStringLiteral("table")); !why.isEmpty()) return fail(why);
    }
    if (now == tableStyleSpecOf(old)) return true;
    Style s = old;
    s.name = now.name;
    s.basedOn = now.basedOn == QLatin1String("TableNormal") && old.basedOn.isEmpty() ? QString() : now.basedOn;
    s.tail = tableStyleFromSpec(now).tail;
    s.raw.clear();
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    addBuiltinTableStyleInStep(doc, s.basedOn);
    if (!doc.styleSheet().find(id)) {
        doc.putStyle(old);
        doc.builtInTableStylesAdded.insert(id);
    }
    doc.putStyle(s);
    restyleTablesOfStyles(doc, descendantsOf(doc.styleSheet(), id, QStringLiteral("table")) | QSet<QString>{id});
    touchStyles(doc);
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return fail(QCoreApplication::translate("jp::write::Styles", "The document keeps no history, so the style was not changed."));
    return true;
}

bool updateStyleToSelection(WriteDoc &doc, QTextCursor &c, QString *problem)
{
    QTextBlock b = c.document()->findBlock(c.selectionStart());
    if (!b.isValid() || c.document() != doc.story() || isLocked(b)) {
        if (problem) *problem = QCoreApplication::translate("jp::write::Styles", "There is no style to update here.");
        return false;
    }
    QString id = styleOfBlock(b.blockFormat());
    if (id.isEmpty()) id = doc.defaultParagraphStyle();
    const std::optional<Style> has = styleOfDocument(doc, id);
    if (!has) {
        if (problem) *problem = QCoreApplication::translate("jp::write::Styles", "The document has no such style.");
        return false;
    }
    Style s = *has;
    const ParaProps said = paragraphSaid(doc, b, id);
    s.pPr.overlay(said);
    s.rPr.overlay(runSaid(doc, c, id));
    return modifyStyle(doc, c, id, s, problem);
}

// ---- Copy Formatting

namespace {

// Whether a selection takes in the paragraph mark of the first paragraph it touches.
bool takesInMark(const QTextCursor &c)
{
    if (!c.hasSelection()) return false;
    const QTextBlock first = c.document()->findBlock(c.selectionStart());
    return c.selectionEnd() > first.position() + first.length() - 1;
}

} // namespace

FormatBrush copyFormat(WriteDoc &doc, const QTextCursor &c)
{
    FormatBrush brush;
    if (c.document() != doc.story()) return brush;
    QTextCursor at(c);
    if (c.hasSelection()) at.setPosition(c.selectionStart() + 1);
    brush.chars = withoutAtom(at.charFormat());
    brush.valid = true;
    if (!c.hasSelection() || takesInMark(c)) {
        const QTextBlock first = c.document()->findBlock(c.selectionStart());
        if (first.isValid() && !isLocked(first)) {
            brush.hasParagraph = true;
            brush.paragraph = first.blockFormat();
        }
    }
    return brush;
}

bool pasteFormat(WriteDoc &doc, QTextCursor &c, const FormatBrush &brush)
{
    if (!brush.valid) return false;
    const NoteScopeGuard scopeGuard(doc, c);
    const AutoRedefineOff noAutoUpdate;   // (a paint is not a person's formatting of one paragraph: the styles do not follow it)
    if (!intoBody(c)) return false;
    const bool paragraphs = brush.hasParagraph && (!c.hasSelection() || takesInMark(c));
    QTextCursor range(c);
    if (!range.hasSelection()) range.select(QTextCursor::WordUnderCursor);
    if (!contentControlsAllowFormat(c.document(), range.selectionStart(), range.selectionEnd())) return false;   // (a content control keeps the look of what is in it)
    c.beginEditBlock();
    bool changed = false;
    if (range.hasSelection())
        changeCharFormat(doc, range, [&](QTextCharFormat &f) {
            if (isAtom(f)) return;
            QTextCharFormat nf = restyleCharFormat(f, f, brush.chars);
            if (brush.chars.hasProperty(tp::CharStyle)) nf.setProperty(tp::CharStyle, brush.chars.property(tp::CharStyle));
            else nf.clearProperty(tp::CharStyle);
            changed = changed || nf != f;
            f = nf;
        });
    if (paragraphs)
        for (const QTextBlock &b : selectedBlocks(c)) {
            if (isLocked(b)) continue;
            const QTextBlockFormat bf = b.blockFormat();
            QTextBlockFormat nf = brush.paragraph;
            const QMap<int, QVariant> mine = bf.properties(), theirs = brush.paragraph.properties();
            for (auto it = theirs.cbegin(); it != theirs.cend(); ++it)
                if (paragraphKeepsOwn(it.key())) nf.clearProperty(it.key());
            for (auto it = mine.cbegin(); it != mine.cend(); ++it)
                if (paragraphKeepsOwn(it.key())) nf.setProperty(it.key(), it.value());
            // (The style is the brush's, and a paragraph in a list keeps the list's indents.)
            if (brush.paragraph.hasProperty(tp::StyleName)) nf.setProperty(tp::StyleName, brush.paragraph.property(tp::StyleName));
            else nf.clearProperty(tp::StyleName);
            if (bf.hasProperty(prop::NumId)) {
                nf.setLeftMargin(bf.leftMargin());
                nf.setTextIndent(bf.textIndent());
            }
            nf.setObjectIndex(bf.objectIndex());
            if (nf != bf) {
                QTextCursor(b).setBlockFormat(nf);
                changed = true;
            }
        }
    c.endEditBlock();
    return changed;
}

QString styleScreenName(const Style &style) { return shownName(style); }

} // namespace jp::write
