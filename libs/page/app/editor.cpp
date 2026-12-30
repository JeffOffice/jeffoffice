#include "app/objects.h"
#include "core/pageobject.h"
#include "app/editor.h"
#include "render/pictureguard.h"

#include <QSet>
#include <QThreadPool>
#include "app/pastedefaults.h"
#include "app/shutdown.h"
#include "core/blipeffects.h"
#include "app/pastetable.h"
#include "app/pictureask.h"
#include "app/settings.h"
#include "app/spelling.h"

#include <algorithm>
#include <cmath>

#include "core/chartobject.h"
#include "core/presets.h"
#include "ole/embedobj.h"
#include "office/bodyoptions.h"
#include "text/storyio.h"
#include "core/comments.h"
#include "text/textprops.h"
#include "wml/wmlhtmlread.h"
#include "render/shapes.h"
#include "text/textengine.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <atomic>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeData>
#include <QTextBlock>
#include <QTextList>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QUndoCommand>

namespace jp {

static const char *kItemsMime = "application/x-jeffpub-items";
// The theme of the presentation a copy was made in (its eight scheme colors and its two font names), so a paste can write the copy's theme references out as they were there.
static const char *kThemeMime = "application/x-jeffpub-theme";
// A real one is about 250 bytes; a font name is a few dozen characters.
static constexpr qsizetype kMaxThemeBytes = 8192;
static constexpr int kMaxThemeStyles = 64;   // (a presentation has about 20)
static constexpr int kMaxThemeFontChars = 128;

using SourceTheme = Editor::SourceTheme;

static QByteArray themeMimeOf(const Document &d)
{
    QJsonArray colors;
    for (int i = 0; i < SlotCount; ++i) colors.append(d.colors.slot(i).name(QColor::HexArgb));
    QJsonObject styles;
    for (const TextStyle &st : d.styles) {
        QString color, font;
        const TextStyle *at = &st;
        for (int depth = 0; at && depth < 8; ++depth, at = at->basedOn.isEmpty() ? nullptr : d.style(at->basedOn)) {
            if (color.isEmpty()) color = at->chr.stringProperty(tp::ColorRefP);
            if (font.isEmpty() && !at->chr.hasProperty(QTextFormat::FontFamilies)) font = at->chr.stringProperty(tp::ThemeFont);
        }
        if (styles.size() < kMaxThemeStyles && (!color.isEmpty() || !font.isEmpty())) styles.insert(st.name.left(kMaxThemeFontChars), QJsonArray{color.left(kMaxThemeFontChars), font.left(kMaxThemeFontChars)});
    }
    return QJsonDocument(QJsonObject{{"colors", colors}, {"heading", d.fonts.heading.left(kMaxThemeFontChars)}, {"body", d.fonts.body.left(kMaxThemeFontChars)}, {"styles", styles}}).toJson(QJsonDocument::Compact);
}

// The theme a copy came from, or none when the data has no theme, is too large, or is not one (data from an older build has none).
static std::optional<SourceTheme> themeFromMime(const QMimeData *md)
{
    if (!md || !md->hasFormat(kThemeMime)) return std::nullopt;
    const QByteArray bytes = md->data(kThemeMime);
    if (bytes.isEmpty() || bytes.size() > kMaxThemeBytes) return std::nullopt;
    const QJsonObject o = QJsonDocument::fromJson(bytes).object();
    const QJsonArray colors = o["colors"].toArray();
    if (colors.size() != SlotCount || !o["heading"].isString() || !o["body"].isString()) return std::nullopt;
    SourceTheme t;
    for (int i = 0; i < SlotCount; ++i) {
        const QColor c(colors[i].toString());
        if (!c.isValid()) return std::nullopt;
        t.colors.c[i] = c;
    }
    t.fonts.heading = o["heading"].toString().left(kMaxThemeFontChars);
    t.fonts.body = o["body"].toString().left(kMaxThemeFontChars);
    const QJsonObject styles = o["styles"].toObject();
    for (auto it = styles.begin(); it != styles.end() && t.styles.size() < kMaxThemeStyles; ++it) {
        const QJsonArray v = it.value().toArray();
        if (v.size() == 2) t.styles.insert(it.key().left(kMaxThemeFontChars), {v[0].toString().left(kMaxThemeFontChars), v[1].toString().left(kMaxThemeFontChars)});
    }
    return t;
}

static bool themeDiffers(const SourceTheme &t, const Document &d)
{
    for (int i = 0; i < SlotCount; ++i)
        if (t.colors.c[i] != d.colors.c[i]) return true;
    return t.fonts.heading != d.fonts.heading || t.fonts.body != d.fonts.body;
}

// Keep Source Formatting: what names the source's theme is written out as what it was there.
static void bakeColor(ColorRef &c, const ColorScheme &s)
{
    if (c.kind() == ColorRef::Scheme) c = ColorRef::rgb(c.resolve(s));
}

static void bakeFill(Fill &f, const ColorScheme &s)
{
    bakeColor(f.color, s);
    bakeColor(f.color2, s);
    for (GradientStop &st : f.stops) bakeColor(st.color, s);
}

static void bakeStroke(Stroke &st, const ColorScheme &s)
{
    bakeColor(st.color, s);
    bakeFill(st.gradient, s);
}

static void bakeItem(Item &it, const ColorScheme &s)
{
    bakeFill(it.fill, s);
    bakeStroke(it.stroke, s);
    bakeColor(it.fx.shadow.color, s);
    bakeColor(it.fx.glow.color, s);
    switch (it.type()) {
    case ItemType::Picture: bakeColor(static_cast<PictureItem &>(it).recolorColor, s); break;
    case ItemType::Table:
        for (TableCell &c : static_cast<TableItem &>(it).cells) {
            bakeFill(c.fill, s);
            for (Stroke *line : {&c.border.top, &c.border.bottom, &c.border.left, &c.border.right, &c.diagonalLine}) bakeStroke(*line, s);
        }
        break;
    case ItemType::Group:
        for (const auto &c : static_cast<GroupItem &>(it).children) bakeItem(*c, s);
        break;
    default: break;
    }
}

// The text of `sd` from `from` to `to`: scheme colors become the colors they were, and the theme's fonts the fonts they were.
static void bakeText(QTextDocument *sd, int from, int to, const SourceTheme &t)
{
    struct Run {
        int from, to;
        QTextCharFormat format;
    };
    QVector<Run> runs;
    for (QTextBlock b = sd->begin(); b.isValid(); b = b.next())
        for (auto f = b.begin(); !f.atEnd(); ++f) {
            const int a = f.fragment().position(), z = a + f.fragment().length();
            if (z <= from || a >= to) continue;
            QTextCharFormat cf = f.fragment().charFormat();
            bool changed = false;
            // (a run with no color or font of its own takes them from its named style, here as the source had them)
            QString styleName = cf.stringProperty(tp::CharStyle);
            if (styleName.isEmpty()) styleName = b.blockFormat().stringProperty(tp::StyleName);
            if (const auto st = t.styles.constFind(styleName); st != t.styles.cend()) {
                if (!cf.hasProperty(tp::ColorRefP) && ColorRef::fromString(st->first).kind() == ColorRef::Scheme) cf.setProperty(tp::ColorRefP, st->first);
                if (!cf.hasProperty(tp::ThemeFont) && !cf.hasProperty(QTextFormat::FontFamilies) && !st->second.isEmpty()) cf.setProperty(tp::ThemeFont, st->second);
            }
            if (const ColorRef ref = ColorRef::fromString(cf.stringProperty(tp::ColorRefP)); ref.kind() == ColorRef::Scheme) {
                const QColor c = ref.resolve(t.colors);
                cf.setForeground(QBrush(c));
                cf.setProperty(tp::ColorRefP, ColorRef::rgb(c).toString());
                changed = true;
            }
            if (cf.hasProperty(tp::ThemeFont) && !cf.hasProperty(QTextFormat::FontFamilies)) {
                cf.setFontFamilies(QStringList{cf.stringProperty(tp::ThemeFont) == QLatin1String("major") ? t.fonts.heading : t.fonts.body});
                cf.clearProperty(tp::ThemeFont);
                changed = true;
            }
            if (changed) runs << Run{std::max(a, from), std::min(z, to), cf};
        }
    for (const Run &r : runs) {
        QTextCursor c(sd);
        c.setPosition(r.from);
        c.setPosition(r.to, QTextCursor::KeepAnchor);
        c.setCharFormat(r.format);
    }
}

class SnapshotCommand : public QUndoCommand {
public:
    SnapshotCommand(Editor *e, const QString &label, QByteArray before, QByteArray after, QStringList selB, QStringList selA,
                    int pageB, int pageA, QString masterB, QString masterA)
        : QUndoCommand(label), m_e(e), m_before(std::move(before)), m_after(std::move(after)), m_selB(std::move(selB)),
          m_selA(std::move(selA)), m_pageB(pageB), m_pageA(pageA), m_masterB(std::move(masterB)), m_masterA(std::move(masterA))
    {
    }
    void undo() override { m_e->restore(m_before, m_selB, m_pageB, m_masterB); }
    void redo() override
    {
        if (m_first) { m_first = false; return; }
        m_e->restore(m_after, m_selA, m_pageA, m_masterA);
    }

private:
    Editor *m_e;
    QByteArray m_before, m_after;
    QStringList m_selB, m_selA;
    int m_pageB, m_pageA;
    QString m_masterB, m_masterA;
    bool m_first = true;
};

Editor::Editor(QObject *parent) : QObject(parent)
{
    m_doc = Document::blank(QSizeF(612, 792));
    // "Check spelling as you type" is the suite's one choice, not the document's.
    view.spelling = spellAsYouType();
    // (Words another app added or excluded: the text is checked again.)
    connect(Speller::get().watch(), &SpellingWatch::changed, this, [this] { invalidateSpelling(); });
    // (A picture's filters finished beside the window: it is drawn again.)
    m_filterListener = addBlipFilterListener([this] { Q_EMIT changed(); });
    static const bool stopStep = (addShutdownStep([](int budgetMs) { return stopBlipFilters(budgetMs); }), true);
    Q_UNUSED(stopStep)
    connect(&SpellSettingNotifier::get(), &SpellSettingNotifier::changed, this, [this](bool on) {
        view.spelling = on;
        Q_EMIT viewChanged();
    });
    view.grammar = grammarAsYouType();
    connect(&GrammarSettingNotifier::get(), &GrammarSettingNotifier::changed, this, [this](bool on) {
        view.grammar = on;
        Q_EMIT viewChanged();
    });
    m_undo.setUndoLimit(kUndoSteps);
    m_typingTimer.setSingleShot(true);
    m_typingTimer.setInterval(1200);
    connect(&m_typingTimer, &QTimer::timeout, this, &Editor::flushTyping);
    connect(&m_undo, &QUndoStack::cleanChanged, this, [this](bool clean) { Q_EMIT modifiedChanged(!clean); });
    connect(this, &Editor::pageChanged, this, [this] {
        if (m_cropOpen) endCrop(true);   // another slide: the crop is done (it is filed on its own slide, whatever the page is now)
    });
}

Editor::~Editor()
{
    removeBlipFilterListener(m_filterListener);
    // Destroying the undo stack emits cleanChanged; nothing should hear about
    // an editor that is going away.
    blockSignals(true);
    for (auto &j : m_rbJobs) j->cancel = true;
    m_rbJobs.clear();
    // (the jobs not begun are let go, so that closing does not wait for the backlog)
    if (m_grammarShared) GrammarCheck::shutDown(m_grammarShared);
    if (m_grammarPool) m_grammarPool->clear();
}

// A new document: nothing of the old one's checking is kept (its budget, its ignored issues, its jobs).
void Editor::resetGrammar()
{
    if (m_grammarShared) GrammarCheck::shutDown(m_grammarShared);
    if (m_grammarPool) m_grammarPool->clear();
    m_grammar.clear();
    m_grammarCache.clear();
    m_grammarShared.reset();
    m_grammarPool.reset();
    m_grammarStopSaid = false;
}

void Editor::setDocument(std::unique_ptr<Document> d, const QString &path)
{
    m_typingTimer.stop();
    m_typing = false;
    m_changeDepth = 0;
    if (m_cropOpen) cropItem.clear();
    m_cropOpen = false;
    if (m_rbOpen) { for (auto &j : m_rbJobs) j->cancel = true; m_rbJobs.clear(); removeBgItem.clear(); }
    m_rbOpen = false;
    m_text = TextTarget();
    m_cursor = QTextCursor();
    m_readStory.clear();
    m_doc = std::move(d);
    resetGrammar();
    if (m_doc->pages.isEmpty()) m_doc->addPage();
    m_doc->dropChainIndex();
    m_cache.clear();
    m_path = path;
    if (!path.isEmpty()) m_doc->folder = QFileInfo(path).absolutePath();
    m_doc->fieldFilePath = path;
    m_untitledName.clear();
    m_page = 0;
    m_master.clear();
    m_sel.clear();
    m_block = CellBlock();
    m_mergeRecord = -1;
    m_spread = m_doc->facingPages;
    m_tool = Tool::Select;
    linkSource.clear();
    m_undo.clear();
    m_undo.setClean();
    Q_EMIT documentReplaced();
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
    Q_EMIT changed();
}

void Editor::setFilePath(const QString &p)
{
    m_path = p;
    if (!p.isEmpty()) m_doc->folder = QFileInfo(p).absolutePath();
    m_doc->fieldFilePath = p;
    Q_EMIT changed();
}

QString Editor::displayName() const
{
    if (!m_path.isEmpty()) return QFileInfo(m_path).completeBaseName();
    if (!m_untitledName.isEmpty()) return m_untitledName;
    if (!m_doc->props.title.isEmpty()) return m_doc->props.title;
    return m_newName.isEmpty() ? tr("Publication1") : m_newName;
}

// ---------- view ----------
void Editor::setCurrentPage(int i, bool keepTextEdit)
{
    if (m_doc->pages.isEmpty()) return;
    i = std::clamp(i, 0, int(m_doc->pages.size()) - 1);
    if (i == m_page && m_master.isEmpty()) return;
    leaveCrop();
    if (m_rbOpen) endRemoveBackground(true);   // (the page it was made on, not the one gone to)
    if (!keepTextEdit) endTextEdit();
    m_page = i;
    m_master.clear();
    if (!keepTextEdit) m_sel.clear();
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
}

void Editor::setMasterView(const QString &id)
{
    stopHighlighter();   // (a changed view ends the highlighter)
    endTextEdit();
    if (!id.isEmpty() && !m_doc->master(id)) return;
    leaveCrop();
    if (m_rbOpen) endRemoveBackground(true);
    m_master = id;
    m_sel.clear();
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
}

void Editor::setTwoPageSpread(bool on)
{
    m_spread = on;
    Q_EMIT viewChanged();
    Q_EMIT pageChanged();
}

void Editor::setView(const std::function<void(ViewOptions &)> &fn)
{
    fn(view);
    Q_EMIT viewChanged();
}

void Editor::setMergeRecord(int r)
{
    m_mergeRecord = r;
    Q_EMIT viewChanged();
    Q_EMIT changed();
}

QVector<int> Editor::visiblePages() const
{
    if (!m_master.isEmpty()) return {};
    const int n = m_doc->pages.size();
    if (!m_spread || n < 2) return {m_page};
    // Page 1 stands alone on the right; then 2-3, 4-5, ...
    if (m_page == 0) return {0};
    const int left = (m_page % 2 == 1) ? m_page : m_page - 1;
    QVector<int> v{left};
    if (left + 1 < n) v << left + 1;
    return v;
}

// ---------- surface ----------
PageBase *Editor::surface() const
{
    if (!m_master.isEmpty())
        if (MasterPage *m = m_doc->master(m_master)) return m;
    return m_doc->pages[std::clamp(m_page, 0, std::max(0, int(m_doc->pages.size()) - 1))].get();
}

RulerGuides &Editor::rulerGuides() const { return view.sharedGuides ? m_doc->viewGuides : surface()->guides; }

ItemList &Editor::surfaceItems() const { return surface()->items; }

QSizeF Editor::surfaceSize() const
{
    QSizeF s = m_doc->pageSize();
    if (!m_master.isEmpty())
        if (MasterPage *m = m_doc->master(m_master); m && m->twoPage) s.setWidth(s.width() * 2);
    return s;
}

int Editor::surfacePageNumber() const { return m_master.isEmpty() ? m_page + 1 : 1; }

void Editor::setReadHighlight(const QString &storyId, int from, int to)
{
    if (m_readStory == storyId && m_readFrom == from && m_readTo == to) return;
    m_readStory = storyId;
    m_readFrom = from;
    m_readTo = to;
    Q_EMIT viewChanged();
}

RenderOptions Editor::renderOptions() const
{
    RenderOptions o;
    o.mergeRecord = m_mergeRecord;
    o.shadeFields = view.fields;
    o.showSpecial = view.special;
    o.tableGridlines = view.gridlines;
    o.colorView = view.colorView;
    if (isEditingText()) {
        o.editStory = m_text.storyId;
        o.selFrom = m_cursor.selectionStart();
        o.selTo = m_cursor.selectionEnd();
    }
    if (!m_readStory.isEmpty()) o.found[m_readStory].push_back({m_readFrom, m_readTo});
    if (view.spelling) {
        for (auto it = m_doc->stories.cbegin(); it != m_doc->stories.cend(); ++it) {
            QVector<QPair<int, int>> r = misspelledIn(it.key());
            // Don't flag the word still being typed.
            if (isEditingText() && it.key() == m_text.storyId && !m_cursor.hasSelection()) {
                const int pos = m_cursor.position();
                r.erase(std::remove_if(r.begin(), r.end(), [pos](const QPair<int, int> &m) { return pos >= m.first && pos <= m.second; }), r.end());
            }
            if (!r.isEmpty()) o.misspelled.insert(it.key(), r);
        }
    }
    if (view.grammar) {
        for (auto it = m_grammar.begin(); it != m_grammar.end();) {   // (the checks of stories that are gone, by name and by story)
            const auto st = m_doc->stories.constFind(it->first);
            if (st == m_doc->stories.cend()) {
                m_grammarCache.remove(it->first);
                it = m_grammar.erase(it);
            } else {
                ++it;
            }
        }
        for (const QString &id : visibleStories()) {
            QVector<QPair<int, int>> r;
            for (const GrammarCheck::Issue &g : grammarIssuesIn(id)) r << qMakePair(g.start, g.end);
            if (!r.isEmpty()) o.grammar.insert(id, r);
        }
    }
    return o;
}

QVector<QPair<int, int>> Editor::misspelledIn(const QString &storyId) const
{
    if (!view.spelling) return {};
    const Story *st = m_doc->story(storyId);
    if (!st || !st->doc) return {};
    SpellEntry &e = m_spell[storyId];
    if (e.serial != st->serial || e.revision != st->doc->revision() || e.dict != spellingRevision()) {
        const bool all = e.serial != st->serial || e.dict != spellingRevision();
        e.serial = st->serial;
        e.revision = st->doc->revision();
        e.dict = spellingRevision();
        if (all) e.blocks.clear();
        QVector<SpellBlock> now;
        now.reserve(st->doc->blockCount());
        e.ranges.clear();
        int n = 0;
        for (QTextBlock b = st->doc->begin(); b.isValid(); b = b.next(), ++n) {
            quint64 sig = qHash(b.text(), 0x9e3779b9u);
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat cf = it.fragment().charFormat();
                sig = sig * 1099511628211ULL + quint64(it.fragment().length());
                sig = sig * 1099511628211ULL + qHash(cf.stringProperty(tp::Language), 7) + (cf.boolProperty(tp::NoProof) ? 3 : 0) + (cf.boolProperty(tp::HiddenText) ? 5 : 0);
            }
            SpellBlock sb;
            if (n < e.blocks.size() && e.blocks[n].sig == sig) {
                sb = e.blocks[n];
            } else {
                ++s_spellBlocks;
                sb.sig = sig;
                for (const auto &m : misspellingsIn(b)) sb.rel.append({m.first - b.position(), m.second - b.position()});
            }
            for (const auto &m : sb.rel) e.ranges.append({m.first + b.position(), m.second + b.position()});
            now.append(sb);
        }
        e.blocks = now;
    }
    return e.ranges;
}

