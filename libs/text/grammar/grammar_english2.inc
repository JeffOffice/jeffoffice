// The English rules of the final version 1 slice: everyday mistakes that a plain rule finds with almost no false alarms (a missing apostrophe, a word for another, a verb that does not agree,
// a question without its mark). (Included in grammarrules.cpp, inside its unnamed namespace, after the English rules and before the table: the tokens, the context, and the helpers are its own.)
// Each rule looks at the few words round a word it names, so the work of a check grows in line with the text.

const QString &e2Lower(const Ctx &c, int i)
{
    static const QString none;
    return c.isWord(i) ? c.tokens[i].lower : none;
}

const QSet<QString> &e2BeForms()
{
    return WORDS("is", "are", "was", "were", "am", "be", "been", "being", "isn't", "aren't", "wasn't", "weren't", "it's", "that's", "he's", "she's", "who's", "what's", "there's", "you're", "they're", "we're",
                 "i'm", "ain't");
}

const QSet<QString> &e2Subjects()
{
    return WORDS("i", "you", "we", "they", "he", "she", "it", "who", "that", "there");
}

const QSet<QString> &e2GoingVerbs()
{
    return WORDS("be", "have", "get", "do", "make", "take", "see", "need", "love", "find", "say", "try", "win", "want", "help");
}

// Whether the word at token k ends its clause: the end of the text, a mark, or a word that joins another clause. With `joins` false only the end and the marks count.
bool e2ClauseEnd(const Ctx &c, int k, bool joins = true)
{
    const int e = k + 1;
    if (e >= c.size()) return true;
    if (c.tokens[e].kind == Tok::Punct) return QLatin1String(".,;:!?)").contains(c.text.at(c.tokens[e].start));
    const int n = c.nextWord(k);
    if (n < 0 || c.tokens[n].kind != Tok::Word) return false;
    return joins ? WORDS("and", "but", "or", "for", "so", "to", "that", "because", "than").contains(c.tokens[n].lower) : WORDS("but", "that", "about", "because").contains(c.tokens[n].lower);
}

// Whether the word at token k, after a noun at token j, goes on with a verb or a word like "of" (or the clause ends): the noun is the end of its phrase ("it's name is", not "it's name tag").
bool e2NounEnds(const Ctx &c, int j)
{
    const int k = c.nextWord(j);
    return e2ClauseEnd(c, j, false) || (k >= 0 && WORDS("is", "was", "are", "were", "has", "had", "will", "would", "can", "could", "may", "in", "on", "of", "and", "to", "for", "with", "at", "by", "from").contains(e2Lower(c, k)));
}

// A word as it is written with its apostrophe in the style of the paragraph (straight or curly).
QString e2WithApostrophe(Ctx &c, const QString &w)
{
    QString out = w;
    out.replace(QLatin1Char('\''), c.apostrophe());
    return out;
}

// The word after token i (one space between) if it is in `set`, else -1.
int e2Next(const Ctx &c, int i, const QSet<QString> &set)
{
    const int j = c.nextWord(i);
    return (j >= 0 && c.tokens[j].kind == Tok::Word && set.contains(c.tokens[j].lower)) ? j : -1;
}

// The word after token i (one space between) if it is `word`, else -1.
int e2NextIs(const Ctx &c, int i, QLatin1String word)
{
    const int j = c.nextWord(i);
    return (j >= 0 && c.tokens[j].kind == Tok::Word && c.tokens[j].lower == word) ? j : -1;
}

// The rules below are written for one token: `at(c, i)` looks at the word at token i (the first word of the mistake). The check goes through the tokens once for all of them, and a rule
// is called only for the words it lists in its table entry (its triggers), so adding a rule adds no pass over the text.

