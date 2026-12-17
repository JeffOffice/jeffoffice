#pragma once
#include "core/export.h"
// The line a person types a cell's contents into, over the cell. It knows the keys of an entry: Enter and Tab (and with Shift) finish it, and say which way the selection goes on;
// Escape gives it up; F2 changes between typing over a cell (where an arrow finishes the entry and moves on) and editing what is in it (where an arrow moves in the text); Alt+Enter
// starts a new line in the text. The window does the rest. While an entry is typed, words that are not in the dictionary are underlined in red, the right-click menu offers the
// dictionary's words, and AutoCorrect fixes what is typed (a typing slip, capitals, smart quotes, dashes, fractions); none of it inside a formula.

#include <QLineEdit>
#include <QPair>
#include <QTimer>
#include <QVector>
#include <QFont>
#include <optional>
#include "text/autocorrect.h"

class QMenu;

namespace jp {

class JO_COMMON_EXPORT CellEditor : public QLineEdit {
    Q_OBJECT
public:
    explicit CellEditor(QWidget *parent = nullptr);

    // How the entry was begun: typing over the cell (the first key is the cell's first character; arrows finish it), or editing what the cell holds.
    enum class Mode { Typing, Editing };
    Mode mode() const { return m_mode; }
    void setMode(Mode mode) { m_mode = mode; }
    // A new entry begins in this mode: what AutoCorrect may correct at its end is what the person types from now on (an entry that was typed over a cell is all typed; one that was opened
    // to be edited holds what the cell had, and only what is typed after it is looked at).
    void beginEntry(Mode mode)
    {
        m_mode = mode;
        m_typedEnd = false;
        m_firstTyped = mode == Mode::Typing;
    }
    // The entry was typed in another line (the formula bar), and is `text` now.
    void typedElsewhere(const QString &text) { m_typedEnd = !text.isEmpty() && text.back().isLetterOrNumber(); }
    // The entry is being finished, by any way (Enter, Tab, an arrow, a click on another cell, Enter in the formula bar): the word it ends on, and its first word when more words follow it, are
    // corrected as they are when a space or mark ends them, when the person typed them in this entry and did not take the typing back. Nothing is done to a formula, a number, an address,
    // or an entry that is not changed; Escape gives the entry up without this.
    void correctAtEnd();

    // How an entry was finished: the key, and so the way the selection goes.
    enum class Way { Stay, Enter, ShiftEnter, Tab, ShiftTab, Up, Down, Left, Right, Fill, Array };

    // The misspelled words in the entry, as [start, end) places in its text, as they are underlined (an entry that is a formula has none; the word still being typed is not one).
    QVector<QPair<int, int>> misspellings() const { return m_wrong; }
    // How many times the characters of an entry were measured for the underlines (once for a text and a font, not at every paint; for tests).
    int measureCount() const { return m_measureCount; }
    // How many times the entry was looked at for misspelled words (for tests: none while "Check spelling as you type" is off).
    int checkCount() const { return m_checkCount; }
    // The language the entry is checked in (a tag such as "fr-FR"; empty for Options > Proofing's), and whether it is not checked at all: what the format of the cell being edited says.
    void setProofing(const QString &language, bool noProof) { m_language = language; m_noProof = noProof; }
    // Whether Options > Proofing has "Check spelling as you type" on (it is, unless turned off).
    static bool spellingOn();
    void checkSpelling();
    // How far along the line (in the entry's own coordinates) the character at `position` begins, as the text is scrolled (for the mini toolbar and its tests).
    int xOfPosition(int position) const;
    // The list of a box on the mini toolbar takes the keyboard when it opens (as a list does: not as a popup, so the entry would drop what is selected); asked for before it opens, the entry
    // keeps its selection (and the bar over it stays) until the keyboard comes back.
    void keepSelectionWhileAListOpens() { m_keepSelection = true; }
    // Puts the dictionary's words for the misspelled word at `position`, Ignore All, and Add to Dictionary in the menu, and a separator after them. False, with nothing put in, if the
    // word there is spelled right (or the entry is a formula).
    bool addSpellingSuggestions(QMenu &menu, int position);
    // Whether the entry is a formula (it starts with = , or with + or - and then something that is not a number): AutoCorrect leaves it alone.
    static bool isFormulaEntry(const QString &text);
    // The most characters of an entry that are looked at for misspelled words as it is typed.
    static constexpr int kSpellLimit = 20000;

Q_SIGNALS:
    void finished(jp::CellEditor::Way way);
    void cancelled();

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    bool focusNextPrevChild(bool) override { return false; }
    void paintEvent(QPaintEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    // A character typed, with the fixes AutoCorrect makes; false if it is typed as it is.
    bool typeWithAutoCorrect(QKeyEvent *e);
    void replaceRange(int from, int to, const QString &with);
    // `firstToo`: the first word of the entry is corrected as any other (the end of an entry that has more words than that one).
    static std::optional<jp::autotext::Fix> proseFix(const QString &before, QChar typed, bool smartQuotes, bool firstToo = false);
    Mode m_mode = Mode::Typing;
    bool m_typedEnd = false;     // the word the entry ends on was typed in this entry, and not taken back
    bool m_firstTyped = false;   // the first word was
    QString m_language;
    bool m_noProof = false;
    QVector<QPair<int, int>> m_wrong;
    QTimer m_spellTimer;
    bool m_keepSelection = false;
    QString m_measuredText;       // the text whose characters are measured in m_advances (how far along the line each starts), with the font they were measured in
    QFont m_measuredFont;
    QVector<int> m_advances;
    int m_measureCount = 0, m_checkCount = 0;
};

} // namespace jp