// The stories of what is on the page or master being shown, and the one being typed in: the others (on other pages, or in no box) are not checked until they are shown.
QStringList Editor::visibleStories() const
{
    QStringList out;
    QSet<QString> seen;
    auto add = [&](const QString &id) {
        if (!id.isEmpty() && !seen.contains(id)) {
            seen.insert(id);
            out << id;
        }
    };
    walkItems(surfaceItems(), [&](const ItemPtr &it) {
        if (it->hidden) return;
        if (it->type() == ItemType::Text) {
            add(static_cast<TextItem *>(it.get())->storyId);
        } else if (it->type() == ItemType::Shape) {
            add(static_cast<ShapeItem *>(it.get())->storyId);
        } else if (it->type() == ItemType::Table) {
            const auto *tb = static_cast<TableItem *>(it.get());
            for (const TableCell &c : tb->cells) {
                add(c.storyId);
                add(c.storyId2);
            }
        }
    });
    if (isEditingText()) add(m_text.storyId);
    return out;
}

// The check of a story: one for each, made when first asked for, on the one thread and the one budget of the publication. What it kept of answers (by the text of
// each paragraph) goes with it when the story's document is replaced, as an undo does.
GrammarCheck *Editor::grammarCheckOf(const QString &storyId) const
{
    const Story *st = m_doc->story(storyId);
    if (!st || !st->doc) return nullptr;
    if (!m_grammarPool) {
        m_grammarPool = std::make_unique<QThreadPool>();
        m_grammarPool->setMaxThreadCount(1);
        m_grammarShared = GrammarCheck::newShared();
    }
    std::unique_ptr<GrammarCheck> &slot = m_grammar[storyId];
    if (!slot) {
        slot = std::make_unique<GrammarCheck>(st->doc.get(), m_grammarShared, m_grammarPool.get());
        slot->setDelayMs(m_grammarDelayMs);
        Editor *self = const_cast<Editor *>(this);
        connect(slot.get(), &GrammarCheck::changed, self, &Editor::viewChanged);
        connect(slot.get(), &GrammarCheck::budgetExhausted, self, [self] {
            if (self->m_grammarStopSaid) return;
            self->m_grammarStopSaid = true;
            Q_EMIT self->grammarStopped();
        });
    } else {
        slot->setStory(st->doc.get());
    }
    return slot.get();
}

// The issues of a story, kept until the story or its check changes (a repaint or a caret move that changes neither does no work).
QVector<GrammarCheck::Issue> Editor::grammarIssuesIn(const QString &storyId) const
{
    if (!view.grammar) return {};
    GrammarCheck *g = grammarCheckOf(storyId);
    if (!g) return {};
    const Story *st = m_doc->story(storyId);
    if (isEditingText() && storyId == m_text.storyId) g->setPriorityBlock(m_cursor.blockNumber());
    GrammarEntry &e = m_grammarCache[storyId];
    if (e.serial != st->serial || e.revision != st->doc->revision() || e.version != g->version()) {
        ++m_grammarScans;
        e.serial = st->serial;
        e.revision = st->doc->revision();
        e.issues = g->issuesIn(0, st->doc->characterCount());
        e.version = g->version();   // (after: finding the issues may have asked for paragraphs, which changes nothing until their answers come)
    }
    return e.issues;
}

GrammarCheck::Issue Editor::grammarIssueAt(const QString &storyId, int position) const
{
    if (!view.grammar) return {};
    GrammarCheck *g = grammarCheckOf(storyId);
    return g ? g->issueAt(position) : GrammarCheck::Issue();
}

void Editor::ignoreGrammarAll(const GrammarCheck::Issue &issue, const QString &storyId)
{
    const Story *st = m_doc->story(storyId);
    if (!st || !st->doc || !issue.valid()) return;
    const QTextBlock b = st->doc->findBlock(issue.start);
    const QString words = b.text().mid(issue.start - b.position(), issue.end - issue.start);
    if (m_grammar.empty()) return;
    for (auto &g : m_grammar) g.second->ignoreAllOf(issue.message, words);   // (the list is shared: stories made later follow it)
}

int Editor::grammarParagraphsChecked() const
{
    int n = 0;
    for (const auto &g : m_grammar) n += g.second->paragraphsChecked();
    return n;
}

bool Editor::grammarPending() const
{
    for (const auto &g : m_grammar)
        if (g.second->pending()) return true;
    return false;
}

void Editor::setGrammarDelayMs(int ms)
{
    m_grammarDelayMs = ms;
    for (auto &g : m_grammar) g.second->setDelayMs(ms);
}

// ---------- selection ----------
void Editor::select(const QStringList &ids, bool add)
{
    if (editingStoryOnly()) endTextEdit();   // (a choice on the page, or none, takes the keyboard commands from the notes: no focus event has to come)
    QStringList next = add ? m_sel : QStringList();
    QSet<QString> have(next.cbegin(), next.cend());   // (a list of thousands is not searched for each id)
    for (const auto &id : ids)
        if (!have.contains(id) && m_doc->item(id)) {
            have.insert(id);
            next << id;
        }
    const bool hadBlock = hasCellBlock();   // choosing a selection puts the block away
    m_block = CellBlock();
    if (next == m_sel) {
        if (hadBlock) Q_EMIT selectionChanged();
        return;
    }
    if (isEditingText() && !next.contains(m_text.itemId)) endTextEdit();
    if (!pointsItem.isEmpty() && !next.contains(pointsItem)) pointsItem.clear();
    if (!wrapItem.isEmpty() && !next.contains(wrapItem)) wrapItem.clear();
    if (m_cropOpen && next != QStringList{cropItem}) endCrop(true);
    if (m_rbOpen && next != QStringList{removeBgItem}) endRemoveBackground(true);
    m_sel = next;
    Q_EMIT selectionChanged();
}

void Editor::toggleSelect(const QString &id)
{
    QStringList next = m_sel;
    if (next.contains(id)) next.removeAll(id); else next << id;
    if (isEditingText()) endTextEdit();
    if (m_cropOpen && next != QStringList{cropItem}) endCrop(true);
    if (m_rbOpen && next != QStringList{removeBgItem}) endRemoveBackground(true);
    m_block = CellBlock();
    m_sel = next;
    Q_EMIT selectionChanged();
}

QVector<Item *> Editor::selectedItems() const
{
    QVector<Item *> out;
    for (const auto &id : m_sel)
        if (Item *it = m_doc->item(id)) out << it;
    return out;
}

Item *Editor::single() const
{
    const auto v = selectedItems();
    return v.size() == 1 ? v.first() : nullptr;
}

QString Editor::selectionKind() const
{
    const auto v = selectedItems();
    if (v.isEmpty()) return {};
    if (v.size() > 1) return QStringLiteral("multi");
    switch (v.first()->type()) {
    case ItemType::Text: return QStringLiteral("text");
    case ItemType::Picture: return QStringLiteral("picture");
    case ItemType::Shape: return QStringLiteral("shape");
    case ItemType::Line: return QStringLiteral("line");
    case ItemType::Table: return QStringLiteral("table");
    case ItemType::TextArt: return QStringLiteral("textart");
    case ItemType::Group: return QStringLiteral("group");
    case ItemType::Equation: return QStringLiteral("equation");
    }
    return {};
}

QRectF Editor::selectionBounds() const
{
    QRectF r;
    for (Item *it : selectedItems()) r = r.isNull() ? pageReach(*it) : r.united(pageReach(*it));   // (a callout's pointer is part of it)
    return r;
}

QStringList Editor::topLevelSelection() const
{
    // Selected items that live directly in a list (not inside a selected group).
    QStringList out;
    for (const auto &id : m_sel) {
        const auto loc = m_doc->find(id);
        if (!loc.item) continue;
        bool parentSelected = false;
        if (loc.parent) parentSelected = m_sel.contains(loc.parent->id);
        if (!parentSelected) out << id;
    }
    return out;
}

// ---------- table cell block ----------
Editor::CellBlock Editor::cellBlock() const
{
    // Only while the table is the one selected object and no text is being edited.
    if (m_block.itemId.isEmpty() || isEditingText() || m_sel != QStringList{m_block.itemId}) return CellBlock();
    const auto *t = dynamic_cast<const TableItem *>(m_doc->item(m_block.itemId));
    if (!t || m_block.range.r1 >= t->rows || m_block.range.c1 >= t->cols) return CellBlock();
    return m_block;
}

void Editor::selectCells(const QString &tableId, int fromRow, int fromCol, int toRow, int toCol)
{
    const QString id = tableId;   // may be the text target's own, which ending the edit clears
    auto *t = dynamic_cast<TableItem *>(m_doc->item(id));
    if (!t) return;
    const CellRange range = t->cellsBetween(fromRow, fromCol, toRow, toCol);
    if (!range.valid()) return;
    endTextEdit();
    leaveCrop();
    if (m_sel != QStringList{id}) {
        if (!pointsItem.isEmpty()) pointsItem.clear();
        if (!wrapItem.isEmpty()) wrapItem.clear();
    }
    m_sel = QStringList{id};
    m_block = CellBlock{id, range, std::clamp(fromRow, 0, t->rows - 1), std::clamp(fromCol, 0, t->cols - 1)};
    Q_EMIT selectionChanged();
}

void Editor::clearCellBlock()
{
    const bool had = hasCellBlock();
    m_block = CellBlock();
    if (had) Q_EMIT selectionChanged();
}

CellRange Editor::targetCells() const
{
    if (const CellBlock b = cellBlock(); b.range.valid()) return b.range;
    if (isEditingText() && m_text.row >= 0)
        if (const auto *t = dynamic_cast<const TableItem *>(m_doc->item(m_text.itemId))) return t->cellsBetween(m_text.row, m_text.col, m_text.row, m_text.col);
    return CellRange();
}

CellRange Editor::cellsToFormat(const TableItem *t) const
{
    const CellRange r = targetCells();
    return r.valid() ? r : CellRange{0, 0, t->rows - 1, t->cols - 1};
}

void Editor::clearCellBlockText()
{
    const CellBlock b = cellBlock();
    auto *t = b.range.valid() ? dynamic_cast<TableItem *>(m_doc->item(b.itemId)) : nullptr;
    if (!t) return;
    change(tr("Clear Cells"), [&] {
        for (int r = b.range.r0; r <= b.range.r1; ++r)
            for (int c = b.range.c0; c <= b.range.c1; ++c) {
                for (const QString &story : {t->cell(r, c).storyId, t->cell(r, c).storyId2}) {
                    QTextDocument *d = m_doc->storyDoc(story);
                    if (!d || d->isEmpty()) continue;
                    QTextCursor cur(d);
                    cur.select(QTextCursor::Document);
                    cur.removeSelectedText();
                }
            }
    });
}

// ---------- text editing ----------
QTextDocument *Editor::editDoc() const { return m_doc->storyDoc(m_text.storyId); }

void Editor::beginTextEdit(const QString &itemId, int pos, int row, int col, int half)
{
    ++s_entries;
    if (m_closed) return;
    if (m_readOnly) return;
    Item *it = m_doc->item(itemId);
    if (!it) return;
    QString story;
    if (it->type() == ItemType::Text) {
        const auto chain = m_doc->chainOf(itemId);
        story = chain.isEmpty() ? static_cast<TextItem *>(it)->storyId : chain.first()->storyId;
    } else if (it->type() == ItemType::Shape) {
        auto *s = static_cast<ShapeItem *>(it);
        if (s->storyId.isEmpty()) {
            change(tr("Add Text"), [&] {
                s->storyId = m_doc->createStory();
                QTextCursor c(m_doc->storyDoc(s->storyId));
                QTextBlockFormat bf;
                bf.setAlignment(Qt::AlignHCenter);
                c.mergeBlockFormat(bf);
                QTextCharFormat cf;
                cf.setProperty(tp::ColorRefP, QStringLiteral("#FFFFFF"));
                c.mergeBlockCharFormat(cf);
                c.mergeCharFormat(cf);
            });
        }
        story = s->storyId;
    } else if (it->type() == ItemType::Table) {
        auto *t = static_cast<TableItem *>(it);
        if (row < 0 || col < 0) { row = 0; col = 0; }
        row = std::clamp(row, 0, t->rows - 1);
        col = std::clamp(col, 0, t->cols - 1);
        while (t->cell(row, col).covered && col > 0) --col;
        while (t->cell(row, col).covered && row > 0) --row;
        const TableCell &cell = t->cell(row, col);
        half = half && cell.divided() ? 1 : 0;
        // A half with no text yet has no story (an older file's cell divided by a diagonal has none). Making it is
        // no edit: it has no step to undo, does not ask to save, and leaves Redo.
        if (half && cell.storyId2.isEmpty()) t->cell(row, col).storyId2 = m_doc->createStory();
        story = t->cell(row, col).halfStory(half);
    } else {
        return;
    }
    if (story.isEmpty() || !m_doc->storyDoc(story)) return;
    flushTyping();
    leaveCrop();   // typing is not part of a crop
    m_block = CellBlock();
    releaseNumbers();
    m_text = TextTarget{itemId, story, row, col, half};
    m_cursor = QTextCursor(m_doc->storyDoc(story));
    if (pos >= 0) m_cursor.setPosition(std::clamp(pos, 0, m_doc->storyDoc(story)->characterCount() - 1));
    else m_cursor.movePosition(QTextCursor::End);
    desiredX = -1;
    if (!m_sel.contains(itemId) || m_sel.size() != 1) {
        m_sel = QStringList{itemId};
        Q_EMIT selectionChanged();
    }
    Q_EMIT textCursorChanged();
    Q_EMIT changed();
}

