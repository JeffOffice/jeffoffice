#pragma once
// How many UTF-16 units the first `letters` letters of a text take when a drop cap is made of them: the one count the page's layout and the .docx writer both use, so a drop cap is the same
// on the screen and in the saved file.

#include <QChar>
#include <QString>

namespace jp::tp {

// The most combining marks one letter of a drop cap takes. A real letter has one to three (an accent, a vowel sign, or a tone mark); a text of more is made to be slow or to fill the cap, and the
// rest of the marks stay in the paragraph.
constexpr int kMostDropCapMarks = 8;

// Units taken by up to `letters` letters from the start of `text`: a letter is a whole character (two units when outside the basic plane) with the combining marks that follow it (up to
// kMostDropCapMarks). `taken`, when given, gets how many letters were found (fewer than asked where the text ends). Not counted, and so cut: joined emoji, flags, skin tones, and conjoining letters.
inline qsizetype dropCapLength(const QString &text, int letters, int *taken = nullptr)
{
    auto codePointAt = [&text](qsizetype n, int *units) {
        const bool pair = text.at(n).isHighSurrogate() && n + 1 < text.size() && text.at(n + 1).isLowSurrogate();
        *units = pair ? 2 : 1;
        return pair ? QChar::surrogateToUcs4(text.at(n), text.at(n + 1)) : uint(text.at(n).unicode());
    };
    qsizetype n = 0;
    int seen = 0;
    for (; seen < letters && n < text.size(); ++seen) {
        int units = 1;
        codePointAt(n, &units);
        n += units;
        for (int marks = 0; marks < kMostDropCapMarks && n < text.size(); ++marks) {
            const QChar::Category cat = QChar::category(codePointAt(n, &units));
            if (cat != QChar::Mark_NonSpacing && cat != QChar::Mark_SpacingCombining && cat != QChar::Mark_Enclosing) break;
            n += units;
        }
    }
    if (taken) *taken = seen;
    return n;
}

} // namespace jp::tp
