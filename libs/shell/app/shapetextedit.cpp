#include "app/shapetextedit.h"
#include "core/fonts.h"

#include <QAbstractTextDocumentLayout>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QPainter>
#include <QMimeData>
#include <QFontMetricsF>
#include <QPalette>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextLayout>
#include <QTextLine>
#include <QTextList>
#include <QToolTip>
#include "app/plaintext.h"
#include "text/textengine.h"
#include "wml/htmlguard.h"
#include "render/pictureguard.h"
#include "render/shapes.h"

#include <QVector>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>

namespace jp {

SelectedShapeKey keyOnSelectedShape(const QKeyEvent *e, QString *typed)
{
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_F2) && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) return SelectedShapeKey::Begin;
    const QString text = e->text();
    if (!ctrl && !text.isEmpty() && text[0].isPrint() && e->key() != Qt::Key_Return && e->key() != Qt::Key_Enter) {
        if (typed) *typed = text;
        return SelectedShapeKey::BeginTyped;
    }
    return SelectedShapeKey::None;
}

double nextFontSize(double points, int direction)
{
    static const double steps[] = {6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72, 96, 120, 144, 200, 288};
    double next = points;
    if (direction > 0) {
        for (double v : steps)
            if (v > points + 0.01) {
                next = v;
                break;
            }
        if (next == points) next = points + 12;
    } else {
        for (int i = int(std::size(steps)) - 1; i >= 0; --i)
            if (steps[i] < points - 0.01) {
                next = steps[i];
                break;
            }
        if (next == points) next = std::max(1.0, points - 1);
    }
    return next;
}

namespace {

// A paragraph whose lines the editor set to the page's height keeps what it had here (its height and kind), to give back when the words are taken.
constexpr int kOwnLineHeight = QTextFormat::UserProperty + 0x2a1;
constexpr int kOwnLineType = QTextFormat::UserProperty + 0x2a2;

// A paragraph longer than this (in characters) is left as it is while it is typed in (Qt's own lines, or the pitch it had before it grew): laying it out a second time on every key is the cost (a paragraph of 35,000 characters took
// 12 ms of every key, 8 ms more than Qt's own lines). Real shape paragraphs are a few hundred characters; a full page of text is about 3,000 in all.
constexpr int kMaxPitchedParagraph = 4000;
// The most letters of a story that are laid out in columns as the page does (real boxes hold a few thousand at the most; a longer story is set in one column while it is typed in).
// A key in a story of 19,990 letters in three columns took 12 to 35 ms (a build with debug symbols, the story's start); that is under the 50 ms a key may take, so the limit stays.
constexpr int kMaxColumnedLetters = 20000;

// Every size a story holds (its default font, each run's, and each paragraph's end mark: what typing in an empty paragraph takes), changed by `map`. The places are collected first, and
// the sizes put in afterward, so that nothing changes under the walk.
void mapSizes(QTextDocument *story, const std::function<double(double)> &map)
{
    struct Run {
        int from, to;
        double size;
    };
    QVector<Run> runs;
    QVector<QPair<int, double>> marks;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        if (b.charFormat().hasProperty(QTextFormat::FontPointSize)) marks << qMakePair(b.position(), b.charFormat().fontPointSize());
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            if (fr.charFormat().hasProperty(QTextFormat::FontPointSize)) runs << Run{fr.position(), fr.position() + fr.length(), fr.charFormat().fontPointSize()};
        }
    }
    QFont f = story->defaultFont();
    if (f.pointSizeF() > 0) {
        f.setPointSizeF(map(f.pointSizeF()));
        story->setDefaultFont(f);
    }
    for (const Run &r : runs) {
        QTextCursor c(story);
        c.setPosition(r.from);
        c.setPosition(r.to, QTextCursor::KeepAnchor);
        QTextCharFormat cf;
        cf.setFontPointSize(map(r.size));
        c.mergeCharFormat(cf);
    }
    for (const auto &m : marks) {
        QTextCursor c(story->findBlock(m.first));
        QTextCharFormat cf = c.blockCharFormat();
        cf.setFontPointSize(map(m.second));
        c.setBlockCharFormat(cf);
    }
}

// Gives each run that names no typeface (it follows the default font) and is upright and regular the style name of the face a name listed as a style asks for; the default font has none,
// so a run that is made bold or slanted does not carry it (a font with a style name ignores weight and slant).
void giveStyleName(QTextDocument *story, const QString &style)
{
    QVector<QPair<int, int>> runs;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(QTextFormat::FontFamilies) && !cf.hasProperty(QTextFormat::FontStyleName) && cf.fontWeight() == QFont::Normal && !cf.fontItalic())
                runs << qMakePair(it.fragment().position(), it.fragment().length());
        }
    QTextCharFormat cf;
    cf.setFontStyleName(style);
    for (const auto &r : runs) {
        QTextCursor c(story);
        c.setPosition(r.first);
        c.setPosition(r.first + r.second, QTextCursor::KeepAnchor);
        c.mergeCharFormat(cf);
    }
}

// Takes the style names off every run again (the story a file holds never names a style).
void dropStyleNames(QTextDocument *story)
{
    QVector<QPair<int, int>> runs;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it)
            if (it.fragment().charFormat().hasProperty(QTextFormat::FontStyleName)) runs << qMakePair(it.fragment().position(), it.fragment().length());
    for (const auto &r : runs) {
        QTextCursor c(story);
        c.setPosition(r.first);
        c.setPosition(r.first + r.second, QTextCursor::KeepAnchor);
        QTextCharFormat cf = c.charFormat();
        cf.clearProperty(QTextFormat::FontStyleName);
        c.setCharFormat(cf);
    }
}

} // namespace

// The back of the editor: the words of the shape that the page still draws under it do not show through.
class ShapeTextBack : public QWidget {
public:
    explicit ShapeTextBack(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hide();
    }

protected:
    void paintEvent(QPaintEvent *) override { QPainter(this).fillRect(rect(), QColor(255, 255, 255, 190)); }
};

namespace {
// The theme reference the words of a story carry (the first found among its paragraph marks and runs, a few hundred at most), as a format that holds only it; empty when none follow the theme.
QTextCharFormat themeReferenceOf(const QTextDocument *story)
{
    constexpr int kMostLooked = 512;   // (a shape's words are a few runs)
    QTextCharFormat out;
    int looked = 0;
    for (QTextBlock b = story->begin(); b.isValid() && looked < kMostLooked; b = b.next()) {
        const auto take = [&out](const QTextCharFormat &cf) {
            if (cf.hasProperty(QTextFormat::FontFamilies) || !cf.hasProperty(tp::ThemeFont)) return false;
            out.setProperty(tp::ThemeFont, cf.stringProperty(tp::ThemeFont));
            return true;
        };
        if (take(b.charFormat())) return out;
        ++looked;
        for (auto it = b.begin(); !it.atEnd() && looked < kMostLooked; ++it, ++looked)
            if (take(it.fragment().charFormat())) return out;
    }
    return out;
}
}   // namespace

ShapeTextEdit::ShapeTextEdit(QWidget *parent) : QTextEdit(parent)
{
    setFrameShape(QFrame::NoFrame);
    // (the program's style sheet gives a text view a border and a padding of 4px 8px, which set the words in from the insets the host's page prints them at)
    setStyleSheet(QStringLiteral("QTextEdit { border: none; padding: 0; }"));
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAcceptRichText(true);
    QPalette p = palette();
    // (the whole frame is backed, by a widget of its own under the editor: the viewport has no back, for the room round the words and the room the words are set down by)
    p.setColor(QPalette::Base, Qt::transparent);
    p.setColor(QPalette::Text, Qt::black);
    setPalette(p);
    viewport()->setAutoFillBackground(false);
    document()->setDocumentMargin(0);
}