// "dont", "isnt", "youre": a contraction written without its apostrophe, where the bare word is not a word of its own.
void missingApostropheAt(Ctx &c, int i)
{
    static const QHash<QString, QString> table = {
        {QStringLiteral("isnt"), QStringLiteral("isn't")},       {QStringLiteral("arent"), QStringLiteral("aren't")},       {QStringLiteral("wasnt"), QStringLiteral("wasn't")},
        {QStringLiteral("werent"), QStringLiteral("weren't")},   {QStringLiteral("hasnt"), QStringLiteral("hasn't")},       {QStringLiteral("havent"), QStringLiteral("haven't")},
        {QStringLiteral("hadnt"), QStringLiteral("hadn't")},     {QStringLiteral("doesnt"), QStringLiteral("doesn't")},     {QStringLiteral("didnt"), QStringLiteral("didn't")},
        {QStringLiteral("dont"), QStringLiteral("don't")},       {QStringLiteral("wouldnt"), QStringLiteral("wouldn't")},   {QStringLiteral("couldnt"), QStringLiteral("couldn't")},
        {QStringLiteral("shouldnt"), QStringLiteral("shouldn't")}, {QStringLiteral("mustnt"), QStringLiteral("mustn't")},     {QStringLiteral("youre"), QStringLiteral("you're")},
        {QStringLiteral("theyre"), QStringLiteral("they're")},   {QStringLiteral("thats"), QStringLiteral("that's")}};
    const QSet<QString> &imNext = WORDS("going", "not", "sure", "so", "very", "just", "glad", "sorry", "happy", "afraid", "still", "also", "trying", "here", "now", "really", "always", "never", "looking", "writing",
                                        "sending", "working", "wondering", "thinking", "available", "back", "a", "an", "the", "too", "gonna");
    const QSet<QString> &iveNext = WORDS("been", "got", "had", "never", "seen", "always", "done", "made", "just", "heard", "tried", "found", "wanted", "lost", "decided", "read", "learned", "added", "attached", "sent");
    const QString &l = c.tokens[i].lower;
    QString with;
    bool pronoun = false;
    if (const auto it = table.constFind(l); it != table.constEnd()) {
        with = *it;
    } else if (l == QLatin1String("im") || l == QLatin1String("ive")) {
        if (e2Next(c, i, l == QLatin1String("im") ? imNext : iveNext) < 0) return;
        if (c.original(i) != l && c.original(i) != matchCase(QStringLiteral("A"), l)) return;
        with = l == QLatin1String("im") ? QStringLiteral("I'm") : QStringLiteral("I've");
        pronoun = true;
    } else {
        return;
    }
    if (c.chunkAddress[i] || c.chunkDots[i] > 0 || allCaps(c, i) || quotedAround(c, i, i)) return;
    with = e2WithApostrophe(c, with);
    c.add(c.tokens[i].start, c.tokens[i].end, GK::Punctuation, QCoreApplication::translate("Grammar", "This word needs an apostrophe."), pronoun ? with : matchCase(c.original(i), with));
}

// "I cant", "he wont": a word that is also a word of its own ("cant", "wont"), flagged only after a pronoun.
void cantWontAt(Ctx &c, int i)
{
    const int p = c.prevWord(i);
    if (p < 0 || !e2Subjects().contains(c.tokens[p].lower) || c.chunkAddress[i] || c.chunkDots[i] > 0) return;
    replaceToken(c, i, e2WithApostrophe(c, c.tokens[i].lower == QLatin1String("cant") ? QStringLiteral("can't") : QStringLiteral("won't")), GK::Punctuation,
                 QCoreApplication::translate("Grammar", "This word needs an apostrophe."));
}

// "is apart of" for "is a part of".
void apartOfAt(Ctx &c, int i)
{
    const int j = e2NextIs(c, i, QLatin1String("of"));
    const int p = c.prevWord(i);
    if (j < 0 || p < 0 || !e2BeForms().contains(c.tokens[p].lower)) return;
    replacePhrase(c, i, j, QStringLiteral("a part of"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"a part of\" (one piece of) here, not \"apart of\"."));
}

// "is suppose to" for "is supposed to".
void supposeToAt(Ctx &c, int i)
{
    const int p = c.prevWord(i);
    if (e2NextIs(c, i, QLatin1String("to")) < 0 || p < 0 || !e2BeForms().contains(c.tokens[p].lower)) return;
    replaceToken(c, i, QStringLiteral("supposed"), GK::Grammar, QCoreApplication::translate("Grammar", "Write \"supposed to\" with a \"d\" here."));
}

// "anyways" for "anyway".
void anywaysAt(Ctx &c, int i)
{
    if (!c.chunkAddress[i] && c.chunkDots[i] == 0)
        replacePhrase(c, i, i, QStringLiteral("anyway"), GK::Style, QCoreApplication::translate("Grammar", "\"Anyway\" is the usual form in writing."));
}