void Editor::beginStoryEdit(const QString &storyId, int pos)
{
    ++s_entries;
    if (m_closed || m_readOnly) return;
    QTextDocument *sd = m_doc->storyDoc(storyId);
    if (!sd) return;
    if (m_text.storyId == storyId && m_text.itemId.isEmpty() && m_cursor.document() == sd) return;   // (already there: the caret stays)
    flushTyping();
    leaveCrop();
    m_block = CellBlock();
    releaseNumbers();
    m_text = TextTarget{QString(), storyId, -1, -1, 0};
    m_cursor = QTextCursor(sd);
    if (pos >= 0) m_cursor.setPosition(std::clamp(pos, 0, sd->characterCount() - 1));
    else m_cursor.movePosition(QTextCursor::End);
    desiredX = -1;
    if (!m_sel.isEmpty()) {
        m_sel.clear();
        Q_EMIT selectionChanged();
    }
    Q_EMIT textCursorChanged();
    Q_EMIT changed();
}

// A document open for reading only takes no text edit: what was typed is settled first, and the caret goes, so no later command holds a cursor into text
// that a refused edit rolled back.
void Editor::setReadOnly(bool on)
{
    if (on && !m_readOnly) {
        flushTyping();
        endTextEdit();
    }
    m_readOnly = on;
}

void Editor::endTextEdit()
{
    if (visitEnds) visitEnds();
    if (!isEditingText()) return;
    flushTyping();
    releaseNumbers();
    m_text = TextTarget();
    m_cursor = QTextCursor();
    Q_EMIT textCursorChanged();
    Q_EMIT changed();
}

void Editor::setCursor(const QTextCursor &c)
{
    if (m_cursor.position() != c.position() || m_cursor.anchor() != c.anchor() || m_cursor.document() != c.document()) releaseNumbers();
    m_cursor = c;
    Q_EMIT textCursorChanged();
}

void Editor::textEdited()
{
    // Called after typing; groups keystrokes into one undo step.
    releaseNumbers();
    m_typingTimer.start();
    if (Item *it = m_doc->item(m_text.itemId)) {
        if (it->type() == ItemType::Text) {
            for (TextItem *f : m_doc->chainOf(it->id))
                if (f->autofit == TextItem::GrowBox) autoGrowText(f, true);
        } else if (it->type() == ItemType::Shape) {
            autoGrowShape(static_cast<ShapeItem *>(it), true);
        } else if (it->type() == ItemType::Table) {
            fitTableRows(static_cast<TableItem *>(it));
        }
    }
    Q_EMIT textCursorChanged();
    Q_EMIT changed();
}

void Editor::flushTyping()
{
    m_typingTimer.stop();
    if (m_typing) {
        m_typing = false;
        endChange();
    }
}

// ---------- undo ----------
QByteArray Editor::snapshot() const
{
    ++s_snapshots;
    return qCompress(QJsonDocument(m_doc->toJson()).toJson(QJsonDocument::Compact), 1);
}

void Editor::restore(const QByteArray &snap, const QStringList &sel, int page, const QString &master)
{
    const QJsonDocument jd = QJsonDocument::fromJson(qUncompress(snap));
    const QString editItem = m_text.itemId;
    m_text = TextTarget();
    m_cursor = QTextCursor();
    m_doc->fromJson(jd.object());
    m_cache.clear();
    m_page = std::clamp(page, 0, std::max(0, int(m_doc->pages.size()) - 1));
    m_master = (!master.isEmpty() && m_doc->master(master)) ? master : QString();
    m_sel.clear();
    for (const auto &id : sel)
        if (m_doc->item(id)) m_sel << id;
    // A block stays while its table is still the selection and large enough, whole over any merged cells.
    if (hasCellBlock()) m_block.range = static_cast<TableItem *>(m_doc->item(m_block.itemId))->cellsBetween(m_block.range.r0, m_block.range.c0, m_block.range.r1, m_block.range.c1);
    else m_block = CellBlock();
    Q_UNUSED(editItem);
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
    Q_EMIT textCursorChanged();
    Q_EMIT changed();
}

void Editor::setCropItem(const QString &id)
{
    if (cropSessions && id != cropItem) {
        if (m_cropOpen) endCrop(true);
        if (!id.isEmpty()) {
            beginCropChange(tr("Crop"));
            m_cropOpen = true;
            m_cropPage = m_page;
            m_cropSel = m_sel;
        }
    }
    cropItem = id;
    Q_EMIT viewChanged();
}

void Editor::endCrop(bool keep)
{
    const bool open = m_cropOpen;
    m_cropOpen = false;
    cropItem.clear();
    if (open) {
        if (keep) finishChange(m_cropPage, m_cropSel);
        else cancelChange();
    }
    Q_EMIT viewChanged();
}

bool Editor::setSelectedBwMode(BwMode mode, const QString &label)
{
    const QVector<Item *> items = selectedItems();
    bool differs = false;
    for (const Item *it : items) differs = differs || it->bwMode != mode || !it->bwModeSet;
    if (!differs) return false;
    change(label, [&] {
        for (Item *it : selectedItems()) {
            it->bwMode = mode;
            it->bwModeSet = true;
        }
    });
    return true;
}

void Editor::beginChange(const QString &label)
{
    ++s_entries;
    if (m_closed) return;
    // Every change but the one made to the picked numbers themselves lets them go first: the menus, galleries, and commands reach a change by many routes, and this is where they all pass.
    if (m_changeDepth == 0 && !m_changingNumbers && !m_numberPick.storyId.isEmpty()) releaseNumbers();
    m_doc->dropChainIndex();
    // A crop in progress is one step of its own: any other change ends it first (its own drags begin theirs with beginCropChange).
    if (m_cropOpen && m_changeDepth == 1) endCrop(true);
    // Remove Background is one step of its own too (a delete, a paste, or any other change ends it, keeping what it did, and is a step after it).
    if (m_rbOpen && m_changeDepth == 1) endRemoveBackground(true);
    beginCropChange(label);
}

void Editor::beginCropChange(const QString &label)
{
    ++s_entries;
    if (m_closed) return;
    if (m_typing && label != tr("Typing")) flushTyping();
    if (m_changeDepth++ == 0) {
        m_before = snapshot();
        m_selBefore = m_sel;
        m_pageBefore = m_page;
        m_masterBefore = m_master;
        m_label = label;
    }
}

void Editor::endChange() { m_doc->dropChainIndex(); finishChange(m_page, m_sel); }

// The step that ends a change: undone, it goes back to what was selected and where before, and redone, to the page and the selection given
// (a crop's own, which the page and the selection may have left by the time it ends).
void Editor::finishChange(int page, const QStringList &selection)
{
    if (m_changeDepth == 0) return;
    if (--m_changeDepth > 0) return;
    // Connectors follow the objects they're attached to.
    m_doc->routeConnectors();
    // A chart whose frame was sized anew is drawn again at the new size.
    redrawResizedCharts(*m_doc);
    // Keep the editing cursor valid if the story was replaced.
    QByteArray after = snapshot();
    if (after != m_before && masterEdited && !m_master.isEmpty()) {
        Document earlier;
        earlier.fromJson(QJsonDocument::fromJson(qUncompress(m_before)).object());
        if (masterEdited(*m_doc, earlier)) after = snapshot();
    }
    if (after != m_before && m_readOnly) {
        // A document open for reading only is not changed, whatever asked for the change: it is taken back, and no step is made.
        restore(m_before, m_selBefore, m_pageBefore, m_masterBefore);
        m_before.clear();
        Q_EMIT changed();
        return;
    }
    if (after != m_before) {
        m_undo.push(new SnapshotCommand(this, m_label, m_before, after, m_selBefore, selection, m_pageBefore, page, m_masterBefore, m_master));
    }
    // What a chart kept beside it stays in the history's steps (they hold the whole document), not in the document once the chart is gone.
    dropOrphanChartEntries(*m_doc);
    m_before.clear();
    Q_EMIT changed();
}

void Editor::cancelChange()
{
    if (m_changeDepth == 0) return;
    m_changeDepth = 0;
    restore(m_before, m_selBefore, m_pageBefore, m_masterBefore);
}

void Editor::notifyLive()
{
    m_doc->routeConnectors();
    Q_EMIT changed();
}

void Editor::undo()
{
    Q_EMIT historyAboutToChange();
    flushTyping();
    releaseNumbers();
    if (m_cropOpen) {
        endCrop(false);   // Undo while cropping takes the crop back
        return;
    }
    if (m_changeDepth) return;
    m_undo.undo();
}

void Editor::redo()
{
    Q_EMIT historyAboutToChange();
    flushTyping();
    leaveCrop();
    releaseNumbers();
    if (m_changeDepth) return;
    m_undo.redo();
}

// ---------- tools ----------
void Editor::setTool(Tool t, const QString &shape)
{
    m_tool = t;
    m_toolShape = shape;
    if (t != Tool::Link) linkSource.clear();
    Q_EMIT toolChanged();
}

// ---------- items ----------
QString Editor::addItem(const ItemPtr &it, bool selectIt)
{
    beginChange(tr("Insert %1").arg(itemTypeName(it->type())));
    surfaceItems().push_back(it);
    endChange();
    if (selectIt) select(it->id);
    return it->id;
}

ItemPtr Editor::newTextBox(const QRectF &r, const QString &text)
{
    auto t = std::make_shared<TextItem>();
    t->rect = r;
    t->storyId = m_doc->createStory(text);
    // Options > Advanced: hyphenate automatically in new text boxes.
    t->hyphenate = Settings::get().value("edit/hyphenate", true).toBool();
    return t;
}

ItemPtr Editor::newTable(const QRectF &r, int rows, int cols, const QString &format)
{
    auto t = std::make_shared<TableItem>();
    t->rows = std::max(1, rows);
    t->cols = std::max(1, cols);
    t->rect = r;
    t->colW = QVector<double>(t->cols, r.width() / t->cols);
    t->rowH = QVector<double>(t->rows, std::max(18.0, r.height() / t->rows));
    t->cells.resize(t->rows * t->cols);
    for (auto &c : t->cells) c.storyId = m_doc->createStory();
    t->syncRect();
    applyTableFormat(t.get(), format);
    return t;
}

void Editor::removeFromChains(const QStringList &ids)
{
    for (const auto &id : ids) {
        Item *it = m_doc->item(id);
        if (!it || it->type() != ItemType::Text) continue;
        auto *t = static_cast<TextItem *>(it);
        TextItem *prev = m_doc->prevFrame(id);
        if (prev) prev->nextId = t->nextId;
        t->nextId.clear();
    }
}

void Editor::deleteItems(const QStringList &ids)
{
    if (ids.isEmpty()) return;
    endTextEdit();
    if (m_cropOpen) endCrop(true);
    beginChange(tr("Delete"));
    QStringList all;
    for (const auto &id : ids) {
        all << id;
        if (Item *it = m_doc->item(id); it && it->type() == ItemType::Group)
            walkItems(static_cast<GroupItem *>(it)->children, [&](const ItemPtr &c) { all << c->id; });
    }
    if (itemsDeleting) itemsDeleting(all);
    removeFromChains(all);
    for (const auto &id : ids) {
        const auto loc = m_doc->find(id);
        if (loc.list) loc.list->erase(loc.list->begin() + loc.index);
        if (loc.parent) {
            loc.parent->syncRect();
            if (loc.parent->children.empty()) {
                // A group a file gave with one child is empty without it.
                const auto ploc = m_doc->find(loc.parent->id);
                if (ploc.list) ploc.list->erase(ploc.list->begin() + ploc.index);
            } else if (loc.parent->children.size() == 1) {
                // A group of one dissolves.
                const auto ploc = m_doc->find(loc.parent->id);
                if (ploc.list) (*ploc.list)[ploc.index] = loc.parent->children.front();
            }
        }
    }
    // Drop stories no longer referenced.
    const QSet<QString> used = m_doc->storiesInUse();
    for (const auto &sid : m_doc->stories.keys())
        if (!used.contains(sid)) m_doc->removeStory(sid);
    m_sel.clear();
    endChange();
    Q_EMIT selectionChanged();
}

void Editor::deleteSelection()
{
    // With cells selected, Delete clears their text and the table stays.
    if (hasCellBlock()) { clearCellBlockText(); return; }
    deleteItems(topLevelSelection());
}

// ---- objects set in text ----

TextItem *Editor::textBoxUnder(const Item &obj) const
{
    const QPointF c = obj.transform().map(QPointF(obj.rect.width() / 2, obj.rect.height() / 2));
    const ItemList &items = surfaceItems();
    for (int i = int(items.size()) - 1; i >= 0; --i) {
        auto *t = dynamic_cast<TextItem *>(items[i].get());
        if (!t || t->id == obj.id) continue;
        if (QRectF(QPointF(), t->rect.size()).contains(t->transform().inverted().map(c))) return t;
    }
    return nullptr;
}

bool Editor::canMoveIntoText() const
{
    const Item *it = single();
    if (!it || isEditingText() || it->locked || it->type() == ItemType::Line || it->type() == ItemType::Table) return false;
    // A box in a chain of linked boxes stays on the page.
    if (it->type() == ItemType::Text && (!static_cast<const TextItem *>(it)->nextId.isEmpty() || m_doc->prevFrame(it->id))) return false;
    bool onSurface = false;
    for (const ItemPtr &x : surfaceItems()) onSurface = onSurface || x.get() == it;
    return onSurface && textBoxUnder(*it);
}

bool Editor::moveIntoText()
{
    if (!canMoveIntoText()) return false;
    Item *it = single();
    TextItem *t = textBoxUnder(*it);
    const auto fl = m_cache.textFrame(*m_doc, *t, surfacePageNumber(), renderOptions());
    if (!fl.layout) return false;
    QPointF local = t->transform().inverted().map(it->transform().map(QPointF(0, 0)));
    local = t->layoutPoint(local);
    int pos = fl.layout->hitTest(fl.frame, local);
    if (pos < 0) pos = fl.layout->lastPosition(fl.frame);
    const QVector<TextItem *> chain = m_doc->chainOf(t->id);
    QTextDocument *sd = m_doc->storyDoc(chain.isEmpty() ? t->storyId : chain.first()->storyId);
    if (!sd) return false;
    pos = std::clamp(pos, 0, sd->characterCount() - 1);
    const QString json = QString::fromUtf8(QJsonDocument(it->toJson()).toJson(QJsonDocument::Compact));
    const QString id = it->id;
    beginChange(tr("In Line with Text"));
    QTextCursor c(sd);
    c.setPosition(pos);
    QTextCharFormat f = c.charFormat();
    f.clearProperty(tp::Field);
    f.setProperty(tp::InlineObject, json);
    c.insertText(QString(QChar::ObjectReplacementCharacter), f);
    const auto loc = m_doc->find(id);
    if (loc.list) loc.list->erase(loc.list->begin() + loc.index);
    m_sel.clear();
    endChange();
    Q_EMIT selectionChanged();
    return true;
}

bool Editor::selectionIsInlineObject() const
{
    if (!isEditingText() || std::abs(m_cursor.position() - m_cursor.anchor()) != 1) return false;
    QTextCursor c(m_cursor.document());
    c.setPosition(std::max(m_cursor.position(), m_cursor.anchor()));   // the character before
    return !c.charFormat().stringProperty(tp::InlineObject).isEmpty();
}

bool Editor::moveOutOfText(Wrap::Mode mode)
{
    if (!selectionIsInlineObject()) return false;
    const int pos = std::min(m_cursor.position(), m_cursor.anchor());
    QTextCursor c(m_cursor.document());
    c.setPosition(pos + 1);
    ItemPtr it = Item::fromJsonAny(QJsonDocument::fromJson(c.charFormat().stringProperty(tp::InlineObject).toUtf8()).object());
    if (!it) return false;
    // New ids, so a copy of the object stays apart from this one.
    std::function<void(Item *)> renumber = [&](Item *x) {
        x->id = newId();
        if (x->type() == ItemType::Group)
            for (const ItemPtr &k : static_cast<GroupItem *>(x)->children) renumber(k.get());
    };
    renumber(it.get());
    // Where the text box shows it (its top left, when it doesn't).
    auto *t = dynamic_cast<TextItem *>(m_doc->item(m_text.itemId));
    if (!t) return false;
    QPointF at = t->transform().map(QPointF(0, 0));
    const auto fl = m_cache.textFrame(*m_doc, *t, surfacePageNumber(), renderOptions());
    if (fl.layout)
        for (const auto &ob : fl.layout->inlineObjects())
            if (ob.frame == fl.frame && ob.docPos == pos) at = t->transform().map(t->vertical ? (t->turnedBack ? QPointF(ob.rect.top(), t->rect.height() - ob.rect.right()) : QPointF(t->rect.width() - ob.rect.bottom(), ob.rect.left())) : ob.rect.topLeft());
    it->moveBy(at.x() - it->rect.x(), at.y() - it->rect.y());
    it->wrap.mode = mode;
    beginChange(tr("Wrap Text"));
    QTextCursor del(m_cursor.document());
    del.setPosition(pos);
    del.setPosition(pos + 1, QTextCursor::KeepAnchor);
    del.removeSelectedText();
    surfaceItems().push_back(it);
    endChange();
    endTextEdit();
    select(it->id);
    return true;
}

