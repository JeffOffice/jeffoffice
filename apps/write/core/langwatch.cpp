#include "core/langwatch.h"

#include "core/proofops.h"
#include "core/writedoc.h"
#include "core/workthread.h"
#include "text/dictionaries.h"
#include "text/textprops.h"

#include <QMetaObject>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include <algorithm>

namespace jp::write {

LanguageWatch::LanguageWatch(WriteDoc *doc, QObject *parent) : QObject(parent), m_doc(doc)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(600);
    connect(&m_timer, &QTimer::timeout, this, &LanguageWatch::look);
    // (a change is a place and a count; nothing is read here, so a key costs the same in a long paragraph)
    connect(doc->story(), &QTextDocument::contentsChange, this, [this](int position, int removed, int added) {
        if (m_applying) return;
        ++m_noted;
        noteChange(position, removed, added);
        m_followUps = 0;
        m_at = position + added;
        m_timer.start();
    });
}

LanguageWatch::~LanguageWatch()
{
    m_timer.stop();
    m_loader.reset();   // (waits for the thread: it posts to this object when it is done)
}

// Where the paragraphs the watch remembers are after a change: a place before the change stays, one after it moves by what the change added or took, one inside what was taken goes to the
// change. (A paragraph split by Enter is made again from its start, so both its halves are in it: the remembered paragraph is both. The empty paragraph that Enter at the end or the start of
// one makes is not the remembered paragraph: it is left out at either end.)
void LanguageWatch::follow(QVector<Span> &spans, const QTextDocument *story, int position, int removed, int added)
{
    auto move = [&](int x) {
        if (x <= position) return x;
        if (x >= position + removed) return x + added - removed;
        return position;
    };
    for (Span &s : spans) {
        s.from = move(s.from);
        s.to = move(s.to);
        while (s.to > s.from) {
            const QTextBlock last = story->findBlock(s.to - 1);
            if (!last.isValid() || last.position() <= s.from || last.length() > 1) break;
            s.to = last.position();
        }
        while (s.to > s.from) {
            const QTextBlock first = story->findBlock(s.from);
            if (!first.isValid() || first.position() + first.length() >= s.to || first.length() > 1) break;
            s.from = first.position() + first.length();
        }
    }
    spans.erase(std::remove_if(spans.begin(), spans.end(), [](const Span &s) { return s.to <= s.from; }), spans.end());
}

void LanguageWatch::noteChange(int position, int removed, int added)
{
    follow(m_made, m_doc->story(), position, removed, added);
    follow(m_refused, m_doc->story(), position, removed, added);
}

bool LanguageWatch::touches(const QVector<Span> &spans, const QTextBlock &block)
{
    const int from = block.position(), to = block.position() + block.length();
    for (const Span &s : spans)
        if (s.from < to && s.to > from) return true;
    return false;
}

void LanguageWatch::add(QVector<Span> &spans, const QTextBlock &block)
{
    spans.push_back({block.position(), block.position() + block.length()});
    if (spans.size() > kMostRemembered) spans.removeFirst();
}

void LanguageWatch::drop(QVector<Span> &spans, const QTextBlock &block)
{
    const int from = block.position(), to = block.position() + block.length();
    spans.erase(std::remove_if(spans.begin(), spans.end(), [&](const Span &s) { return s.from < to && s.to > from; }), spans.end());
}

QVector<std::pair<int, int>> LanguageWatch::sentencesOf(const QString &text)
{
    QVector<std::pair<int, int>> out;
    const int n = int(text.size());
    int start = 0, i = 0;
    while (i < n) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('.') || c == QLatin1Char('!') || c == QLatin1Char('?') || c == QChar(0x2026)) {
            int j = i + 1;
            while (j < n && QStringLiteral(")]}\"'»”’").contains(text.at(j))) ++j;
            if (j >= n || text.at(j).isSpace()) {
                while (j < n && text.at(j).isSpace()) ++j;
                out.push_back({start, j});
                start = i = j;
                continue;
            }
        }
        ++i;
    }
    if (start < n) out.push_back({start, n});
    return out;
}

void LanguageWatch::askForDictionaries(const QStringList &codes)
{
    if (m_loader || m_loading || m_followUps >= kMostFollowUps) return;
    ++m_followUps;
    m_loadsAsked += codes.size();
    m_loading = true;
    m_loader = std::make_unique<jp::WorkThread>([this, codes] {
        for (const QString &code : codes) jp::dict::preload(code);
        QMetaObject::invokeMethod(this, [this] {
            m_loader.reset();
            m_loading = false;
            m_timer.start();   // (look again: the dictionaries are there)
        }, Qt::QueuedConnection);
    });
    if (!m_loader->started()) {
        m_loader.reset();
        m_loading = false;
    }
}