// "its important" for "it's important", "it's name is" for "its name is".
void itsMoreAt(Ctx &c, int i)
{
    const QSet<QString> &adjectives = WORDS("important", "true", "possible", "necessary", "too", "ok", "okay", "easy", "hard", "difficult", "impossible", "nice", "obvious", "likely", "unlikely");
    const QSet<QString> &after = WORDS("to", "that", "for", "when", "if", "because", "enough", "it");
    const QSet<QString> &gettings = WORDS("better", "worse", "late", "harder", "easier", "cold", "colder", "dark", "darker", "close", "closer", "hot", "hotter", "old", "older");
    const QSet<QString> &nouns = WORDS("name", "purpose", "size", "color", "colour", "shape", "price", "owner", "location", "weight", "length", "width", "height", "speed", "population", "creator", "author");
    const QSet<QString> &verbsAfter = WORDS("is", "was", "are", "were", "has", "had", "will", "would", "can", "could", "may", "in", "on", "of", "and", "to", "for", "with", "from", "at", "by");
    const bool its = c.tokens[i].lower == QLatin1String("its");
    if (c.original(i).at(0).isUpper() && !startsSentence(c, i)) return;
    const int j = c.nextWord(i);
    if (j < 0 || c.tokens[j].kind != Tok::Word) return;
    const QString &w = c.tokens[j].lower;
    const int k = c.nextWord(j);
    if (its) {
        bool ok = false;
        if (w == QLatin1String("going")) ok = k >= 0 && e2Lower(c, k) == QLatin1String("to");
        else if (w == QLatin1String("getting")) ok = k >= 0 && gettings.contains(e2Lower(c, k));
        else if (w == QLatin1String("raining") || w == QLatin1String("snowing") || w == QLatin1String("because")) ok = true;
        else if (adjectives.contains(w)) ok = e2ClauseEnd(c, j, false) || (k >= 0 && after.contains(e2Lower(c, k)));
        if (ok) replaceToken(c, i, QStringLiteral("it's"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"it's\" (it is) here, not \"its\"."));
    } else if (nouns.contains(w) && k >= 0 && verbsAfter.contains(e2Lower(c, k))) {
        replaceToken(c, i, QStringLiteral("its"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"its\" (belonging to it) here, not \"it's\"."));
    }
}

// "your going to" for "you're going to", "you're car" for "your car".
void yourMoreAt(Ctx &c, int i)
{
    const QSet<QString> &possessed = WORDS("car", "house", "phone", "email", "order", "account", "password", "mom", "mother", "dad", "father", "wife", "husband", "boss", "team", "company", "website", "business",
                                           "job", "address");
    const bool your = c.tokens[i].lower == QLatin1String("your");
    if (c.original(i).at(0).isUpper() && !startsSentence(c, i)) return;
    const int j = c.nextWord(i);
    if (j < 0 || c.tokens[j].kind != Tok::Word || c.original(j) != c.tokens[j].lower) return;
    const QString &w = c.tokens[j].lower;
    const int k = c.nextWord(j);
    if (your) {
        bool ok = false;
        if (w == QLatin1String("going")) ok = k >= 0 && e2Lower(c, k) == QLatin1String("to") && e2GoingVerbs().contains(e2Lower(c, c.nextWord(k)));   // ("Your going to Paris" is a gerund)
        else if (w == QLatin1String("ready")) ok = k >= 0 && (e2Lower(c, k) == QLatin1String("to") || e2Lower(c, k) == QLatin1String("for"));
        else if (w == QLatin1String("right") || w == QLatin1String("wrong") || w == QLatin1String("correct")) {   // ("to your right." is right: the phrase must begin a clause)
            const int p = c.prevWord(i);
            ok = e2ClauseEnd(c, j, false) && (startsSentence(c, i) || (p >= 0 && WORDS("but", "because", "if", "so", "that", "then", "while").contains(c.tokens[p].lower)));
        }
        if (ok) replaceToken(c, i, QStringLiteral("you're"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"you're\" (you are) here, not \"your\"."));
    } else if (possessed.contains(w) && e2NounEnds(c, j) && !startsSentence(c, i)) {   // (a sentence that begins "You're car is" may be talking about the words)
        replaceToken(c, i, QStringLiteral("your"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"your\" (belonging to you) here, not \"you're\"."));
    }
}

// "their going to be" for "they're going to be", "their not a" for "they're not a", "they're car" for "their car": only these word sequences (a possessive may go before a gerund: "their never giving up").
void theirMoreAt(Ctx &c, int i)
{
    const QSet<QString> &possessed = WORDS("car", "dog", "cat", "phone", "office", "computer", "mother", "father", "mom", "dad", "wife", "husband", "brother", "sister");
    const bool their = c.tokens[i].lower == QLatin1String("their");
    if (c.original(i).at(0).isUpper() && !startsSentence(c, i)) return;
    const int j = c.nextWord(i);
    if (j < 0 || c.tokens[j].kind != Tok::Word || c.original(j) != c.tokens[j].lower) return;
    const QString &w = c.tokens[j].lower;
    if (their) {
        const int k = c.nextWord(j), m = k >= 0 ? c.nextWord(k) : -1;
        const bool going = w == QLatin1String("going") && k >= 0 && e2Lower(c, k) == QLatin1String("to") && m >= 0 && e2GoingVerbs().contains(e2Lower(c, m));
        const bool notA = w == QLatin1String("not") && k >= 0 && WORDS("a", "an", "the", "sure", "ready", "here", "there", "very", "so", "too").contains(e2Lower(c, k));
        if (going || notA)
            replaceToken(c, i, QStringLiteral("they're"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"they're\" (they are) here, not \"their\"."));
    } else if (possessed.contains(w) && e2NounEnds(c, j)) {
        replaceToken(c, i, QStringLiteral("their"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"their\" (belonging to them) here, not \"they're\"."));
    }
}