namespace {

// The objects of other apps a page keeps (its "charts" entries of kind "object": the package of each, named by the picture that shows it).
bool isObjectEntry(const QJsonObject &e) { return e.value(QStringLiteral("kind")).toString() == QLatin1String("object"); }

// The entries of the pictures given, for a copy to carry: a pasted picture of an object is an object of its own, not a picture that has lost its program.
QJsonArray objectEntriesOf(const PageBase &page, const QSet<QString> &ids)
{
    QJsonArray found;
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray())
        if (isObjectEntry(v.toObject()) && ids.contains(v.toObject().value(QStringLiteral("item")).toString())) found.append(v);
    return found;
}

// The entries put on the page for the copies of their pictures (`copies`: the old item's id to the new one's), as long as the objects of the presentation stay within the caps of a file.
void putObjectEntries(Document &doc, PageBase &page, const QJsonArray &entries, const QHash<QString, QString> &copies)
{
    int count = 0;
    qint64 bytes = 0;
    for (const auto &p : doc.pages)
        for (const QJsonValue &v : p->props.value(QStringLiteral("charts")).toArray())
            if (isObjectEntry(v.toObject())) {
                ++count;
                bytes += v.toObject().value(QStringLiteral("data")).toString().size() / 4 * 3;
            }
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    for (const QJsonValue &v : entries) {
        QJsonObject e = v.toObject();
        const qint64 size = e.value(QStringLiteral("data")).toString().size() / 4 * 3;
        if (!isObjectEntry(e) || !copies.contains(e.value(QStringLiteral("item")).toString()) || count + 1 > office::ole::limits().objects || bytes + size > office::ole::limits().totalBytes) continue;
        e[QStringLiteral("item")] = copies.value(e.value(QStringLiteral("item")).toString());
        charts.append(e);
        ++count;
        bytes += size;
    }
    page.props[QStringLiteral("charts")] = charts;
}

} // namespace

void Editor::duplicateSelection() { duplicateSteps(DuplicateSteps()); }

bool Editor::duplicateSteps(const DuplicateSteps &steps, QString *why)
{
    const QStringList ids = topLevelSelection();
    auto refuse = [&](const QString &reason) {
        if (why) *why = reason;
        return false;
    };
    if (ids.isEmpty() || steps.copies < 1 || steps.copies > kMaxDuplicateCopies) return false;
    if (!std::isfinite(steps.growPercent) || !std::isfinite(steps.offset.x()) || !std::isfinite(steps.offset.y())) return refuse(tr("The numbers for the copies must be real numbers."));
    if (qint64(ids.size()) * steps.copies > kMaxDuplicateObjects) return refuse(tr("That would make more than 2,000 new objects. Make fewer copies, or select fewer objects."));
    // The most a copy may reach: 20 times the larger side of the page for its size and for how far it is moved, and at least a point on each side.
    const QSizeF page = m_doc->pageSize();
    const double most = 20 * std::max(page.width(), page.height());
    const double grow = 1 + std::clamp(steps.growPercent, -90.0, 1000.0) / 100;
    beginChange(steps.copies == 1 ? tr("Duplicate") : tr("Duplicate Several Times"));
    ItemList originals;
    for (const auto &id : ids)
        if (ItemPtr it = m_doc->itemPtr(id)) originals.push_back(it);
    QStringList made;
    int workbooksLeft = 0;
    for (int k = 1; k <= steps.copies; ++k) {
        const double factor = std::pow(grow, k);
        bool inside = std::abs(steps.offset.x() * k) <= most && std::abs(steps.offset.y() * k) <= most;
        for (const ItemPtr &o : originals) {
            if (factor == 1) continue;
            const QSizeF own = o->bounds().size(), size = own * factor;
            inside = inside && size.width() <= most && size.height() <= most && (own.width() < 1 || size.width() >= 1) && (own.height() < 1 || size.height() >= 1);
        }
        if (!inside) break;   // (and no copy after it: each would be further out)
        const ItemList clones = m_doc->cloneItems(originals);
        QHash<QString, QString> copies;
        QSet<QString> copied;
        made.clear();
        for (int i = 0; i < clones.size(); ++i) {
            Item *c = clones[i].get();
            const QRectF b = c->bounds();
            c->moveBy(steps.offset.x() * k, steps.offset.y() * k);
            if (factor != 1) {
                const QRectF at = b.translated(steps.offset * k);
                c->scaleInto(at, QRectF(at.topLeft(), at.size() * factor));
            }
            if (steps.stepColor && steps.lastColor.isValid() && c->fill.type == Fill::Solid && !c->fill.color.isNone()) {
                const double t = double(k) / steps.copies;
                c->fill = Fill::solid(ColorRef::rgb(mix(c->fill.color.resolve(m_doc->colors), steps.lastColor, t)), c->fill.transparency);
            }
            surfaceItems().push_back(clones[i]);
            made << clones[i]->id;
            copies.insert(originals[i]->id, clones[i]->id);
            copied.insert(originals[i]->id);
        }
        if (m_master.isEmpty()) putObjectEntries(*m_doc, *surface(), objectEntriesOf(*surface(), copied), copies);
        workbooksLeft += copyKeptCharts(*m_doc, *surface(), *surface(), originals, clones);
    }
    if (made.isEmpty()) {
        cancelChange();
        return refuse(tr("The first copy would be bigger or smaller than an object can be, or off the page by too much."));
    }
    m_sel = made;
    endChange();
    Q_EMIT selectionChanged();
    saidWorkbooksLeft(workbooksLeft);
    return true;
}

// Told once for a copy, a paste, or a duplicate: the charts that could not keep the workbook they were made from (past what a document keeps) keep their numbers only.
void Editor::saidWorkbooksLeft(int charts)
{
    if (charts > 0) Q_EMIT status(workbooksLeftText(charts));
}

QString Editor::workbooksLeftText(int charts) { return tr("%n chart(s) could not keep their workbook, so only the numbers the chart shows are kept.", nullptr, charts); }

void Editor::keepChartsOfCopies(const ItemList &originals, const ItemList &clones) { saidWorkbooksLeft(copyKeptCharts(*m_doc, *surface(), *surface(), originals, clones)); }

void Editor::moveSelectionBy(double dx, double dy, const QString &label)
{
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return;
    beginChange(label);
    for (const auto &id : ids)
        if (Item *it = m_doc->item(id); it && !it->locked) {
            it->moveBy(dx, dy);
            if (auto loc = m_doc->find(id); loc.parent) loc.parent->syncRect();
        }
    endChange();
}

void Editor::forEachSelected(const QString &label, const std::function<void(Item *)> &fn)
{
    const auto items = selectedItems();
    if (items.isEmpty()) return;
    beginChange(label);
    for (Item *it : items) fn(it);
    endChange();
}

// The objects of `ids` (found on the surface, in their stacking order) as a group put where the topmost of them was, inside a change the caller has begun. Null when fewer than two are there.
GroupItem *Editor::buildGroup(const QStringList &ids)
{
    ItemList &list = surfaceItems();
    auto g = std::make_shared<GroupItem>();
    int insertAt = -1;
    for (int i = 0; i < int(list.size());) {
        if (ids.contains(list[i]->id)) {
            g->children.push_back(list[i]);
            list.erase(list.begin() + i);
            insertAt = i;
        } else {
            ++i;
        }
    }
    if (g->children.size() < 2) {
        for (auto &c : g->children) list.push_back(c);
        return nullptr;
    }
    g->syncRect();
    list.insert(list.begin() + std::clamp(insertAt, 0, int(list.size())), g);
    return g.get();
}

void Editor::groupSelection()
{
    const QStringList ids = topLevelSelection();
    if (ids.size() < 2) return;
    beginChange(tr("Group"));
    GroupItem *g = buildGroup(ids);
    if (!g) {
        cancelChange();
        return;
    }
    m_sel = QStringList{g->id};
    endChange();
    Q_EMIT selectionChanged();
}

void Editor::ungroupSelection()
{
    const auto items = selectedItems();
    bool any = false;
    for (Item *it : items) any |= it->type() == ItemType::Group;
    if (!any) return;
    beginChange(tr("Ungroup"));
    QStringList newSel;
    m_regroup.clear();   // (the groups of this one ungrouping, each remembered: Regroup puts them all back)
    for (Item *it : items) {
        if (it->type() != ItemType::Group) continue;
        const auto loc = m_doc->find(it->id);
        if (!loc.list) continue;
        ItemPtr keep = (*loc.list)[loc.index];
        auto *g = static_cast<GroupItem *>(keep.get());
        loc.list->erase(loc.list->begin() + loc.index);
        int at = loc.index;
        RegroupSet set;
        for (auto &c : g->children) {
            loc.list->insert(loc.list->begin() + at++, c);
            newSel << c->id;
            set.ids << c->id;
        }
        // What the group itself had stays with its objects: its name, description, links, and the number its animations aim at.
        g->children.clear();
        set.group = keep;
        if (set.ids.size() >= 2) m_regroup << set;
    }
    m_sel = newSel;
    endChange();
    Q_EMIT selectionChanged();
}