ShapeTextEdit::~ShapeTextEdit()
{
    blockSignals(true);   // (a host that is going away is told nothing)
    delete m_back.data();
    // (the story is the editor's until take(): it is not the editor's own document, so the editor stops using it first)
    if (m_story) setDocument(new QTextDocument(this));
}

void ShapeTextEdit::begin(std::unique_ptr<QTextDocument> story, const QRect &frame, const ShapeTextLook &look, const QString &typed, bool replace)
{
    m_look = look;
    m_frame = frame;
    // (The columns are few, and the space between them is less than the room: a caller's count or space never makes a column of no width.)
    m_look.columns = std::clamp(m_look.columns, 1, 16);
    const double roomPoints = std::max(1.0, frame.width() - look.insets.left() - look.insets.right()) / (std::max(look.zoom, 0.01) * 96.0 / 72.0);
    m_look.columnGap = m_look.columnGap >= 0.0 ? std::min(m_look.columnGap, roomPoints) : 0.0;
    // (Words shown through a turn, the shape's own angle, or a flip are laid out in the frame's own axes and painted through the transform; the editor then covers the turned frame.)
    m_own = turned() || look.angle != 0 || look.flipDown || columnsOn();
    m_cuts.clear();
    m_planKey.clear();
    m_givenInsets = look.insets;
    placeRoom();
    m_changed = false;
    m_done = false;
    m_laidOut = 0;
    m_fitAll = true;
    m_dirtyFrom = m_dirtyTo = -1;
    m_fitWidth = -1;
    m_pageBaseline.reset();
    m_story = std::move(story);
    m_story->setDocumentMargin(0);
    m_story->setUndoRedoEnabled(false);
    m_originals.clear();
    if (look.env) {
        // (Words that name no typeface are drawn in the page's own font for them: the editor sets them in it.)
        // (When this computer lacks the theme's font, words that follow the theme are drawn in its stand-in, so the words here are asked for as the page asks: by their theme reference.)
        const QTextCharFormat resolved = resolveCharFormat(themeReferenceOf(m_story.get()), *look.env);
        const QStringList families = resolved.fontFamilies().toStringList();
        QFont f = m_story->defaultFont();
        m_hinting = f.hintingPreference();
        if (!families.isEmpty() && !families.first().isEmpty()) f.setFamilies(families);
        // (The page sets its words unhinted: hinted, a toolkit on Windows rounds each letter's advance to a whole pixel and the lines come out 8 percent wider than the page's.)
        f.setHintingPreference(QFont::PreferNoHinting);
        m_story->setDefaultFont(f);
        // (The face of the family that a name listed as a style asks for goes on the regular runs, not on the default font.)
        m_styledRuns = false;
        {
            const QString theme = themeReferenceOf(m_story.get()).stringProperty(tp::ThemeFont);
            m_defaultName = theme == QLatin1String("major") ? look.env->fonts.heading : look.env->fonts.body;
        }
        if (const QString style = resolved.fontStyleName().toString(); !style.isEmpty()) {
            giveStyleName(m_story.get(), style);
            m_styledRuns = true;
        }
    }
    if (!qFuzzyCompare(look.zoom, 1.0)) mapSizes(m_story.get(), [this](double v) { return scaled(v); });
    m_story->setUndoRedoEnabled(true);
    m_story->clearUndoRedoStacks();
    setDocument(m_story.get());
    // (Turned words are laid out and painted by the editor itself, on the frame's other axis, so it never wraps them at the widget's width.)
    setLineWrapMode(look.wrap && !m_own ? QTextEdit::WidgetWidth : QTextEdit::NoWrap);
    if (!m_back) m_back = new ShapeTextBack(parentWidget());
    placeOver();
    m_back->show();
    m_back->stackUnder(this);
    QTextCursor c(m_story.get());
    c.movePosition(QTextCursor::End);
    setTextCursor(c);
    connect(m_story.get(), &QTextDocument::contentsChange, this, [this](int pos, int removed, int added) {
        if (m_refitting) return;   // (the editor's own line heights)
        // (What changed, as one stretch of the words as they are now: an earlier stretch is moved by this change.)
        if (m_dirtyFrom < 0) {
            m_dirtyFrom = pos;
            m_dirtyTo = pos + added;
            return;
        }
        int to = m_dirtyTo;
        if (to >= pos + removed) to += added - removed;
        m_dirtyFrom = std::min(m_dirtyFrom, pos);
        m_dirtyTo = std::max(to, pos + added);
    });
    connect(m_story.get(), &QTextDocument::contentsChanged, this, [this] {
        if (m_refitting) return;   // (the editor's own line heights)
        m_changed = true;
        refit();
        marksChanged();
        Q_EMIT formatChanged();
    });
    connect(this, &QTextEdit::currentCharFormatChanged, this, [this] { Q_EMIT formatChanged(); });
    if (m_own) {
        // (what Qt marks to be painted is in the unturned axes: the whole viewport is painted again)
        const auto again = [this] { viewport()->update(); };
        connect(this, &QTextEdit::textChanged, this, again);
        connect(this, &QTextEdit::cursorPositionChanged, this, again);
        connect(this, &QTextEdit::selectionChanged, this, again);
    }
    connect(this, &QTextEdit::cursorPositionChanged, this, [this] { Q_EMIT formatChanged(); });
    QPalette pal = palette();
    pal.setColor(QPalette::Text, look.textColor.isValid() ? look.textColor : QColor(Qt::black));
    setPalette(pal);
    if (!typed.isEmpty()) {
        if (replace) selectAll();
        textCursor().insertText(typed);
    }
    refit();
    marksChanged();
    m_story->setModified(false);
    if (!typed.isEmpty()) m_changed = true;
    show();
    setFocus(Qt::OtherFocusReason);
}

void ShapeTextEdit::placeRoom()
{
    m_look.insets = m_givenInsets;
    m_room = QRectF(QPointF(0, 0), QSizeF(m_frame.size()));
    if (!m_look.shape.isEmpty() && shapeDef(m_look.shape)) {
        // The outline's text rectangle, as insets of the frame (a mirrored shape has it mirrored: the words of a shape that is shown through a transform are moved by it instead).
        const QSizeF size = m_frame.size();
        const QRectF room = shapeTextRect(m_look.shape, size, m_look.adj);
        m_room = room;
        if (!turned()) {
            const QMarginsF own(room.left(), room.top(), size.width() - room.right(), size.height() - room.bottom());
            m_look.insets += m_look.flipAcross && !m_own ? QMarginsF(own.right(), own.top(), own.left(), own.bottom()) : own;
        }
    }
}

void ShapeTextEdit::setFrame(const QRect &frame, const QRectF &exact)
{
    if (!m_story || m_done || (frame == m_frame && exact == m_look.exactFrame)) return;
    const QRect was = m_frame;
    const QRectF roomWas = m_room;
    m_frame = frame;
    m_look.exactFrame = exact;
    placeRoom();
    // (Only a change of the width, or of where the room a preset gives the words is across, can change the lines: a shape that grew taller leaves them as they are, so a long text is not set again at each new line.)
    if (frame.width() != was.width() || m_room.left() != roomWas.left() || m_room.width() != roomWas.width()) m_fitAll = true;
    placeOver();
    refit();
    viewport()->update();
}

