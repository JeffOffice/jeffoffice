#pragma once
// Which language a text is in, found from the spelling dictionaries that are installed and nothing else: the share of its words each dictionary knows. It is for guessing
// the language of what is being typed, so it is cheap and careful: the words looked at, the dictionaries loaded in one look, and the checks made are all bounded by counts
// (the same on every machine), and it answers only when one language is clearly better than the one the text is already in, so that a guess does not flip back and forth.

#include <QString>
#include <QStringList>

namespace jp::dict {

constexpr int kMostDetectWords = 24;      // the words one look uses (the last ones of the text; a longer text is not read further)
constexpr int kLeastDetectWords = 6;      // fewer different words than this are never guessed from
constexpr int kMostDetectChars = 600;     // the letters of the end of a paragraph that a look reads (the caller cuts a longer one)
constexpr int kMostDetectLoads = 2;       // the dictionaries one look may load that were not loaded before (the rest are looked at in the next look)
constexpr int kMostDetectChecks = kMostDetectWords * 12 + 12;   // the dictionary lookups of one look: every word, and a made-up word that proves the dictionary is strict, in the text's own dictionary and in up to 11 others (the program has 10 languages)
// A language is chosen only when it knows at least this share of the words, the language the text is in knows at most kDetectCurrentMost of them (above it, no other dictionary is looked at: the usual case while typing), the better is ahead of it by
// kDetectLead, and no other language is within kDetectRunnerUp of the better.
constexpr double kDetectBest = 0.8, kDetectCurrentMost = 0.7, kDetectLead = 0.3, kDetectRunnerUp = 0.15;

struct Detection {
    QString code;           // the language found ("fr-FR"); empty when none is clearly better than the one the text is in
    int words = 0;          // the different words looked at
    int checks = 0;         // the dictionary lookups made
    int loads = 0;          // the dictionaries this look had to load
    bool more = false;      // dictionaries were left unlooked at (the load limit): another look goes on with them
    double share = 0;       // the share of the words the language found knows
    double currentShare = 0;   // the share the language the text is in knows
};

// Tells the language of text, by the checks above. A region of the language the text is in is never another language: "en-GB" text is not changed to "en-US", so that spelling a word
// the way the other region does never moves the text. Keeps where the dictionaries not yet loaded are taken up, so that every look loads a few and none is looked at twice before the rest.
class LanguageDetector {
public:
    // The words of a text that count: letters only (an apostrophe or a hyphen inside), two or more, none touching a digit; the last kMostDetectWords different ones, in order. It reads all of
    // `text`, so the caller gives it the tail of a long one (the writer's window gives the last kMostDetectChars letters of the paragraph).
    static QStringList wordsOf(const QString &text);
    // `words` from wordsOf; `current` is the tag the text is in now (empty: US English).
    Detection detect(const QStringList &words, const QString &current);

private:
    int m_next = 0;   // where among the languages the next look takes up the dictionaries that are not loaded
};

} // namespace jp::dict