// "it is to hot." for "it is too hot.": "to" after a form of "be" and before an adjective that ends the clause (called for the adjective).
void toBeforeAdjectiveAt(Ctx &c, int i)
{
    const QSet<QString> &before = WORDS("is", "are", "was", "were", "am", "seems", "seem", "seemed", "looks", "looked", "feels", "felt", "gets", "get", "became", "become", "it's", "that's", "he's", "she's", "you're",
                                        "they're", "we're", "isn't", "aren't", "wasn't");
    const int to = c.prevWord(i);
    if (to < 0 || c.tokens[to].lower != QLatin1String("to") || !e2ClauseEnd(c, i)) return;
    const int p = c.prevWord(to);
    if (p < 0 || !before.contains(c.tokens[p].lower)) return;
    replaceToken(c, to, QStringLiteral("too"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"too\" (more than enough) here, not \"to\"."));
}

// "Me to." for "Me too.": only as a whole sentence.
void meToAt(Ctx &c, int i)
{
    const int j = e2NextIs(c, i, QLatin1String("to"));
    if (j < 0 || !startsSentence(c, i) || c.original(i) != QLatin1String("Me")) return;
    const int e = j + 1;
    if (e < c.size() && !(c.tokens[e].kind == Tok::Punct && QLatin1String(".!,").contains(c.text.at(c.tokens[e].start)))) return;
    replaceToken(c, j, QStringLiteral("too"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"too\" (also) here, not \"to\"."));
}

// "an every day occurrence" for "an everyday occurrence": "every day" before a noun it describes.
void everyDayAdjectiveAt(Ctx &c, int i)
{
    const QSet<QString> &before = WORDS("the", "an", "a", "our", "your", "their", "my", "his", "her", "its", "of", "for", "in", "to", "on", "with", "from", "during", "by", "about", "into");
    const QSet<QString> &nouns = WORDS("life", "use", "items", "objects", "tasks", "activities", "clothes", "english", "language", "occurrence", "occurrences", "wear", "situations", "routine");
    const int j = e2NextIs(c, i, QLatin1String("day"));
    if (j < 0) return;
    const int p = c.prevWord(i), n = c.nextWord(j);
    if (p < 0 || n < 0 || !before.contains(c.tokens[p].lower) || !nouns.contains(c.tokens[n].lower) || c.original(j) != QLatin1String("day")) return;
    replacePhrase(c, i, j, QStringLiteral("everyday"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"everyday\" (ordinary) before a noun."));
}

// More sayings with a word wrong: "bare with me", "wreck havoc", "baited breath". (Called for the rarest word of each, so that the common words round it cost nothing.)
void idiomsMoreAt(Ctx &c, int i)
{
    static const PhraseTable table({{"supposably", "supposedly"}, {"per say", "per se"}, {"bare with me", "bear with me"}, {"bare with us", "bear with us"}, {"wreck havoc", "wreak havoc"},
                                    {"wrecked havoc", "wreaked havoc"}, {"wrecking havoc", "wreaking havoc"}, {"baited breath", "bated breath"}, {"escape goat", "scapegoat"}});
    if (c.chunkAddress[i] || c.chunkDots[i] > 1) return;
    table.at(c, i, [&](int first, int last, const QString &with) {
        replacePhrase(c, first, last, with, GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"%1\" here.").arg(with));
    });
    const QString &w = c.tokens[i].lower;
    const int p = c.prevWord(i), pp = p >= 0 ? c.prevWord(p) : -1;
    const QString &before = e2Lower(c, p);
    if (w == QLatin1String("everyone") && before == QLatin1String("and") && e2Lower(c, pp) == QLatin1String("each"))
        replacePhrase(c, pp, i, QStringLiteral("each and every one"), GK::WordChoice, QCoreApplication::translate("Grammar", "Use \"%1\" here.").arg(QStringLiteral("each and every one")));
    // ", ect." for ", etc.": only after a comma and before a period (a scrambled scan has "ect" in the middle of other letters).
    else if (i >= 2 && i + 1 < c.size() && w == QLatin1String("ect") && c.original(i) == QLatin1String("ect") && c.isPunct(i + 1, QLatin1Char('.')) && c.isSpace(i - 1) && c.isPunct(i - 2, QLatin1Char(',')))
        replacePhrase(c, i, i, QStringLiteral("etc"), GK::WordChoice, QCoreApplication::translate("Grammar", "This is spelled \"etc.\""));
}