std::unique_ptr<QTextDocument> ShapeTextEdit::take()
{
    m_done = true;
    disconnect(m_story.get(), nullptr, this, nullptr);
    std::unique_ptr<QTextDocument> out = std::move(m_story);
    setDocument(new QTextDocument(this));
    if (m_back) m_back->hide();
    if (m_look.env) {
        QFont f = out->defaultFont();
        f.setHintingPreference(m_hinting);
        out->setDefaultFont(f);
    }
    out->setUndoRedoEnabled(false);
    if (m_styledRuns) dropStyleNames(out.get());
    restoreLineHeights(out.get());
    if (!qFuzzyCompare(m_look.zoom, 1.0)) mapSizes(out.get(), [this](double v) { return unscaled(v); });
    hide();
    return out;
}

double ShapeTextEdit::scaled(double points)
{
    if (qFuzzyCompare(m_look.zoom, 1.0)) return points;
    const double shown = std::round(points * m_look.zoom * 1000) / 1000;
    m_originals.insert(qRound64(shown * 1000), points);   // (a size is given back as it was, to its last digit)
    return shown;
}

double ShapeTextEdit::unscaled(double shown) const
{
    if (qFuzzyCompare(m_look.zoom, 1.0)) return shown;
    const auto it = m_originals.constFind(qRound64(shown * 1000));
    return it != m_originals.cend() ? it.value() : std::round(shown / m_look.zoom * 100) / 100;
}

std::unique_ptr<QTextDocument> ShapeTextEdit::snapshot() const
{
    if (!m_story) return nullptr;
    std::unique_ptr<QTextDocument> copy(m_story->clone());
    copy->setUndoRedoEnabled(false);
    if (m_styledRuns) dropStyleNames(copy.get());
    if (m_look.env) {
        QFont f = copy->defaultFont();
        f.setHintingPreference(m_hinting);
        copy->setDefaultFont(f);
    }
    restoreLineHeights(copy.get());
    if (!qFuzzyCompare(m_look.zoom, 1.0)) mapSizes(copy.get(), [this](double v) { return unscaled(v); });
    return copy;
}

void ShapeTextEdit::restoreLineHeights(QTextDocument *story) const
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        QTextBlockFormat bf = b.blockFormat();
        if (!bf.hasProperty(kOwnLineType)) continue;
        bf.setLineHeight(bf.doubleProperty(kOwnLineHeight), bf.intProperty(kOwnLineType));
        bf.clearProperty(kOwnLineHeight);
        bf.clearProperty(kOwnLineType);
        QTextCursor(b).setBlockFormat(bf);
    }
}

void ShapeTextEdit::setLineHeights(const QTextBlock &first, const QVector<double> &heights)
{
    QVector<QTextBlock> change;
    QVector<double> to;
    int at = 0;
    for (QTextBlock b = first; b.isValid() && at < heights.size(); b = b.next(), ++at) {
        const QTextBlockFormat bf = b.blockFormat();
        const bool own = bf.hasProperty(kOwnLineType);
        if (heights[at] < 0) continue;   // (a paragraph too long to set: it keeps what it has)
        const bool same = heights[at] > 0 ? own && std::abs(bf.lineHeight() - heights[at]) < 0.005 : !own;
        if (same) continue;
        change << b;
        to << heights[at];
    }
    if (change.isEmpty()) return;
    // (One step with the change that brought them: Undo does not stop at them.)
    const bool hadSteps = m_story->availableUndoSteps() > 0 || m_story->availableRedoSteps() > 0;
    QTextCursor edit(m_story.get());
    if (m_story->availableUndoSteps() > 0) edit.joinPreviousEditBlock();
    else edit.beginEditBlock();
    for (int i = 0; i < change.size(); ++i) {
        QTextBlockFormat bf = change[i].blockFormat();
        if (to[i] > 0) {
            if (!bf.hasProperty(kOwnLineType)) {
                bf.setProperty(kOwnLineHeight, bf.lineHeight());
                bf.setProperty(kOwnLineType, bf.lineHeightType());
            }
            bf.setLineHeight(to[i], QTextBlockFormat::FixedHeight);
            QTextCursor(change[i]).setBlockFormat(bf);
        } else {
            bf.setLineHeight(bf.doubleProperty(kOwnLineHeight), bf.intProperty(kOwnLineType));
            bf.clearProperty(kOwnLineHeight);
            bf.clearProperty(kOwnLineType);
            QTextCursor(change[i]).setBlockFormat(bf);
        }
    }
    edit.endEditBlock();
    if (!hadSteps) m_story->clearUndoRedoStacks();
}

void ShapeTextEdit::pitchesOf(const QTextBlock &first, const QTextBlock &last, double width, double k, QVector<double> *heights, double *baseline)
{
    // (A copy of just these paragraphs, in the story's own points with their own line heights.)
    QTextDocument words;
    words.setUndoRedoEnabled(false);
    words.setDocumentMargin(0);
    words.setDefaultFont(m_story->defaultFont());
    words.setDefaultTextOption(m_story->defaultTextOption());
    words.setIndentWidth(m_story->indentWidth());
    QTextCursor from(m_story.get());
    from.setPosition(first.position());
    from.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    QTextCursor(&words).insertFragment(QTextDocumentFragment(from));
    int count = 0;
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        ++count;
        if (b == last) break;
    }
    m_laidOut += count;
    if (words.blockCount() != count) {
        for (int i = 0; i < count; ++i) *heights << 0.0;
        return;
    }
    restoreLineHeights(&words);
    if (!qFuzzyCompare(m_look.zoom, 1.0)) mapSizes(&words, [this](double v) { return unscaled(v); });
    FrameSpec spec;
    spec.size = QSizeF(m_look.wrap ? width / k : 1e5, 1e6);
    spec.hyphenate = false;
    StoryLayout page;
    page.build(&words, {spec}, *m_look.env);
    const QVector<StoryLayout::LineInfo> lines = page.lineInfo(0);
    QHash<int, QVector<int>> byParagraph;
    for (int i = 0; i < lines.size(); ++i) byParagraph[lines[i].docStart] << i;
    // A paragraph's lines are set to the page's pitch when all its lines have one (a paragraph with taller words on one line keeps Qt's own lines).
    for (QTextBlock b = words.begin(); b.isValid(); b = b.next()) {
        const QVector<int> mine = byParagraph.value(b.position());
        double pitch = 0;
        if (mine.size() == 1) {
            pitch = lines[mine[0]].rect.height();
        } else if (mine.size() > 1) {
            pitch = lines[mine[1]].rect.y() - lines[mine[0]].rect.y();
            for (int i = 2; i < mine.size() && pitch > 0; ++i)
                if (std::abs((lines[mine[i]].rect.y() - lines[mine[i - 1]].rect.y()) - pitch) > 0.02) pitch = 0;
        }
        *heights << (pitch > 0 ? pitch * k : 0.0);
    }
    if (baseline && !lines.isEmpty()) *baseline = lines[0].baseline * k;
}

