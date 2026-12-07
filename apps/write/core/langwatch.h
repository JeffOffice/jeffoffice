#pragma once
// Detecting the language of text as it is typed. Every change of the text is only noted (the place, a count: no text is read); when typing has paused, the paragraph last changed is looked
// at once, by the dictionaries' share of its last words (libs/base/text/langdetect.h), and, if its last sentences are clearly in another language than the document's, those sentences (and
// only those: what the person wrote before them in the document's language keeps it) are marked as that language (the file keeps it as w:lang), as one step Undo takes back.
//
// What keeps a wrong guess from coming back: only a paragraph whose text says no language of its own (and is not "do not check spelling") is looked at; a language the program marked is
// told from one a person chose (a mark of its own, never written to a file), so the person's is never touched; a regional spelling (en-GB for en-US) is never a different language; a mark
// is taken back from sentences that turn out to be in the document's language (typed on after Enter or after a pause); and after Undo takes a mark back, the paragraph is left as it is for the
// rest of the session however it grows, split, or joins (the places of those paragraphs are followed through every change).
//
// A look reads no dictionary from disk on the window's thread: the dictionaries it needs and has not got are loaded on a thread of its own (jp::WorkThread), and the look is made again when
// they are there. Only a paragraph that has the little words of another language (a first, cheap test) asks for any.

#include "text/langdetect.h"

#include <QObject>
#include <QTimer>
#include <QVector>

#include <functional>
#include <memory>

class QTextBlock;
class QTextDocument;

namespace jp {
class WorkThread;
}

namespace jp::write {

class WriteDoc;

class LanguageWatch : public QObject {
    Q_OBJECT
public:
    explicit LanguageWatch(WriteDoc *doc, QObject *parent = nullptr);
    ~LanguageWatch() override;

    // Asked at each look: whether it may go on (the person's choice, a document that can be changed, no tracked changes: a mark made while changes are tracked would be one of them).
    std::function<bool()> allowed;
    // The paragraphs with more pieces of text than this (each with its own look) are not looked at: they say too much of their own (real paragraphs have a few).
    static constexpr int kMostPieces = 200;
    // The paragraphs a watch remembers it marked, and those whose mark was taken back, at most each.
    static constexpr int kMostRemembered = 64;
    // The looks that follow one without a change in between (for dictionaries that were being loaded), at most this many for a change.
    static constexpr int kMostFollowUps = 6;
    // The last sentences of a paragraph a look judges one by one (real sentences are a few dozen words; a longer paragraph's earlier ones are left as they are).
    static constexpr int kMostSentences = 12;
    // The letters at the end of a paragraph a look reads (a longer paragraph is not read further; the same as the detector's).
    static constexpr int kMostChars = jp::dict::kMostDetectChars;
    // The pause after the last change before the look, in milliseconds.
    void setIdleMs(int ms) { m_timer.setInterval(ms); }

    // For the tests: the changes noted, the looks made, the dictionary lookups of the last look and of the most any look made, the paragraphs marked, the dictionaries asked for, and the looks that were left.
    qint64 changesNoted() const { return m_noted; }
    qint64 looks() const { return m_looks; }
    int lastChecks() const { return m_lastChecks; }
    int mostChecks() const { return m_mostChecks; }
    qint64 markedCount() const { return m_marked; }
    qint64 loadsAsked() const { return m_loadsAsked; }
    bool pending() const { return m_timer.isActive() || m_loading; }
    // The most letters one look read, and the most sentences it judged (for the tests).
    int mostCharsRead() const { return m_mostChars; }
    int mostSentencesJudged() const { return m_mostSentences; }
    // The sentences of a text: [from, to) pairs, in order, covering it all (a sentence ends after . ! ? and the quotes and spaces that follow; the last may have no end mark).
    static QVector<std::pair<int, int>> sentencesOf(const QString &text);

Q_SIGNALS:
    // Text was marked as `tag`.
    void marked(const QString &tag);
    // A mark was made or taken back by the watch (the language at the caret may be another now).
    void changed();

private:
    struct Span {
        int from = 0, to = 0;   // a paragraph, followed through the changes of the text
    };
    void look();
    void noteChange(int position, int removed, int added);
    static void follow(QVector<Span> &spans, const QTextDocument *story, int position, int removed, int added);
    static bool touches(const QVector<Span> &spans, const QTextBlock &block);
    static void add(QVector<Span> &spans, const QTextBlock &block);
    static void drop(QVector<Span> &spans, const QTextBlock &block);
    void askForDictionaries(const QStringList &codes);

    WriteDoc *m_doc;
    QTimer m_timer;
    int m_followUps = 0;      // (the looks since the last change that went on with the dictionaries left)
    int m_at = -1;            // where the last change was
    bool m_applying = false;  // (the mark's own change is no reason to look again)
    bool m_loading = false;   // (a thread is loading dictionaries)
    std::unique_ptr<jp::WorkThread> m_loader;
    jp::dict::LanguageDetector m_detector;
    QVector<Span> m_made, m_refused;   // the paragraphs marked, and those whose mark was taken back
    qint64 m_noted = 0, m_looks = 0, m_marked = 0, m_loadsAsked = 0;
    int m_lastChecks = 0, m_mostChecks = 0, m_mostChars = 0, m_mostSentences = 0;
};

} // namespace jp::write