// More words run together that are two: "eventhough", "ofcourse", "incase you".
void runTogetherMoreAt(Ctx &c, int i)
{
    static const QHash<QString, QString> table = {{QStringLiteral("eventhough"), QStringLiteral("even though")}, {QStringLiteral("ofcourse"), QStringLiteral("of course")},
                                                  {QStringLiteral("afterall"), QStringLiteral("after all")},     {QStringLiteral("infront"), QStringLiteral("in front")},
                                                  {QStringLiteral("incase"), QStringLiteral("in case")}};
    const QSet<QString> &caseNext = WORDS("you", "i", "we", "they", "he", "she", "it", "of", "there", "the", "a", "anyone", "something", "your", "that", "any", "someone", "my", "our");
    const auto it = table.constFind(c.tokens[i].lower);
    if (it == table.constEnd() || c.chunkAddress[i] || c.chunkDots[i] > 0) return;
    if (c.tokens[i].lower == QLatin1String("incase") && e2Next(c, i, caseNext) < 0) return;
    replacePhrase(c, i, i, *it, GK::WordChoice, QCoreApplication::translate("Grammar", "These are two words."));
}

// "two book." for "two books.": a number word and a singular noun that ends its phrase.
void numberSingularNounAt(Ctx &c, int i)
{
    static const QHash<QString, QString> plural = {
        {QStringLiteral("book"), QStringLiteral("books")},       {QStringLiteral("car"), QStringLiteral("cars")},         {QStringLiteral("dog"), QStringLiteral("dogs")},
        {QStringLiteral("cat"), QStringLiteral("cats")},         {QStringLiteral("day"), QStringLiteral("days")},         {QStringLiteral("week"), QStringLiteral("weeks")},
        {QStringLiteral("month"), QStringLiteral("months")},     {QStringLiteral("hour"), QStringLiteral("hours")},       {QStringLiteral("minute"), QStringLiteral("minutes")},
        {QStringLiteral("student"), QStringLiteral("students")}, {QStringLiteral("thing"), QStringLiteral("things")},     {QStringLiteral("idea"), QStringLiteral("ideas")},
        {QStringLiteral("item"), QStringLiteral("items")},       {QStringLiteral("page"), QStringLiteral("pages")},       {QStringLiteral("problem"), QStringLiteral("problems")},
        {QStringLiteral("question"), QStringLiteral("questions")}, {QStringLiteral("reason"), QStringLiteral("reasons")}, {QStringLiteral("example"), QStringLiteral("examples")},
        {QStringLiteral("friend"), QStringLiteral("friends")},   {QStringLiteral("file"), QStringLiteral("files")},       {QStringLiteral("user"), QStringLiteral("users")},
        {QStringLiteral("customer"), QStringLiteral("customers")}, {QStringLiteral("employee"), QStringLiteral("employees")}, {QStringLiteral("word"), QStringLiteral("words")},
        {QStringLiteral("place"), QStringLiteral("places")},     {QStringLiteral("point"), QStringLiteral("points")},     {QStringLiteral("case"), QStringLiteral("cases")},
        {QStringLiteral("team"), QStringLiteral("teams")},       {QStringLiteral("member"), QStringLiteral("members")},   {QStringLiteral("game"), QStringLiteral("games")},
        {QStringLiteral("line"), QStringLiteral("lines")},       {QStringLiteral("step"), QStringLiteral("steps")},       {QStringLiteral("option"), QStringLiteral("options")},
        {QStringLiteral("choice"), QStringLiteral("choices")},   {QStringLiteral("person"), QStringLiteral("people")},    {QStringLiteral("child"), QStringLiteral("children")},
        {QStringLiteral("woman"), QStringLiteral("women")}};
    const QSet<QString> &endings = WORDS("of", "in", "on", "at", "for", "with", "that", "who", "is", "are", "was", "were", "to", "from", "by", "and", "or", "but");
    const QSet<QString> &labels = WORDS("grade", "year", "group", "team", "section", "chapter", "page", "room", "level", "phase", "stage", "step", "type", "class", "unit", "part", "figure", "table", "item",
                                        "line", "version", "number", "no", "form", "set", "plan", "tier", "round", "model", "option", "list", "article", "rule", "exhibit", "lane", "gate", "track", "grades", "volume", "book", "day");
    const int j = c.nextWord(i);
    if (j < 0 || c.tokens[j].kind != Tok::Word || c.original(j) != c.tokens[j].lower) return;
    if (const int b = c.prevWord(i); b >= 0 && labels.contains(c.tokens[b].lower)) return;   // ("a grade three student", "year two student": the number names the one that follows)
    const auto it = plural.constFind(c.tokens[j].lower);
    if (it == plural.constEnd()) return;
    const int e = j + 1;
    bool ends = e >= c.size();
    if (!ends && c.tokens[e].kind == Tok::Punct) {
        ends = QLatin1String(".,;:!?)").contains(c.text.at(c.tokens[e].start));
    } else if (!ends) {
        const int n = c.nextWord(j);
        ends = n >= 0 && c.tokens[n].kind == Tok::Word && endings.contains(c.tokens[n].lower);
    }
    if (!ends) return;
    replacePhrase(c, j, j, *it, GK::Grammar, QCoreApplication::translate("Grammar", "Use the plural after a number above one."));
}