void ShapeTextEdit::fitLines(double availWidth, bool all, int from, int to)
{
    const double k = m_look.zoom * 96.0 / 72.0;
    if (!m_story || k <= 0) return;
    QTextBlock b0 = m_story->begin(), b1 = m_story->lastBlock();
    if (!all) {
        const int end = std::max(0, m_story->characterCount() - 1);
        b0 = from < 0 ? QTextBlock() : m_story->findBlock(std::clamp(from, 0, end));
        b1 = to < 0 ? QTextBlock() : m_story->findBlock(std::clamp(to, 0, end));
        if (from >= 0 && (!b0.isValid() || !b1.isValid() || b1.position() < b0.position())) {
            b0 = m_story->begin();
            b1 = m_story->lastBlock();
        }
    }
    if (b0.isValid() && b1.isValid()) {
        // (Each stretch of paragraphs that are not too long is laid out by itself; a long one keeps Qt's own lines.)
        QVector<double> heights;
        QTextBlock run, previous;
        double baseline = -1;
        const auto flush = [&] {
            if (!run.isValid()) return;
            pitchesOf(run, previous, availWidth, k, &heights, run.blockNumber() == 0 ? &baseline : nullptr);
            run = QTextBlock();
        };
        for (QTextBlock b = b0; b.isValid(); b = b.next()) {
            if (b.length() - 1 > kMaxPitchedParagraph) {
                flush();
                heights << -1.0;
            } else if (!run.isValid()) {
                run = b;
            }
            previous = b;
            if (b == b1) break;
        }
        flush();
        if (b0.blockNumber() == 0) {
            if (baseline >= 0) m_pageBaseline = baseline;
            else m_pageBaseline.reset();
        }
        setLineHeights(b0, heights);
    }
    if (!all && from < 0 && m_story->begin().isValid() && m_story->begin().length() - 1 <= kMaxPitchedParagraph) {
        // (Nothing to set, as while Undo goes back: the first paragraph's baseline may still have moved.)
        QVector<double> unused;
        double baseline = -1;
        pitchesOf(m_story->begin(), m_story->begin(), availWidth, k, &unused, &baseline);
        if (baseline >= 0) m_pageBaseline = baseline;
        else m_pageBaseline.reset();
    }
    m_story->documentLayout()->documentSize();
    const QTextBlock first = m_story->begin();
    m_lineShift = 0;
    if (m_pageBaseline && first.isValid() && first.layout() && first.layout()->lineCount() > 0) {
        const QTextLine line = first.layout()->lineAt(0);
        // (Qt puts each line's top on a whole pixel when it paints.)
        const double mine = m_story->documentLayout()->blockBoundingRect(first).top() + std::round(line.y()) + line.ascent();
        m_lineShift = *m_pageBaseline - mine;
    }
}

int ShapeTextEdit::columnWidthFor(int availWidth) const
{
    const double k = m_look.zoom * 96.0 / 72.0;
    const int n = std::max(1, m_look.columns);
    const double gap = std::max(0.0, m_look.columnGap) * k;
    return std::max(1, int((availWidth - gap * (n - 1)) / n));
}

// Lays the whole story out as the page does (the same layout routine, over the same room: the columns' count and space) and works out, for each column the page puts lines in, which
// of the story's own lines it begins with and where the page has it, so that the editor draws each column's lines there. Done again only when what it depends on is different.
void ShapeTextEdit::planColumns(int roomWidth, double availHeight)
{
    const double k = m_look.zoom * 96.0 / 72.0;
    const QString key = QStringLiteral("%1/%2/%3/%4/%5/%6").arg(m_story->revision()).arg(roomWidth).arg(availHeight).arg(m_look.columns).arg(m_look.columnGap).arg(int(m_look.anchor));
    if (key == m_planKey) return;
    m_planKey = key;
    m_cuts.clear();
    if (!m_story || k <= 0 || !m_look.env) return;
    m_story->documentLayout()->documentSize();
    // (A copy of the words in their own points, as pitchesOf makes.)
    QTextDocument words;
    words.setUndoRedoEnabled(false);
    words.setDocumentMargin(0);
    words.setDefaultFont(m_story->defaultFont());
    words.setDefaultTextOption(m_story->defaultTextOption());
    words.setIndentWidth(m_story->indentWidth());
    QTextCursor all(m_story.get());
    all.select(QTextCursor::Document);
    QTextCursor(&words).insertFragment(QTextDocumentFragment(all));
    if (words.characterCount() != m_story->characterCount() || words.blockCount() != m_story->blockCount()) return;
    restoreLineHeights(&words);
    if (!qFuzzyCompare(m_look.zoom, 1.0)) mapSizes(&words, [this](double v) { return unscaled(v); });
    const int n = std::max(1, m_look.columns);
    const double gapPx = std::max(0.0, m_look.columnGap) * k;
    // (The page's columns are not whole pixels: each one's place is the fraction's, and is rounded only where a line is put.)
    m_columnPitch = std::max(1.0, (roomWidth - gapPx * (n - 1)) / n) + gapPx;
    FrameSpec spec;
    spec.size = QSizeF(std::max(1.0, double(roomWidth)) / k, std::max(1.0, availHeight) / k);
    spec.insets = QMarginsF();
    spec.columns = n;
    spec.gap = std::max(0.0, m_look.columnGap);
    spec.valign = (m_look.anchor & Qt::AlignVCenter) ? VAlign::Middle : (m_look.anchor & Qt::AlignBottom) ? VAlign::Bottom : VAlign::Top;
    spec.hyphenate = false;
    StoryLayout page;
    page.build(&words, {spec}, *m_look.env);
    const QVector<StoryLayout::LineInfo> lines = page.lineInfo(0);
    int last = -1;
    for (const StoryLayout::LineInfo &li : lines) {
        const int column = std::clamp(int(li.rect.center().x() * k / m_columnPitch), 0, n - 1);
        if (column <= last) continue;   // (only a column's first line)
        const QTextBlock b = m_story->findBlock(li.docPos);
        if (!b.isValid() || !b.layout()) continue;
        const QTextLine ql = b.layout()->lineForTextPosition(li.docPos - b.position());
        if (!ql.isValid()) continue;
        const double top = m_story->documentLayout()->blockBoundingRect(b).top() + std::round(ql.y());
        ColumnCut cut;
        cut.column = column;
        cut.top = top;
        cut.dx = std::round(column * m_columnPitch);
        cut.dy = std::round(li.baseline * k - (top + ql.ascent()));   // (a column's lines are on whole pixels, as Qt puts a line)
        if (!m_cuts.isEmpty() && cut.top <= m_cuts.last().top) continue;
        m_cuts << cut;
        last = column;
    }
}

// The story's own point at a point of the frame's axes (where the words begin taken off): in the column it is across from, and within that column's lines.
bool ShapeTextEdit::atColumns(const QPointF &own, QPointF *story) const
{
    if (m_cuts.isEmpty()) return false;
    int at = 0;
    for (int i = 0; i < m_cuts.size(); ++i)
        if (own.x() >= m_cuts[i].dx - m_columnPitch / 2) at = i;
    const ColumnCut &c = m_cuts[at];
    double y = own.y() - c.dy;
    if (at > 0) y = std::max(y, c.top);
    if (at + 1 < m_cuts.size()) y = std::min(y, m_cuts[at + 1].top - 1);
    *story = QPointF(own.x() - c.dx, y);
    return true;
}

QVector<ShapeTextEdit::DrawnLine> ShapeTextEdit::drawnLines() const
{
    QVector<DrawnLine> out;
    if (!m_story) return out;
    m_story->documentLayout()->documentSize();
    for (QTextBlock b = m_story->begin(); b.isValid(); b = b.next()) {
        if (!b.layout()) continue;
        const double blockTop = m_story->documentLayout()->blockBoundingRect(b).top();
        for (int i = 0; i < b.layout()->lineCount(); ++i) {
            const QTextLine ql = b.layout()->lineAt(i);
            const double top = blockTop + std::round(ql.y());
            const ColumnCut *cut = nullptr;
            for (const ColumnCut &c : m_cuts)
                if (c.top <= top + 1e-6) cut = &c;
            DrawnLine d;
            d.column = cut ? cut->column : 0;
            d.docPos = b.position() + ql.textStart();
            d.origin = QPointF(m_turnOrigin.x() + (cut ? cut->dx : 0.0) + ql.x(), m_turnOrigin.y() + top + ql.ascent() + (cut ? cut->dy : 0.0));
            out << d;
        }
    }
    return out;
}

