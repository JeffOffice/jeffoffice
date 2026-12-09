// The numbers of a list picked out by a click (JeffDeck and JeffPub share it): which they are, what they look like, and how a font, size, or color changes them.

#include "app/editor.h"

#include "app/shapetextedit.h"
#include "text/textprops.h"

#include <QSet>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>

namespace jp {

namespace {

int levelOf(const QTextList *list) { return std::clamp(list->format().intProperty(tp::ListLevel), 0, 8); }

} // namespace

QString Editor::numbersPickedNotice()
{
    return tr("The numbers of this list are selected. Choose a font, size, or color to change them. Press Escape to go back to the text.");
}

bool Editor::numbersPicked() const
{
    if (m_numberPick.storyId.isEmpty() || !isEditingText() || m_text.storyId != m_numberPick.storyId) return false;
    const QTextDocument *d = editDoc();
    if (!d) return false;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
        if (const QTextList *l = b.textList(); l && levelOf(l) == m_numberPick.level) return true;
    return false;
}

QVector<int> Editor::numberedParagraphs() const
{
    QVector<int> out;
    const QTextDocument *d = numbersPicked() ? editDoc() : nullptr;
    if (!d) return out;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
        if (const QTextList *l = b.textList(); l && levelOf(l) == m_numberPick.level) out << b.position();
    return out;
}

bool Editor::pickNumbers(const QString &itemId, int position, int row, int col, int half)
{
    if (m_readOnly || m_closed) return false;
    const bool there = isEditingText() && m_text.itemId == itemId && m_text.row == row && m_text.col == col && m_text.half == half;
    if (!there) beginTextEdit(itemId, position, row, col, half);
    QTextDocument *d = isEditingText() && m_text.itemId == itemId ? editDoc() : nullptr;
    if (!d) return false;
    const QTextBlock b = d->findBlock(std::clamp(position, 0, d->characterCount() - 1));
    const QTextList *list = b.textList();
    if (!list) return false;
    m_numberPick = NumberPick{itemId, m_text.storyId, levelOf(list)};
    // (The caret goes to the start of the item, and a move of it from there lets the numbers go.)
    m_cursor.setPosition(b.position());
    desiredX = -1;
    Q_EMIT textCursorChanged();
    Q_EMIT numbersPickChanged(true);
    Q_EMIT changed();
    Q_EMIT status(numbersPickedNotice());
    return true;
}

bool Editor::pickNumbersAtCaret()
{
    if (!isEditingText() || m_text.itemId.isEmpty() || m_cursor.hasSelection() || !m_cursor.block().textList()) {
        // (The command stays on, so the key says why it did nothing.)
        Q_EMIT status(tr("To select the numbers of a list, put the caret in a bullet or numbered line with no words selected, then choose Select Numbers."));
        return false;
    }
    return pickNumbers(m_text.itemId, m_cursor.position(), m_text.row, m_text.col, m_text.half);
}

void Editor::releaseNumbers()
{
    if (m_numberPick.storyId.isEmpty()) return;
    m_numberPick = NumberPick();
    Q_EMIT numbersPickChanged(false);
    Q_EMIT textCursorChanged();   // (the Font and Size boxes show the words' again)
    Q_EMIT changed();
}

QTextCharFormat Editor::numbersLook() const
{
    QTextCharFormat out;
    const QVector<int> at = numberedParagraphs();
    if (at.isEmpty()) return out;
    const QTextBlock b = editDoc()->findBlock(at.first());
    const QTextListFormat lf = b.textList()->format();
    QTextCharFormat words = b.charFormat();
    if (!b.begin().atEnd()) words = b.begin().fragment().charFormat();
    const QString family = lf.stringProperty(tp::BulletFont);
    if (!family.isEmpty()) out.setFontFamilies(QStringList{family});
    else if (words.hasProperty(QTextFormat::FontFamilies)) out.setFontFamilies(words.fontFamilies().toStringList());
    if (lf.hasProperty(tp::BulletSize)) out.setFontPointSize(lf.property(tp::BulletSize).toDouble());
    else if (words.hasProperty(QTextFormat::FontPointSize)) out.setFontPointSize(words.fontPointSize());
    const QString color = lf.stringProperty(tp::BulletColor);
    if (!color.isEmpty()) out.setProperty(tp::ColorRefP, color);
    else if (words.hasProperty(tp::ColorRefP)) out.setProperty(tp::ColorRefP, words.stringProperty(tp::ColorRefP));
    return out;
}

bool Editor::changeNumberProps(const std::function<void(QTextListFormat &)> &change, const QString &label)
{
    if (!numbersPicked()) return false;
    QTextDocument *d = editDoc();
    QSet<QTextList *> seen;
    QVector<QTextList *> lists;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
        if (QTextList *l = b.textList(); l && levelOf(l) == m_numberPick.level && !seen.contains(l)) {
            seen.insert(l);
            lists << l;
        }
    m_changingNumbers = true;
    beginChange(label);
    m_changingNumbers = false;
    for (QTextList *l : std::as_const(lists)) {
        QTextListFormat lf = l->format();
        change(lf);
        l->setFormat(lf);
    }
    endChange();
    Q_EMIT textCursorChanged();
    return true;
}

bool Editor::changeNumbers(const QTextCharFormat &f, const QString &label)
{
    if (!numbersPicked()) return false;
    const bool family = f.hasProperty(QTextFormat::FontFamilies), size = f.hasProperty(QTextFormat::FontPointSize), color = f.hasProperty(tp::ColorRefP);
    if (!family && !size && !color) {
        releaseNumbers();   // (a look the numbers do not keep: the command goes on to the words)
        return false;
    }
    const QString name = family ? f.fontFamilies().toStringList().value(0) : QString();
    const double points = size ? f.fontPointSize() : 0;
    const QString ref = color ? f.stringProperty(tp::ColorRefP) : QString();
    return changeNumberProps([&](QTextListFormat &lf) {
        if (family && !name.isEmpty()) lf.setProperty(tp::BulletFont, name);
        if (size && points > 0) lf.setProperty(tp::BulletSize, points);
        if (color && !ref.isEmpty()) lf.setProperty(tp::BulletColor, ref);
    }, label);
}

bool Editor::numbersLetGoBefore(const QString &commandId)
{
    // (Font, Size, Grow, Shrink, Font Color, the Font box, and Clear Formatting change the numbers; Copy does nothing to them; Undo and Redo take steps back and forth; Select Numbers picks them.)
    static const QSet<QString> forNumbers = {QStringLiteral("fmt.grow"),     QStringLiteral("fmt.shrink"),  QStringLiteral("fmt.clear"),  QStringLiteral("fmt.fontDialog"),
                                             QStringLiteral("edit.copy"),
                                             QStringLiteral("edit.undo"),    QStringLiteral("edit.redo"),   QStringLiteral("list.selectNumbers")};
    if (!forNumbers.contains(commandId)) releaseNumbers();
    return m_commandHookForTest && m_commandHookForTest(commandId, numbersPicked());
}

} // namespace jp
