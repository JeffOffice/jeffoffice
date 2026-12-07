#include "core/langwatch.h"

#include "core/proofops.h"
#include "core/writedoc.h"
#include "text/textprops.h"

#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace jp::write {

namespace {
constexpr int kKeyWords = 3;   // the words at the start of a paragraph that stand for it
}

LanguageWatch::LanguageWatch(WriteDoc *doc, QObject *parent) : QObject(parent), m_doc(doc)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(600);
    connect(&m_timer, &QTimer::timeout, this, &LanguageWatch::look);
    // (a change is a place and a count; nothing is read here, so a key costs the same in a long paragraph)
    connect(doc->story(), &QTextDocument::contentsChange, this, [this](int position, int, int added) {
        if (m_applying) return;
        ++m_noted;
        m_followUps = 0;
        m_at = position + added;
        m_timer.start();
    });
}

// The first words of a paragraph, lowercased: what a paragraph is called here (it holds no pointer to it, which a paragraph's removal would leave hanging).
QString LanguageWatch::key(const QTextBlock &block)
{
    const QString head = block.text().left(120);
    const QStringList words = jp::dict::LanguageDetector::wordsOf(head);
    return words.mid(0, kKeyWords).join(QLatin1Char(' ')).toLower();
}

void LanguageWatch::look()
{
    ++m_looks;
    m_lastChecks = 0;
    if (allowed && !allowed()) return;
    QTextDocument *story = m_doc->story();
    const QTextBlock block = story->findBlock(std::min(std::max(m_at, 0), std::max(0, story->characterCount() - 1)));
    if (!block.isValid() || block.length() < 2) return;
    // a paragraph that already says its language, or is not checked, is the person's (or an earlier look's)
    int pieces = 0;
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        if (++pieces > kMostPieces) return;
        const QTextCharFormat f = it.fragment().charFormat();
        if (!f.stringProperty(tp::Language).isEmpty() || f.boolProperty(tp::NoProof)) return;
    }
    const QString name = key(block);
    if (name.isEmpty() || m_undone.contains(name)) return;
    QTextCursor at(story);
    at.setPosition(block.position() + 1);
    const QString current = proofingLanguageAt(*m_doc, at);
    // a paragraph that was marked and now says no language: the mark was taken back; it stays as it is
    if (m_made.contains(name)) {
        if (m_undone.size() >= kMostRemembered) m_undone.clear();
        m_undone.insert(name);
        return;
    }
    const QString tail = block.text().right(jp::dict::kMostDetectChars);
    const jp::dict::Detection found = m_detector.detect(jp::dict::LanguageDetector::wordsOf(tail), current);
    m_lastChecks = found.checks;
    m_mostChecks = std::max(m_mostChecks, found.checks);
    if (found.code.isEmpty()) {
        if (found.more && m_followUps < kMostFollowUps) {
            ++m_followUps;
            m_timer.start();
        }
        return;
    }
    QTextCursor all(story);
    all.setPosition(block.position());
    all.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
    m_applying = true;
    all.beginEditBlock();
    setProofingLanguage(*m_doc, all, found.code);
    all.endEditBlock();
    m_applying = false;
    // (the format may have been refused: a document that limits its formatting)
    const QTextBlock now = story->findBlock(block.position());
    if (now.begin().atEnd() || now.begin().fragment().charFormat().stringProperty(tp::Language).isEmpty()) return;
    if (m_made.size() >= kMostRemembered) m_made.clear();
    m_made.insert(name);
    ++m_marked;
    Q_EMIT marked(found.code);
}

} // namespace jp::write