void ShapeTextEdit::refit()
{
    if (m_refitting || !m_story) return;
    m_refitting = true;
    if (turned()) {
        // The words run along the frame's height: the insets turn with them (as the page draws a turned box), and the words' own top is the frame's right edge (a quarter turn
        // clockwise) or left edge.
        const QMarginsF in = m_look.insets;
        const bool cw = m_look.quarterTurns == 1;
        const int left = int(cw ? in.top() : in.bottom()), right = int(cw ? in.bottom() : in.top());
        const int top = int(cw ? in.right() : in.left()), bottom = int(cw ? in.left() : in.right());
        const int along = std::max(1, m_frame.height() - left - right), across = std::max(1, m_frame.width() - top - bottom);
        wrapAt(m_look.wrap ? along : -1);
        const double h = m_story->documentLayout()->documentSize().height();
        int offset = 0;
        if (h < across) {
            if (m_look.anchor & Qt::AlignVCenter) offset = int((across - h) / 2);
            else if (m_look.anchor & Qt::AlignBottom) offset = int(across - h);
        }
        m_dirtyFrom = m_dirtyTo = -1;
        m_turnOrigin = QPointF(left, top + offset);
        setViewportMargins(0, 0, 0, 0);
        viewport()->update();
        m_refitting = false;
        return;
    }
    const QMarginsF in = m_look.insets;
    const int left = int(in.left()), right = int(in.right()), top = int(in.top()), bottom = int(in.bottom());
    const int roomWidth = std::max(1, (m_own ? m_frame.width() : width()) - left - right);
    // (Words in columns are broken at a column's width, as the page breaks them; a story too long for that is set across the whole width.)
    const bool inColumns = columnsOn() && m_story->characterCount() <= kMaxColumnedLetters;
    const int availWidth = inColumns ? columnWidthFor(roomWidth) : roomWidth;
    const bool exact = !m_own && !m_look.exactFrame.isEmpty();
    const double exactHeight = exact ? m_look.exactFrame.height() : (m_own ? m_frame.height() : height());
    const double avail = std::max(1.0, exactHeight - in.top() - in.bottom());
    const double frameDy = exact ? m_look.exactFrame.top() - y() : 0.0;
    // (The editor is told the width too, not only the story: left to itself it lays the words out at the widget's width, which is the insets wider than the room, as soon as the box is shown.)
    wrapAt(m_look.wrap ? availWidth : -1);
    if (m_look.env) {
        // (While Undo is going back through the steps, the line heights come back with the step that made them, as one: setting them here would be a step of its own, and
        // Undo would then undo and make it again for ever. The paragraphs wait, and are fitted at the next change.)
        if (m_story->availableRedoSteps() > 0) {
            m_fitAll = true;   // (the steps undone changed paragraphs that are not marked: the next change fits every one)
            fitLines(availWidth, false, -1, -1);
        } else {
            const bool all = m_fitAll || availWidth != m_fitWidth;
            fitLines(availWidth, all, m_dirtyFrom, m_dirtyTo);
            m_fitAll = false;
            m_fitWidth = availWidth;
            m_dirtyFrom = m_dirtyTo = -1;
        }
    } else {
        m_dirtyFrom = m_dirtyTo = -1;
    }
    const double h = m_story->documentLayout()->documentSize().height();
    double offset = 0;
    if (h < avail) {
        if (m_look.anchor & Qt::AlignVCenter) offset = (avail - h) / 2;
        else if (m_look.anchor & Qt::AlignBottom) offset = avail - h;
    }
    if (m_own && columnsOn()) {
        // (Each column's lines are drawn where the page has them, from the top of the words' room: the anchor is in the page's lines.)
        if (inColumns) planColumns(roomWidth, avail);
        else m_cuts.clear();
        m_turnOrigin = QPointF(left, m_cuts.isEmpty() ? qRound(in.top() + offset + m_lineShift) : qRound(in.top()));
        setViewportMargins(0, 0, 0, 0);
        viewport()->update();
        m_refitting = false;
        return;
    }
    if (m_own) {
        // (the words are painted through the transform from this origin, in the frame's own axes)
        m_turnOrigin = QPointF(left, m_look.env ? qRound(in.top() + offset + m_lineShift) : top + int(offset));
        setViewportMargins(0, 0, 0, 0);
        viewport()->update();
        m_refitting = false;
        return;
    }
    if (m_look.env) {
        setViewportMargins(left, qRound(in.top() + offset + m_lineShift + frameDy), right, bottom);
    } else {
        setViewportMargins(left, top + int(offset), right, bottom);
    }
    m_refitting = false;
    if (h > avail) ensureCursorVisible();
}

void ShapeTextEdit::resizeEvent(QResizeEvent *e)
{
    QTextEdit::resizeEvent(e);
    if (m_back) m_back->setGeometry(geometry());
    refit();
}

void ShapeTextEdit::moveEvent(QMoveEvent *e)
{
    QTextEdit::moveEvent(e);
    if (m_back) m_back->setGeometry(geometry());
}

void ShapeTextEdit::focusOutEvent(QFocusEvent *e)
{
    QTextEdit::focusOutEvent(e);
    if (m_done || !m_story) return;
    // (A pop-up, as the menu of the spelling marks, or another window coming forward does not end the edit: the host decides about the rest.)
    if (e->reason() != Qt::PopupFocusReason && e->reason() != Qt::ActiveWindowFocusReason) Q_EMIT focusLeft();
}

void ShapeTextEdit::mergeFormat(const QTextCharFormat &f)
{
    QTextCursor c = textCursor();
    c.mergeCharFormat(f);
    mergeCurrentCharFormat(f);
}

void ShapeTextEdit::setBold(bool on)
{
    QTextCharFormat f;
    f.setFontStyleName(QString());   // (a font with a style name ignores its weight and slant; the empty name is taken off again with the others)
    m_styledRuns = true;
    f.setFontWeight(on ? QFont::Bold : QFont::Normal);
    textCursor().beginEditBlock();
    mergeFormat(f);
    if (!on) restoreStyleNames();
    textCursor().endEditBlock();
}

void ShapeTextEdit::setItalic(bool on)
{
    QTextCharFormat f;
    f.setFontStyleName(QString());
    m_styledRuns = true;
    f.setFontItalic(on);
    textCursor().beginEditBlock();
    mergeFormat(f);
    if (!on) restoreStyleNames();
    textCursor().endEditBlock();
}

// The style name the page gives words that follow the default font, by weight and slant (as resolveCharFormat chooses it); empty where the family alone gives the face.
QString ShapeTextEdit::styleNameFor(int weight, bool italic) const
{
    if (!m_look.env || m_defaultName.isEmpty()) return {};
    const DocumentFont d = documentFont(m_defaultName);
    if (d.installed && !d.style.isEmpty()) return d.styleFor(weight, italic);
    if (weight == QFont::Normal && !italic && plainFamilyGivesOtherFace(m_defaultName)) return QStringLiteral("Regular");
    return {};
}

// After Bold or Italic goes off: the words that follow the default font are given the page's face for their weight and slant again, at once (turning it on took the style name off).
void ShapeTextEdit::restoreStyleNames()
{
    if (!m_story) return;
    const auto styled = [this](const QTextCharFormat &cf) {
        QTextCharFormat out;
        if (cf.hasProperty(QTextFormat::FontFamilies)) return out;
        const QString style = styleNameFor(cf.fontWeight(), cf.fontItalic());
        if (!style.isEmpty()) out.setFontStyleName(style);
        return out;
    };
    const QTextCursor sel = textCursor();
    if (!sel.hasSelection()) {
        const QTextCharFormat f = styled(currentCharFormat());
        if (!f.properties().isEmpty()) mergeCurrentCharFormat(f);
        return;
    }
    struct Piece { int from, to; QTextCharFormat f; };
    QVector<Piece> pieces;
    const int from = sel.selectionStart(), to = sel.selectionEnd();
    for (QTextBlock b = m_story->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            const int a = std::max(from, fr.position()), z = std::min(to, fr.position() + fr.length());
            if (a >= z) continue;
            const QTextCharFormat f = styled(fr.charFormat());
            if (!f.properties().isEmpty()) pieces << Piece{a, z, f};
        }
    for (const Piece &p : pieces) {
        QTextCursor c(m_story.get());
        c.setPosition(p.from);
        c.setPosition(p.to, QTextCursor::KeepAnchor);
        c.mergeCharFormat(p.f);
    }
}