// "there was two cars" for "there were two cars", "there's several".
void thereWasPluralAt(Ctx &c, int i)
{
    const QSet<QString> &plurals = WORDS("two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "twelve", "twenty", "dozens", "hundreds", "thousands", "millions", "few");
    if (c.tokens[i].lower == QLatin1String("there's")) {
        const int n = e2Next(c, i, plurals), m = n >= 0 ? c.nextWord(n) : -1;
        const QSet<QString> &measures = WORDS("second", "seconds", "minute", "minutes", "hour", "hours", "day", "days", "week", "weeks", "month", "months", "year", "years", "mile", "miles", "foot", "feet", "inch", "inches",
                                              "yard", "yards", "meter", "meters", "dollar", "dollars", "cent", "cents", "pound", "pounds", "ounce", "ounces", "percent", "hundred", "thousand", "million", "left", "more", "of", "or");
        if (n >= 0 && !measures.contains(e2Lower(c, m))) replaceToken(c, i, QStringLiteral("there are"), GK::Grammar, QCoreApplication::translate("Grammar", "Use \"are\" or \"were\" before a plural."));
        return;
    }
    const int j = e2Next(c, i, WORDS("is", "was"));
    if (j < 0 || e2Next(c, j, plurals) < 0) return;
    replacePhrase(c, j, j, e2Lower(c, j) == QLatin1String("is") ? QStringLiteral("are") : QStringLiteral("were"), GK::Grammar, QCoreApplication::translate("Grammar", "Use \"are\" or \"were\" before a plural."));
}

// "he are", "I is", "I are": a form of "be" that does not go with its pronoun.
void singularAreAt(Ctx &c, int i)
{
    const QSet<QString> &conj = WORDS("but", "because", "when", "while", "if", "that", "so", "then", "though", "although", "since", "what", "how");   // (not "and": "Ann and I are")
    const bool me = c.tokens[i].lower == QLatin1String("i");
    const int j = me ? c.nextWord(i) : e2NextIs(c, i, QLatin1String("are"));
    if (j < 0 || c.tokens[j].kind != Tok::Word || (me && c.tokens[j].lower != QLatin1String("is") && c.tokens[j].lower != QLatin1String("are"))) return;
    const int p = c.prevWord(i);
    const bool opens = startsSentence(c, i) || (p >= 0 && conj.contains(c.tokens[p].lower));
    if (!opens || (me && c.original(i) != QLatin1String("I"))) return;
    if (me) replacePhrase(c, j, j, QStringLiteral("am"), GK::Grammar, QCoreApplication::translate("Grammar", "Use \"am\" after \"I\"."));
    else replacePhrase(c, j, j, QStringLiteral("is"), GK::Grammar, QCoreApplication::translate("Grammar", "Use \"is\" after \"he\" and \"she\"."));
}

// "he do not" for "he does not": "do" after "he", "she", or "it" that begins a clause (after a "did he do" it is right). (Called for "do".)
void singularDoAt(Ctx &c, int i)
{
    const QSet<QString> &conj = WORDS("and", "but", "because", "while", "then", "so", "when", "although", "since");
    const int s = c.prevWord(i);
    if (s < 0 || !WORDS("he", "she", "it").contains(c.tokens[s].lower)) return;
    const int p = c.prevWord(s);
    const bool opens = (p < 0 && (s == 0 || startsSentence(c, s))) || (p >= 0 && conj.contains(c.tokens[p].lower));
    if (opens) replacePhrase(c, i, i, QStringLiteral("does"), GK::Grammar, QCoreApplication::translate("Grammar", "Use \"does\" after \"he\", \"she\", and \"it\"."));
}

// "the" at the end of a line and "the" at the start of the next.
void repeatedWordLineBreakAt(Ctx &c, int i)
{
    const int j = c.nextWord(i);
    if (j < 0 || c.tokens[j].kind != Tok::Word || c.tokens[i].lower != c.tokens[j].lower) return;
    const QString between = c.text.mid(c.tokens[i].end, c.tokens[j].start - c.tokens[i].end);
    if (!between.contains(QLatin1Char('\n')) && !between.contains(QChar(0x2028)) && !between.contains(QChar(0x2029)) && !between.contains(QChar(0x0B))) return;
    if (c.firstUpper(j) || (c.firstUpper(i) && !startsSentence(c, i))) return;
    int end = c.tokens[j].end;
    if (j + 1 < c.size() && c.tokens[j + 1].kind == Tok::Space && c.text.at(c.tokens[j + 1].start) == QLatin1Char(' ')) ++end;
    c.add(c.tokens[j].start, end, GK::Repetition, QCoreApplication::translate("Grammar", "Repeated word."), QString());
}

// "Really? yes." for "Really? Yes.": a small letter that begins a sentence after a question mark or an exclamation mark, before a word that only begins a sentence.
void smallLetterAfterMarkAt(Ctx &c, int i)
{
    const QSet<QString> &starters = WORDS("the", "this", "that", "these", "those", "it", "its", "if", "in", "on", "at", "we", "you", "they", "he", "she", "a", "an", "there", "here", "what", "when", "where", "why",
                                          "how", "who", "our", "my", "your", "their", "his", "her", "please", "now", "then", "however", "some", "many", "most", "one", "let");
    if (c.parenDepth > 0 || i < 1 || i + 2 >= c.size()) return;   // (a list of short questions inside brackets: "(a house? a condominium? where?)")
    if (c.tokens[i + 1].kind != Tok::Space || !c.plainSpaces(i + 1) || !c.isWord(i + 2) || !c.isWord(i - 1)) return;
    const int w = i + 2;
    if (c.original(w) != c.tokens[w].lower || !starters.contains(c.tokens[w].lower) || c.chunkAddress[w]) return;
    if (c.tokens[i - 1].lower.size() < 2 || c.firstUpper(i - 1)) return;   // (Yahoo! it: a name with its mark; "Wow" as a name)
    if (c.isWord(w + 2) && WORDS("said", "asked", "replied", "answered", "whispered", "shouted", "wondered", "added", "nodded", "thought", "wrote", "cried", "muttered", "demanded", "called").contains(c.tokens[w + 2].lower)) return;   // ("Did you see it? he asked.": the words of the one who spoke)
    const int after = w + 1 < c.size() && c.tokens[w + 1].kind == Tok::Space ? w + 2 : w + 1;
    if (after < c.size() && c.tokens[after].kind == Tok::Punct && QLatin1String("(.)").contains(c.text.at(c.tokens[after].start))) return;   // (code: "? if (x)", or a list: "? a. height")
    const int b1 = c.prevWord(i - 1);
    if (b1 < 0 || c.prevWord(b1) < 0) return;   // (a short fragment before the mark: "Where? how many?" is a list of questions)
    // (an echo question: "Is it done? you think it is done?")
    for (int t = w + 1, words = 0; t < c.size() && words <= 25; ++t) {
        c.step();
        if (c.tokens[t].kind == Tok::Word || c.tokens[t].kind == Tok::Number) {
            ++words;
        } else if (c.tokens[t].kind == Tok::Punct) {
            const QChar m = c.text.at(c.tokens[t].start);
            if (m == QLatin1Char('\'') || m == QChar(0x2019) || m == QLatin1Char('-') || m == QLatin1Char('/') || m == QLatin1Char(',')) continue;
            if (m == QLatin1Char('?')) return;
            break;
        }
    }
    const int s0 = c.tokens[w].start;
    c.add(s0, s0 + 1, GK::Capitalization, QCoreApplication::translate("Grammar", "Start a sentence with a capital letter."), QString(c.text.at(s0).toUpper()));
}

// "What do you want." for "What do you want?": a sentence that begins with a question word and a verb or with a verb, then a pronoun, and ends with a period.
void missingQuestionMarkAt(Ctx &c, int i)
{
    const QSet<QString> &qwords = WORDS("who", "what", "when", "where", "why", "how", "which");
    const QSet<QString> &aux = WORDS("is", "are", "was", "were", "do", "does", "did", "can", "could", "will", "would", "should", "have", "has", "had", "am", "may", "might", "must");
    const QSet<QString> &yesNo = WORDS("do", "does", "did", "can", "could", "will", "would", "should", "is", "are", "was", "were", "am", "have", "has", "had");
    const QSet<QString> &pronouns = WORDS("you", "i", "we", "they", "he", "she");
    if (!startsSentence(c, i) || c.original(i).at(0).isLower()) return;
    const QString &l = c.tokens[i].lower;
    int pron = -1;
    if (qwords.contains(l)) {
        const int j = e2Next(c, i, aux);
        if (j >= 0) {
            const int k = c.nextWord(j);
            if (k >= 0 && (pronouns.contains(e2Lower(c, k)) || e2Lower(c, k) == QLatin1String("it"))) pron = k;
        }
    } else if (yesNo.contains(l)) {
        pron = e2Next(c, i, pronouns);
    }
    if (pron < 0) return;
    int end = -1, words = 0;
    for (int t = pron + 1; t < c.size() && words <= 25; ++t) {
        c.step();
        const Token &tk = c.tokens[t];
        if (tk.kind == Tok::Word || tk.kind == Tok::Number) {
            ++words;
            continue;
        }
        if (tk.kind != Tok::Punct) continue;
        const QChar m = c.text.at(tk.start);
        if (m == QLatin1Char('\'') || m == QChar(0x2019) || m == QLatin1Char('-') || m == QLatin1Char('/')) continue;
        if (m == QLatin1Char('.')) end = t;
        break;   // (any other mark: a comma, a quote, a colon, a question mark: left alone)
    }
    if (end < 0 || !c.isWord(end - 1) || (end + 1 < c.size() && c.tokens[end + 1].kind != Tok::Space)) return;
    // (a sentence of three words or fewer, and the fixed forms said as a remark: "What do you know.", "Do you mind.", "How do you like that.")
    int sentenceWords = 0;
    for (int t = i; t < end; ++t)
        if (c.tokens[t].kind == Tok::Word || c.tokens[t].kind == Tok::Number) ++sentenceWords;
    if (sentenceWords <= 3 || WORDS("what do you know", "what do i know", "do you mind", "how do you like that", "how do you like it", "how do you do", "what can i say", "what did i tell you", "why do i even bother",
                                                                                                                                                  "why do i bother", "will you look at that", "can you believe it", "can you believe that").contains(c.text.mid(c.tokens[i].start, c.tokens[end].start - c.tokens[i].start).simplified().toLower())) return;
    const QString &lastWord = c.tokens[end - 1].lower;   // ("Can you see that Ms. Herman?", "MR. Smith", "St. Louis": the period is part of a short form)
    if (lastWord.size() == 1 || abbreviations().contains(lastWord) || WORDS("mr", "ms", "dr", "st", "mt", "jr", "sr", "no", "co", "lt", "ft").contains(lastWord) || (lastWord.size() <= 4 && allCaps(c, end - 1))) return;
    c.add(c.tokens[end].start, c.tokens[end].end, GK::Punctuation, QCoreApplication::translate("Grammar", "This sentence asks a question: end it with a question mark."), QStringLiteral("?"));
}

// "in regards to" for "regarding" (called for "regards"; "with regards to" is a phrase of the wordy-phrases rule).
void inRegardsToAt(Ctx &c, int i)
{
    const int p = c.prevWord(i), t = e2NextIs(c, i, QLatin1String("to"));
    if (p < 0 || t < 0) return;
    const QString &before = c.tokens[p].lower;
    if (before == QLatin1String("in")) replacePhrase(c, p, t, QStringLiteral("regarding"), GK::Style, QCoreApplication::translate("Grammar", "Use \"regarding\" here."));
}

// "I seen it" for "I saw it", "he done it" for "he did it": the past form used as the participle, without "have" (called for "seen" and "done").
void seenDoneAt(Ctx &c, int i)
{
    const QSet<QString> &objects = WORDS("it", "that", "this", "the", "what", "a", "all", "nothing", "everything");
    const int s = c.prevWord(i);
    if (s < 0 || !WORDS("i", "he", "she", "we", "they").contains(c.tokens[s].lower) || (c.tokens[s].lower == QLatin1String("i") && c.original(s) != QLatin1String("I"))) return;
    const bool seen = c.tokens[i].lower == QLatin1String("seen");
    const int p = c.prevWord(s);
    const QSet<QString> &conj = WORDS("and", "but", "because", "when", "while", "if", "that", "so", "then", "though", "although", "since", "as", "after", "before", "until", "or");
    if (p >= 0 && !conj.contains(c.tokens[p].lower)) return;   // (the pronoun must begin its clause: not "Have I seen", "What did he done", "Are we done so soon")
    if (!seen) {
        const int n = c.nextWord(i);
        if (n < 0 || !objects.contains(e2Lower(c, n))) return;
    }
    replacePhrase(c, i, i, seen ? QStringLiteral("saw") : QStringLiteral("did"), GK::Grammar,
                  QCoreApplication::translate("Grammar", "Use \"saw\" or \"did\" here; \"seen\" and \"done\" need \"have\" before them."));
}

// "couldn't of" and "would not of" for "couldn't have" and "would not have".
void modalNotOfAt(Ctx &c, int i)
{
    const QSet<QString> &notHave = WORDS("course", "the", "a", "an", "which", "whom", "whose", "these", "those", "them", "us", "you", "him", "her", "it", "all", "one", "any", "each", "both", "my", "your", "his",
                                         "our", "their", "this", "that", "what", "many", "some", "no", "itself", "its", "necessity", "right", "themselves", "himself", "herself");
    int of = -1;
    if (c.tokens[i].lower.endsWith(QLatin1String("n't"))) {
        of = e2NextIs(c, i, QLatin1String("of"));
    } else if (const int j = e2NextIs(c, i, QLatin1String("not")); j >= 0) {
        of = e2NextIs(c, j, QLatin1String("of"));
    }
    if (of < 0) return;
    const int n = c.nextWord(of);
    if (n >= 0 && notHave.contains(e2Lower(c, n))) return;
    c.add(c.tokens[of].start, c.tokens[of].end, GK::Grammar, QCoreApplication::translate("Grammar", "Use \"have\", not \"of\", after this word."), QStringLiteral("have"));
}
