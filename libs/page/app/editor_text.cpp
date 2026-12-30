// Text formatting commands. When editing text they apply to the selection
// (or the word at the cursor); when text boxes are selected but not being
// edited they apply to all of their text.

#include "app/editor.h"
#include "app/autocorrectconfig.h"
#include "app/settings.h"
#include "app/shapetextedit.h"

#include "core/texteffects.h"
#include "text/autocorrect.h"
#include "text/mergeformat.h"
#include "text/textprops.h"
#include "app/plaintext.h"

#include <QKeyEvent>
#include <QLabel>
#include <QRegularExpression>
#include <QTextBoundaryFinder>
#include <QStatusBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>
#include <algorithm>

namespace jp {

QVector<QTextCursor> Editor::formatTargets() const
{
    QVector<QTextCursor> out;
    if (isEditingText()) {
        out << m_cursor;
        return out;
    }
    QSet<QString> seen;
    auto addStory = [&](const QString &sid) {
        if (sid.isEmpty() || seen.contains(sid)) return;
        seen.insert(sid);
        if (QTextDocument *d = m_doc->storyDoc(sid)) {
            QTextCursor c(d);
            c.select(QTextCursor::Document);
            out << c;
        }
    };
    std::function<void(Item *)> visit = [&](Item *it) {
        switch (it->type()) {
        case ItemType::Text: addStory(static_cast<TextItem *>(it)->storyId); break;
        case ItemType::Shape: addStory(static_cast<ShapeItem *>(it)->storyId); break;
        case ItemType::Table: {
            // Selected cells: just their text; otherwise all of the table's.
            auto *t = static_cast<TableItem *>(it);
            const CellBlock b = cellBlock();
            for (int r = 0; r < t->rows; ++r)
                for (int c = 0; c < t->cols; ++c)
                    if (b.itemId != t->id || b.range.contains(r, c)) {
                        addStory(t->cell(r, c).storyId);
                        addStory(t->cell(r, c).storyId2);
                    }
            break;
        }
        case ItemType::Group: for (const auto &c : static_cast<GroupItem *>(it)->children) visit(c.get()); break;
        default: break;
        }
    };
    for (Item *it : selectedItems()) visit(it);
    return out;
}

QTextCharFormat Editor::currentCharFormat() const
{
    if (numbersPicked()) return numbersLook();   // (the numbers picked out are what the Font and Size boxes show)
    if (isEditingText()) {
        QTextCursor c = m_cursor;
        if (c.hasSelection() && c.position() > c.anchor()) {
            // Format of the first selected character.
            QTextCursor f(c.document());
            f.setPosition(c.selectionStart() + 1);
            return f.charFormat();
        }
        return c.charFormat();
    }
    const auto t = formatTargets();
    if (t.isEmpty()) return QTextCharFormat();
    QTextCursor f(t.first().document());
    f.setPosition(std::min(1, t.first().document()->characterCount() - 1));
    return f.charFormat();
}

QTextBlockFormat Editor::currentBlockFormat() const
{
    if (isEditingText()) return m_cursor.blockFormat();
    const auto t = formatTargets();
    return t.isEmpty() ? QTextBlockFormat() : t.first().document()->begin().blockFormat();
}

QString Editor::currentStyleName() const { return currentBlockFormat().stringProperty(tp::StyleName); }

// A caret inside a word, or right before it, takes the word; one right after it sets only what is typed next.
static void selectWordIfCollapsed(QTextCursor &c)
{
    if (c.hasSelection()) return;
    QTextCursor w = c;
    w.select(QTextCursor::WordUnderCursor);
    if (w.hasSelection() && !w.selectedText().trimmed().isEmpty() && c.position() < w.selectionEnd()) c = w;
}

// Text formatted by hand tells which properties were: a change to its style does not reach those. These mark them in a range of runs (and the paragraphs' own
// character formats), or in a range of paragraphs.
static void markDirectChars(QTextCursor c, const QTextCharFormat &what)
{
    QTextDocument *d = c.document();
    const int s = c.selectionStart(), e = c.selectionEnd();
    for (QTextBlock b = d->findBlock(s); b.isValid() && (b.position() < e || b.position() == s); b = b.next()) {
        struct Run {
            int at, len;
            QTextCharFormat f;
        };
        QVector<Run> runs;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            const int fs = std::max(s, fr.position()), fe = std::min(e, fr.position() + fr.length());
            if (fs >= fe) continue;
            QTextCharFormat cf = fr.charFormat();
            if (tp::addDirect(cf, what)) runs.append({fs, fe - fs, cf});
        }
        for (const Run &r : runs) {
            QTextCursor fc(d);
            fc.setPosition(r.at);
            fc.setPosition(r.at + r.len, QTextCursor::KeepAnchor);
            fc.setCharFormat(r.f);
        }
        QTextCharFormat bcf = b.charFormat();
        QTextCharFormat mine;   // (the properties the paragraph's own character format took)
        const QMap<int, QVariant> props = what.properties();
        for (auto it = props.cbegin(); it != props.cend(); ++it)
            if (bcf.hasProperty(it.key())) mine.setProperty(it.key(), it.value());
        if (tp::addDirect(bcf, mine)) QTextCursor(b).setBlockCharFormat(bcf);
    }
}

static void markDirectBlocks(QTextCursor c, const QTextBlockFormat &what)
{
    QTextDocument *d = c.document();
    const int s = c.selectionStart(), e = c.selectionEnd();
    for (QTextBlock b = d->findBlock(s); b.isValid() && b.position() <= e; b = b.next()) {
        QTextBlockFormat bf = b.blockFormat();
        if (tp::addDirect(bf, what)) QTextCursor(b).setBlockFormat(bf);
    }
}

// A paragraph's format set by hand: what it changes is its own.
static void setBlockDirect(QTextBlock b, QTextBlockFormat bf)
{
    tp::addDirectDiff(bf, b.blockFormat());
    QTextCursor(b).setBlockFormat(bf);
}

void Editor::mergeCharFormat(const QTextCharFormat &f, const QString &label)
{
    if (charFormatHook && charFormatHook(f, label)) return;
    if (changeNumbers(f, label)) return;
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(label);
    if (isEditingText()) {
        QTextCursor c = m_cursor;
        selectWordIfCollapsed(c);
        // (A selection that ends where a paragraph starts holds the mark before it; the mark's format in the text is the next paragraph's own, so that one is left out.)
        auto withoutNextMark = [](QTextCursor t) {
            if (t.hasSelection() && t.selectionEnd() > t.selectionStart() && t.document()->findBlock(t.selectionEnd()).position() == t.selectionEnd()) {
                const int s = t.selectionStart(), e = t.selectionEnd();
                t.setPosition(s);
                t.setPosition(e - 1, QTextCursor::KeepAnchor);
            }
            return t;
        };
        if (c.hasSelection()) withoutNextMark(c).mergeCharFormat(f);
        if (m_cursor.hasSelection()) withoutNextMark(m_cursor).mergeCharFormat(f);   // also affects text typed next
        else m_cursor.mergeCharFormat(f);
        if (!c.hasSelection() || c.selectionStart() == c.block().position()) c.mergeBlockCharFormat(f);
        // (A paragraph whose mark is selected takes the format itself: the format of the mark in the text is the next paragraph's own.)
        if (c.hasSelection())
            for (QTextBlock b = c.document()->findBlock(c.selectionStart()); b.isValid() && b.position() + b.length() <= c.selectionEnd(); b = b.next())
                if (b.position() >= c.selectionStart()) QTextCursor(b).mergeBlockCharFormat(f);
        if (c.hasSelection()) markDirectChars(c, f);
        if (!m_cursor.hasSelection()) {
            QTextCharFormat typed = m_cursor.charFormat();
            if (tp::addDirect(typed, f)) m_cursor.setCharFormat(typed);
        }
    } else {
        for (QTextCursor &c : targets) {
            c.mergeCharFormat(f);
            c.mergeBlockCharFormat(f);
            markDirectChars(c, f);
        }
    }
    endChange();
    textCursorChanged();
}