void ShapeTextEdit::setUnderline(bool on)
{
    QTextCharFormat f;
    f.setFontUnderline(on);
    mergeFormat(f);
}

void ShapeTextEdit::setFontFamilyName(const QString &family)
{
    QTextCharFormat f;
    f.setFontFamilies({family});
    mergeFormat(f);
}

double ShapeTextEdit::fontSizePt() const
{
    const QTextCharFormat f = currentCharFormat();
    return f.hasProperty(QTextFormat::FontPointSize) ? unscaled(f.fontPointSize()) : 0;
}

void ShapeTextEdit::setFontSizePt(double points)
{
    QTextCharFormat f;
    f.setFontPointSize(scaled(points));
    mergeFormat(f);
}

void ShapeTextEdit::growFont(int direction)
{
    QTextCursor c = textCursor();
    if (!c.hasSelection()) {
        const double cur = fontSizePt() > 0 ? fontSizePt() : unscaled(document()->defaultFont().pointSizeF());
        setFontSizePt(nextFontSize(cur > 0 ? cur : 11, direction));
        return;
    }
    const int from = c.selectionStart(), to = c.selectionEnd();
    c.beginEditBlock();
    struct Run { int from, to; QTextCharFormat cf; };
    QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
    for (QTextBlock b = document()->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            const int fs = std::max(from, fr.position()), fe = std::min(to, fr.position() + fr.length());
            if (fs >= fe) continue;
            const double cur = fr.charFormat().hasProperty(QTextFormat::FontPointSize) ? unscaled(fr.charFormat().fontPointSize()) : 11;
            QTextCharFormat f;
            f.setFontPointSize(scaled(nextFontSize(cur, direction)));
            runs.append({fs, fe, f});
        }
    for (const Run &r : runs) {
        QTextCursor fc(document());
        fc.setPosition(r.from);
        fc.setPosition(r.to, QTextCursor::KeepAnchor);
        fc.mergeCharFormat(r.cf);
    }
    c.endEditBlock();
}

void ShapeTextEdit::setColor(const QColor &color)
{
    QTextCharFormat f;
    f.setForeground(color);
    mergeFormat(f);
}

void ShapeTextEdit::setAlign(Qt::Alignment alignment)
{
    setAlignment(alignment);
}

bool ShapeTextEdit::hasBullets() const
{
    return textCursor().block().textList() != nullptr;
}

void ShapeTextEdit::setBullets(bool on)
{
    if (m_bullets) {
        QTextCursor own = textCursor();
        m_bullets(own, on);
        setTextCursor(own);
        return;
    }
    QTextCursor c = textCursor();
    const int from = c.selectionStart(), to = c.selectionEnd();
    c.beginEditBlock();
    QTextList *list = nullptr;
    for (QTextBlock b = document()->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        if (b.position() == to && to > from) break;
        QTextCursor bc(b);
        if (on) {
            if (b.textList()) {
                list = b.textList();
                continue;
            }
            if (list) {
                list->add(b);
            } else {
                QTextListFormat lf;
                lf.setStyle(QTextListFormat::ListDisc);
                lf.setIndent(1);
                list = bc.createList(lf);
            }
        } else if (QTextList *l = b.textList()) {
            l->remove(b);
            QTextBlockFormat bf = b.blockFormat();
            bf.setIndent(0);
            bf.setTextIndent(0);
            bc.setBlockFormat(bf);
        }
    }
    c.endEditBlock();
}

void ShapeTextEdit::indent(int direction)
{
    QTextCursor c = textCursor();
    const int from = c.selectionStart(), to = c.selectionEnd();
    c.beginEditBlock();
    for (QTextBlock b = document()->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        if (b.position() == to && to > from) break;
        if (QTextList *l = b.textList()) {
            QTextListFormat lf = l->format();
            lf.setIndent(std::max(1, lf.indent() + direction));
            l->setFormat(lf);
        } else {
            QTextCursor bc(b);
            QTextBlockFormat bf = b.blockFormat();
            bf.setIndent(std::max(0, bf.indent() + direction));
            bc.setBlockFormat(bf);
        }
    }
    c.endEditBlock();
}

void ShapeTextEdit::setSpellCheck(SpellCheck check)
{
    m_check = std::move(check);
    marksChanged();
}

void ShapeTextEdit::marksChanged()
{
    m_marks = 0;
    if (!m_check || !m_story) {
        if (!extraSelections().isEmpty()) setExtraSelections({});
        return;
    }
    QList<QTextEdit::ExtraSelection> marks;
    QTextCharFormat under;
    under.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
    under.setUnderlineColor(Qt::red);
    for (const QPair<int, int> &r : m_check(m_story.get())) {
        QTextEdit::ExtraSelection s;
        s.cursor = QTextCursor(m_story.get());
        s.cursor.setPosition(r.first);
        s.cursor.setPosition(r.second, QTextCursor::KeepAnchor);
        s.format = under;
        marks << s;
    }
    m_marks = int(marks.size());
    setExtraSelections(marks);
}

QMimeData *ShapeTextEdit::createMimeDataFromSelection() const
{
    if (!m_story || !textCursor().hasSelection()) return QTextEdit::createMimeDataFromSelection();
    QTextDocument words;
    words.setUndoRedoEnabled(false);
    words.setDocumentMargin(0);
    words.setDefaultFont(m_story->defaultFont());
    QTextCursor(&words).insertFragment(textCursor().selection());
    restoreLineHeights(&words);
    auto *data = new QMimeData;
    data->setHtml(QTextDocumentFragment(&words).toHtml());
    data->setText(textCursor().selection().toPlainText());
    return data;
}

void ShapeTextEdit::insertFromMimeData(const QMimeData *source)
{
    // (the parser is given the guarded page, never the page as it came; a page that is refused is pasted as its plain text, and the person is told)
    const std::unique_ptr<QMimeData> pictureGuarded = jp::mimeDataWithGuardedPicture(source);
    if (pictureGuarded) source = pictureGuarded.get();
    bool refused = false;
    const std::unique_ptr<QMimeData> guarded = office::wml::guardedMimeData(source, &refused);
    if (guarded) source = guarded.get();
    if (refused) {
        QToolTip::showText(mapToGlobal(cursorRect().bottomLeft()), jp::plainToolTip(office::wml::htmlPasteRefusedNote()), this);
        QTextEdit::insertFromMimeData(source);
        return;
    }
    // (Paste into an empty paragraph brings the pasted paragraph's alignment with it: Qt keeps the paragraph's own.)
    const QTextCursor at = textCursor();
    const bool intoEmpty = at.block().text().isEmpty() || (at.hasSelection() && at.selectionStart() <= at.block().position() && at.selectionEnd() >= at.block().position() + at.block().length() - 1);
    const int start = at.selectionStart();
    std::optional<Qt::Alignment> align;
    if (intoEmpty && source->hasHtml()) {
        QTextDocument tmp;
        // (the fragment marks make the importer drop the paragraph's own look)
        tmp.setHtml(QString(source->html()).remove(QStringLiteral("<!--StartFragment-->")).remove(QStringLiteral("<!--EndFragment-->")));
        align = tmp.firstBlock().blockFormat().alignment();
    }
    QTextEdit::insertFromMimeData(source);
    if (align) {
        QTextCursor b(document()->findBlock(start));
        QTextBlockFormat bf = b.blockFormat();
        bf.setAlignment(*align);
        b.setBlockFormat(bf);
    }
}

