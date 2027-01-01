#include "app/pagefonts.h"

#include "app/editor.h"
#include "core/document.h"
#include "text/textprops.h"
#include "text/fontreplace.h"

#include <QCoreApplication>
#include <QMap>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <algorithm>
#include <utility>

namespace jp {

namespace {

// 1 when the style sets no family and follows the theme's heading font, 2 its body font, else 0.
int themeOfStyle(const TextStyle &style)
{
    const QStringList families = fontFamiliesOf(style.chr);
    if (!families.isEmpty() && !families.first().isEmpty()) return 0;
    const QString follows = style.chr.stringProperty(tp::ThemeFont);
    return follows == QLatin1String("major") ? 1 : follows == QLatin1String("minor") ? 2 : 0;
}

}

QVector<FontUse> pageFontsUsed(const Document &doc, bool themeByStyles)
{
    QMap<QString, int> content, styles;
    int major = 0, minor = 0, styleMajor = 0, styleMinor = 0;
    for (const auto &story : doc.stories)
        if (story && story->doc) collectFontFamilies(story->doc.get(), &content, &major, &minor);
    for (const TextStyle &style : doc.styles) {
        const QStringList families = fontFamiliesOf(style.chr);
        if (!families.isEmpty() && !families.first().isEmpty()) ++styles[families.first()];
        else if (const int theme = themeByStyles ? themeOfStyle(style) : 0; theme > 0) ++(theme == 1 ? styleMajor : styleMinor);   // (a style that follows the theme's font lists it, with no use of its own)
    }
    doc.forEachItem([&](Item *item, int, const QString &) {
        if (item->type() == ItemType::TextArt) {
            const QString font = static_cast<TextArtItem *>(item)->font;
            if (!font.isEmpty()) ++content[font];
        }
    });
    // (A font a .pub file named that nothing else names is a font of the file, not of any content.)
    for (const QString &name : doc.pubFonts)
        if (!name.isEmpty()) styles.insert(name, styles.value(name));
    QVector<FontUse> out = fontUsesOf(content, styles);
    // (A style-only theme font is listed when it needs replacing, that is, when this computer lacks it.)
    if (major > 0 || (styleMajor > 0 && !fontIsInstalled(doc.fonts.heading))) out.push_back({QStringLiteral("+Heading"), QCoreApplication::translate("jp::ReplaceFonts", "%1 (Headings)").arg(doc.fonts.heading), major, true});
    if (minor > 0 || (styleMinor > 0 && !fontIsInstalled(doc.fonts.body))) out.push_back({QStringLiteral("+Body"), QCoreApplication::translate("jp::ReplaceFonts", "%1 (Body)").arg(doc.fonts.body), minor, true});
    return out;
}

int replacePageFont(Document &doc, const QString &key, const QString &to)
{
    if (key.isEmpty() || to.trimmed().isEmpty()) return 0;
    int changed = 0;
    if (key == QLatin1String("+Heading") || key == QLatin1String("+Body")) {
        QString &scheme = key == QLatin1String("+Heading") ? doc.fonts.heading : doc.fonts.body;
        if (scheme == to) return 0;
        // (Every run that follows the theme's font is a use.)
        for (const auto &story : doc.stories) {
            if (!story || !story->doc) continue;
            QMap<QString, int> ignored;
            int major = 0, minor = 0;
            collectFontFamilies(story->doc.get(), &ignored, &major, &minor);
            changed += key == QLatin1String("+Heading") ? major : minor;
        }
        scheme = to;
        return std::max(changed, 1);
    }
    for (const auto &story : doc.stories)
        if (story && story->doc) changed += replaceFontFamily(story->doc.get(), key, to);
    for (TextStyle &style : doc.styles)
        if (replaceFontFamilyIn(&style.chr, key, to)) ++changed;
    doc.forEachItem([&](Item *item, int, const QString &) {
        if (item->type() == ItemType::TextArt) {
            auto *art = static_cast<TextArtItem *>(item);
            if (art->font.compare(key, Qt::CaseInsensitive) == 0 && art->font != to) {
                art->font = to;
                ++changed;
            }
        }
    });
    for (QString &name : doc.pubFonts)
        if (name.compare(key, Qt::CaseInsensitive) == 0) name = to;
    doc.pubFonts.removeDuplicates();
    return changed;
}

ReplaceFontsResult askReplacePageFonts(QWidget *parent, Editor *ed, const std::function<int(Document &, const QString &, const QString &)> &theme, bool themeByStyles)
{
    ed->endTextEdit();
    ReplaceFontsHost host;
    host.fontsUsed = [ed, themeByStyles] { return pageFontsUsed(*ed->doc(), themeByStyles); };
    host.replace = [ed, theme](const QString &key, const QString &to) {
        int n = 0;
        ed->change(QCoreApplication::translate("jp::ReplaceFonts", "Replace Fonts"), [&] {
            Document &d = *ed->doc();
            const bool scheme = key == QLatin1String("+Heading") || key == QLatin1String("+Body");
            n = scheme && theme ? theme(d, key, to) : replacePageFont(d, key, to);
        });
        return n;
    };
    return askReplaceFonts(parent, host);
}

} // namespace jp