// Whether the remembered objects can all go back into their groups: each is still there, on the surface in front of the person, and in no group. `why` says what is wrong when not.
bool Editor::regroupPossible(QString *why) const
{
    auto refuse = [why](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (m_regroup.isEmpty()) return refuse(tr("There is no group to put back."));
    const ItemList *here = &surfaceItems();
    for (const RegroupSet &set : m_regroup)
        for (const QString &id : set.ids) {
            const auto loc = m_doc->find(id);
            if (!loc.item) return refuse(tr("The group can't be put back: one of its objects was deleted."));
            if (loc.parent) return refuse(tr("The group can't be put back: one of its objects is in another group now."));
            if (loc.list != here) return refuse(m_master.isEmpty() ? tr("The group can't be put back: one of its objects is not on this page now.") : tr("The group can't be put back: one of its objects is not on this master now."));
        }
    return true;
}

bool Editor::canRegroup() const { return regroupPossible(nullptr); }

void Editor::regroup()
{
    QString why;
    if (!regroupPossible(&why)) {
        Q_EMIT status(why);
        return;
    }
    beginChange(tr("Regroup"));
    QStringList made;
    for (const RegroupSet &set : m_regroup) {
        GroupItem *g = buildGroup(set.ids);
        if (!g) continue;
        const auto *old = static_cast<const GroupItem *>(set.group.get());
        g->name = old->name;
        g->role = old->role;
        g->altText = old->altText;
        g->altTitle = old->altTitle;
        g->decorative = old->decorative;
        g->hyperlink = old->hyperlink;
        g->hoverLink = old->hoverLink;
        g->clickExtras = old->clickExtras;
        g->hoverExtras = old->hoverExtras;
        g->keptHover = old->keptHover;
        g->keptClick = old->keptClick;
        g->clickSoundMedia = old->clickSoundMedia;
        g->clickSoundName = old->clickSoundName;
        g->clickStopsSound = old->clickStopsSound;
        g->barcode = old->barcode;
        // The number the group's animations aim at, unless something else has it now.
        bool taken = false;
        if (old->sourceId)
            walkItems(surfaceItems(), [&](const ItemPtr &it) { taken = taken || (it.get() != g && it->sourceId == old->sourceId); });
        if (!taken) g->sourceId = old->sourceId;
        made << g->id;
    }
    if (made.isEmpty()) {
        cancelChange();
        return;
    }
    m_sel = made;
    endChange();
    Q_EMIT selectionChanged();
}

void Editor::arrange(Order o)
{
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return;
    beginChange(tr("Arrange"));
    for (const auto &id : ids) {
        const auto loc = m_doc->find(id);
        if (!loc.list) continue;
        ItemList &l = *loc.list;
        ItemPtr it = l[loc.index];
        l.erase(l.begin() + loc.index);
        int to = loc.index;
        switch (o) {
        case Order::Forward: to = std::min<int>(loc.index + 1, l.size()); break;
        case Order::Backward: to = std::max(0, loc.index - 1); break;
        case Order::Front: to = l.size(); break;
        case Order::Back: to = 0; break;
        }
        l.insert(l.begin() + to, it);
    }
    endChange();
}

void Editor::align(Align a, bool toMargins)
{
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return;
    QRectF ref;
    if (toMargins || ids.size() == 1) {
        const QSizeF ps = m_doc->pageSize();
        ref = QRectF(QPointF(0, 0), ps);
        if (toMargins) ref = ref.marginsRemoved(m_doc->setup.margins);
    } else {
        for (const auto &id : ids) ref = ref.isNull() ? m_doc->item(id)->bounds() : ref.united(m_doc->item(id)->bounds());
    }
    beginChange(tr("Align"));
    for (const auto &id : ids) {
        Item *it = m_doc->item(id);
        if (!it || it->locked) continue;
        const QRectF b = it->bounds();
        double dx = 0, dy = 0;
        switch (a) {
        case Align::Left: dx = ref.left() - b.left(); break;
        case Align::Center: dx = ref.center().x() - b.center().x(); break;
        case Align::Right: dx = ref.right() - b.right(); break;
        case Align::Top: dy = ref.top() - b.top(); break;
        case Align::Middle: dy = ref.center().y() - b.center().y(); break;
        case Align::Bottom: dy = ref.bottom() - b.bottom(); break;
        }
        it->moveBy(dx, dy);
    }
    endChange();
}

void Editor::distribute(bool horizontal, bool toMargins)
{
    QStringList ids = topLevelSelection();
    if (ids.size() < 2 && !toMargins) return;
    QVector<Item *> items;
    for (const auto &id : ids) items << m_doc->item(id);
    std::sort(items.begin(), items.end(), [&](Item *a, Item *b) {
        return horizontal ? a->bounds().center().x() < b->bounds().center().x() : a->bounds().center().y() < b->bounds().center().y();
    });
    double start, end;
    if (toMargins) {
        const QRectF m = QRectF(QPointF(0, 0), m_doc->pageSize()).marginsRemoved(m_doc->setup.margins);
        start = horizontal ? m.left() : m.top();
        end = horizontal ? m.right() : m.bottom();
    } else {
        start = horizontal ? items.first()->bounds().left() : items.first()->bounds().top();
        end = horizontal ? items.last()->bounds().right() : items.last()->bounds().bottom();
    }
    double total = 0;
    for (Item *it : items) total += horizontal ? it->bounds().width() : it->bounds().height();
    const double gap = items.size() > 1 ? (end - start - total) / (items.size() - 1) : 0;
    beginChange(tr("Distribute"));
    double pos = start;
    for (Item *it : items) {
        const QRectF b = it->bounds();
        if (horizontal) it->moveBy(pos - b.left(), 0); else it->moveBy(0, pos - b.top());
        pos += (horizontal ? b.width() : b.height()) + gap;
    }
    endChange();
}

bool Editor::equalize(bool width, bool height)
{
    const QStringList ids = topLevelSelection();
    if (ids.size() < 2 || (!width && !height)) return false;
    const Item *first = m_doc->item(ids.first());
    if (!first) return false;
    const QSizeF want = first->rect.size();   // (its own size: a turned object's frame, not the outline of it turned)
    beginChange(width && height ? tr("Equalize Size") : width ? tr("Equalize Width") : tr("Equalize Height"));
    for (int i = 1; i < ids.size(); ++i) {
        Item *it = m_doc->item(ids[i]);
        if (!it || it->locked) continue;
        // (the object's own width and height, the frame it is turned about: scaleInto, with the turn taken off for it, keeps the frame's top left corner)
        const QRectF frame = it->rect;
        const QRectF to(frame.topLeft(), QSizeF(width ? want.width() : frame.width(), height ? want.height() : frame.height()));
        const double turn = it->rotation;
        it->rotation = 0;
        it->scaleInto(frame, to);
        it->rotation = turn;
        if (auto loc = m_doc->find(ids[i]); loc.parent) loc.parent->syncRect();
    }
    endChange();
    return true;
}

// Moves the top-level selected objects from one surface to another, `dx` over where it differs per object (a two-page master's right half is one page wide further on).
bool Editor::moveSelectionToSurface(PageBase &from, PageBase &to, bool toMaster, const std::function<double(const Item &)> &dx, QString *why)
{
    const QStringList ids = topLevelSelection();
    auto refuse = [&](const QString &reason) {
        if (why) *why = reason;
        return false;
    };
    if (ids.isEmpty()) return refuse(tr("Select an object first."));
    QSet<QString> moving;
    for (const auto &id : ids) {
        const ItemPtr it = m_doc->itemPtr(id);
        if (!it) continue;
        if (it->locked) return refuse(tr("An object that is locked stays where it is."));
        if (const auto at = m_doc->find(id); at.parent) return refuse(tr("An object inside a group stays where it is. Select the whole group."));
        const ItemList one{it};
        walkItems(one, [&](const ItemPtr &c) { moving << c->id; });
    }
    QSet<QString> held;
    for (const QJsonValue &v : from.props.value(QStringLiteral("charts")).toArray()) held << v.toObject().value(QStringLiteral("item")).toString();
    bool chained = false, kept = false;
    walkItems(from.items, [&](const ItemPtr &it) {
        const bool in = moving.contains(it->id);
        if (in && held.contains(it->id)) kept = true;
        if (const auto *t = dynamic_cast<const TextItem *>(it.get())) {
            if (in && !t->nextId.isEmpty() && !moving.contains(t->nextId)) chained = true;
            if (!in && !t->nextId.isEmpty() && moving.contains(t->nextId)) chained = true;
        }
    });
    if (chained) return refuse(tr("A text box linked to another one stays on its page."));
    if (kept) return refuse(tr("An embedded object stays on its page."));
    beginChange(toMaster ? tr("Send to Master Page") : tr("Send to Page"));
    for (const auto &id : ids) {
        const auto loc = m_doc->find(id);
        if (!loc.list) continue;
        ItemPtr it = (*loc.list)[loc.index];
        loc.list->erase(loc.list->begin() + loc.index);
        it->moveBy(dx(*it), 0);
        to.items.push_back(it);
    }
    m_sel.clear();
    endChange();
    Q_EMIT selectionChanged();
    return true;
}

bool Editor::sendToMaster(QString *why)
{
    if (!m_master.isEmpty()) return false;
    Page &page = *m_doc->pages[std::clamp(m_page, 0, int(m_doc->pages.size()) - 1)];
    MasterPage *mp = m_doc->masterFor(page);
    if (!mp) {
        if (why) *why = tr("This page has no master page.");
        return false;
    }
    // (a two-page master's right half shows on a page that is a right-hand page, the first, third, and so on)
    const double over = mp->twoPage && m_page % 2 == 0 ? m_doc->pageSize().width() : 0;
    return moveSelectionToSurface(page, *mp, true, [over](const Item &) { return over; }, why);
}

bool Editor::sendToPage(QString *why)
{
    MasterPage *mp = m_master.isEmpty() ? nullptr : m_doc->master(m_master);
    if (!mp || m_doc->pages.isEmpty()) return false;
    Page &page = *m_doc->pages[std::clamp(m_page, 0, int(m_doc->pages.size()) - 1)];
    const double w = m_doc->pageSize().width();
    const bool two = mp->twoPage;
    return moveSelectionToSurface(*mp, page, false, [two, w](const Item &it) { return two && it.bounds().center().x() >= w ? -w : 0.0; }, why);
}

void Editor::rotateSelection(double deg)
{
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return;
    beginChange(tr("Rotate"));
    for (const auto &id : ids)
        if (Item *it = m_doc->item(id); it && !it->locked) {
            const QPointF c = it->bounds().center();
            it->rotateAround(deg, c);
        }
    endChange();
}

void Editor::flipSelection(bool horizontal)
{
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return;
    beginChange(horizontal ? tr("Flip Horizontal") : tr("Flip Vertical"));
    for (const auto &id : ids) {
        Item *it = m_doc->item(id);
        if (!it) continue;
        std::function<void(Item *, const QRectF &)> flip = [&](Item *x, const QRectF &box) {
            if (x->type() == ItemType::Group) {
                for (auto &c : static_cast<GroupItem *>(x)->children) flip(c.get(), box);
                static_cast<GroupItem *>(x)->syncRect();
                return;
            }
            if (x->type() == ItemType::Line) {
                auto *l = static_cast<LineItem *>(x);
                if (horizontal) { l->p1.setX(box.left() + box.right() - l->p1.x()); l->p2.setX(box.left() + box.right() - l->p2.x()); }
                else { l->p1.setY(box.top() + box.bottom() - l->p1.y()); l->p2.setY(box.top() + box.bottom() - l->p2.y()); }
                l->syncRect();
                return;
            }
            const QPointF c = x->rect.center();
            const QPointF nc = horizontal ? QPointF(box.left() + box.right() - c.x(), c.y()) : QPointF(c.x(), box.top() + box.bottom() - c.y());
            x->rect.moveCenter(nc);
            if (horizontal) x->flipH = !x->flipH; else x->flipV = !x->flipV;
            x->rotation = std::fmod(360 - x->rotation, 360.0);
        };
        flip(it, it->bounds());
    }
    endChange();
}

// The picture tray: pictures on the scratch area become thumbnails (no
// side over 1.5 inches) in columns to the right of the page, in order.
void Editor::arrangeThumbnails()
{
    const QSizeF ps = m_doc->pageSize();
    const double thumb = 108, gap = 12;
    double x = ps.width() + 36, y = 0, colW = 0;
    beginChange(tr("Arrange Thumbnails"));
    for (const ItemPtr &it : m_doc->scratch) {
        auto *pic = dynamic_cast<PictureItem *>(it.get());
        if (!pic) continue;
        QSizeF sz = pic->rect.size();
        if (sz.width() > thumb || sz.height() > thumb) sz.scale(thumb, thumb, Qt::KeepAspectRatio);
        if (y > 0 && y + sz.height() > ps.height()) {
            x += colW + gap;
            y = 0;
            colW = 0;
        }
        pic->scaleInto(pic->rect, QRectF(QPointF(x, y), sz));
        pic->rotation = 0;
        y += sz.height() + gap;
        colW = std::max(colW, sz.width());
    }
    endChange();
}

void Editor::selectRecipients(const MergeSource &list)
{
    change(tr("Select Recipients"), [&] {
        m_doc->merge = list;
        if (!list.path.isEmpty()) m_doc->allowFolder(QFileInfo(list.path).absolutePath());
    });
}

bool Editor::updateLink(const QString &pictureId, QWidget *askParent)
{
    const auto *pic = dynamic_cast<PictureItem *>(m_doc->item(pictureId));
    if (!pic || !m_doc->images.value(pic->imageId).linked) return false;
    const ImageData d = m_doc->images.value(pic->imageId);
    return changeLink(pictureId, d.sourcePath, d.linkPage, askParent);
}

bool Editor::changeLink(const QString &pictureId, const QString &path, int pdfPage, QWidget *askParent, const QString &pdfPassword)
{
    auto *pic = dynamic_cast<PictureItem *>(m_doc->item(pictureId));
    if (!pic || pic->imageId.isEmpty()) return false;
    const QString oldId = pic->imageId;
    const ImageData old = m_doc->images.value(oldId);
    QByteArray bytes, hash;
    QString format;
    QSize px;
    const bool read = !pdfPassword.isEmpty() ? readPictureFile(path, pdfPage, &bytes, &format, &px, &hash, pdfPassword)
                      : askParent ? readPictureFileAsking(askParent, path, pdfPage, &bytes, &format, &px, &hash) : readPictureFile(path, pdfPage, &bytes, &format, &px, &hash);
    if (!read) {
        Q_EMIT status(QFileInfo(path).isFile() ? tr("JeffPub can't read \"%1\" as a picture.").arg(QFileInfo(path).fileName())
                                              : tr("JeffPub can't find \"%1\".").arg(QDir::toNativeSeparators(path)));
        return false;
    }
    // The same file again is an update, and every picture with that link follows.
    const bool update = old.linked && QDir::cleanPath(QFileInfo(path).absoluteFilePath()) == old.sourcePath;
    change(update ? tr("Update Link") : tr("Change Link"), [&] {
        const QString id = m_doc->addLinkedImage(bytes, format, path, old.keepsCopy, pdfPage, QImage(), hash);
        m_doc->forEachItem([&](Item *it, int, const QString &) {
            auto *p = dynamic_cast<PictureItem *>(it);
            if (!p || p->imageId != oldId || (!update && p != pic)) return;
            p->imageId = id;
            p->keepProportions(m_doc->imageSize(id));
        });
    });
    return true;
}

bool Editor::embedPicture(const QString &pictureId)
{
    auto *pic = dynamic_cast<PictureItem *>(m_doc->item(pictureId));
    if (!pic) return false;
    const ImageData d = m_doc->images.value(pic->imageId);
    if (!d.linked || d.bytes.isEmpty()) return false;
    const LinkStatus link = m_doc->linkStatus(pic->imageId);
    change(tr("Embed Picture"), [&] { pic->imageId = m_doc->addImage(d.bytes, d.format, d.sourcePath, d.cache); });
    if (link == LinkStatus::Missing && !d.keepsCopy) Q_EMIT status(tr("The file is missing, so the small preview is what was embedded."));
    if (link == LinkStatus::NotUpdated && !d.keepsCopy) Q_EMIT status(tr("The link was not updated, so the small preview is what was embedded. Update Link first to embed the whole picture."));
    return true;
}

void Editor::settleScratch(const QStringList &ids)
{
    if (!m_master.isEmpty()) return;
    const QRectF pageRect(QPointF(0, 0), m_doc->pageSize());
    bool moved = false;
    for (const auto &id : ids) {
        const auto loc = m_doc->find(id);
        if (!loc.list || loc.parent) continue;
        ItemPtr it = (*loc.list)[loc.index];
        const bool onPage = it->bounds().intersects(pageRect);
        if (loc.scratch && onPage) {
            loc.list->erase(loc.list->begin() + loc.index);
            surfaceItems().push_back(it);
            moved = true;
        } else if (loc.page >= 0 && !onPage) {
            loc.list->erase(loc.list->begin() + loc.index);
            m_doc->scratch.push_back(it);
            moved = true;
        }
    }
    if (moved) Q_EMIT changed();
}

void Editor::linkFrames(const QString &from, const QString &to)
{
    auto *a = dynamic_cast<TextItem *>(m_doc->item(from));
    auto *b = dynamic_cast<TextItem *>(m_doc->item(to));
    if (!a || !b || a == b || !a->nextId.isEmpty() || m_doc->prevFrame(b->id)) {
        Q_EMIT status(tr("You can link only to an empty text box that is not already linked."));
        return;
    }
    QTextDocument *bd = m_doc->storyDoc(b->storyId);
    if (bd && !bd->toPlainText().trimmed().isEmpty()) {
        Q_EMIT status(tr("The text box you link to must be empty."));
        return;
    }
    // b must not already be in a's chain.
    for (TextItem *f : m_doc->chainOf(a->id))
        if (f == b) return;
    beginChange(tr("Create Text Box Link"));
    const QString head = m_doc->chainOf(a->id).first()->storyId;
    QString old = b->storyId;
    for (TextItem *f : m_doc->chainOf(b->id)) f->storyId = head;
    a->nextId = b->id;
    if (!m_doc->storiesInUse().contains(old)) m_doc->removeStory(old);
    endChange();
}

void Editor::breakLink(const QString &from)
{
    auto *a = dynamic_cast<TextItem *>(m_doc->item(from));
    if (!a || a->nextId.isEmpty()) return;
    beginChange(tr("Break Forward Link"));
    auto *b = dynamic_cast<TextItem *>(m_doc->item(a->nextId));
    a->nextId.clear();
    if (b) {
        const QString fresh = m_doc->createStory();
        for (TextItem *f : m_doc->chainOf(b->id)) f->storyId = fresh;
    }
    endChange();
}

// A frame that fits its words is made `height` tall. While words are typed (`typing`) it grows away from where its words are anchored; any other fit (a resize drag, a paste, a changed
// setting) keeps the top the person placed. A turned or flipped frame keeps its top: the turn is about its center, and a flip puts the words in the room the flip leaves them.
static void growAwayFromAnchor(QRectF &rect, double height, int anchor, double rotation, bool flipV, bool typing)
{
    const double top = (typing && rotation == 0 && !flipV) ? office::topAfterFit(rect.top(), rect.height(), height, anchor) : rect.top();
    rect.setTop(top);
    rect.setHeight(height);
}

void Editor::autoGrowText(TextItem *t, bool typing)
{
    if (!t || t->autofit != TextItem::GrowBox) return;
    PaintContext ctx;
    ctx.doc = m_doc.get();
    ctx.cache = &m_cache;
    ctx.opt = renderOptions();
    ctx.pageNumber = surfacePageNumber();
    const double need = Renderer::bodyNeed(ctx, *t);
    if (need < 0) return;
    // (Turned words are laid out on their side: what they need is the box's width.)
    if (t->vertical) {
        if (std::abs(need - t->rect.width()) > 0.5) t->rect.setWidth(need);
    } else if (std::abs(need - t->rect.height()) > 0.5) growAwayFromAnchor(t->rect, need, int(t->valign), t->rotation, t->flipV, typing);
}

int Editor::textFitOf(const Item &it, bool bestFit)
{
    if (it.type() == ItemType::Text) {
        const auto a = static_cast<const TextItem &>(it).autofit;
        return a == TextItem::GrowBox ? 2 : a == TextItem::NoAutofit ? 0 : a == TextItem::BestFit && bestFit ? 3 : 1;
    }
    if (it.type() == ItemType::Shape) {
        const auto &s = static_cast<const ShapeItem &>(it);
        return s.growsBox ? 2 : s.shrinks ? (s.bestFit && bestFit ? 3 : 1) : 0;
    }
    return -1;
}

void Editor::setTextFit(Item &it, int how)
{
    if (it.type() == ItemType::Text) {
        auto &t = static_cast<TextItem &>(it);
        t.autofit = how == 3 ? TextItem::BestFit : how == 2 ? TextItem::GrowBox : how == 1 ? TextItem::ShrinkOnOverflow : TextItem::NoAutofit;
        t.fitAsStored = false;
        t.fitScale = 1.0;
        t.fitLineCut = 0;
        if (how == 2) autoGrowText(&t);
    } else if (it.type() == ItemType::Shape) {
        auto &s = static_cast<ShapeItem &>(it);
        s.shrinks = how == 1 || how == 3;
        s.bestFit = how == 3;
        s.growsBox = how == 2;
        s.fitAsStored = false;
        s.fitScale = 1.0;
        s.fitLineCut = 0;
        if (how == 2) autoGrowShape(&s);
    }
}

void Editor::autoGrowShape(ShapeItem *s, bool typing)
{
    if (!s || !s->growsBox || s->storyId.isEmpty()) return;
    PaintContext ctx;
    ctx.doc = m_doc.get();
    ctx.cache = &m_cache;
    ctx.opt = renderOptions();
    ctx.pageNumber = surfacePageNumber();
    const double need = Renderer::bodyNeed(ctx, *s);
    if (need < 0) return;
    // (Turned words: the shape grows in width.)
    if (s->vertical) {
        if (std::abs(need - s->rect.width()) > 0.5) s->rect.setWidth(need);
    } else if (std::abs(need - s->rect.height()) > 0.5) growAwayFromAnchor(s->rect, need, int(s->valign), s->rotation, s->flipV, typing);
}

void Editor::fitTableRows(TableItem *t)
{
    if (!t || !t->growToFit) return;
    LayoutEnv env = Renderer::layoutEnv(*m_doc);
    bool grew = false;
    for (int r = 0; r < t->rows; ++r) {
        double need = 0;
        for (int c = 0; c < t->cols; ++c) {
            const TableCell &cell = t->cell(r, c);
            // Text turned 90 degrees runs along the row, so the row doesn't grow for it, and neither does it for a
            // cell divided by a diagonal, whose halves hold what fits (as in Publisher).
            if (cell.covered || cell.rowSpan > 1 || cell.vertical || cell.divided()) continue;
            Story *s = m_doc->story(cell.storyId);
            if (!s) continue;
            FrameSpec spec;
            spec.size = QSizeF(t->cellRect(r, c).width(), 1e5);
            spec.insets = cell.margins;
            spec.hyphenate = cell.hyphenate;
            spec.hyphenZone = cell.hyphenZone;
            StoryLayout lay;
            lay.build(s->doc.get(), {spec}, env);
            need = std::max(need, lay.usedHeight(0));
        }
        if (need > t->rowH[r] + 0.5) { t->rowH[r] = need; grew = true; }
    }
    if (grew) t->syncRect();
}

void Editor::resizeTable(TableItem *t, double width, double height)
{
    if (!t) return;
    const double kx = width > 0 && t->rect.width() > 0 ? width / t->rect.width() : 1;
    const double ky = height > 0 && t->rect.height() > 0 ? height / t->rect.height() : 1;
    change(tr("Table Size"), [&] {
        for (double &w : t->colW) w *= kx;
        for (double &h : t->rowH) h *= ky;
        t->syncRect();
        fitTableRows(t);   // a row never shrinks below its text
    });
}

void Editor::applyTableFormat(TableItem *t, const QString &format, bool headerRowOnly)
{
    const QVector<TableCell> was = headerRowOnly ? t->cells : QVector<TableCell>();
    auto formatStory = [this, headerRowOnly](const QString &storyId, bool head, bool firstCol) {
        if (headerRowOnly && !head) return;
        QTextDocument *d = m_doc->storyDoc(storyId);
        if (!d) return;
        QTextCursor cur(d);
        cur.select(QTextCursor::Document);
        QTextCharFormat cf;
        if (head) {
            cf.setProperty(tp::ColorRefP, QStringLiteral("#FFFFFF"));
            cf.setFontWeight(QFont::Bold);
        } else {
            cf.setFontWeight(firstCol ? QFont::Bold : QFont::Normal);
        }
        cur.mergeCharFormat(cf);
        cur.mergeBlockCharFormat(cf);
        if (!head) {
            // Body cells go back to the default text color.
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
                struct Run { int from, to; QTextCharFormat cf; };
                QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
                for (auto it = b.begin(); !it.atEnd(); ++it) {
                    const QTextFragment fr = it.fragment();
                    if (fr.charFormat().stringProperty(tp::ColorRefP) != QLatin1String("#FFFFFF")) continue;
                    QTextCharFormat f = fr.charFormat();
                    f.clearProperty(tp::ColorRefP);
                    runs.append({fr.position(), fr.position() + fr.length(), f});
                }
                for (const Run &r : runs) {
                    QTextCursor fc(d);
                    fc.setPosition(r.from);
                    fc.setPosition(r.to, QTextCursor::KeepAnchor);
                    fc.setCharFormat(r.cf);
                }
                QTextCharFormat bcf = b.charFormat();
                if (bcf.stringProperty(tp::ColorRefP) == QLatin1String("#FFFFFF")) {
                    bcf.clearProperty(tp::ColorRefP);
                    QTextCursor(b).setBlockCharFormat(bcf);
                }
            }
        }
    };
    applyTableFormatCells(t, format, [&](TableCell &cell, bool head, bool firstCol) {
        formatStory(cell.storyId, head, firstCol);
        formatStory(cell.storyId2, head, firstCol);
    });
    // The other rows keep what the person gave them.
    if (headerRowOnly)
        for (int r = 1; r < t->rows; ++r)
            for (int c = 0; c < t->cols; ++c) {
                t->cell(r, c).fill = was[r * t->cols + c].fill;
                t->cell(r, c).border = was[r * t->cols + c].border;
            }
}