// The frame's own axes to the editor's pixels as the page draws the shape: the frame turned by the shape's angle and flips about its middle, the words taken back out of a mirror
// (as shapeWordsMap does: a flip never mirrors them, and a flip top to bottom alone turns them 180 degrees where `flipTurnsV`).
QTransform ShapeTextEdit::frameTransform() const
{
    const double w = m_frame.width(), h = m_frame.height();
    QTransform t;
    const bool fh = m_look.flipAcross, fv = m_look.flipDown, turns = m_look.flipTurnsV;
    if (turns ? fh != fv : (fh || fv)) {
        t.translate(m_room.center().x(), m_room.center().y());
        t.scale(turns || fh ? -1 : 1, !turns && fv ? -1 : 1);
        t.translate(-m_room.center().x(), -m_room.center().y());
    }
    QTransform item;
    item.translate(w / 2, h / 2);
    item.rotate(m_look.angle);
    item.scale(fh ? -1 : 1, fv ? -1 : 1);
    item.translate(-w / 2, -h / 2);
    t = t * item;
    // (the editor's own corner is the covering box's, not the frame's)
    return t * QTransform::fromTranslate(m_frame.x() - x(), m_frame.y() - y());
}

QTransform ShapeTextEdit::turnTransform() const
{
    QTransform t;
    if (m_look.quarterTurns == 1) {
        t.translate(m_frame.width(), 0);
        t.rotate(90);
    } else if (m_look.quarterTurns == 3) {
        t.translate(0, m_frame.height());
        t.rotate(-90);
    }
    return t * frameTransform();
}

// Lines break at this width in the frame's own axes (-1: they don't). The editor's own relayouts (a resize, a change of margins) keep it, which they would not if only the story were told.
void ShapeTextEdit::wrapAt(int width)
{
    setLineWrapMode(width < 0 ? QTextEdit::NoWrap : QTextEdit::FixedPixelWidth);
    if (width >= 0) setLineWrapColumnOrWidth(width);
    m_story->setTextWidth(width);
}

// Puts the editor (and the white back under it) over the frame, or over the box the turned frame covers; the room that box has outside the frame lets clicks through.
void ShapeTextEdit::placeOver()
{
    QRect box = m_frame;
    QRegion shape;
    if (m_look.angle != 0) {
        QTransform r;
        const QPointF middle = QRectF(m_frame).center();
        r.translate(middle.x(), middle.y());
        r.rotate(m_look.angle);
        r.translate(-middle.x(), -middle.y());
        const QPolygonF corners = r.map(QPolygonF(QRectF(m_frame)));
        box = corners.boundingRect().toAlignedRect();
        shape = QRegion(corners.translated(-box.topLeft()).toPolygon());
    }
    setGeometry(box);
    if (m_back) m_back->setGeometry(box);
    if (!shape.isEmpty()) {
        setMask(shape);
        if (m_back) m_back->setMask(shape);
    }
}

QTransform ShapeTextEdit::storyToViewport() const
{
    QTransform t;
    if (!m_own) return t;
    t.translate(m_turnOrigin.x(), m_turnOrigin.y());
    return t * turnTransform();
}

bool ShapeTextEdit::viewportEvent(QEvent *e)
{
    if (m_own && m_story && turnedViewportEvent(e)) return true;
    return QTextEdit::viewportEvent(e);
}

// Turned words: painted through the turn, and the mouse taken back through it, so that what is clicked is what is shown.
bool ShapeTextEdit::turnedViewportEvent(QEvent *e)
{
    switch (e->type()) {
    case QEvent::Paint: {
        QPainter p(viewport());
        p.setTransform(turnTransform());
        p.translate(m_turnOrigin);
        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.palette = palette();
        ctx.cursorPosition = hasFocus() ? textCursor().position() : -1;
        const QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            QAbstractTextDocumentLayout::Selection sel;
            sel.cursor = cursor;
            sel.format.setBackground(palette().brush(QPalette::Highlight));
            sel.format.setForeground(palette().brush(QPalette::HighlightedText));
            ctx.selections.append(sel);
        }
        for (const QTextEdit::ExtraSelection &x : extraSelections()) {
            QAbstractTextDocumentLayout::Selection sel;
            sel.cursor = x.cursor;
            sel.format = x.format;
            ctx.selections.append(sel);
        }
        if (!m_cuts.isEmpty()) {
            // (Each column is the story's lines from its first to just before the next column's, moved to where the page has them; the last goes on as far as the words do.)
            for (int i = 0; i < m_cuts.size(); ++i) {
                p.save();
                p.translate(m_cuts[i].dx, m_cuts[i].dy);
                const double from = i == 0 ? -1e7 : m_cuts[i].top, to = i + 1 < m_cuts.size() ? m_cuts[i + 1].top : 1e7;
                const QRectF range(-1e7, from, 2e7, to - from);
                p.setClipRect(range, Qt::IntersectClip);
                // (The layout is told the range too, so that it draws only the blocks and lines in it, not every line of the story once for each column.)
                ctx.clip = range;
                m_story->documentLayout()->draw(&p, ctx);
                p.restore();
            }
            return true;
        }
        m_story->documentLayout()->draw(&p, ctx);
        return true;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::MouseButtonRelease: {
        const auto *m = static_cast<QMouseEvent *>(e);
        const bool left = e->type() == QEvent::MouseMove ? (m->buttons() & Qt::LeftButton) && m_turnDragging : m->button() == Qt::LeftButton;
        if (!left) return false;
        if (e->type() == QEvent::MouseButtonRelease) {
            m_turnDragging = false;
            return true;
        }
        QPointF at = turnTransform().inverted().map(QPointF(m->position())) - m_turnOrigin;
        QPointF inColumn;
        if (atColumns(at, &inColumn)) at = inColumn;
        const int position = m_story->documentLayout()->hitTest(at, Qt::FuzzyHit);
        if (position < 0) return true;
        QTextCursor c = textCursor();
        if (e->type() == QEvent::MouseMove) {
            c.setPosition(position, QTextCursor::KeepAnchor);
        } else {
            m_turnDragging = true;
            setFocus(Qt::MouseFocusReason);
            c.setPosition(position, (m->modifiers() & Qt::ShiftModifier) && e->type() == QEvent::MouseButtonPress ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
            if (e->type() == QEvent::MouseButtonDblClick) c.select(QTextCursor::WordUnderCursor);
        }
        setTextCursor(c);
        return true;
    }
    default: return false;
    }
}

bool ShapeTextEdit::event(QEvent *e)
{
    // The keys of the words are the editor's, whatever a window has them for: they reach it as keys, not as the window's shortcuts.
    if (e->type() == QEvent::ShortcutOverride) {
        auto *k = static_cast<QKeyEvent *>(e);
        // (Picked numbers take the look commands: the keys of those go on to the window's own shortcuts, which change the numbers.)
        if ((k->modifiers() & ~Qt::KeypadModifier) == Qt::ControlModifier && !(m_numbers.anyPicked && m_numbers.anyPicked())) {
            switch (k->key()) {
            case Qt::Key_B: case Qt::Key_I: case Qt::Key_U: case Qt::Key_E: case Qt::Key_L: case Qt::Key_R: case Qt::Key_J: case Qt::Key_BracketLeft: case Qt::Key_BracketRight:
                e->accept();
                return true;
            default: break;
            }
        }
        if (k->key() == Qt::Key_Escape && !(k->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier))) {
            e->accept();
            return true;
        }
    }
    return QTextEdit::event(e);
}