void Editor::mergeBlockFormat(const QTextBlockFormat &f, const QString &label)
{
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(label);
    for (QTextCursor &c : targets) {
        c.mergeBlockFormat(f);
        markDirectBlocks(c, f);
    }
    if (isEditingText()) {
        m_cursor.mergeBlockFormat(f);
        markDirectBlocks(m_cursor, f);
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::setCharProperty(int prop, const QVariant &v, const QString &label)
{
    QTextCharFormat f;
    f.setProperty(prop, v);
    mergeCharFormat(f, label);
}

void Editor::clearCharProperty(int prop, const QString &label)
{
    if (numbersPicked()) {
        const bool family = prop == QTextFormat::FontFamilies || prop == QTextFormat::FontFamily, size = prop == QTextFormat::FontPointSize, color = prop == tp::ColorRefP;
        if (family || size || color) {
            changeNumberProps([&](QTextListFormat &lf) { lf.clearProperty(family ? tp::BulletFont : size ? tp::BulletSize : tp::BulletColor); }, label);
            return;
        }
        releaseNumbers();
    }
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(label);
    for (QTextCursor c : targets) {
        if (isEditingText()) selectWordIfCollapsed(c);
        // Walk fragments in the selection and remove the property.
        const int s = c.selectionStart(), e = c.selectionEnd();
        QTextDocument *d = c.document();
        for (QTextBlock b = d->findBlock(s); b.isValid() && b.position() <= e; b = b.next()) {
            struct Run { int from, to; QTextCharFormat cf; };
            QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                const int fs = std::max(s, fr.position()), fe = std::min(e, fr.position() + fr.length());
                if (fs >= fe) continue;
                QTextCharFormat cf = fr.charFormat();
                cf.clearProperty(prop);
                tp::removeDirect(cf, {prop});
                runs.append({fs, fe, cf});
            }
            for (const Run &r : runs) {
                QTextCursor fc(d);
                fc.setPosition(r.from);
                fc.setPosition(r.to, QTextCursor::KeepAnchor);
                fc.setCharFormat(r.cf);
            }
            QTextCursor bc(b);
            QTextCharFormat bcf = b.charFormat();
            bcf.clearProperty(prop);
            tp::removeDirect(bcf, {prop});
            bc.setBlockCharFormat(bcf);
        }
    }
    if (isEditingText()) {
        QTextCharFormat cf = m_cursor.charFormat();
        cf.clearProperty(prop);
        m_cursor.setCharFormat(cf);
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::editCharFormats(const std::function<void(QTextCharFormat &)> &change, const QString &label)
{
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(label);
    for (QTextCursor c : targets) {
        if (isEditingText()) selectWordIfCollapsed(c);
        const int s = c.selectionStart(), e = c.selectionEnd();
        QTextDocument *d = c.document();
        for (QTextBlock b = d->findBlock(s); b.isValid() && b.position() <= e; b = b.next()) {
            struct Run { int from, to; QTextCharFormat cf; };
            QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                const int fs = std::max(s, fr.position()), fe = std::min(e, fr.position() + fr.length());
                if (fs >= fe) continue;
                QTextCharFormat cf = fr.charFormat();
                const QTextCharFormat before = cf;
                change(cf);
                tp::addDirectDiff(cf, before);
                runs.append({fs, fe, cf});
            }
            for (const Run &r : runs) {
                QTextCursor fc(d);
                fc.setPosition(r.from);
                fc.setPosition(r.to, QTextCursor::KeepAnchor);
                fc.setCharFormat(r.cf);
            }
            QTextCursor bc(b);
            QTextCharFormat bcf = b.charFormat();
            const QTextCharFormat bcBefore = bcf;
            change(bcf);
            tp::addDirectDiff(bcf, bcBefore);
            bc.setBlockCharFormat(bcf);
        }
    }
    // (What is typed next, with no selection: a selection's runs are done, each by itself, and a cursor's format would set them all alike.)
    if (isEditingText() && !m_cursor.hasSelection()) {
        QTextCharFormat cf = m_cursor.charFormat();
        const QTextCharFormat before = cf;
        change(cf);
        tp::addDirectDiff(cf, before);
        m_cursor.setCharFormat(cf);
    }
    endChange();
    Q_EMIT textCursorChanged();
}

bool Editor::hasTextShadow(const QTextCharFormat &cf)
{
    const QString list = cf.stringProperty(tp::TextFx);
    return list.isEmpty() ? cf.boolProperty(tp::Shadow) : TextEffects::fromJson(list).outer.on;
}

void Editor::setTextShadow(bool on, const QString &label)
{
    editCharFormats([on](QTextCharFormat &cf) {
        const QString list = cf.stringProperty(tp::TextFx);
        TextEffects fx = list.isEmpty() ? TextEffects() : TextEffects::fromJson(list);
        if (on && !fx.outer.on) {
            fx.outer = defaultTextShadow().outer;
            fx.xml.clear();
            cf.setProperty(tp::TextFx, fx.toJson());
        } else if (!on && fx.outer.on) {
            // Off, in a list that says so (if nothing else is left in it): the shadow a style gives the run stays off too.
            fx.outer.on = false;
            fx.xml.clear();
            cf.setProperty(tp::TextFx, fx.any() ? fx.toJson() : TextEffects::noneJson());
        }
        cf.clearProperty(tp::Shadow);
    }, label);
}

void Editor::toggleBold()
{
    QTextCharFormat f;
    f.setFontWeight(currentCharFormat().fontWeight() >= QFont::DemiBold ? QFont::Normal : QFont::Bold);
    mergeCharFormat(f, tr("Bold"));
}

void Editor::toggleItalic()
{
    QTextCharFormat f;
    f.setFontItalic(!currentCharFormat().fontItalic());
    mergeCharFormat(f, tr("Italic"));
}

void Editor::toggleUnderline(QTextCharFormat::UnderlineStyle style, int kind)
{
    const QTextCharFormat cur = currentCharFormat();
    QTextCharFormat f;
    const bool on = cur.underlineStyle() != QTextCharFormat::NoUnderline && cur.underlineStyle() == style && cur.intProperty(tp::UnderlineKind) == kind;
    f.setUnderlineStyle(on ? QTextCharFormat::NoUnderline : style);
    f.setProperty(tp::UnderlineKind, on ? 0 : kind);
    mergeCharFormat(f, tr("Underline"));
}

void Editor::toggleStrike()
{
    QTextCharFormat f;
    f.setFontStrikeOut(!currentCharFormat().fontStrikeOut());
    mergeCharFormat(f, tr("Strikethrough"));
}

void Editor::toggleScript(bool super)
{
    const auto want = super ? QTextCharFormat::AlignSuperScript : QTextCharFormat::AlignSubScript;
    QTextCharFormat f;
    f.setVerticalAlignment(currentCharFormat().verticalAlignment() == want ? QTextCharFormat::AlignNormal : want);
    mergeCharFormat(f, super ? tr("Superscript") : tr("Subscript"));
}

void Editor::setFontFamily(const QString &family)
{
    QTextCharFormat f;
    if (family.startsWith(QLatin1String("+"))) {
        releaseNumbers();   // (a font that follows the theme is the words')
        // "+Heading" / "+Body": follow the font scheme.
        f.setProperty(tp::ThemeFont, family == QLatin1String("+Heading") ? QStringLiteral("major") : QStringLiteral("minor"));
        // (one step of Undo: the families go and the scheme's font comes)
        change(tr("Font"), [&] {
            clearCharProperty(QTextFormat::FontFamilies, tr("Font"));
            mergeCharFormat(f, tr("Font"));
        });
        return;
    }
    f.setFontFamilies(QStringList{family});
    mergeCharFormat(f, tr("Font"));
}

void Editor::setFontSize(double pt)
{
    if (pt <= 0) return;
    QTextCharFormat f;
    f.setFontPointSize(std::clamp(pt, 0.5, 999.0));
    mergeCharFormat(f, tr("Font Size"));
}

void Editor::growFont(int dir)
{
    if (numbersPicked()) {
        const QTextCharFormat look = numbersLook();
        const double next = nextFontSize(look.hasProperty(QTextFormat::FontPointSize) ? look.fontPointSize() : 11, dir);
        changeNumberProps([&](QTextListFormat &lf) { lf.setProperty(tp::BulletSize, next); }, dir > 0 ? tr("Grow Font") : tr("Shrink Font"));
        return;
    }
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(dir > 0 ? tr("Grow Font") : tr("Shrink Font"));
    for (QTextCursor c : targets) {
        if (isEditingText()) selectWordIfCollapsed(c);
        const int s = c.selectionStart(), e = c.selectionEnd();
        QTextDocument *d = c.document();
        for (QTextBlock b = d->findBlock(s); b.isValid() && b.position() <= e; b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                const int fs = std::max(s, fr.position()), fe = std::min(e, fr.position() + fr.length());
                if (fs >= fe) continue;
                const double cur = fr.charFormat().hasProperty(QTextFormat::FontPointSize) ? fr.charFormat().fontPointSize() : 11;
                const double next = nextFontSize(cur, dir);
                QTextCursor fc(d);
                fc.setPosition(fs);
                fc.setPosition(fe, QTextCursor::KeepAnchor);
                QTextCharFormat f;
                f.setFontPointSize(next);
                fc.mergeCharFormat(f);
                markDirectChars(fc, f);
            }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::clearFormatting()
{
    if (numbersPicked()) {
        // (The numbers' own look goes, and they are the words' again.)
        changeNumberProps([](QTextListFormat &lf) { lf.clearProperty(tp::BulletFont); lf.clearProperty(tp::BulletSize); lf.clearProperty(tp::BulletColor); }, tr("Clear All Formatting"));
        return;
    }
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(tr("Clear All Formatting"));
    for (QTextCursor c : targets) {
        if (isEditingText() && !c.hasSelection()) c.select(QTextCursor::BlockUnderCursor);
        const int s = c.selectionStart(), e = c.selectionEnd();
        QTextDocument *d = c.document();
        for (QTextBlock b = d->findBlock(s); b.isValid() && b.position() <= e; b = b.next()) {
            const QString st = b.blockFormat().stringProperty(tp::StyleName);
            const TextStyle ts = m_doc->resolvedStyle(st.isEmpty() ? QStringLiteral("Normal") : st);   // (with what its bases set)
            QTextCharFormat base = ts.chr;
            QTextCursor bc(d);
            bc.setPosition(std::max(s, b.position()));
            bc.setPosition(std::min(e, b.position() + b.length() - 1), QTextCursor::KeepAnchor);
            QTextCharFormat keepFields;
            // Keep fields working.
            struct Run { int from, to; QTextCharFormat cf; };
            QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                const int fs = std::max(bc.selectionStart(), fr.position()), fe = std::min(bc.selectionEnd(), fr.position() + fr.length());
                if (fs >= fe) continue;
                QTextCharFormat nf = base;
                const QString field = fr.charFormat().stringProperty(tp::Field);
                if (!field.isEmpty()) nf.setProperty(tp::Field, field);
                runs.append({fs, fe, nf});
            }
            for (const Run &r : runs) {
                QTextCursor fc(d);
                fc.setPosition(r.from);
                fc.setPosition(r.to, QTextCursor::KeepAnchor);
                fc.setCharFormat(r.cf);
            }
        }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::setTextColor(const ColorRef &c)
{
    if (c.isNone()) { clearCharProperty(tp::ColorRefP, tr("Font Color")); return; }
    QTextCharFormat f;
    f.setProperty(tp::ColorRefP, c.toString());
    f.setProperty(tp::TextFill, QString());   // a solid color replaces a gradient fill
    f.clearForeground();
    mergeCharFormat(f, tr("Font Color"));
}

void Editor::setTextHighlight(const ColorRef &c)
{
    QTextCharFormat f;
    if (!c.isNone()) f.setProperty(tp::HighlightRefP, c.toString());
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    // The words only: a paragraph's own character format (the mark at its end) is not given the color, or a file that keeps it by paragraph would show it on every word.
    beginChange(tr("Text Highlight Color"));
    for (QTextCursor &t : targets) {
        if (!t.hasSelection()) continue;
        if (!c.isNone()) {
            t.mergeCharFormat(f);
            markDirectChars(t, f);
            continue;
        }
        // Off: the runs are listed first, then changed (changing one while walking the list would move it).
        QVector<QPair<int, int>> runs;
        QVector<int> marks;   // paragraphs whose own format carries the color (files saved before the words-only rule)
        for (QTextBlock b = t.document()->findBlock(t.selectionStart()); b.isValid() && b.position() < t.selectionEnd(); b = b.next()) {
            if (b.charFormat().hasProperty(tp::HighlightRefP)) marks << b.position();
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                const int from = std::max(t.selectionStart(), fr.position()), to = std::min(t.selectionEnd(), fr.position() + fr.length());
                if (from < to && fr.charFormat().hasProperty(tp::HighlightRefP)) runs << qMakePair(from, to);
            }
        }
        for (const int pos : std::as_const(marks)) {
            QTextCursor bc(t.document());
            bc.setPosition(pos);
            QTextCharFormat bf = bc.blockCharFormat();
            bf.clearProperty(tp::HighlightRefP);
            tp::removeDirect(bf, {tp::HighlightRefP});
            bc.setBlockCharFormat(bf);
        }
        for (const auto &r : std::as_const(runs)) {
            QTextCursor fc(t.document());
            fc.setPosition(r.first);
            fc.setPosition(r.second, QTextCursor::KeepAnchor);
            QTextCharFormat cf = fc.charFormat();
            cf.clearProperty(tp::HighlightRefP);
            tp::removeDirect(cf, {tp::HighlightRefP});
            fc.setCharFormat(cf);
        }
    }
    endChange();
    textCursorChanged();
}

void Editor::chooseHighlight(const ColorRef &c)
{
    if (!c.isNone()) m_lastHighlight = c;
    const bool selected = isEditingText() ? m_cursor.hasSelection() : !selectedItems().isEmpty();
    if (selected || c.isNone()) setTextHighlight(c);
    else armHighlighter(c);
}

void Editor::armHighlighter(const ColorRef &c)
{
    if (c.isNone()) return;
    m_lastHighlight = c;
    m_highlighterOn = true;
    Q_EMIT highlighterChanged();
}

void Editor::stopHighlighter()
{
    if (!m_highlighterOn) return;
    m_highlighterOn = false;
    Q_EMIT highlighterChanged();
}

void Editor::highlightSelectedText()
{
    if (m_highlighterOn && isEditingText() && m_cursor.hasSelection()) setTextHighlight(m_lastHighlight);
}

void Editor::changeCase(int mode)
{
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(tr("Change Case"));
    for (QTextCursor c : targets) {
        if (isEditingText()) selectWordIfCollapsed(c);
        const int s = c.selectionStart(), e = c.selectionEnd();
        QTextDocument *d = c.document();
        bool newSentence = true;
        // Replace character by character to keep formatting.
        for (int pos = s; pos < e; ++pos) {
            const QChar ch = d->characterAt(pos);
            if (ch == QChar::ObjectReplacementCharacter) continue;
            QChar out = ch;
            switch (mode) {
            case 0: out = newSentence ? ch.toUpper() : ch.toLower(); break;
            case 1: out = ch.toLower(); break;
            case 2: out = ch.toUpper(); break;
            case 3: {
                const QChar prev = pos > 0 ? d->characterAt(pos - 1) : QChar(' ');
                out = (prev.isSpace() || prev == QChar::ParagraphSeparator || pos == s && !prev.isLetter()) ? ch.toUpper() : ch.toLower();
                break;
            }
            case 4: out = ch.isUpper() ? ch.toLower() : ch.toUpper(); break;
            }
            if (ch.isLetter()) newSentence = false;
            if (ch == '.' || ch == '!' || ch == '?' || ch == QChar::ParagraphSeparator) newSentence = true;
            if (out != ch) {
                QTextCursor fc(d);
                fc.setPosition(pos);
                fc.setPosition(pos + 1, QTextCursor::KeepAnchor);
                const QTextCharFormat cf = fc.charFormat();
                fc.insertText(QString(out), cf);
            }
        }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::setAlignment(Qt::Alignment a)
{
    QTextBlockFormat f;
    f.setAlignment(a);
    f.setProperty(tp::Distribute, false);
    mergeBlockFormat(f, tr("Alignment"));
}

void Editor::setDirection(Qt::LayoutDirection d)
{
    QTextBlockFormat f;
    f.setLayoutDirection(d);
    const Qt::Alignment al = currentBlockFormat().alignment() & Qt::AlignHorizontal_Mask;
    if (d == Qt::RightToLeft && (al == 0 || al == Qt::AlignLeft || al == Qt::AlignLeading)) f.setAlignment(Qt::AlignRight);
    if (d == Qt::LeftToRight && (al == Qt::AlignRight || al == Qt::AlignTrailing)) f.setAlignment(Qt::AlignLeft);
    mergeBlockFormat(f, tr("Text Direction"));
}

void Editor::setLineSpacing(int type, double value)
{
    QTextBlockFormat f;
    f.setLineHeight(value, type);
    mergeBlockFormat(f, tr("Line Spacing"));
}

void Editor::setParagraphSpacing(double before, double after)
{
    QTextBlockFormat f;
    if (before >= 0) f.setTopMargin(before);
    if (after >= 0) f.setBottomMargin(after);
    mergeBlockFormat(f, tr("Paragraph Spacing"));
}

namespace {

// Whether two list formats look the same at a level (the bullet or the numbering, not where it starts).
bool sameListLook(const QTextListFormat &a, const QTextListFormat &b)
{
    return a.style() == b.style() && a.numberPrefix() == b.numberPrefix() && a.numberSuffix() == b.numberSuffix() && a.stringProperty(tp::BulletChar) == b.stringProperty(tp::BulletChar) &&
           a.stringProperty(tp::BulletFont) == b.stringProperty(tp::BulletFont) && a.intProperty(tp::ListLevel) == b.intProperty(tp::ListLevel);
}

// Puts the paragraph in the list of this look at this level: the list just above at that level when it looks the same (so the numbers go on), else a new one.
void putInList(QTextBlock b, QTextListFormat lf, int level)
{
    lf.setIndent(0);
    lf.setProperty(tp::ListLevel, level);
    QTextList *join = nullptr;
    for (QTextBlock p = b.previous(); p.isValid(); p = p.previous()) {
        QTextList *pl = p.textList();
        if (!pl) break;
        const int pv = pl->format().intProperty(tp::ListLevel);
        if (pv == level && sameListLook(pl->format(), lf)) {
            join = pl;
            break;
        }
        if (pv < level || pv == level) break;   // a shallower item, or another look at this level: a new list
    }
    if (QTextList *old = b.textList()) old->remove(b);
    if (join) join->add(b);
    else QTextCursor(b).createList(lf);
}

} // namespace

void Editor::setListFormat(const QTextListFormat &look, double indent)
{
    if (listHook && listHook(&look)) return;
    setMultilevelList({look}, indent);
}

void Editor::setMultilevelList(const QVector<QTextListFormat> &levels, double indent)
{
    if (levels.isEmpty()) return;
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(levels.size() > 1 ? tr("Multilevel List") : levels.first().style() == QTextListFormat::ListDisc || levels.first().hasProperty(tp::BulletChar) ? tr("Bullets") : tr("Numbering"));
    for (QTextCursor c : targets) {
        QTextDocument *d = c.document();
        QTextBlock first = d->findBlock(c.selectionStart()), last = d->findBlock(c.selectionEnd());
        for (QTextBlock b = first; b.isValid(); b = b.next()) {
            const QTextList *was = b.textList();
            const int level = was ? std::clamp(was->format().intProperty(tp::ListLevel), 0, 8) : 0;
            if (!was) {
                QTextBlockFormat bf = b.blockFormat();
                bf.setLeftMargin(indent >= 0 ? indent : std::max(bf.leftMargin(), 18.0));
                bf.setTextIndent(indent >= 0 ? -indent : -18);
                bf.setIndent(0);
                setBlockDirect(b, bf);
            }
            putInList(b, levels.at(std::min(level, int(levels.size()) - 1)), level);
            if (b == last) break;
        }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

// An indent moved by a step: a larger one grows by it; a smaller one shrinks toward 0 and stops there,
// so a negative (hanging) indent is not thrown to 0 and its hang lost by a step that should only reduce it.
static double steppedIndent(double indent, double step)
{
    if (step >= 0) return indent + step;
    return indent > 0 ? std::max(0.0, indent + step) : std::min(0.0, indent - step);
}

void Editor::setListLevel(int level)
{
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(tr("Change List Level"));
    for (QTextCursor c : targets) {
        QTextDocument *d = c.document();
        QTextBlock first = d->findBlock(c.selectionStart()), last = d->findBlock(c.selectionEnd());
        for (QTextBlock b = first; b.isValid(); b = b.next()) {
            if (QTextList *l = b.textList()) {
                const int was = l->format().intProperty(tp::ListLevel), to = std::clamp(level, 0, 8);
                if (was != to) {
                    QTextBlockFormat bf = b.blockFormat();
                    bf.setLeftMargin(steppedIndent(bf.leftMargin(), (to - was) * 18.0));
                    QTextListFormat lf = l->format();
                    lf.setProperty(tp::ListLevel, to);
                    lf.setStart(1);
                    setBlockDirect(b, bf);
                    putInList(b, lf, to);
                }
            }
            if (b == last) break;
        }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::changeIndent(int dir)
{
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(dir > 0 ? tr("Increase Indent") : tr("Decrease Indent"));
    for (QTextCursor c : targets) {
        QTextDocument *d = c.document();
        for (QTextBlock b = d->findBlock(c.selectionStart()); b.isValid() && b.position() <= c.selectionEnd(); b = b.next()) {
            QTextBlockFormat bf = b.blockFormat();
            bf.setLeftMargin(steppedIndent(bf.leftMargin(), dir * 18.0));
            setBlockDirect(b, bf);
            // A list item moves a level in or out: into the list of that level
            // just above it (so its numbers go on), or a new one, numbered
            // 1. a. i. or bulleted • ◦ ▪ by level.
            QTextList *l = b.textList();
            if (!l) continue;
            const QTextListFormat lf = l->format();
            const int level = lf.intProperty(tp::ListLevel), to = std::clamp(level + dir, 0, 8);
            if (to == level) continue;
            QTextList *join = nullptr;
            for (QTextBlock p = b.previous(); p.isValid(); p = p.previous()) {
                QTextList *pl = p.textList();
                if (!pl) break;
                const int pv = pl->format().intProperty(tp::ListLevel);
                if (pv == to) { join = pl; break; }
                if (pv < to) break;   // a shallower item: this one starts a new list under it
            }
            l->remove(b);
            if (join) {
                join->add(b);
                continue;
            }
            QTextListFormat nf = lf;
            nf.setProperty(tp::ListLevel, to);
            nf.setStart(1);
            const bool bullets = lf.style() == QTextListFormat::ListDisc || lf.style() == QTextListFormat::ListCircle || lf.style() == QTextListFormat::ListSquare;
            if (bullets) {
                static const QTextListFormat::Style marks[] = {QTextListFormat::ListDisc, QTextListFormat::ListCircle, QTextListFormat::ListSquare};
                nf.setStyle(marks[to % 3]);
                nf.clearProperty(tp::BulletChar);   // the level's own mark
            } else {
                static const QTextListFormat::Style numbers[] = {QTextListFormat::ListDecimal, QTextListFormat::ListLowerAlpha, QTextListFormat::ListLowerRoman};
                static const int formats[] = {1, 2, 4};   // tp::NumberFormat: "1." "a." "i."
                nf.setStyle(numbers[to % 3]);
                nf.setProperty(tp::NumberFormat, formats[to % 3]);
                nf.setNumberPrefix(QString());
                nf.setNumberSuffix(QStringLiteral("."));
            }
            QTextCursor(b).createList(nf);
        }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::setList(int kind, int format, const QString &bullet, int start, double indent)
{
    if (listHook) {
        QTextListFormat probe;
        probe.setStyle(kind == 1 ? QTextListFormat::ListDisc : QTextListFormat::ListDecimal);
        if (kind == 1 && !bullet.isEmpty()) probe.setProperty(tp::BulletChar, bullet);
        if (listHook(kind == 0 ? nullptr : &probe)) return;
    }
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(kind == 0 ? tr("Remove List") : kind == 1 ? tr("Bullets") : tr("Numbering"));
    for (QTextCursor c : targets) {
        QTextDocument *d = c.document();
        QTextBlock first = d->findBlock(c.selectionStart()), last = d->findBlock(c.selectionEnd());
        if (kind == 0) {
            for (QTextBlock b = first; b.isValid(); b = b.next()) {
                if (QTextList *l = b.textList()) l->remove(b);
                QTextBlockFormat bf = b.blockFormat();
                bf.setIndent(0);
                bf.setTextIndent(0);
                bf.setLeftMargin(steppedIndent(bf.leftMargin(), -18));
                setBlockDirect(b, bf);
                if (b == last) break;
            }
            continue;
        }
        QTextListFormat lf;
        if (kind == 1) {
            lf.setStyle(QTextListFormat::ListDisc);
            if (!bullet.isEmpty()) lf.setProperty(tp::BulletChar, bullet);
        } else {
            static const QTextListFormat::Style styles[] = {QTextListFormat::ListDecimal, QTextListFormat::ListDecimal, QTextListFormat::ListLowerAlpha,
                                                           QTextListFormat::ListUpperAlpha, QTextListFormat::ListLowerRoman, QTextListFormat::ListUpperRoman,
                                                           QTextListFormat::ListDecimal, QTextListFormat::ListDecimal};
            lf.setStyle(styles[std::clamp(format, 0, 7)]);
            lf.setNumberSuffix(format == 6 || format == 7 ? QStringLiteral(")") : QStringLiteral("."));
            if (format == 7) lf.setNumberPrefix(QStringLiteral("("));
            lf.setStart(std::max(1, start));
            lf.setProperty(tp::NumberFormat, format);
        }
        lf.setIndent(0);
        QTextList *list = nullptr;
        for (QTextBlock b = first; b.isValid(); b = b.next()) {
            if (QTextList *old = b.textList()) old->remove(b);
            QTextBlockFormat bf = b.blockFormat();
            bf.setLeftMargin(indent >= 0 ? indent : std::max(bf.leftMargin(), 18.0));
            bf.setTextIndent(indent >= 0 ? -indent : -18);
            bf.setIndent(0);
            QTextCursor bc(b);
            bc.setBlockFormat(bf);
            if (!list) list = bc.createList(lf);
            else list->add(b);
            if (b == last) break;
        }
    }
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::applyStyle(const QString &name)
{
    const TextStyle resolved = m_doc->resolvedStyle(name);   // with what its base style sets
    const TextStyle *s = resolved.name.isEmpty() ? nullptr : &resolved;
    if (!s) return;
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(tr("Apply Style"));
    // A style applied takes the properties it gives out of what was set by hand.
    QSet<int> gives = tp::keysOf(s->chr);
    gives.insert(QTextFormat::FontFamilies);   // (a style with no font of its own puts the scheme font back)
    auto takeOver = [&](QTextCharFormat &f) { tp::removeDirect(f, gives); };
    for (QTextCursor c : targets) {
        if (s->charOnly) {
            if (isEditingText()) selectWordIfCollapsed(c);
            QTextCharFormat cf = s->chr;
            cf.setProperty(tp::CharStyle, name);   // (so a change to the style reaches the text)
            c.mergeCharFormat(cf);
            // (each run keeps what it was given by hand, less what the style sets)
            QTextDocument *d = c.document();
            struct Run { int from, to; QTextCharFormat cf; };
            QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
            for (QTextBlock b = d->findBlock(c.selectionStart()); b.isValid() && b.position() <= c.selectionEnd(); b = b.next())
                for (auto it = b.begin(); !it.atEnd(); ++it) {
                    const QTextFragment fr = it.fragment();
                    const int fs = std::max(c.selectionStart(), fr.position()), fe = std::min(c.selectionEnd(), fr.position() + fr.length());
                    QTextCharFormat ff = fr.charFormat();
                    if (fs >= fe || !tp::removeDirect(ff, gives)) continue;
                    runs.append({fs, fe, ff});
                }
            for (const Run &r : runs) {
                QTextCursor fc(d);
                fc.setPosition(r.from);
                fc.setPosition(r.to, QTextCursor::KeepAnchor);
                fc.setCharFormat(r.cf);
            }
            continue;
        }
        QTextDocument *d = c.document();
        const QSet<int> givesBlk = tp::keysOf(s->blk);
        for (QTextBlock b = d->findBlock(c.selectionStart()); b.isValid() && b.position() <= c.selectionEnd(); b = b.next()) {
            QTextCursor bc(b);
            QTextBlockFormat bf = b.blockFormat();
            tp::setProperties(bf, s->blk);
            bf.setProperty(tp::StyleName, name);
            tp::removeDirect(bf, givesBlk);
            bc.setBlockFormat(bf);
            bc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            QTextCharFormat cf = s->chr;
            cf.setProperty(tp::CharStyle, QString());
            bc.mergeCharFormat(cf);
            bc.mergeBlockCharFormat(cf);
            QTextCharFormat bcf = b.charFormat();
            takeOver(bcf);
            QTextCursor(b).setBlockCharFormat(bcf);
            // The runs: the style's look over theirs, the properties it sets no longer hand-set, and the scheme font where the style names none.
            struct Run { int from, to; QTextCharFormat cf; };
            QVector<Run> runs;   // (collected first: a changed format can merge neighboring fragments)
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                QTextCharFormat ff = fr.charFormat();
                if (!s->chr.hasProperty(QTextFormat::FontFamilies)) ff.clearProperty(QTextFormat::FontFamilies);
                takeOver(ff);
                runs.append({fr.position(), fr.position() + fr.length(), ff});
            }
            for (const Run &r : runs) {
                QTextCursor fc(d);
                fc.setPosition(r.from);
                fc.setPosition(r.to, QTextCursor::KeepAnchor);
                fc.setCharFormat(r.cf);
            }
        }
    }
    if (isEditingText()) m_cursor.setCharFormat(m_cursor.block().charFormat());
    endChange();
    Q_EMIT textCursorChanged();
}

void Editor::setDropCap(int lines, int chars, const QString &font)
{
    QTextBlockFormat f;
    f.setProperty(tp::DropCapLines, lines);
    f.setProperty(tp::DropCapChars, chars);
    if (!font.isEmpty()) f.setProperty(tp::DropCapFont, font);
    // Drop caps apply to the first paragraph of the selection only.
    if (isEditingText()) {
        beginChange(tr("Drop Cap"));
        m_cursor.mergeBlockFormat(f);
        markDirectBlocks(QTextCursor(m_cursor.block()), f);
        endChange();
        Q_EMIT textCursorChanged();
        return;
    }
    auto targets = formatTargets();
    if (targets.isEmpty()) return;
    beginChange(tr("Drop Cap"));
    for (QTextCursor c : targets) {
        QTextCursor first(c.document()->begin());
        first.mergeBlockFormat(f);
        markDirectBlocks(first, f);
    }
    endChange();
}

void Editor::insertText(const QString &t)
{
    if (!isEditingText()) return;
    if (!m_typing) {
        beginChange(tr("Typing"));
        m_typing = true;
    }
    keepFirstParagraphLook(m_cursor);
    if (emptyParagraphTypingHook && !m_cursor.hasSelection() && m_cursor.block().length() <= 1) emptyParagraphTypingHook(m_cursor);
    m_cursor.insertText(t);
    textEdited();
}

// The language that AutoCorrect and smart quotes follow in the text boxes: the one the program shows its words in.
QString typingLanguage()
{
    const QString ui = Settings::get().value("ui/language").toString();
    return !ui.isEmpty() ? ui : QLocale().language() == QLocale::C ? QStringLiteral("en-US") : QLocale().name();
}

void Editor::autoCorrectWord()
{
    if (!isEditingText() || m_cursor.hasSelection() || !Settings::get().value("proof/autocorrect", true).toBool()) return;
    const QTextBlock b = m_cursor.block();
    const int rel = m_cursor.position() - b.position();
    const auto fix = autotext::correctWord(b.text(), rel, Settings::get().value("proof/smartQuotes", true).toBool(), autoCorrectConfig(typingLanguage()));
    if (!fix) return;
    if (!m_typing) {
        beginChange(tr("Typing"));
        m_typing = true;
    }
    QTextCursor c = m_cursor;
    c.setPosition(b.position() + fix->from);
    c.setPosition(b.position() + rel, QTextCursor::KeepAnchor);
    c.insertText(fix->with, c.charFormat());
    m_cursor.setPosition(b.position() + fix->from + int(fix->with.size()));
    textEdited();
}

// AutoFormat as you type: "word--word" becomes an em dash, "word - word" an
// en dash, 1/2 1/4 3/4 become fractions, and 1st 2nd 3rd 4th get raised
// suffixes, when the word after ends.
void Editor::autoFormatWord()
{
    if (!isEditingText() || m_cursor.hasSelection() || !Settings::get().value("proof/autoformat", true).toBool()) return;
    const QTextBlock b = m_cursor.block();
    const QString text = b.text().left(m_cursor.position() - b.position());
    const auto fix = autotext::formatWord(text);
    if (!fix) return;
    if (!m_typing) {
        beginChange(tr("Typing"));
        m_typing = true;
    }
    QTextCursor c = m_cursor;
    c.setPosition(b.position() + fix->from);
    c.setPosition(b.position() + fix->to, QTextCursor::KeepAnchor);
    if (fix->superscript) {
        QTextCharFormat sup;
        sup.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
        c.mergeCharFormat(sup);
    } else {
        c.insertText(fix->with, c.charFormat());
    }
    textEdited();
    if (fix->superscript) {
        // Typing goes on in plain text.
        QTextCharFormat plain = m_cursor.charFormat();
        plain.setVerticalAlignment(QTextCharFormat::AlignNormal);
        m_cursor.setCharFormat(plain);
    } else if (fix->with.size() == 1 && fix->to - fix->from == 3) {
        m_cursor.setPosition(b.position() + fix->from + 1);
    }
}

// A web or email address just before the cursor, when a space ends it, becomes a link (one step of its own); what is typed next is not in the link.
void Editor::autoLinkWord()
{
    if (!isEditingText() || m_cursor.hasSelection() || !Settings::get().value("proof/autolink", true).toBool()) return;
    const QTextBlock b = m_cursor.block();
    const auto fix = autotext::linkWord(b.text().left(m_cursor.position() - b.position()));
    if (!fix) return;
    QTextCursor c = m_cursor;
    c.setPosition(b.position() + fix->from);
    c.setPosition(b.position() + fix->to, QTextCursor::KeepAnchor);
    if (c.charFormat().isAnchor()) return;
    flushTyping();
    beginChange(tr("Insert Hyperlink"));
    QTextCharFormat link;
    link.setAnchor(true);
    link.setAnchorHref(fix->with);
    c.mergeCharFormat(link);
    endChange();
    textEdited();
    // Typing goes on outside the link.
    QTextCharFormat plain = m_cursor.charFormat();
    plain.setAnchor(false);
    plain.setAnchorHref(QString());
    m_cursor.setCharFormat(plain);
}

// The keys that change the words of the text being edited, whatever is showing it (a text box on the canvas, the notes pane): Backspace, Delete, Enter, Tab in a list,
// and the letters. Not the keys that move the caret, which each view does by its own lines. False when the key is none of these.
void Editor::keepFirstParagraphLook(QTextCursor &c) const
{
    if (!editingStoryOnly() || !c.hasSelection()) return;
    const QTextBlock first = c.document()->findBlock(c.selectionStart()), last = c.document()->findBlock(c.selectionEnd());
    if (first == last) return;
    QTextCursor at(last);
    at.setBlockFormat(first.blockFormat());
    at.setBlockCharFormat(first.charFormat());
}

bool Editor::handleEditKey(const QKeyEvent *e)
{
    if (!isEditingText()) return false;
    const bool shift = e->modifiers() & Qt::ShiftModifier;
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    switch (e->key()) {
    case Qt::Key_Backspace:
        editText([&](QTextCursor &c) {
            if (c.hasSelection()) { keepFirstParagraphLook(c); c.removeSelectedText(); }
            else if (ctrl) { c.movePosition(QTextCursor::PreviousWord, QTextCursor::KeepAnchor); c.removeSelectedText(); }
            else {
                // Backspace at the start of a list item removes the bullet first.
                if (c.atBlockStart() && c.block().textList()) {
                    QTextBlock b = c.block();
                    b.textList()->remove(b);
                    QTextBlockFormat bf = b.blockFormat();
                    bf.setTextIndent(0);
                    tp::addDirectDiff(bf, b.blockFormat());
                    c.setBlockFormat(bf);
                } else c.deletePreviousChar();
            }
        });
        return true;
    case Qt::Key_Delete:
        editText([&](QTextCursor &c) {
            if (c.hasSelection()) { keepFirstParagraphLook(c); c.removeSelectedText(); }
            else if (ctrl) { c.movePosition(QTextCursor::NextWord, QTextCursor::KeepAnchor); c.removeSelectedText(); }
            else c.deleteChar();
        });
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        autoLinkWord();
        autoCorrectWord();   // a word ends here too
        autoFormatWord();
        editText([&](QTextCursor &c) {
            if (shift) { c.insertText(QString(QChar::LineSeparator)); return; }
            // An empty list item ends the list.
            if (c.block().textList() && c.block().text().isEmpty()) {
                QTextBlock b = c.block();
                b.textList()->remove(b);
                QTextBlockFormat bf = b.blockFormat();
                bf.setTextIndent(0);
                bf.setLeftMargin(std::max(0.0, bf.leftMargin() - 18));
                tp::addDirectDiff(bf, b.blockFormat());
                c.setBlockFormat(bf);
                return;
            }
            const QString style = c.blockFormat().stringProperty(tp::StyleName);
            const TextStyle *ts = doc()->style(style);
            const bool atEnd = c.atBlockEnd();
            QTextBlockFormat nbf = c.blockFormat();
            nbf.clearProperty(tp::DropCapLines);
            nbf.clearProperty(tp::StartInNextBox);
            QTextCharFormat ncf = c.charFormat();
            if (ts && atEnd && !ts->next.isEmpty() && ts->next != style) {
                if (doc()->style(ts->next)) {
                    // The next style as the style gives it (with what its bases set), over what this paragraph's own style gave it. What was set by hand stays.
                    const TextStyle was = doc()->resolvedStyle(style), nx = doc()->resolvedStyle(ts->next);
                    const QSet<int> direct = tp::directOf(nbf);
                    const QMap<int, QVariant> wasBlk = was.blk.properties(), nxBlk = nx.blk.properties();
                    for (auto k = wasBlk.cbegin(); k != wasBlk.cend(); ++k)
                        if (!direct.contains(k.key()) && !tp::isBookkeeping(k.key())) nbf.clearProperty(k.key());
                    for (auto k = nxBlk.cbegin(); k != nxBlk.cend(); ++k)
                        if (!direct.contains(k.key()) && !tp::isBookkeeping(k.key())) nbf.setProperty(k.key(), k.value());
                    nbf.setProperty(tp::StyleName, nx.name);
                    ncf = nx.chr;
                }
            }
            c.insertBlock(nbf, ncf);
            c.setCharFormat(ncf);
        });
        return true;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        {
            // Tab at the start of a list item (and Shift+Tab anywhere in one) moves it a level in or out, as a step of its own.
            const QTextCursor cur = cursor();
            const bool back = e->key() == Qt::Key_Backtab || shift;
            if (!cur.hasSelection() && (cur.block().textList() || (changeListLevelHook && hasLevelsHook && hasLevelsHook())) && (cur.atBlockStart() || back)) {
                if (changeListLevelHook) changeListLevelHook(back ? -1 : 1);
                else changeIndent(back ? -1 : 1);
                return true;
            }
        }
        insertText(QStringLiteral("\t"));
        return true;
    default: break;
    }
    const QString text = e->text();
    if (!text.isEmpty() && !ctrl && (text[0].isPrint() || text[0] == QChar(0x00A0))) {
        typeText(text);
        return true;
    }
    return false;
}

void Editor::typeText(const QString &t)
{
    if (!isEditingText()) return;
    QString s = t;
    // AutoFormat: "* " or "- " starts a bulleted list, "1. " or "1) " a
    // numbered one, at the start of a paragraph.
    if (!m_overtype && s == QLatin1String(" ") && !m_cursor.hasSelection() && !m_cursor.block().textList() && Settings::get().value("proof/autoformat", true).toBool()) {
        const QTextBlock b = m_cursor.block();
        const QString before = b.text().left(m_cursor.position() - b.position());
        const auto list = autotext::listStart(before);
        if (list) {
            flushTyping();
            beginChange(tr("AutoFormat List"));
            QTextCursor c = m_cursor;
            c.setPosition(b.position());
            c.setPosition(b.position() + list->length, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            m_cursor.setPosition(b.position());
            if (list->numbered) setList(2, list->paren ? 6 : 0, QString(), list->number);
            else setList(1);
            endChange();
            textEdited();
            return;
        }
    }
    // Smart quotes: opening after a space, an opening bracket or the start
    // of the paragraph; closing (and apostrophes) otherwise.
    if (!m_overtype && (s == QLatin1String("\"") || s == QLatin1String("'")) && Settings::get().value("proof/smartQuotes", true).toBool()) {
        const QTextBlock b = m_cursor.block();
        const int rel = m_cursor.selectionStart() - b.position();
        const QChar before = rel > 0 ? b.text().at(rel - 1) : QChar();
        s = autotext::smartQuote(s, before, typingLanguage());
    }
    // A word ends: fix it before going on.
    if (!m_overtype && s.size() == 1 && (s[0].isSpace() || QStringLiteral(".,;:!?").contains(s[0]))) {
        if (s[0].isSpace()) autoLinkWord();
        autoCorrectWord();
        autoFormatWord();
    }
    commitText(s);
}

// Overtype: each letter (a whole grapheme: a pair of UTF-16 units, or a letter with its accent) typed takes the place of one after the caret, as far as the paragraph goes, and never an
// object (a field, a picture): the typing goes before that. The typing is the same undo step as ever.
void Editor::commitText(const QString &t)
{
    if (!isEditingText()) return;
    if (m_overtype && !m_cursor.hasSelection() && !t.isEmpty()) {
        const QTextBlock b = m_cursor.block();
        const QString text = b.text();
        const int from = m_cursor.position() - b.position();
        int typed = 0;
        QTextBoundaryFinder in(QTextBoundaryFinder::Grapheme, t);
        while (in.toNextBoundary() >= 0) ++typed;
        int end = from;
        QTextBoundaryFinder after(QTextBoundaryFinder::Grapheme, text);
        after.setPosition(from);
        for (int i = 0; i < typed && end < text.size() && text[end] != QChar::ObjectReplacementCharacter; ++i) {
            const int next = after.toNextBoundary();
            if (next < 0) break;
            end = next;
        }
        if (end > from) m_cursor.setPosition(b.position() + end, QTextCursor::KeepAnchor);
    }
    insertText(t);
}

void Editor::setOvertype(bool on)
{
    if (m_overtype == on) return;
    m_overtype = on;
    Q_EMIT overtypeChanged();
}

bool Editor::handleInsertKey(const QKeyEvent *e)
{
    if (e->key() != Qt::Key_Insert || (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier))) return false;
    if (!Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool() || !isEditingText()) return false;
    setOvertype(!m_overtype);
    return true;
}

void Editor::syncOvertypeOption()
{
    if (!Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool()) m_overtype = false;
    Q_EMIT overtypeChanged();
}

QLabel *makeOvertypeIndicator(Editor *ed, QStatusBar *bar)
{
    auto *label = plainLabel(new QLabel(bar));
    label->setObjectName(QStringLiteral("overtypeMode"));
    label->setAccessibleName(QCoreApplication::translate("Editor", "Typing mode"));
    label->setContentsMargins(8, 0, 8, 0);
    label->setMinimumWidth(std::max(label->fontMetrics().horizontalAdvance(QCoreApplication::translate("Editor", "Overtype")), label->fontMetrics().horizontalAdvance(QCoreApplication::translate("Editor", "Insert"))) + 24);
    auto refresh = [ed, label] {
        const bool allowed = Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool();
        label->setVisible(allowed);
        label->setText(ed->overtype() ? QCoreApplication::translate("Editor", "Overtype") : QCoreApplication::translate("Editor", "Insert"));
    };
    QObject::connect(ed, &Editor::overtypeChanged, label, refresh);
    refresh();
    bar->addPermanentWidget(label);
    return label;
}

void Editor::editText(const std::function<void(QTextCursor &)> &fn)
{
    if (!isEditingText()) return;
    if (!m_typing) {
        beginChange(tr("Typing"));
        m_typing = true;
    }
    fn(m_cursor);
    textEdited();
}

void Editor::retargetText(const QString &itemId)
{
    if (!isEditingText() || itemId == m_text.itemId) return;
    m_text.itemId = itemId;
    m_sel = QStringList{itemId};
    Q_EMIT selectionChanged();
}

void Editor::insertField(const QString &code)
{
    if (!isEditingText()) return;
    beginChange(tr("Insert Field"));
    QTextCharFormat f = m_cursor.charFormat();
    f.setProperty(tp::Field, code);
    m_cursor.insertText(QString(QChar::ObjectReplacementCharacter), f);
    f.clearProperty(tp::Field);
    m_cursor.setCharFormat(f);
    endChange();
    textEdited();
}

namespace {

// The places of the merge fields' marks in the part of the story from `from` to `to` (or, with nothing there, the character just before and just after `at`). It walks the text's
// fragments, not its characters; `first` stops at the first mark found, and at most 1,000 places are given.
QVector<int> mergeFieldPlaces(QTextDocument *doc, int from, int to, int at, bool first = false)
{
    QVector<int> places;
    if (from >= to) {
        from = std::max(0, at - 1);
        to = std::min(at + 1, doc->characterCount() - 1);
    }
    for (QTextBlock b = doc->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            const int s = std::max(from, fr.position()), e = std::min(to, fr.position() + fr.length());
            if (s >= e || !fr.charFormat().stringProperty(tp::Field).startsWith(QLatin1String("merge:"))) continue;
            for (int p = s; p < e && places.size() < 1000; ++p) places << p;
            if (first || places.size() >= 1000) return places;
        }
    return places;
}

} // namespace

bool Editor::mergeFieldAtCaret() const
{
    return isEditingText() && !mergeFieldPlaces(m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd(), m_cursor.position(), true).isEmpty();
}

QString Editor::mergeFieldFormat(bool *mixed) const
{
    if (mixed) *mixed = false;
    if (!isEditingText()) return QString();
    QString format;
    bool first = true;
    for (int p : mergeFieldPlaces(m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd(), m_cursor.position())) {
        QTextCursor c(m_cursor.document());
        c.setPosition(p);
        c.setPosition(p + 1, QTextCursor::KeepAnchor);
        const QString f = splitMergeField(c.charFormat().stringProperty(tp::Field).mid(6)).format;
        if (first) format = f;
        else if (f != format && mixed) *mixed = true;
        first = false;
    }
    return format;
}

bool Editor::setMergeFieldFormat(const QString &format)
{
    if (!isEditingText() || (!format.isEmpty() && !isMergeFormat(format))) return false;
    const QVector<int> places = mergeFieldPlaces(m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd(), m_cursor.position());
    if (places.isEmpty()) return false;
    beginChange(tr("Format Merge Field"));
    for (int p : places) {
        QTextCursor c(m_cursor.document());
        c.setPosition(p);
        c.setPosition(p + 1, QTextCursor::KeepAnchor);
        QTextCharFormat f = c.charFormat();
        f.setProperty(tp::Field, QStringLiteral("merge:") + joinMergeField(splitMergeField(f.stringProperty(tp::Field).mid(6)).name, format));
        c.setCharFormat(f);
    }
    endChange();
    textEdited();
    return true;
}

void Editor::editTextAs(const QString &label, const std::function<void(QTextCursor &)> &fn)
{
    if (!isEditingText()) return;
    beginChange(label);
    fn(m_cursor);
    endChange();
    textEdited();
}

void Editor::insertTextBlock(const QString &text, const QString &label)
{
    if (!isEditingText()) return;
    beginChange(label);
    m_cursor.insertText(text);
    endChange();
    textEdited();
}

// ---------------- copying formatting ----------------
void Editor::copyFormatting()
{
    painterItem = QJsonObject();
    painterHasText = false;
    if (Item *it = single()) {
        const QJsonObject o = it->toJson();
        for (const char *k : {"fill", "stroke", "fx"})
            if (o.contains(k)) painterItem[k] = o[k];
        if (!o.contains("fill")) painterItem["fill"] = Fill().toJson();
        if (!o.contains("stroke")) painterItem["stroke"] = Stroke().toJson();
    }
    if (isEditingText() || (single() && single()->hasText())) {
        painterText = currentCharFormat();
        painterHasText = true;
    }
}

void Editor::applyCopiedFormatting(Item *it)
{
    const QJsonObject &f = painterItem;
    if (f.contains("fill")) it->fill = Fill::fromJson(f["fill"].toObject());
    if (f.contains("stroke")) it->stroke = Stroke::fromJson(f["stroke"].toObject());
    if (f.contains("fx")) {
        it->fx = Effects::fromJson(f["fx"].toObject());
        it->forgetKeptEffects();
    }
    if (!painterHasText) return;
    QString sid;
    if (it->type() == ItemType::Text) sid = m_doc->chainOf(it->id).value(0, static_cast<TextItem *>(it))->storyId;
    else if (it->type() == ItemType::Shape) sid = static_cast<ShapeItem *>(it)->storyId;
    if (QTextDocument *d = m_doc->storyDoc(sid)) {
        QTextCursor c(d);
        c.select(QTextCursor::Document);
        c.mergeCharFormat(painterText);
    }
}

void Editor::pasteFormattingTo(const QString &itemId)
{
    Item *it = m_doc->item(itemId);
    if (!it || !hasCopiedFormatting()) return;
    change(tr("Paste Formatting"), [&] { applyCopiedFormatting(it); });
}

void Editor::pasteFormatting()
{
    if (!hasCopiedFormatting()) return;
    if (isEditingText()) {
        if (painterHasText) mergeCharFormat(painterText, tr("Paste Formatting"));
        return;
    }
    const QVector<Item *> items = selectedItems();
    if (items.isEmpty()) return;
    change(tr("Paste Formatting"), [&] {
        for (Item *it : items) applyCopiedFormatting(it);
    });
}

} // namespace jp