// ---------- clipboard ----------
void Editor::copy()
{
    if (isEditingText()) {
        if (!m_cursor.hasSelection()) return;
        auto *md = new QMimeData;
        const QTextDocumentFragment frag = m_cursor.selection();
        md->setText(frag.toPlainText().replace(QChar::ParagraphSeparator, '\n').replace(QChar::LineSeparator, '\n'));
        md->setHtml(frag.toHtml());
        // Lossless copy that keeps JeffPub properties.
        QTextDocument tmp;
        QTextCursor tc(&tmp);
        tc.insertFragment(frag);
        md->setData(QStringLiteral("application/x-jeffpub-text"), QJsonDocument(storyToJson(&tmp)).toJson(QJsonDocument::Compact));
        md->setData(QLatin1String(kThemeMime), themeMimeOf(*m_doc));
        stampPasteOrigin(md, m_originId);
        QApplication::clipboard()->setMimeData(md);
        return;
    }
    if (const CellBlock b = cellBlock(); b.range.valid()) {
        // Selected cells copy as their text, a row to a line and a tab between cells, as a spreadsheet takes it.
        const auto *t = dynamic_cast<const TableItem *>(m_doc->item(b.itemId));
        QStringList lines;
        for (int r = b.range.r0; r <= b.range.r1; ++r) {
            QStringList row;
            for (int c = b.range.c0; c <= b.range.c1; ++c) {
                QStringList halves;
                for (const QString &story : {t->cell(r, c).storyId, t->cell(r, c).storyId2})
                    if (const QTextDocument *d = m_doc->storyDoc(story); d && !d->isEmpty())
                        halves << d->toPlainText().replace(QChar::ParagraphSeparator, ' ').replace(QLatin1Char('\n'), QLatin1Char(' '));
                row << halves.join(QLatin1Char(' '));
            }
            lines << row.join(QLatin1Char('\t'));
        }
        auto *md = new QMimeData;
        md->setText(lines.join(QLatin1Char('\n')));
        stampPasteOrigin(md, m_originId);
        QApplication::clipboard()->setMimeData(md);
        return;
    }
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return;
    QJsonArray items;
    QJsonObject stories;
    // The pictures are written into the clipboard's text one at a time, after the rest, so no copy of their text is held beside the text itself.
    struct Written { QString id; ImageData *image; bool withLink; };
    QVector<Written> written;
    auto writePicture = [&](const QString &iid, bool withLink) {
        auto im = m_doc->images.find(iid);
        if (im == m_doc->images.end()) return;
        for (Written &w : written)
            if (w.id == iid) { w.image = &*im; w.withLink = withLink; return; }
        written.push_back({iid, &*im, withLink});
    };
    QSet<QString> copied;
    std::function<void(const Item &)> collect = [&](const Item &it) {
        copied.insert(it.id);
        auto addStory = [&](const QString &sid) {
            if (QTextDocument *d = m_doc->storyDoc(sid)) stories[sid] = storyToJson(d);
        };
        switch (it.type()) {
        case ItemType::Text: addStory(static_cast<const TextItem &>(it).storyId); break;
        case ItemType::Shape: addStory(static_cast<const ShapeItem &>(it).storyId); break;
        case ItemType::Table: for (const auto &c : static_cast<const TableItem &>(it).cells) { addStory(c.storyId); addStory(c.storyId2); } break;
        case ItemType::Picture: writePicture(static_cast<const PictureItem &>(it).imageId, true); break;
        case ItemType::Group: for (const auto &c : static_cast<const GroupItem &>(it).children) collect(*c); break;
        default: break;
        }
        if (!it.fill.imageId.isEmpty()) writePicture(it.fill.imageId, false);
    };
    for (const auto &id : ids) {
        Item *it = m_doc->item(id);
        if (!it) continue;
        QJsonObject o = it->toJson();
        if (it->type() == ItemType::Text) o.remove("next");
        items.append(o);
        collect(*it);
    }
    // Also offer a picture of the selection to other programs. It is made first: drawing decodes the pictures, and the decodes made for it only (pictures of 64 MB or more together:
    // 1 GiB of them beside the text of a big selection) are dropped before the text is made.
    QSet<QString> decoded;
    qint64 pictureBytes = 0;
    for (auto it = m_doc->images.cbegin(); it != m_doc->images.cend(); ++it) {
        if (!it->cache.isNull()) decoded.insert(it.key());
    }
    for (const Written &w : std::as_const(written)) pictureBytes += w.image->bytes.size();
    QImage selectionImage;
    {
        PaintContext ctx;
        ctx.doc = m_doc.get();
        ctx.cache = &m_cache;
        ctx.opt.output = true;
        ItemList list;
        for (const auto &id : ids) list.push_back(m_doc->itemPtr(id));
        selectionImage = Renderer::renderItemsToImage(ctx, list, 2.0);
    }
    if (pictureBytes >= (qint64(64) << 20)) m_doc->dropDecodesExcept(decoded);
    auto *md = new QMimeData;
    QJsonObject payload{{"items", items}, {"stories", stories}};
    if (const QJsonArray objects = objectEntriesOf(*surface(), copied); !objects.isEmpty()) payload["objects"] = objects;
    if (const QJsonArray kept = keptChartEntriesOf(*surface(), copied); !kept.isEmpty()) payload["charts"] = kept;
    {
        // The structure first (its closing brace left off), then each picture's text appended to the same array: the array is made as large as it will be, so nothing grows by copying.
        QByteArray text = QJsonDocument(payload).toJson(QJsonDocument::Compact);
        text.chop(1);
        const QByteArray head = QByteArrayLiteral(",\"images\":{");
        QVector<QByteArray> entries;
        qint64 size = text.size() + head.size() + 2;
        for (const Written &w : std::as_const(written)) {
            QJsonObject io{{"format", w.image->format}};
            if (w.withLink && w.image->linked) io["link"] = QJsonObject{{"path", w.image->sourcePath}, {"copy", w.image->keepsCopy}, {"page", w.image->linkPage}, {"hash", QString::fromLatin1(w.image->fileHash)}};
            QByteArray meta = QJsonDocument(io).toJson(QJsonDocument::Compact);
            meta.chop(1);
            QByteArray key = QJsonDocument(QJsonArray{w.id}).toJson(QJsonDocument::Compact);
            key = key.mid(1, key.size() - 2);
            entries << key + ':' + meta + ",\"data\":\"";
            size += entries.last().size() + (w.image->bytes.size() + 2) / 3 * 4 + 3;
        }
        text.reserve(size);
        text += head;
        for (qsizetype i = 0; i < written.size(); ++i) {
            if (i) text += ',';
            text += entries[i];
            // (in pieces of 3 MB, so the text of a picture is made a piece at a time)
            const QByteArray &bytes = written[i].image->bytes;
            for (qsizetype at = 0; at < bytes.size(); at += 3 << 20) text += bytes.mid(at, 3 << 20).toBase64();
            text += "\"}";
        }
        text += "}}";
        md->setData(kItemsMime, text);
    }
    md->setImageData(selectionImage);
    md->setData(QLatin1String(kThemeMime), themeMimeOf(*m_doc));
    stampPasteOrigin(md, m_originId);
    // (one worksheet or other object of ours selected goes to the other apps as the object it is: they put it in with their From Clipboard and As Object)
    if (ids.size() == 1) {
        const QString only = ids.first();
        if (auto object = pageobject::of(*m_doc, *surface(), only); object && object->isOurs) {
            const auto kept = std::make_shared<office::ole::EmbeddedObject>(*object);
            md = objects::withObject(md, [kept]() -> std::optional<office::ole::EmbeddedObject> { return *kept; });
        }
    }
    QApplication::clipboard()->setMimeData(md);
}

// How far an object's look reaches past its frame: the larger of its shadow (blur and distance), glow, reflection, and half its line; a group's is the largest of its objects'.
static double reachOf(const Item &it)
{
    double reach = 0;
    if (it.type() == ItemType::Group)
        for (const auto &child : static_cast<const GroupItem &>(it).children) reach = std::max(reach, reachOf(*child));
    const Effects &fx = it.fx;
    if (fx.shadow.on && !fx.shadow.inner) reach = std::max(reach, fx.shadow.blur + std::hypot(fx.shadow.offset().x(), fx.shadow.offset().y()) + it.rect.size().height() * std::max(0.0, fx.shadow.size / 100 - 1));
    if (fx.glow.on) reach = std::max(reach, fx.glow.size);
    if (fx.reflection.on) reach = std::max(reach, it.rect.height() * fx.reflection.size + fx.reflection.distance);
    return reach;
}

QImage Editor::selectionPicture(double scale, bool *reduced)
{
    if (reduced) *reduced = false;
    const QStringList ids = topLevelSelection();
    if (ids.isEmpty()) return QImage();
    PaintContext ctx;
    ctx.doc = m_doc.get();
    ctx.cache = &m_cache;
    ctx.opt = renderOptions();
    ctx.opt.output = true;
    ctx.opt.colorView = ColorView::Color;   // (a picture leaves the window in color, whatever the window shows)
    ctx.opt.tableGridlines = false;
    ctx.pageNumber = surfacePageNumber();
    ctx.pageCount = std::max(1, int(m_doc->pages.size()));
    ItemList list;
    double pad = 4;
    for (const auto &id : ids) {
        list.push_back(m_doc->itemPtr(id));
        if (list.back()) pad = std::max(pad, 4 + std::ceil(reachOf(*list.back())));
    }
    // Held to a size a picture file can have.
    const QRectF b = unionBounds(list).adjusted(-pad, -pad, pad, pad);
    const double side = std::max(b.width(), b.height()), area = b.width() * b.height();
    double k = scale;
    if (side * k > kMostPictureSide) k = kMostPictureSide / side;
    if (area * k * k > double(kMostPicturePixels)) k = std::sqrt(double(kMostPicturePixels) / area);
    if (reduced && k < scale) *reduced = true;
    return Renderer::renderItemsToImage(ctx, list, k, pad);
}

void Editor::cut()
{
    copy();
    if (isEditingText()) {
        if (!m_cursor.hasSelection()) return;
        beginChange(tr("Cut"));
        keepFirstParagraphLook(m_cursor);
        m_cursor.removeSelectedText();
        endChange();
        textEdited();
        return;
    }
    deleteSelection();
}

static std::atomic<qint64> g_blockBytesRead{0};
qint64 Editor::blockBytesReadForTest() { return g_blockBytesRead.load(); }

QByteArray Editor::readBlockFile(const QString &path)
{
    const QFileInfo fi(path);
    if (!fi.isFile() || fi.size() <= 0 || fi.size() > kMaxBlockBytes) return QByteArray();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > kMaxBlockBytes) return QByteArray();
    const QByteArray bytes = f.read(kMaxBlockBytes + 1);
    g_blockBytesRead += bytes.size();
    return bytes.size() > kMaxBlockBytes ? QByteArray() : bytes;
}

QStringList Editor::insertBlockFile(const QString &path, const QString &label)
{
    const QByteArray bytes = readBlockFile(path);
    if (bytes.isEmpty()) {
        Q_EMIT status(tr("That building block can't be read, so nothing was inserted."));
        return {};
    }
    return insertItemsJson(bytes, label);
}

// Whether the objects of a block are few enough, nested shallowly enough, and the pictures and stories of it few enough, all counted before anything is made.
static bool blockWithinLimits(const QJsonObject &o)
{
    int items = 0;
    std::function<bool(const QJsonArray &, int)> count = [&](const QJsonArray &list, int depth) {
        for (const auto &v : list) {
            if (depth > Editor::kMaxBlockDepth || ++items > Editor::kMaxBlockItems) return false;
            if (!count(v.toObject()["children"].toArray(), depth + 1)) return false;
        }
        return true;
    };
    return count(o["items"].toArray(), 1) && o["images"].toObject().size() <= Editor::kMaxBlockPictures && o["stories"].toObject().size() <= Editor::kMaxBlockStories;
}

namespace {
// Where the text of one picture lies in the text of a block: the characters of the string between its quotes.
struct BlockPictureText {
    QString name;
    qsizetype from = 0, size = 0;
};

struct BlockScan {
    QVector<BlockPictureText> pictures;
    qint64 pictureChars = 0;
    bool tooMany = false;
};
}

// The characters of a JSON string (as written between its quotes, with escapes) as the text they stand for.
static QString unescapedJsonString(QByteArrayView raw)
{
    return QJsonDocument::fromJson("[\"" + raw.toByteArray() + "\"]").array().first().toString();
}

// The pictures of a block, found in its text without parsing it: the strings under the key "data" of each entry of the object "images" of the whole block, and nothing else (a string
// of any other place is structure). The text is walked once, with no recursion and a stack of the depth the text has (a text deeper than the parser accepts is not walked past).
static BlockScan scanBlockPictures(const QByteArray &json)
{
    BlockScan scan;
    struct Frame {
        bool object;
        bool wantKey;
        qsizetype keyFrom, keySize;
    };
    std::vector<Frame> stack;
    const char *d = json.constData();
    const qsizetype n = json.size();
    auto stringEnd = [&](qsizetype from) -> qsizetype {
        for (qsizetype at = json.indexOf('"', from); at >= 0; at = json.indexOf('"', at + 1)) {
            qsizetype slashes = 0;
            while (at - 1 - slashes >= from && d[at - 1 - slashes] == '\\') ++slashes;
            if (slashes % 2 == 0) return at;
        }
        return -1;
    };
    auto keyIs = [&](const Frame &f, const char *name) { return f.keySize == qsizetype(strlen(name)) && memcmp(d + f.keyFrom, name, size_t(f.keySize)) == 0; };
    for (qsizetype i = 0; i < n;) {
        const char c = d[i];
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            ++i;
        } else if (c == '{' || c == '[') {
            if (stack.size() > 1100) break;
            stack.push_back({c == '{', c == '{', 0, 0});
            ++i;
        } else if (c == '}' || c == ']') {
            if (!stack.empty()) stack.pop_back();
            ++i;
        } else if (c == ',') {
            if (!stack.empty() && stack.back().object) stack.back().wantKey = true;
            ++i;
        } else if (c == ':') {
            if (!stack.empty() && stack.back().object) stack.back().wantKey = false;
            ++i;
        } else if (c == '"') {
            const qsizetype end = stringEnd(i + 1);
            if (end < 0) break;
            if (!stack.empty() && stack.back().object && stack.back().wantKey) {
                stack.back().keyFrom = i + 1;
                stack.back().keySize = end - i - 1;
            } else if (stack.size() == 3 && stack[0].object && stack[1].object && stack[2].object && keyIs(stack[0], "images") && keyIs(stack[2], "data")) {
                if (scan.pictures.size() >= Editor::kMaxBlockPictures) {
                    scan.tooMany = true;
                    break;
                }
                const QByteArrayView name(d + stack[1].keyFrom, stack[1].keySize);
                scan.pictures.append(BlockPictureText{name.contains('\\') ? unescapedJsonString(name) : QString::fromUtf8(name), i + 1, end - i - 1});
                scan.pictureChars += end - i - 1;
            }
            i = end + 1;
        } else {
            while (i < n && d[i] != ',' && d[i] != '}' && d[i] != ']' && d[i] != ' ' && d[i] != '\n' && d[i] != '\r' && d[i] != '\t') ++i;
        }
    }
    return scan;
}

// The text of a block with every picture's characters left out (its structure alone, which is what is parsed).
static QByteArray blockWithoutPictures(const QByteArray &json, const BlockScan &scan)
{
    if (scan.pictures.isEmpty()) return json;
    QByteArray out;
    out.reserve(json.size() - scan.pictureChars);
    qsizetype at = 0;
    for (const BlockPictureText &p : scan.pictures) {
        out.append(json.constData() + at, p.from - at);
        at = p.from + p.size;
    }
    out.append(json.constData() + at, json.size() - at);
    return out;
}