void ShapeTextEdit::keyPressEvent(QKeyEvent *e)
{
    if (m_numbers.anyPicked && m_numbers.anyPicked()) {
        // (Escape lets picked numbers go and nothing more; any other key lets them go first and then does what it does. Copy, Undo, and Redo leave them as they are.)
        const bool plainEscape = e->key() == Qt::Key_Escape && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier));
        if (plainEscape) {
            m_numbers.release();
            e->accept();
            return;
        }
        const int k = e->key();
        const bool modifierOnly = k == Qt::Key_Shift || k == Qt::Key_Control || k == Qt::Key_Alt || k == Qt::Key_Meta || k == Qt::Key_AltGr || k == Qt::Key_CapsLock;
        const bool keeps = e->matches(QKeySequence::Copy) || e->matches(QKeySequence::Undo) || e->matches(QKeySequence::Redo);
        if (!modifierOnly && !keeps) m_numbers.release();
    }
    if (e->key() == Qt::Key_Escape && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier))) {
        e->accept();
        Q_EMIT finished(true);
        return;
    }
    if ((e->modifiers() & ~Qt::KeypadModifier) == Qt::ControlModifier) {
        switch (e->key()) {
        case Qt::Key_B: toggleBold(); e->accept(); return;
        case Qt::Key_I: toggleItalic(); e->accept(); return;
        case Qt::Key_U: toggleUnderline(); e->accept(); return;
        case Qt::Key_E: setAlign(Qt::AlignHCenter); e->accept(); return;
        case Qt::Key_L: setAlign(Qt::AlignLeft); e->accept(); return;
        case Qt::Key_R: setAlign(Qt::AlignRight); e->accept(); return;
        case Qt::Key_J: setAlign(Qt::AlignJustify); e->accept(); return;
        case Qt::Key_BracketRight: growFont(1); e->accept(); return;
        case Qt::Key_BracketLeft: growFont(-1); e->accept(); return;
        default: break;
        }
    }
    QTextEdit::keyPressEvent(e);
}

} // namespace jp

namespace jp {

namespace {

// The font a list item's marker is set in (the first run of its words, else the paragraph's mark), as the editor draws it.
QFont markerFontOf(const QTextBlock &block)
{
    QTextCharFormat cf = block.charFormat();
    if (const QTextBlock::iterator it = block.begin(); !it.atEnd()) cf = it.fragment().charFormat();
    return cf.font();
}

QString plainMarkerText(const QTextBlock &block)
{
    QTextList *list = block.textList();
    if (!list) return QString();
    switch (list->format().style()) {
    case QTextListFormat::ListDisc:
    case QTextListFormat::ListCircle:
    case QTextListFormat::ListSquare:
    case QTextListFormat::ListStyleUndefined: return QString();
    default: return list->itemText(block);
    }
}

} // namespace

// The marker's own box: the editor puts a plain marker (the number, or a bullet a third of a line high) one space left of the words' first line.
static QRectF plainMarker(const QTextBlock &block, const QPointF &origin, const QTextLine &line)
{
    const QFontMetricsF fm(markerFontOf(block));
    const QString text = plainMarkerText(block);
    const double width = text.isEmpty() ? fm.lineSpacing() / 3 : fm.horizontalAdvance(text);
    const double height = text.isEmpty() ? width : fm.height();
    const double right = origin.x() + line.naturalTextRect().left() - fm.horizontalAdvance(QLatin1Char(' '));
    return QRectF(right - width, origin.y() + line.y() + (fm.height() - height) / 2, width, height);
}

QRectF ShapeTextEdit::markerRect(const QTextBlock &block) const
{
    if (!m_story || m_own || !block.isValid() || !block.textList() || !block.layout() || block.layout()->lineCount() == 0 || block.textDirection() == Qt::RightToLeft) return QRectF();
    const QPointF origin = block.layout()->position() - QPointF(horizontalScrollBar()->value(), verticalScrollBar()->value());
    const QTextLine line = block.layout()->lineAt(0);
    QRectF r = plainMarker(block, origin, line);
    QTextCharFormat look;
    QString label;
    if (m_numbers.markerLook && m_numbers.markerLook(block, &look, &label)) {
        QFont f = look.font();
        if (look.fontPointSize() > 0) f.setPointSizeF(look.fontPointSize() * m_look.zoom);
        else f = markerFontOf(block);
        const QFontMetricsF fm(f);
        const double right = origin.x() + line.naturalTextRect().left() - fm.horizontalAdvance(QLatin1Char(' '));
        r = r.united(QRectF(right - fm.horizontalAdvance(label), origin.y() + line.y(), fm.horizontalAdvance(label), std::max(fm.height(), line.height())));
    }
    return r;
}

void ShapeTextEdit::paintEvent(QPaintEvent *e)
{
    QTextEdit::paintEvent(e);
    if (!m_story || m_own || (!m_numbers.markerLook && !m_numbers.picked)) return;
    QPainter p(viewport());
    const QRect clip = e->rect();
    for (QTextBlock b = m_story->begin(); b.isValid(); b = b.next()) {
        if (!b.textList() || !b.layout() || b.layout()->lineCount() == 0) continue;
        const QRectF all = markerRect(b);
        if (!all.isValid() || !all.intersects(QRectF(clip).adjusted(-4, -4, 4, 4))) continue;
        QTextCharFormat look;
        QString label;
        QRectF shown = all;
        if (m_numbers.markerLook && m_numbers.markerLook(b, &look, &label)) {
            // (The marker has a look of its own: the plain one is covered, and the numbers are drawn in that look, ending where the plain one did.)
            const QPointF origin = b.layout()->position() - QPointF(horizontalScrollBar()->value(), verticalScrollBar()->value());
            const QTextLine line = b.layout()->lineAt(0);
            p.fillRect(plainMarker(b, origin, line).adjusted(-1, -1, 1, 1), Qt::white);
            QFont f = look.font();
            if (look.fontPointSize() > 0) f.setPointSizeF(look.fontPointSize() * m_look.zoom);
            else f = markerFontOf(b);
            const QFontMetricsF fm(f);
            const double right = origin.x() + line.naturalTextRect().left() - fm.horizontalAdvance(QLatin1Char(' '));
            p.setFont(f);
            p.setPen(look.hasProperty(QTextFormat::ForegroundBrush) ? look.foreground().color() : (m_look.textColor.isValid() ? m_look.textColor : QColor(Qt::black)));
            p.drawText(QPointF(right - fm.horizontalAdvance(label), origin.y() + line.y() + line.ascent()), label);
            shown = QRectF(right - fm.horizontalAdvance(label), origin.y() + line.y(), fm.horizontalAdvance(label), std::max(fm.height(), line.height()));
        }
        if (m_numbers.picked && m_numbers.picked(b)) {
            QColor c = palette().color(QPalette::Highlight);
            p.setPen(c);
            c.setAlpha(70);
            p.setBrush(c);
            p.drawRect(shown.adjusted(-2, -1, 2, 1));
        }
    }
}

void ShapeTextEdit::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && m_story && !m_own && (m_numbers.pick || m_numbers.anyPicked)) {
        if (m_numbers.pick && !(e->modifiers() & Qt::ShiftModifier)) {
            const QTextBlock hit = cursorForPosition(e->position().toPoint()).block();
            const QRectF r = markerRect(hit);
            if (r.isValid() && r.adjusted(-1, 0, 1, 0).contains(e->position())) {
                m_numbers.pick(hit);
                e->accept();
                return;
            }
        }
        if (m_numbers.anyPicked && m_numbers.release && m_numbers.anyPicked()) m_numbers.release();   // (a click in the words lets picked numbers go, and is a click as before)
    }
    QTextEdit::mousePressEvent(e);
}

} // namespace jp
