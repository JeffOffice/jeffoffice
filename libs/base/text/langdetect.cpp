#include "text/langdetect.h"

#include "text/dictionaries.h"

#include <QSet>
#include <QStringView>

#include <algorithm>
#include <vector>

namespace jp::dict {

namespace {

QString primary(const QString &code) { return code.section(QLatin1Char('-'), 0, 0).toLower(); }

} // namespace

QStringList LanguageDetector::wordsOf(const QString &text)
{
    QStringList all;
    qsizetype i = 0;
    const qsizetype n = text.size();
    while (i < n) {
        while (i < n && !text.at(i).isLetter()) ++i;
        const qsizetype start = i;
        // (letters, with an apostrophe or a hyphen between two of them)
        while (i < n) {
            const QChar c = text.at(i);
            if (c.isLetter() || c.isMark()) ++i;
            else if ((c == QLatin1Char('\'') || c == QChar(0x2019) || c == QLatin1Char('-')) && i + 1 < n && text.at(i + 1).isLetter()) ++i;
            else break;
        }
        if (i == start) continue;
        const bool digit = (start > 0 && text.at(start - 1).isDigit()) || (i < n && text.at(i).isDigit());   // (a letter run touching a digit is a code, not a word)
        if (i - start >= 2 && i - start <= 40 && !digit) all << text.mid(start, i - start);
    }
    // the last different words, in order
    QStringList last;
    QSet<QString> seen;
    for (qsizetype k = all.size() - 1; k >= 0 && last.size() < kMostDetectWords; --k) {
        if (seen.contains(all.at(k).toLower())) continue;
        seen.insert(all.at(k).toLower());
        last.prepend(all.at(k));
    }
    return last;
}

Detection LanguageDetector::detect(const QStringList &words, const QString &current)
{
    Detection out;
    out.words = int(words.size());
    if (out.words < kLeastDetectWords) return out;
    const QString own = match(current);
    const QString ownPrimary = primary(own.isEmpty() ? current : own);
    auto share = [&](const QString &code) {
        // (a dictionary that takes a made-up word of Latin letters as right takes everything, and tells nothing)
        ++out.checks;
        if (spell(code, QStringLiteral("qzxwvj"))) return 0.0;
        int known = 0;
        for (const QString &w : words) {
            ++out.checks;
            if (spell(code, w)) ++known;
        }
        return double(known) / double(out.words);
    };
    // (a text whose own language knows most of its words is where it should be: nothing else is looked at, which is the usual case while typing)
    if (!own.isEmpty() && hasSpelling(own)) {
        out.currentShare = share(own);
        if (out.currentShare > kDetectCurrentMost) return out;
    }
    // one usual dictionary for each other language, those already loaded first
    std::vector<QString> loaded, others;
    QSet<QString> done;
    const QVector<Language> &list = languages();
    std::vector<int> placeOf;   // (where in the list each of `others` came from)
    for (int n = 0; n < list.size(); ++n) {
        const int at = (m_next + n) % int(list.size());
        const QString p = primary(list.at(at).code);
        if (p == ownPrimary || done.contains(p)) continue;
        done.insert(p);
        const QString usual = match(p);
        if (usual.isEmpty()) continue;
        if (isLoaded(usual)) {
            loaded.push_back(usual);
        } else {
            others.push_back(usual);
            placeOf.push_back(at);
        }
    }
    std::vector<std::pair<double, QString>> scored;
    for (const QString &code : loaded) scored.push_back({share(code), code});
    int lastTaken = -1;
    for (size_t k = 0; k < others.size() && out.loads < kMostDetectLoads; ++k) {
        ++out.loads;
        lastTaken = placeOf[k];
        scored.push_back({hasSpelling(others[k]) ? share(others[k]) : 0.0, others[k]});
    }
    out.more = out.loads >= kMostDetectLoads && size_t(out.loads) < others.size();
    if (lastTaken >= 0) m_next = (lastTaken + 1) % int(list.size());
    std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    if (scored.empty()) return out;
    const double best = scored[0].first, second = scored.size() > 1 ? scored[1].first : 0.0;
    out.share = best;
    if (best >= kDetectBest && best - out.currentShare >= kDetectLead && best - second >= kDetectRunnerUp) out.code = scored[0].second;
    return out;
}

} // namespace jp::dict