// The bytes a base64 text of this many characters holds (as many as its padding leaves).
static qint64 base64BytesOf(const QByteArray &json, const BlockPictureText &t)
{
    qint64 n = t.size / 4 * 3;
    if (t.size > 0 && json[t.from + t.size - 1] == '=') --n;
    if (t.size > 1 && json[t.from + t.size - 1] == '=' && json[t.from + t.size - 2] == '=') --n;
    return n;
}

// The picture a block's text holds, decoded from the text where it lies (no copy of the text is made unless it has escapes).
static QByteArray pictureBytesOf(const QByteArray &json, const BlockPictureText &t)
{
    const QByteArray text = QByteArray::fromRawData(json.constData() + t.from, t.size);
    return QByteArray::fromBase64(text.contains('\\') ? unescapedJsonString(text).toLatin1() : text);
}

QStringList Editor::insertItemsJson(const QByteArray &json, const QString &label, const SourceTheme *keep)
{
    // Everything is judged before anything is made, in the order of what each costs: the whole text, the structure (the text less the pictures', found by a scan, then counted), each
    // picture's size and the pictures' total (from the text, before any is decoded), then each picture's header. The text is parsed without its pictures, and each picture is decoded
    // from the text where it lies, so the pictures cost their own bytes once beside the text. A refusal changes nothing: no change is begun, so the undo steps stay as they were.
    if (json.size() > kMaxBlockBytes) {
        Q_EMIT status(tr("That is too large to insert, so nothing was inserted."));
        return {};
    }
    const BlockScan scan = scanBlockPictures(json);
    if (json.size() - scan.pictureChars > kMaxBlockStructureBytes) {
        Q_EMIT status(tr("That is too large to insert, so nothing was inserted."));
        return {};
    }
    if (scan.tooMany) {
        Q_EMIT status(tr("That has more objects or pictures than can be inserted, so nothing was inserted."));
        return {};
    }
    {
        const QJsonObject o = QJsonDocument::fromJson(blockWithoutPictures(json, scan)).object();
        if (!blockWithinLimits(o)) {
            Q_EMIT status(tr("That has more objects or pictures than can be inserted, so nothing was inserted."));
            return {};
        }
        const QJsonObject stories = o["stories"].toObject(), images = o["images"].toObject();
        QHash<QString, int> textOf;
        for (int i = 0; i < scan.pictures.size(); ++i) textOf[scan.pictures[i].name] = i;
        qint64 pictureBytes = 0;
        for (auto it = images.begin(); it != images.end(); ++it) {
            const qint64 bytes = textOf.contains(it.key()) ? base64BytesOf(json, scan.pictures[textOf[it.key()]]) : 0;
            if (bytes > kMaxPictureFile) {
                Q_EMIT status(tr("A picture in that is too large to insert, so nothing was inserted."));
                return {};
            }
            pictureBytes += bytes;
        }
        if (pictureBytes > kMaxBlockPictureBytes) {
            Q_EMIT status(tr("The pictures in that add up to more than can be inserted, so nothing was inserted."));
            return {};
        }
        // Each picture's bytes, read once here and used below, once its header is within the limits (the same guard every picture goes through).
        QHash<QString, QByteArray> pictures;
        for (auto it = images.begin(); it != images.end(); ++it) {
            QByteArray bytes = textOf.contains(it.key()) ? pictureBytesOf(json, scan.pictures[textOf[it.key()]]) : QByteArray();
            if (checkPictureBytes(bytes) != PictureRefusal::None) {
                Q_EMIT status(tr("A picture in that is too large to insert, so nothing was inserted."));
                return {};
            }
            pictures.insert(it.key(), std::move(bytes));
        }
        beginChange(label);
        QHash<QString, QString> storyMap, imageMap;
        for (auto it = images.begin(); it != images.end(); ++it) {
            const QJsonObject io = it.value().toObject();
            const QByteArray bytes = pictures.take(it.key());
            const QJsonObject link = io["link"].toObject();
            if (link.isEmpty()) {
                imageMap[it.key()] = m_doc->addImage(bytes, io["format"].toString());
                continue;
            }
            // A linked picture stays linked to its file (the same link, if the publication has it).
            const QString file = QDir::cleanPath(QFileInfo(link["path"].toString()).absoluteFilePath());
            const auto same = std::find_if(m_doc->images.cbegin(), m_doc->images.cend(), [&](const ImageData &d) { return d.linked && d.sourcePath == file && d.bytes == bytes; });
            // (Into a publication that came from a file, a link to a file outside its folder comes as the picture alone.)
            if (same == m_doc->images.cend() && !m_doc->mayFollow(file)) {
                imageMap[it.key()] = m_doc->addImage(bytes, io["format"].toString());
                continue;
            }
            imageMap[it.key()] = same != m_doc->images.cend() ? same.key()
                                                              : m_doc->addLinkedImage(bytes, io["format"].toString(), file, link["copy"].toBool(true), link["page"].toInt(), QImage(),
                                                                                      link["hash"].toString().toLatin1());
        }
        auto mapStory = [&](QString &sid) {
            if (sid.isEmpty()) return;
            if (!storyMap.contains(sid)) {
                const QString ns = m_doc->createStory();
                if (stories.contains(sid)) {
                    storyFromJson(m_doc->storyDoc(ns), stories[sid].toObject());
                    if (keep) bakeText(m_doc->storyDoc(ns), 0, m_doc->storyDoc(ns)->characterCount(), *keep);
                    m_doc->adoptText(m_doc->storyDoc(ns), 0, m_doc->storyDoc(ns)->characterCount());
                }
                storyMap[sid] = ns;
            }
            sid = storyMap[sid];
        };
        QHash<QString, QString> idMap;
        std::function<void(Item *)> fix = [&](Item *it) {
            const QString was = it->id;
            it->id = newId();
            idMap[was] = it->id;
            if (!it->fill.imageId.isEmpty()) it->fill.imageId = imageMap.value(it->fill.imageId, it->fill.imageId);
            // (a click sound is a file of the presentation it was copied from; into another one it is not brought, and the shape acts as one with no sound. Movies and sounds
            // of pictures have the same gap.)
            if (!it->clickSoundMedia.isEmpty() && !m_doc->media.contains(it->clickSoundMedia)) it->clickSoundMedia.clear(), it->clickSoundName.clear();
            switch (it->type()) {
            case ItemType::Text: mapStory(static_cast<TextItem *>(it)->storyId); static_cast<TextItem *>(it)->nextId.clear(); break;
            case ItemType::Shape: mapStory(static_cast<ShapeItem *>(it)->storyId); break;
            case ItemType::Table: for (auto &c : static_cast<TableItem *>(it)->cells) { mapStory(c.storyId); mapStory(c.storyId2); } break;
            case ItemType::Picture: { auto *p = static_cast<PictureItem *>(it); p->imageId = imageMap.value(p->imageId, p->imageId); break; }
            case ItemType::Group: for (auto &c : static_cast<GroupItem *>(it)->children) fix(c.get()); break;
            default: break;
            }
        };
        QStringList made;
        // Paste in place when the originals are gone or on another page; else offset.
        bool offset = false;
        // (an original inside a group on this page counts as on this page)
        std::function<bool(const Item *, const QString &)> holds = [&holds](const Item *on, const QString &id) {
            if (on->id == id) return true;
            if (on->type() == ItemType::Group)
                for (const auto &c : static_cast<const GroupItem *>(on)->children)
                    if (holds(c.get(), id)) return true;
            return false;
        };
        for (const auto &v : o["items"].toArray()) {
            const QString id = v.toObject()["id"].toString();
            for (const ItemPtr &on : surfaceItems())
                if (holds(on.get(), id)) offset = true;
        }
        for (const auto &v : o["items"].toArray()) {
            ItemPtr it = Item::fromJsonAny(v.toObject());
            if (!it) continue;
            fix(it.get());
            if (keep) bakeItem(*it, keep->colors);
            if (offset) it->moveBy(12, 12);
            surfaceItems().push_back(it);
            made << it->id;
        }
        if (const QJsonArray objects = o["objects"].toArray(); !objects.isEmpty() && m_master.isEmpty()) putObjectEntries(*m_doc, *surface(), objects, idMap);
        // The charts come with their workbooks and the parts they keep (as far as the document keeps them); a chart that names a workbook it does not get has the name taken out.
        const int workbooksLeft = putKeptChartEntries(*m_doc, *surface(), o["charts"].toArray(), idMap);
        // Pasted connectors stay attached to the pasted copies of their
        // objects, and come loose from objects that weren't copied with them.
        for (const QString &id : made)
            if (ItemPtr top = m_doc->itemPtr(id)) remapGlue(ItemList{top}, idMap);
        m_sel = made;
        endChange();
        Q_EMIT selectionChanged();
        saidWorkbooksLeft(workbooksLeft);
        return made;
    }
}

bool Editor::clipboardMayHaveCells(const QMimeData *md)
{
    return md && office::wml::mayBeClipTable(md->hasHtml() ? md->html() : QString(), md->hasText() ? md->text() : QString());
}

PastedTableResult Editor::pasteHtmlTable(const QMimeData *md, bool overSelected, bool command)
{
    PastedTable pasted;
    const PastedTableResult res = md && md->hasHtml() ? readPastedTable(md->html(), &pasted) : PastedTableResult::NotATable;
    if (res == PastedTableResult::TooBig) {
        const QString big = tr("That table is too big to paste as a table (more than %1 rows, %2 columns, or %3 cells, or too much to read)").arg(kPasteMaxRows).arg(kPasteMaxColumns).arg(kPasteMaxCells);
        Q_EMIT status(big + (command ? tr(", so nothing was pasted.") : tr(", so it was pasted as text.")));
        return res;
    }
    if (res != PastedTableResult::Ok) return res;
    // The cell the cells go from: the one being typed in, the block of selected cells, or the first cell of a selected table (for the Paste Cells command).
    TableItem *into = nullptr;
    int r0 = 0, c0 = 0;
    if (isEditingText() && m_text.row >= 0) {
        into = dynamic_cast<TableItem *>(m_doc->item(m_text.itemId));
        if (into) {
            const CellRange at = targetCells();
            r0 = at.valid() ? at.r0 : m_text.row;
            c0 = at.valid() ? at.c0 : m_text.col;
        }
    } else if (overSelected) {
        into = dynamic_cast<TableItem *>(single());
        const CellRange at = targetCells();
        if (into && at.valid()) r0 = at.r0, c0 = at.c0;
    }
    if (!into && (pasted.rows > kMaxTableRowsOrColumns || pasted.cols > kMaxTableRowsOrColumns)) {
        Q_EMIT status(tr("That table has more than %1 rows, which is more than a table here holds").arg(kMaxTableRowsOrColumns) + (command ? tr(", so nothing was pasted.") : tr(", so it was pasted as text.")));
        return PastedTableResult::TooBig;
    }
    if (isEditingText()) endTextEdit();
    QStringList said;
    if (pasted.truncated) said << tr("Some of the pasted cells were left out: a cell holds at most %1 characters.").arg(kPasteMaxCellChars);
    if (into) {
        change(tr("Paste Cells"), [&] {
            for (int r = 0; r < pasted.rows && r0 + r < into->rows; ++r)
                for (int c = 0; c < pasted.cols && c0 + c < into->cols; ++c) {
                    const PastedCell &src = pasted.cell(r, c);
                    TableCell &dst = into->cell(r0 + r, c0 + c);
                    if (src.origin && !dst.covered) writePastedCell(m_doc.get(), dst, src);
                }
        });
        if (r0 + pasted.rows > into->rows || c0 + pasted.cols > into->cols) said << tr("Some of the pasted cells did not fit in the table and were left out.");
    } else {
        change(tr("Paste Table"), [&] {
            auto t = makePastedTable(m_doc.get(), pasted, m_doc->pageSize());
            surfaceItems().push_back(t);
            m_sel = QStringList{t->id};
        });
    }
    Q_EMIT selectionChanged();
    if (!said.isEmpty()) Q_EMIT status(said.join(QLatin1Char(' ')));
    return res;
}

// Spreadsheet cells on the clipboard: written over the cells of the table that is selected (from its selected cell on; what is past its edge is left out), else a table of their own in the
// middle of the page. One step. False, with a word of why, when the clipboard holds no cells. Only a command of its own does this: Paste itself pastes the clipboard as it is.
bool Editor::pasteCells(const QMimeData *md)
{
    // (a page the parser is not given: its text is read as cells, if it has them, and the person is told)
    const bool refused = md && md->hasHtml() && office::wml::guardHtml(md->html()).refusal != office::wml::HtmlRefusal::None;
    if (md && md->hasHtml() && !refused) {
        const PastedTableResult res = pasteHtmlTable(md, true, true);
        if (res == PastedTableResult::Ok) return true;
        if (res == PastedTableResult::TooBig) return false;   // (said; and not tried again as text cells)
    }
    const auto cells = md ? office::wml::clipTable(md->hasHtml() && !refused ? md->html() : QString(), md->hasText() ? md->text() : QString()) : std::nullopt;
    if (!cells || cells->rows.isEmpty()) {
        Q_EMIT status(refused ? office::wml::htmlPasteRefusedNote(false) : tr("The clipboard has no spreadsheet cells to paste."));
        return false;
    }
    if (refused) Q_EMIT status(office::wml::htmlPasteRefusedNote());
    if (isEditingText()) endTextEdit();
    auto put = [this](TableItem *t, int r, int c, const QString &text) {
        TableCell &cell = t->cell(r, c);
        if (cell.covered) return;
        QTextDocument *story = m_doc->storyDoc(cell.storyId);
        if (!story) return;
        QTextCursor cur(story);
        cur.select(QTextCursor::Document);
        cur.insertText(QString(text).replace(QLatin1Char('\n'), QLatin1Char(' ')));
    };
    const int rows = std::min(int(cells->rows.size()), kMaxTableRowsOrColumns), cols = std::min(int(cells->rows[0].size()), kMaxTableRowsOrColumns);
    QStringList said;
    if (cells->truncated || rows < int(cells->rows.size()) || cols < int(cells->rows[0].size()))
        said << tr("Some of the pasted cells were left out: a pasted table has at most %1 rows and columns, and 4,000 characters in a cell.").arg(kMaxTableRowsOrColumns);
    if (auto *t = dynamic_cast<TableItem *>(single())) {
        const CellRange at = targetCells();
        const int r0 = at.valid() ? at.r0 : 0, c0 = at.valid() ? at.c0 : 0;
        change(tr("Paste Cells"), [&] {
            for (int r = 0; r < rows && r0 + r < t->rows; ++r)
                for (int c = 0; c < cols && c0 + c < t->cols; ++c) put(t, r0 + r, c0 + c, cells->rows[r][c]);
        });
        if (r0 + rows > t->rows || c0 + cols > t->cols) said << tr("Some of the pasted cells did not fit in the table and were left out.");
        if (!said.isEmpty()) Q_EMIT status(said.join(QLatin1Char(' ')));
        return true;
    }
    const QSizeF ps = m_doc->pageSize();
    const QRectF where(ps.width() * 0.1, ps.height() * 0.1, ps.width() * 0.8, std::min(ps.height() * 0.8, rows * 22.0));
    change(tr("Paste Table"), [&] {
        auto t = std::static_pointer_cast<TableItem>(newTable(where, rows, cols));
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) put(t.get(), r, c, cells->rows[r][c]);
        surfaceItems().push_back(t);
        m_sel = QStringList{t->id};
    });
    Q_EMIT selectionChanged();
    if (!said.isEmpty()) Q_EMIT status(said.join(QLatin1Char(' ')));
    return true;
}

// Pictures (and any object set in the text) in [from, to) of a story are taken out: speaker notes hold words only.
void Editor::dropPicturesIn(QTextDocument *story, int from, int to)
{
    for (int pos = std::min(to, story->characterCount() - 1) - 1; pos >= from && pos >= 0; --pos) {
        if (story->characterAt(pos) != QChar::ObjectReplacementCharacter) continue;
        QTextCursor c(story);
        c.setPosition(pos);
        c.setPosition(pos + 1, QTextCursor::KeepAnchor);
        const QTextCharFormat cf = c.charFormat();
        if (cf.isImageFormat() || !cf.stringProperty(tp::InlineObject).isEmpty()) c.removeSelectedText();
    }
}