void LanguageWatch::look()
{
    ++m_looks;
    m_lastChecks = 0;
    if (allowed && !allowed()) return;
    QTextDocument *story = m_doc->story();
    const QTextBlock block = story->findBlock(std::min(std::max(m_at, 0), std::max(0, story->characterCount() - 1)));
    if (!block.isValid() || block.length() < 2) return;
    // a paragraph that has a language the person chose, or is not checked, is the person's; the language the program itself marked is told by its own mark
    int pieces = 0;
    QString autoCode;
    QVector<std::pair<int, int>> autoRanges;
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        if (++pieces > kMostPieces) return;
        const QTextCharFormat f = it.fragment().charFormat();
        if (f.boolProperty(tp::NoProof)) return;
        const QString language = f.stringProperty(tp::Language);
        if (language.isEmpty()) continue;
        if (!automaticLanguage(f)) return;
        if (autoCode.isEmpty()) autoCode = language;
        autoRanges.push_back({it.fragment().position(), it.fragment().position() + it.fragment().length()});
    }
    // a paragraph whose mark was taken back (Undo) stays as it is, however it grows
    if (touches(m_refused, block)) return;
    if (touches(m_made, block) && autoCode.isEmpty()) {
        drop(m_made, block);
        add(m_refused, block);
        return;
    }
    const QString text = block.text();
    const int offset = std::max(0, int(text.size()) - kMostChars);
    const QString tail = text.mid(offset);
    m_mostChars = std::max(m_mostChars, int(tail.size()));
    QVector<std::pair<int, int>> sentences = sentencesOf(tail);
    if (sentences.size() > kMostSentences) sentences.remove(0, sentences.size() - kMostSentences);
    const QString current = m_doc->proofingLanguage().isEmpty() ? QStringLiteral("en-US") : m_doc->proofingLanguage();
    auto wordsIn = [&](const std::pair<int, int> &s) { return jp::dict::LanguageDetector::wordsOf(tail.mid(s.first, s.second - s.first)); };
    int judged = 0;

    if (!autoCode.isEmpty()) {
        // marked sentences that turn out to be in the document's language (typed on in it) lose the mark
        auto covered = [&](int from, int to) {
            int sum = 0;
            for (const auto &r : std::as_const(autoRanges)) sum += std::max(0, std::min(r.second, to) - std::max(r.first, from));
            return sum >= to - from;
        };
        QVector<std::pair<int, int>> strip;
        for (const auto &s : std::as_const(sentences)) {
            const int from = block.position() + offset + s.first, to = block.position() + offset + s.second;
            if (!covered(from, to)) continue;
            ++judged;
            if (jp::dict::LanguageDetector::belongs(wordsIn(s), autoCode, current) < 0) strip.push_back({from, to});
        }
        m_mostSentences = std::max(m_mostSentences, judged);
        if (strip.isEmpty()) return;
        m_applying = true;
        QTextCursor at(story);
        at.beginEditBlock();
        for (const auto &r : std::as_const(strip)) {
            at.setPosition(r.first);
            at.setPosition(std::min(r.second, block.position() + block.length() - 1), QTextCursor::KeepAnchor);
            setProofingLanguage(*m_doc, at, QString());
        }
        at.endEditBlock();
        m_applying = false;
        bool left = false;
        for (QTextBlock::iterator it = story->findBlock(block.position()).begin(); !it.atEnd(); ++it) left = left || automaticLanguage(it.fragment().charFormat());
        if (!left) drop(m_made, block);   // (taken back by the watch itself: not a refusal)
        Q_EMIT changed();
        return;
    }

    const jp::dict::Detection found = m_detector.detect(jp::dict::LanguageDetector::wordsOf(tail), current);
    m_lastChecks = found.checks;
    m_mostChecks = std::max(m_mostChecks, found.checks);
    if (found.more) {
        askForDictionaries(found.wanted);
        return;
    }
    if (found.code.isEmpty()) return;
    // the mark goes on the last sentences that are that language's, whole sentences, and no others: what comes before them keeps the language it was in
    int first = int(sentences.size());
    for (int i = int(sentences.size()) - 1; i >= 0; --i) {
        const QStringList words = wordsIn(sentences.at(i));
        ++judged;
        if (words.isEmpty() && first < int(sentences.size())) {   // (a sentence of no words, marks and numbers, goes with the run beside it)
            first = i;
            continue;
        }
        if (jp::dict::LanguageDetector::belongs(words, found.code, current) <= 0) break;
        first = i;
    }
    m_mostSentences = std::max(m_mostSentences, judged);
    if (first >= int(sentences.size())) return;
    const int from = block.position() + offset + sentences.at(first).first, to = block.position() + block.length() - 1;
    if (to <= from) return;
    QTextCursor all(story);
    all.setPosition(from);
    all.setPosition(to, QTextCursor::KeepAnchor);
    m_applying = true;
    all.beginEditBlock();
    setAutomaticLanguage(*m_doc, all, found.code);
    all.endEditBlock();
    m_applying = false;
    // (the format may have been refused: a document that limits its formatting)
    QTextCursor probe(story);
    probe.setPosition(from + 1);
    if (!automaticLanguage(probe.charFormat())) return;
    add(m_made, block);
    ++m_marked;
    Q_EMIT marked(found.code);
    Q_EMIT changed();
}

} // namespace jp::write
