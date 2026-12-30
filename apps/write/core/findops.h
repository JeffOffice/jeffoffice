#pragma once
// Advanced find: the wildcard language of the Find pane ("Use wildcards") as a regular expression, and the replacement that may name the groups. Nothing here touches a document.
//
// In a pattern: ? is any one character, * is any run of characters (the shortest that fits), < and > are the start and the end of a word, [abc] and [a-z] are one of the characters, [!abc] is any
// but those, {n}, {n,}, and {n,m} are repeats of what comes before, @ is one or more of what comes before, ( and ) make a group, and \ takes the character after it as it is. The special codes
// are ^p (a paragraph mark), ^t (a tab), ^# (a digit), ^$ (a letter), ^w (white space), ^b (a section break), ^d (a field), ^f (a footnote mark), ^e (an endnote mark), and ^^ (a ^). Every other character is itself.
//
// In a replacement: \1 to \9 are the groups, ^& is all of what was found, ^t is a tab, ^p is a paragraph mark's place (a line break is not made: it is left as it is), and \\ is a backslash.

#include <QPair>
#include <QStringList>
#include <QVector>
#include <functional>
#include <QRegularExpression>
#include <QString>
#include <QTextBlockFormat>
#include <QTextCharFormat>

namespace jp::write {

constexpr int kMostPatternLength = 500;   // a longer pattern is refused
constexpr int kMostRepeatCount = 200;     // a counted repeat ({n}, {n,}, {n,m}) with a number over this is refused
// A regular expression is given to the engine in calls that each own this many places to find a match at (a longer paragraph, or the story for a pattern across paragraphs), are shown kRegexAhead
// characters more, and start kRegexOverlap characters before the first place. The engine tries every place up to the end of what it is shown, so this bounds the work of one call (and so the wait for Cancel).
constexpr int kRegexOwned = 2000, kRegexAhead = 256, kRegexOverlap = 2000, kRegexWindow = kRegexOverlap + kRegexOwned + kRegexAhead;
// A match that may go on past the end of what the engine was shown (it reached that end) is looked for again with twice the text, up to this many characters, and the search stops if it still does.
constexpr int kRegexContextMost = 200000;
// The most work the engine does in one call for one place it tries a match at (its own count of steps, set in front of every pattern). A call that goes past it is stopped and the scan says so (`limited`): measured on
// 10,000 characters, every call of the worst patterns known ends in well under a tenth of a second, and ordinary patterns never get near it.
constexpr int kRegexMatchLimit = 10000;
// The most characters one paragraph's search hands to the engine in calls that try a place again with more text; past it the search stops as if the engine had hit its limit of work (`limited`).
constexpr qint64 kRegexRerunBudget = 1000000000;   // (measured: the engine takes in about 280 million characters a second here, so a paragraph that ends every retry at its far end stops in about 4 seconds; ordinary paragraphs, even a 200,000-character one, hand over under a million)
// What the search's text has in the place of a section break (a paragraph mark that ends a section), the start of a field, and a footnote's or an endnote's mark: one character each, from the
// private use area, so that the codes ^b, ^d, ^f, and ^e find them and nothing else does.
constexpr char16_t kFindSectionBreak = 0xE0B0, kFindField = 0xE0D0, kFindEndnoteMark = 0xE0E0, kFindFootnoteMark = 0xE0F0;
inline bool isFindMark(QChar c) { return c == QChar(kFindSectionBreak) || c == QChar(kFindField) || c == QChar(kFindEndnoteMark) || c == QChar(kFindFootnoteMark); }

struct FindPattern {
    QRegularExpression regex;
    QString error;   // empty when the pattern is good; else a sentence saying what is wrong with it
    bool acrossParagraphs = false;   // a regular expression that names a paragraph mark (\n) is searched in the whole story; any other, one paragraph at a time
};

FindPattern wildcardPattern(const QString &pattern, bool matchCase);

// The replacement with its groups and codes worked out for one match.
// ^c is the clipboard's text (`clip`; with none, ^c stays as typed).
QString expandReplacement(const QString &with, const QRegularExpressionMatch &match, const QString *clip = nullptr);

// Whether the replacement has a ^c (a ^^ before it makes it a ^ and a c), and the replacement with only the ^c worked out (for a find without wildcards, where every other code is itself).
bool hasClipboardCode(const QString &with);
QString expandClipboardOnly(const QString &with, const QString *clip);

// "Use regular expressions": the pattern as typed, in the common syntax (classes, anchors, groups, alternation, counted and lazy repeats, \b, \d, \w, \s, \n for a paragraph mark), with letters read as
// Unicode letters and the case of letters following `matchCase`. Anchors are those of a paragraph. Refused, with a sentence naming the place: a pattern that is not valid, longer than kMostPatternLength,
// with more than nine groups that are kept, that looks ahead or behind ((?=, (?!, (?<=, (?<!), with a counted repeat over kMostRepeatCount, in extended mode ((?x)), or that calls itself, runs code, or changes the engine's limits ((?R), (?1), (?C), (*VERB), \g<1>, \K, conditions). A pattern that takes too long on a text is
// stopped by the engine's limit of work, and scanRegex says so (`limited`).
FindPattern regexPattern(const QString &pattern, bool matchCase);

// One match of a regular expression: the characters [first, second) of the text, and the groups (0 is all of it; a group that took no part is empty).
struct RegexHit {
    int first = 0, second = 0;
    QStringList groups;
};
struct RegexScan {
    QVector<RegexHit> hits;
    bool done = false;        // the end of the text was reached (and so no more matches are there)
    bool cancelled = false;   // `keepGoing` said stop
    bool tooLong = false;     // a match may be longer than kRegexContextMost characters (it reached the end of all the text the engine was shown): the search stopped (`hits` are those before it)
    bool limited = false;     // the engine ended a call on its limit of work: the pattern needs too much on this text, and nothing can be said of the matches (`hits` are those before it)
    int paragraphs = 0;       // how many paragraphs were searched (a count of the work done)
    int calls = 0;            // how many calls of the engine were made
    int widest = 0;           // the most characters any one call was given to look at (kRegexWindow, or more for a match that is tried again with more text)
    int startsMost = 0;       // the most places any one call could try a match at (never more than kRegexOwned + kRegexAhead + 1; a match tried again is one place)
    qint64 rerun = 0;         // the most characters one paragraph's search handed to the engine in calls that try a place again with more text (never more than kRegexRerunBudget plus one call)
    int starts = 0;           // how many places all the calls could try a match at, together
    int units = 0;            // the count `keepGoing` was last told: paragraphs ended, and calls of the engine in a long paragraph or a pattern across paragraphs
};
// The matches at or after `from`, at most `most`, one after the other (after a match of no characters the next search starts one character on). A paragraph longer than kRegexOwned is searched in several calls, and
// ^ and $ are still those of the paragraph. `keepGoing` is told the count of units of work done (`units`) and says whether to go on. A call of the engine that ends on its limit of work stops the scan (`limited`).
// (Nothing here touches a document, so it may run on a thread.)
RegexScan scanRegex(const QString &text, const FindPattern &pattern, int from, int most, const std::function<bool(int)> &keepGoing = {});

// The replacement of a regular-expression find: \1 to \9 or $1 to $9 are the groups (0 is all of the match), $$ is a dollar sign, \\ a backslash, \t a tab; anything else is itself.
QString expandRegexReplacement(const QString &with, const QStringList &groups, const QString *clip = nullptr);

// The choices of Advanced Find that read the words in other ways than the letters typed: words that sound like the one typed (the American Soundex code), every form of the word (runs, running, ran),
// and letters found with punctuation or spaces between them that the box leaves out. The search is of one place at a time: the characters [first, second) of the text, or {-1, -1}.
struct AdvancedFind {
    QString query;
    bool matchCase = false, wholeWords = false;
    bool soundsLike = false, wordForms = false, ignorePunctuation = false, ignoreSpaces = false;
    bool active() const { return soundsLike || wordForms || ignorePunctuation || ignoreSpaces; }
};
QPair<int, int> advancedMatch(const QString &text, int from, const AdvancedFind &options);

// The four-character Soundex code of a word (letters only; empty for a word with none), and the stem that the forms of a word have in common (lower case; the irregular verbs and plurals of English are known).
QString soundexOf(const QString &word);
QString wordStem(const QString &word);

// Find by format: what a run of text must be. A choice left at -1 (or empty) is not asked of it.
struct FormatFilter {
    int bold = -1, italic = -1, underline = -1, strike = -1, highlighted = -1;
    QString font;    // the font family (compared without regard to case)
    QString style;   // the paragraph style's id
    int align = -1;  // the paragraph's alignment: 0 left, 1 centered, 2 right, 3 justified (alignmentOf)
    QString language;   // the proofing language's tag (compared as the same language however it is written)
    // The paragraph's indents and spacing, in points (off at -1; each from 0 to kMostLength, the farthest the Paragraph window takes): left, right, before, and after.
    double left = -1, right = -1, before = -1, after = -1;
    int first = -1;      // the special indent: 0 none, 1 first line, 2 hanging (then `firstBy` is how far)
    double firstBy = 0;
    int lineKind = -1;   // the line spacing, as the Paragraph window lists it: 0 single, 1 1.5 lines, 2 double, 3 at least, 4 exactly, 5 multiple (`lineAmount` is points for 3 and 4, the multiple for 5)
    double lineAmount = 0;
    // The paragraph's tab stops: one of them must have the position (points), the kind (0 left, 1 center, 2 right, 3 decimal, 4 bar), and the leader (0 none, 1 dots, 2 dashes, 3 line) that are set.
    double tabAt = -1;
    int tabKind = -1, tabLeader = -1;
    static constexpr double kMostLength = 72 * 240;
    bool anyIndentOrSpacing() const { return left >= 0 || right >= 0 || before >= 0 || after >= 0 || first >= 0 || lineKind >= 0; }
    bool anyTab() const { return tabAt >= 0 || tabKind >= 0 || tabLeader >= 0; }
    // Brings every value within what the Paragraph and Tabs windows take (a value out of range is the nearest one in range; an unset one stays unset).
    void clampParagraphChoices();
    bool matchesIndentAndSpacing(const QTextBlockFormat &paragraph) const;
    bool matchesTabs(const QTextBlockFormat &paragraph) const;
    bool any() const { return anyIndentOrSpacing() || anyTab() || bold >= 0 || italic >= 0 || underline >= 0 || strike >= 0 || highlighted >= 0 || !font.isEmpty() || !style.isEmpty() || align >= 0 || !language.isEmpty(); }
    // The character choices of the filter (the run's language, where it has none of its own, is `documentLanguage`, empty for US English), and the paragraph's style (given by the caller, which knows the paragraph).
    bool matchesChar(const QTextCharFormat &format, const QString &documentLanguage = QString()) const;
    bool matchesStyle(const QString &paragraphStyle) const { return style.isEmpty() || style == paragraphStyle; }
    // The paragraph's alignment as the ribbon reads it (the paragraph's own, the style's under it already resolved into it): 0 left, 1 centered, 2 right, 3 justified.
    static int alignmentOf(const QTextBlockFormat &paragraph);
    bool matchesAlignment(const QTextBlockFormat &paragraph) const { return align < 0 || align == alignmentOf(paragraph); }
    // The paragraph's style and alignment together.
    bool matchesParagraph(const QTextBlockFormat &paragraph) const;
};

} // namespace jp::write