// Items that follow one another with nothing between them are one list in a file (it has no place to say where one ends and the next begins), so what a person sees must be that
// too: after a paste, an item that comes right after another list's item and is numbered or marked the same way joins that list, and so do the items after it. Only the paragraphs
// the paste touched, and the one after them, are looked at. Moving an item is slow in a long list, so at most this many are moved in one paste: a list longer than that is left as it
// was pasted, apart from the one before it.
void Editor::joinNeighborLists(QTextDocument *story, int from, int to)
{
    int budget = kMaxJoinedItems;
    auto sameLook = [](const QTextBlock &a, const QTextBlock &b) {
        QTextListFormat fa = a.textList()->format(), fb = b.textList()->format();
        fa.setObjectIndex(-1);
        fb.setObjectIndex(-1);
        auto levelOf = [](const QTextBlock &x) { return x.blockFormat().hasProperty(tp::ListLevel) ? x.blockFormat().intProperty(tp::ListLevel) : x.textList()->format().intProperty(tp::ListLevel); };
        return fa.properties() == fb.properties() && fa.style() == fb.style() && levelOf(a) == levelOf(b);
    };
    const int last = std::max(0, story->characterCount() - 1);
    const int end = story->findBlock(std::clamp(to, 0, last)).next().isValid() ? story->findBlock(std::clamp(to, 0, last)).next().position() : last;
    for (QTextBlock b = story->findBlock(std::clamp(from, 0, last)); b.isValid() && b.position() <= end; b = b.next()) {
        const QTextBlock before = b.previous();
        if (!b.textList() || !before.isValid() || !before.textList() || before.textList() == b.textList() || !sameLook(before, b)) continue;
        if (b.textList()->count() > budget) continue;
        budget -= b.textList()->count();
        QTextList *keep = before.textList();
        QVector<QTextBlock> items;
        for (int i = 0; i < b.textList()->count(); ++i) items << b.textList()->item(i);
        for (const QTextBlock &item : std::as_const(items)) keep->add(item);
    }
}

std::optional<Editor::SourceTheme> Editor::otherThemeOn(const QMimeData *md) const
{
    if (!md || pasteOriginOf(md, m_originId) != PasteFrom::OtherDocument) return std::nullopt;
    std::optional<SourceTheme> t = themeFromMime(md);
    if (t && !themeDiffers(*t, *m_doc)) return std::nullopt;
    return t;
}

void Editor::paste(bool textOnly, bool keepSourceTheme)
{
    const QMimeData *md = QApplication::clipboard()->mimeData();
    if (!md) return;
    // Keep Source Formatting from another presentation: what names that presentation's theme is written out as it was there. (Without the choice, or with nothing to keep, it follows this one's.)
    const std::optional<SourceTheme> source = keepSourceTheme ? otherThemeOn(md) : std::nullopt;
    // A page the parser is not given (too deep or too much work) is pasted as its plain text, and the person is told.
    const office::wml::GuardedHtml guarded = !textOnly && md->hasHtml() ? office::wml::guardHtml(md->html()) : office::wml::GuardedHtml();
    const bool refused = !textOnly && md->hasHtml() && !md->hasFormat("application/x-jeffpub-text") && !md->hasFormat(kItemsMime) && guarded.refusal != office::wml::HtmlRefusal::None;
    if (refused) {
        textOnly = true;
        Q_EMIT status(office::wml::htmlPasteRefusedNote());
    }
    const auto plain = [&] { return md->hasText() ? md->text() : refused ? office::wml::htmlPlainText(md->html()) : QString(); };
    // A table of HTML (cells from JeffCrunch, a table from a document or a page) is a table, or fills the cells from the one being typed in; one too big for that is pasted as its text.
    // (Notes hold no tables and no pictures: a page's table goes in as its words.)
    if (editingStoryOnly() && !textOnly && md->hasHtml() && !md->hasFormat("application/x-jeffpub-text") && md->html().contains(QLatin1String("<table"), Qt::CaseInsensitive)) textOnly = true;
    if (!editingStoryOnly() && !textOnly && md->hasHtml() && !md->hasFormat("application/x-jeffpub-text") && !md->hasFormat(kItemsMime) && !(md->hasImage() && !isEditingText())) {
        const PastedTableResult res = pasteHtmlTable(md);
        if (res == PastedTableResult::Ok) return;
        if (res == PastedTableResult::TooBig) textOnly = true;
    }
    if (isEditingText()) {
        beginChange(tr("Paste"));
        const int from0 = m_cursor.selectionStart();
        keepFirstParagraphLook(m_cursor);
        if (!textOnly && md->hasFormat("application/x-jeffpub-text")) {
            QTextDocument tmp;
            storyFromJson(&tmp, QJsonDocument::fromJson(md->data("application/x-jeffpub-text")).object());
            const int from = m_cursor.selectionStart();
            m_cursor.insertFragment(QTextDocumentFragment(&tmp));
            if (source) bakeText(m_cursor.document(), from, m_cursor.position(), *source);
            m_doc->adoptText(m_cursor.document(), from, m_cursor.position());
        } else if (!textOnly && md->hasHtml() && guarded.refusal == office::wml::HtmlRefusal::None) {
            m_cursor.insertFragment(QTextDocumentFragment::fromHtml(guarded.html));
        } else if (md->hasText() || refused) {
            m_cursor.insertText(plain());
        }
        if (editingStoryOnly()) {
            dropPicturesIn(m_cursor.document(), from0, m_cursor.position());
            joinNeighborLists(m_cursor.document(), from0, m_cursor.position());
        }
        endChange();
        textEdited();
        return;
    }
    if (md->hasFormat(kItemsMime) && !textOnly) {
        insertItemsJson(md->data(kItemsMime), tr("Paste"), source ? &*source : nullptr);
        return;
    }
    if (md->hasImage() && !textOnly) {
        // (Another program's picture is judged by its header before it is decoded, as every picture is.)
        const QImage img = pictureFromMimeWithinLimits(md);
        if (img.isNull()) {
            Q_EMIT status(tr("The picture on the clipboard can't be used, because it is too large or too complex."));
            return;
        }
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        img.save(&b, "PNG");
        beginChange(tr("Paste Picture"));
        auto pic = std::make_shared<PictureItem>();
        pic->imageId = m_doc->addImage(png, "png");
        QSizeF sz(img.width() * 0.75, img.height() * 0.75);
        const QSizeF ps = m_doc->pageSize();
        sz.scale(std::min(sz.width(), ps.width() * 0.6), std::min(sz.height(), ps.height() * 0.6), Qt::KeepAspectRatio);
        pic->rect = QRectF(QPointF((ps.width() - sz.width()) / 2, (ps.height() - sz.height()) / 2), sz);
        pic->fitImage(img.size(), true);
        surfaceItems().push_back(pic);
        m_sel = QStringList{pic->id};
        endChange();
        Q_EMIT selectionChanged();
        return;
    }
    if (md->hasText() || md->hasHtml()) {
        beginChange(tr("Paste Text"));
        const QSizeF ps = m_doc->pageSize();
        auto t = std::static_pointer_cast<TextItem>(newTextBox(QRectF(ps.width() * 0.2, ps.height() * 0.3, ps.width() * 0.6, ps.height() * 0.25)));
        QTextCursor c(m_doc->storyDoc(t->storyId));
        if (!textOnly && md->hasHtml() && guarded.refusal == office::wml::HtmlRefusal::None) c.insertFragment(QTextDocumentFragment::fromHtml(guarded.html));
        else c.insertText(plain());
        surfaceItems().push_back(t);
        m_sel = QStringList{t->id};
        endChange();
        Q_EMIT selectionChanged();
    }
}

// ---------- Change Template ----------
void Editor::replaceDocument(std::unique_ptr<Document> made, const QString &what)
{
    endTextEdit();
    beginChange(what);
    m_doc->images = std::move(made->images);
    m_doc->fromJson(made->toJson());
    m_cache.clear();
    m_page = 0;
    m_master.clear();
    m_sel.clear();
    endChange();
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
}

QString Editor::placeExtra(const QString &id, const std::optional<QPointF> &at)
{
    const auto found = std::find_if(m_doc->extra.begin(), m_doc->extra.end(), [&](const ItemPtr &it) { return it->id == id; });
    if (found == m_doc->extra.end()) return QString();
    endTextEdit();
    beginChange(tr("Place Extra Content"));
    const ItemPtr it = *found;
    m_doc->extra.erase(found);
    // As big as it was, but no wider than the text area (a text box grows to its text, so it
    // may be taller), and a picture no longer than four inches.
    const QSizeF page = surfaceSize();
    const QRectF area = QRectF(QPointF(0, 0), page).marginsRemoved(m_doc->setup.margins);
    const QRectF was = it->bounds();
    QSizeF size = was.size();
    double k = std::min(1.0, area.width() / std::max(1.0, size.width()));
    if (it->type() != ItemType::Text && it->type() != ItemType::TextArt) k = std::min(k, area.height() / std::max(1.0, size.height()));
    if (it->type() == ItemType::Picture) k = std::min(k, 288.0 / std::max(1.0, std::max(size.width(), size.height())));
    size *= k;
    QPointF topLeft;
    if (at) {
        topLeft = *at;
    } else {
        // Near the middle, and clear of what an earlier one placed there.
        topLeft = QPointF((page.width() - size.width()) / 2, (page.height() - size.height()) / 2);
        for (bool taken = true; taken && topLeft.x() + size.width() + 18 < page.width() && topLeft.y() + size.height() + 18 < page.height();) {
            taken = false;
            for (const auto &other : surfaceItems())
                if (std::abs(other->rect.left() - topLeft.x()) < 1 && std::abs(other->rect.top() - topLeft.y()) < 1) taken = true;
            if (taken) topLeft += QPointF(18, 18);
        }
    }
    it->scaleInto(was, QRectF(topLeft, size));
    surfaceItems().push_back(it);
    if (it->type() == ItemType::Text) {
        auto *t = static_cast<TextItem *>(it.get());
        t->autofit = TextItem::GrowBox;
        autoGrowText(t);
    }
    m_sel = QStringList{it->id};
    endChange();
    Q_EMIT selectionChanged();
    return it->id;
}

void Editor::discardExtra(const QString &id)
{
    const auto found = std::find_if(m_doc->extra.begin(), m_doc->extra.end(), [&](const ItemPtr &it) { return it->id == id; });
    if (found == m_doc->extra.end()) return;
    beginChange(tr("Discard Extra Content"));
    m_doc->extra.erase(found);
    const QSet<QString> used = m_doc->storiesInUse();
    for (const auto &sid : m_doc->stories.keys())
        if (!used.contains(sid)) m_doc->removeStory(sid);
    endChange();
}

// ---------- pages ----------
int Editor::insertPages(int after, int count, bool duplicate, bool oneTextBox, const QString &masterId)
{
    endTextEdit();
    beginChange(count > 1 ? tr("Insert Pages") : tr("Insert Page"));
    int at = std::clamp(after + 1, 0, int(m_doc->pages.size()));
    const auto src = m_doc->pages.value(std::clamp(after, 0, int(m_doc->pages.size()) - 1));
    int workbooksLeft = 0;
    for (int i = 0; i < count; ++i) {
        auto p = m_doc->addPage(at + i, masterId.isEmpty() ? (src ? src->masterId : QStringLiteral("A")) : masterId);
        if (duplicate && src) {
            p->background = src->background;
            p->guides = src->guides;
            const ItemList clones = m_doc->cloneItems(src->items);
            for (const auto &it : clones) p->items.push_back(it);
            workbooksLeft += copyKeptCharts(*m_doc, *src, *p, src->items, clones);
            // The page's comments are copied with it, each on the copy of its object.
            QHash<QString, QString> copies;
            std::vector<const Item *> originals;
            walkItems(src->items, [&](const ItemPtr &it) { originals.push_back(it.get()); });
            size_t k = 0;
            walkItems(p->items, [&](const ItemPtr &it) {
                if (k < originals.size()) copies.insert(originals[k]->id, it->id);
                ++k;
            });
            comments::copyComments(*src, *p, copies);
        } else if (oneTextBox) {
            const QRectF r = QRectF(QPointF(0, 0), m_doc->pageSize()).marginsRemoved(m_doc->setup.margins);
            p->items.push_back(newTextBox(r));
        }
    }
    m_page = at;
    m_master.clear();
    m_sel.clear();
    endChange();
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
    saidWorkbooksLeft(workbooksLeft);
    return at;
}

// A page that starts a section is never the first page (that starts the first section, numbered as Format Page Numbers says): one that has become the first, because the page before it
// went, keeps what it numbered as the publication's first-section numbering.
static void settleFirstPage(Document &doc)
{
    if (doc.pages.isEmpty() || !doc.pages[0]->startsSection) return;
    Page &p = *doc.pages[0];
    if (p.sectionStart > 0) doc.setup.firstPageNumber = p.sectionStart;
    if (p.sectionFormat >= 0 && p.sectionFormat < Document::pageNumberFormats().size()) doc.setup.pageNumberFormat = Document::pageNumberFormats()[p.sectionFormat];
    p.startsSection = false;
    p.sectionStart = 0;
    p.sectionFormat = -1;
}

// The section a page starts passes to the page after it (when that one starts none).
static void passSection(Page &from, Page &to)
{
    if (!from.startsSection || to.startsSection) return;
    to.startsSection = true;
    to.sectionStart = from.sectionStart;
    to.sectionFormat = from.sectionFormat;
}

void Editor::deletePage(int index)
{
    if (m_doc->pages.size() <= 1 || index < 0 || index >= m_doc->pages.size()) {
        Q_EMIT status(tr("A publication must have at least one page."));
        return;
    }
    endTextEdit();
    beginChange(tr("Delete Page"));
    QStringList ids;
    walkItems(m_doc->pages[index]->items, [&](const ItemPtr &it) { ids << it->id; });
    removeFromChains(ids);
    if (index + 1 < m_doc->pages.size()) passSection(*m_doc->pages[index], *m_doc->pages[index + 1]);   // (the section a page starts starts with the page after it)
    m_doc->pages.removeAt(index);
    settleFirstPage(*m_doc);
    // Drop stories no longer referenced.
    const QSet<QString> used = m_doc->storiesInUse();
    for (const auto &sid : m_doc->stories.keys())
        if (!used.contains(sid)) m_doc->removeStory(sid);
    m_page = std::clamp(m_page >= index ? m_page - 1 : m_page, 0, int(m_doc->pages.size()) - 1);
    m_sel.clear();
    endChange();
    Q_EMIT pageChanged();
    Q_EMIT selectionChanged();
}

void Editor::movePage(int from, int to)
{
    const int n = m_doc->pages.size();
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return;
    beginChange(tr("Move Page"));
    const bool startedSection = m_doc->pages[from]->startsSection;
    m_doc->pages.move(from, to);
    // (a section starts with its page, but a page that comes first cannot start one: the next page does)
    if (startedSection && to == 0 && n > 1) {
        passSection(*m_doc->pages[0], *m_doc->pages[1]);
        m_doc->pages[0]->startsSection = false;
        m_doc->pages[0]->sectionStart = 0;
        m_doc->pages[0]->sectionFormat = -1;
    }
    settleFirstPage(*m_doc);
    m_page = to;
    endChange();
    Q_EMIT pageChanged();
}

void Editor::renamePage(int index, const QString &title)
{
    if (index < 0 || index >= m_doc->pages.size()) return;
    change(tr("Rename Page"), [&] { m_doc->pages[index]->title = title; });
}

void Editor::applyMaster(int index, const QString &masterId)
{
    if (index < 0 || index >= m_doc->pages.size()) return;
    change(tr("Apply Master Page"), [&] { m_doc->pages[index]->masterId = masterId; });
}

QString Editor::addMaster(bool duplicateCurrent)
{
    beginChange(duplicateCurrent ? tr("Duplicate Master Page") : tr("New Master Page"));
    auto m = std::make_shared<MasterPage>();
    QString abbr;
    for (char c = 'A'; c <= 'Z'; ++c)
        if (!m_doc->master(QString(QChar(c)))) { abbr = QString(QChar(c)); break; }
    if (abbr.isEmpty()) abbr = newId("M");
    m->id = abbr;
    m->abbr = abbr;
    m->name = QStringLiteral("Master Page %1").arg(abbr);
    int workbooksLeft = 0;
    if (duplicateCurrent) {
        if (MasterPage *src = m_doc->master(m_master.isEmpty() ? QStringLiteral("A") : m_master)) {
            m->background = src->background;
            m->grid = src->grid;
            m->twoPage = src->twoPage;
            m->guides = src->guides;
            const ItemList clones = m_doc->cloneItems(src->items);
            for (const auto &it : clones) m->items.push_back(it);
            workbooksLeft = copyKeptCharts(*m_doc, *src, *m, src->items, clones);
        }
    }
    m_doc->masters << m;
    m_master = m->id;
    endChange();
    Q_EMIT pageChanged();
    saidWorkbooksLeft(workbooksLeft);
    return m->id;
}

void Editor::deleteMaster(const QString &id)
{
    if (m_doc->masters.size() <= 1) {
        Q_EMIT status(tr("A publication needs at least one master page."));
        return;
    }
    beginChange(tr("Delete Master Page"));
    for (int i = 0; i < m_doc->masters.size(); ++i)
        if (m_doc->masters[i]->id == id) { m_doc->masters.removeAt(i); break; }
    const QString fallback = m_doc->masters.first()->id;
    for (auto &p : m_doc->pages)
        if (p->masterId == id) p->masterId = fallback;
    if (m_master == id) m_master = fallback;
    endChange();
    Q_EMIT pageChanged();
}

} // namespace jp
