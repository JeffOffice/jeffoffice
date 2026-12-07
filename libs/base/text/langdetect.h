#pragma once
// Which language a text is in, found from the spelling dictionaries that are installed and nothing else: the share of its words each dictionary knows. It is for guessing
// the language of what is being typed, so it is cheap and careful: the words looked at, the dictionaries asked for in one look, and the checks made are all bounded by counts
// (the same on every machine), and it answers only when one language is clearly better than the one the text is already in, so that a guess does not flip back and forth.
//
// A look loads no dictionary. Its cheap first test is a short built-in list of the little words of each language ("le la les des" for French): a language whose dictionary is looked at is
// one of which the text has at least kLeastLittleWords different ones, so a paragraph of names, code, or places costs no dictionary at all. A dictionary that is wanted and not loaded is
// named in Detection::wanted; the caller loads it on a thread of its own (jp::dict::preload) and looks again.

#include <QString>
#include <QStringList>

namespace jp::dict {

constexpr int kMostDetectWords = 24;      // the words one look uses (the last ones of the text; a longer text is not read further)
constexpr int kLeastDetectWords = 6;      // fewer different words than this are never guessed from
constexpr int kMostDetectChars = 600;     // the letters of the end of a paragraph that a look reads (the caller cuts a longer one)
constexpr int kMostDetectLoads = 2;       // the languages one look may ask to have loaded (the ones whose little words the text has most of; a look loads nothing itself)
constexpr int kLeastLittleWords = 3;      // the different little words ("le", "la", "des") of a language a text must have before that language's dictionary is looked at (a paragraph of names has none)
constexpr int kMostDetectChecks = kMostDetectWords * 12 + 12;   // the dictionary lookups of one look: every word, and a made-up word that proves the dictionary is strict, in the text's own dictionary and in up to 11 others (the program has 10 languages)
// A language is chosen only when it knows at least this share of the words, the language the text is in knows at most kDetectCurrentMost of them (above it, no other dictionary is looked at: the usual case while typing), the better is ahead of it by
// kDetectLead, and no other language is within kDetectRunnerUp of the better.
constexpr double kDetectBest = 0.8, kDetectCurrentMost = 0.7, kDetectLead = 0.3, kDetectRunnerUp = 0.15;

struct Detection {
    QString code;           // the language found ("fr-FR"); empty when none is clearly better than the one the text is in
    int words = 0;          // the different words looked at
    int checks = 0;         // the dictionary lookups made
    int loads = 0;          // the dictionaries this look asked to have loaded (the size of `wanted`)
    bool more = false;      // dictionaries are wanted and not loaded yet: look again when they are
    QStringList wanted;     // their codes (at most kMostDetectLoads)
    double share = 0;       // the share of the words the language found knows
    double currentShare = 0;   // the share the language the text is in knows
};

// Tells the language of text, by the checks above. A region of the language the text is in is never another language: "en-GB" text is not changed to "en-US", so that spelling a word
// the way the other region does never moves the text. A bare language is given the region of the person's own (the system's locale) when it has one, else the region of the language the text
// is in, else its usual one.
class LanguageDetector {
public:
    // The words of a text that count: letters only (an apostrophe or a hyphen inside), two or more, none touching a digit; the last kMostDetectWords different ones, in order. It reads all of
    // `text`, so the caller gives it the tail of a long one (the writer's window gives the last kMostDetectChars letters of the paragraph).
    static QStringList wordsOf(const QString &text);
    // `words` from wordsOf; `current` is the tag the text is in now (empty: US English).
    Detection detect(const QStringList &words, const QString &current) const;
    // The little words of `language` ("fr") that `words` has, counted once each (the cheap first test).
    static int littleWordsOf(const QString &language, const QStringList &words);
    // The dictionary a bare language ("es") means for text in `current`: the one of the person's region, else of the region `current` has, else the usual one.
    static QString dictionaryFor(const QString &language, const QString &current);
    // Whether a sentence's `words` (from wordsOf) are the language `code`'s (+1: it knows at least three of five of them and more than the language `current`), or `current`'s (-1: it knows more of them),
    // or neither (0: too little to tell). Both dictionaries must be loaded; a dictionary that is not gives 0, and nothing is loaded.
    static int belongs(const QStringList &words, const QString &code, const QString &current);
};

} // namespace jp::dict