namespace jp {

namespace {

const FindScope kEveryStory{true, true, 0, false};

QTextDocument *wordsOf(const Document &doc, const FindStory &s) { return s.art ? nullptr : doc.storyDoc(s.storyId); }

}

MissingFontsHost pageMissingFontsHost(Editor *ed, const std::function<QString(const FindStory &)> &place, const std::function<bool()> &refuse,
                                    const std::function<int(Document &, const QString &, const QString &)> &theme, bool countStyles)
{
    MissingFontsHost host;
    host.usage = [ed, place, countStyles] {
        FontUsage u;
        const Document &doc = *ed->doc();
        for (const FindStory &s : findStories(doc, kEveryStory))
            if (const QTextDocument *d = wordsOf(doc, s)) u.addDocument(d, place(s), {}, {doc.fonts.heading, doc.fonts.body});
        // The text styles name fonts too (or follow the theme's): a font only a style names is a font the document uses.
        if (countStyles)
            for (const TextStyle &style : doc.styles)
                u.addFormat(style.chr, QCoreApplication::translate("jp::MissingFonts", "Text styles"), {doc.fonts.heading, doc.fonts.body});
        return u;
    };
    host.replace = [ed, refuse, theme](const QString &from, const QString &to) {
        if (refuse && refuse()) return -1;
        int changed = 0;
        ed->change(QCoreApplication::translate("jp::MissingFonts", "Replace Font"), [&] {
            Document &doc = *ed->doc();
            // Text that names no font is set in the story's own (default) font, which is the missing one then: it is named, and the default is changed too.
            for (const FindStory &s : findStories(doc, kEveryStory)) {
                QTextDocument *d = wordsOf(doc, s);
                if (!d || d->defaultFont().family().compare(from, Qt::CaseInsensitive) != 0) continue;
                int uses = 0;
                bool named = false;
                QVector<std::pair<int, int>> unnamed;
                for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
                    for (auto f = b.begin(); !f.atEnd(); ++f) {
                        const QStringList fams = fontFamiliesOf(f.fragment().charFormat());
                        // (Text that follows the theme stays following it: the theme's own entry is what changes, below.)
                        if (fams.isEmpty() && !f.fragment().charFormat().stringProperty(tp::ThemeFont).isEmpty()) continue;
                        if (fams.isEmpty()) unnamed.push_back({f.fragment().position(), f.fragment().length()});
                        else named = named || fams.contains(from, Qt::CaseInsensitive);
                    }
                QFont own = d->defaultFont();
                own.setFamily(to);
                d->setDefaultFont(own);
                uses = int(unnamed.size());
                QTextCursor edit(d);
                edit.beginEditBlock();
                for (const auto &r : std::as_const(unnamed)) {
                    QTextCursor c(d);
                    c.setPosition(r.first);
                    c.setPosition(r.first + r.second, QTextCursor::KeepAnchor);
                    QTextCharFormat f;
                    f.setFontFamilies({to});
                    c.mergeCharFormat(f);
                }
                edit.endEditBlock();
                if (uses == 0 && !named) ++changed;   // (a story with no text: its font is a place the font was used)
                changed += uses;
            }
            // Then the one swap every app shares: the runs and paragraph marks of every story, the styles, the Text Art, and the fonts the document lists.
            changed += replacePageFont(doc, from, to);
            // The theme's own font entry too when it is the missing font (the text that follows it is a use, as text in the story's default font is).
            // (A program with more to change for the theme, such as a presentation's masters, does that through `theme`.)
            for (const QString &key : {QStringLiteral("+Heading"), QStringLiteral("+Body")}) {
                const QString &scheme = key == QLatin1String("+Heading") ? doc.fonts.heading : doc.fonts.body;
                if (scheme.isEmpty() || scheme.compare(from, Qt::CaseInsensitive) != 0) continue;
                changed += theme ? theme(doc, key, to) : replacePageFont(doc, key, to);
            }
        });
        return changed;
    };
    host.refresh = [ed] {
        ed->cache().clear();
        Q_EMIT ed->viewChanged();
    };
    return host;
}

} // namespace jp
