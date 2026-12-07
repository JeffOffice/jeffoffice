#pragma once
// Detecting the language of a paragraph as it is typed. Every change of the text is only noted (the place, a count: no text is read); when typing has paused, the paragraph last
// changed is looked at once, by the dictionaries' share of its last words (libs/base/text/langdetect.h), and, if it is clearly in another language than the document's, its text is
// marked as that language (the file keeps it as w:lang), as one step Undo takes back.
//
// What keeps a wrong guess from coming back: only a paragraph whose text says no language of its own (and is not "do not check spelling") is looked at, so a paragraph that was
// marked, by this or by a person, is never looked at again; a regional spelling (en-GB for en-US) is never a different language; and after Undo takes a mark back, the paragraph, by its
// first words, is left as it is.

#include "text/langdetect.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <functional>

class QTextBlock;

namespace jp::write {

class WriteDoc;

class LanguageWatch : public QObject {
    Q_OBJECT
public:
    explicit LanguageWatch(WriteDoc *doc, QObject *parent = nullptr);

    // Asked at each look: whether it may go on (the person's choice, a document that can be changed, no tracked changes: a mark made while changes are tracked would be one of them).
    std::function<bool()> allowed;
    // The paragraphs with more pieces of text than this (each with its own look) are not looked at: they say too much of their own.
    static constexpr int kMostPieces = 200;
    // The paragraphs and first words a watch remembers it marked and was undone on, at most.
    static constexpr int kMostRemembered = 64;
    // The looks that follow one without a change in between, when it had no time to load every dictionary (at most this many for a paragraph).
    static constexpr int kMostFollowUps = 6;
    // The pause after the last change before the look, in milliseconds.
    void setIdleMs(int ms) { m_timer.setInterval(ms); }

    // For the tests: the changes noted, the looks made, the dictionary lookups of the last look and of the most any look made, the paragraphs marked, and the looks that were left.
    qint64 changesNoted() const { return m_noted; }
    qint64 looks() const { return m_looks; }
    int lastChecks() const { return m_lastChecks; }
    int mostChecks() const { return m_mostChecks; }
    qint64 markedCount() const { return m_marked; }
    bool pending() const { return m_timer.isActive(); }

Q_SIGNALS:
    // A paragraph was marked as `tag`.
    void marked(const QString &tag);

private:
    void look();
    static QString key(const QTextBlock &block);

    WriteDoc *m_doc;
    QTimer m_timer;
    int m_followUps = 0;      // (the looks since the last change that went on with the dictionaries left)
    int m_at = -1;            // where the last change was
    bool m_applying = false;  // (the mark's own change is no reason to look again)
    jp::dict::LanguageDetector m_detector;
    QSet<QString> m_made, m_undone;   // the first words of paragraphs marked, and of those marks that were taken back
    qint64 m_noted = 0, m_looks = 0, m_marked = 0;
    int m_lastChecks = 0, m_mostChecks = 0;
};

} // namespace jp::write
