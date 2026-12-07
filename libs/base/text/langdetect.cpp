#include "text/langdetect.h"

#include "core/syslocale.h"
#include "text/dictionaries.h"

#include <QSet>
#include <QLocale>
#include <QRegularExpression>
#include <QStringView>

#include <algorithm>
#include <vector>

namespace jp::dict {

namespace {

QString primary(const QString &code) { return code.section(QLatin1Char('-'), 0, 0).toLower(); }
QString regionOf(const QString &code) { return code.section(QRegularExpression(QStringLiteral("[-_]")), 1, 1).toUpper(); }

// The little words of each language that has a dictionary here: ones its own writing uses all the time and a text in another language seldom has. Cyrillic text is told by its letters as well.
struct Little {
    const char *language;
    const char *words;   // (space-separated, lowercase)
};
const Little kLittle[] = {
    {"fr", "le la les des est une dans que qui pour avec nous vous sont mais pas du au sur ces cette de en et"},
    {"es", "el los las del una por con para que como pero está son muy nos mis sus esta este la de en mi se"},
    {"de", "der die das und ist nicht mit ein eine von zu den dem auf wir sehr auch für ich sie"},
    {"it", "il lo gli della che per con una sono non è più nel nella degli questo come ma di la"},
    {"nl", "de het een van en is dat niet voor met zijn ook maar aan wij heel"},
    {"pt", "os uma com para por mais não são você dos das está que um nos de em se"},
    {"ru", "что это как для все его она они был быть или так только уже"},
    {"uk", "що це але він вона вони був який також його які"},
    {"id", "dan yang dengan tidak ini itu untuk ada dari pada akan saya kami"},
};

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

int LanguageDetector::littleWordsOf(const QString &language, const QStringList &words)
{
    for (const Little &l : kLittle) {
        if (language != QLatin1String(l.language)) continue;
        const QStringList mine = QString::fromUtf8(l.words).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        int hits = 0;
        for (const QString &w : mine)
            for (const QString &x : words)
                if (x.compare(w, Qt::CaseInsensitive) == 0) {
                    ++hits;
                    break;
                }
        return hits;
    }
    return 0;
}

QString LanguageDetector::dictionaryFor(const QString &language, const QString &current)
{
    const QString name = jp::systemLocale().locale.name();   // (the person's own region: "es_ES")
    const QString mine = name.contains(QLatin1Char('_')) ? regionOf(name) : QString();
    const QString text = regionOf(current);
    for (const QString &want : {mine, text}) {
        if (want.isEmpty()) continue;
        const QString code = language + QLatin1Char('-') + want;
        if (match(code) == code) return code;
    }
    return match(language);
}

int LanguageDetector::belongs(const QStringList &words, const QString &code, const QString &current)
{
    const QString own = match(current);
    if (words.isEmpty() || own.isEmpty() || !isLoaded(own) || !isLoaded(code)) return 0;
    int knownCode = 0, knownOwn = 0;
    for (const QString &w : words) {
        if (spell(code, w)) ++knownCode;
        if (spell(own, w)) ++knownOwn;
    }
    if (knownCode * 5 >= words.size() * 3 && knownCode > knownOwn) return 1;
    return knownOwn > knownCode ? -1 : 0;
}

Detection LanguageDetector::detect(const QStringList &words, const QString &current) const
{
    Detection out;
    out.words = int(words.size());
    if (out.words < kLeastDetectWords) return out;
    const QString own = match(current);
    const QString ownPrimary = primary(own.isEmpty() ? current : own);
    // the cheap first test: the languages whose little words the text has (no dictionary is read for it), the best kMostDetectLoads of them
    std::vector<std::pair<int, QString>> candidates;
    for (const Little &l : kLittle) {
        const QString p = QLatin1String(l.language);
        if (p == ownPrimary) continue;
        const int hits = littleWordsOf(p, words);
        if (hits >= kLeastLittleWords) candidates.push_back({hits, p});
    }
    if (candidates.empty()) return out;
    std::stable_sort(candidates.begin(), candidates.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    if (candidates.size() > size_t(kMostDetectLoads)) candidates.resize(size_t(kMostDetectLoads));
    // the dictionaries it needs: the language the text is in, and the candidates'
    QStringList codes;
    for (const auto &c : candidates) {
        const QString code = dictionaryFor(c.second, own);
        if (!code.isEmpty()) codes << code;
    }
    const bool checkOwn = !own.isEmpty();
    if (checkOwn && !isLoaded(own)) out.wanted << own;
    for (const QString &code : codes)
        if (!isLoaded(code)) out.wanted << code;
    out.loads = int(out.wanted.size());
    if (!out.wanted.isEmpty()) {
        out.more = true;
        return out;
    }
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
    // (a text whose own language knows most of its words is where it should be)
    if (checkOwn && hasSpelling(own)) {
        out.currentShare = share(own);
        if (out.currentShare > kDetectCurrentMost) return out;
    }
    std::vector<std::pair<double, QString>> scored;
    for (const QString &code : codes) scored.push_back({share(code), code});
    std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    if (scored.empty()) return out;
    const double best = scored[0].first, second = scored.size() > 1 ? scored[1].first : 0.0;
    out.share = best;
    if (best >= kDetectBest && best - out.currentShare >= kDetectLead && best - second >= kDetectRunnerUp) out.code = scored[0].second;
    return out;
}

} // namespace jp::dict
