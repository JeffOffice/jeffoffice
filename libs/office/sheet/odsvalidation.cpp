#include "sheet/odsvalidation.h"

#include <QStringList>

namespace jp::office::sheet {

namespace {

// `text` cut at the top-level `sep` characters (not inside a string, a bracket, a parenthesis, or braces).
QStringList splitTop(const QString &text, QChar sep)
{
    QStringList out;
    int depth = 0;
    bool inString = false, inQuote = false;
    qsizetype from = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (inString) {
            if (c == QLatin1Char('"')) inString = false;   // (a doubled quote closes and opens again)
            continue;
        }
        if (inQuote) {
            if (c == QLatin1Char('\'')) inQuote = false;
            continue;
        }
        if (c == QLatin1Char('"')) inString = true;
        else if (c == QLatin1Char('\'') && depth > 0) inQuote = true;
        else if (c == QLatin1Char('(') || c == QLatin1Char('[') || c == QLatin1Char('{')) ++depth;
        else if (c == QLatin1Char(')') || c == QLatin1Char(']') || c == QLatin1Char('}')) depth = std::max(0, depth - 1);
        else if (c == sep && depth == 0) {
            out << text.mid(from, i - from);
            from = i + 1;
        }
    }
    out << text.mid(from);
    return out;
}

// The conditions joined by "and" at the top level.
QStringList splitAnd(const QString &text)
{
    QStringList out;
    int depth = 0;
    bool inString = false;
    qsizetype from = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (inString) {
            if (c == QLatin1Char('"')) inString = false;
            continue;
        }
        if (c == QLatin1Char('"')) inString = true;
        else if (c == QLatin1Char('(') || c == QLatin1Char('[') || c == QLatin1Char('{')) ++depth;
        else if (c == QLatin1Char(')') || c == QLatin1Char(']') || c == QLatin1Char('}')) depth = std::max(0, depth - 1);
        else if (depth == 0 && c.isSpace() && text.mid(i, 5) == QLatin1String(" and ")) {
            out << text.mid(from, i - from);
            from = i + 5;
            i += 4;
        }
    }
    out << text.mid(from);
    return out;
}

bool isStringLiteral(const QString &a) { return a.size() >= 2 && a.startsWith(QLatin1Char('"')) && a.endsWith(QLatin1Char('"')); }

QString unquoted(const QString &a)
{
    QString s = a.mid(1, a.size() - 2);
    s.replace(QLatin1String("\"\""), QLatin1String("\""));
    return s;
}

struct Condition {
    enum Kind { None, Whole, Decimal, Date, Time, Length, List, Custom } kind = None;
    bool hasCompare = false;
    Validation::Compare compare = Validation::Compare::Between;
    QString first, second;   // the limits (one for a comparison, two for a range), or the list's items joined, or the formula
    QStringList items;       // a list's arguments
};

// The comparison written as an operator after "cell-content()": "<=5" and so on.
bool compareOf(const QString &rest, Validation::Compare *compare, QString *operand)
{
    static const struct { const char *op; Validation::Compare c; } ops[] = {{">=", Validation::Compare::GreaterEqual}, {"<=", Validation::Compare::LessEqual}, {"!=", Validation::Compare::NotEqual},
                                                                         {"<>", Validation::Compare::NotEqual}, {"=", Validation::Compare::Equal}, {">", Validation::Compare::Greater},
                                                                         {"<", Validation::Compare::Less}};
    const QString r = rest.trimmed();
    for (const auto &o : ops)
        if (r.startsWith(QLatin1String(o.op))) {
            *compare = o.c;
            *operand = r.mid(qstrlen(o.op)).trimmed();
            return !operand->isEmpty();
        }
    return false;
}

// One condition of the text; false for one this code does not know.
bool onePart(QString part, Condition *c)
{
    part = part.trimmed();
    // ("of:" is the standard's prefix; "oooc:" is the one the older programs wrote, and a condition may have none)
    if (part.startsWith(QLatin1String("of:"))) part = part.mid(3);
    else if (part.startsWith(QLatin1String("oooc:"))) part = part.mid(5);
    const qsizetype open = part.indexOf(QLatin1Char('('));
    if (open <= 0) return false;
    const QString name = part.left(open);
    // the matching parenthesis
    int depth = 0;
    bool inString = false;
    qsizetype close = -1;
    for (qsizetype i = open; i < part.size() && close < 0; ++i) {
        const QChar ch = part[i];
        if (inString) {
            if (ch == QLatin1Char('"')) inString = false;
            continue;
        }
        if (ch == QLatin1Char('"')) inString = true;
        else if (ch == QLatin1Char('(')) ++depth;
        else if (ch == QLatin1Char(')') && --depth == 0) close = i;
    }
    if (close < 0) return false;
    const QString inner = part.mid(open + 1, close - open - 1).trimmed();
    const QString rest = part.mid(close + 1);
    auto setKind = [&](Condition::Kind k) {
        if (c->kind != Condition::None || !inner.isEmpty() || !rest.trimmed().isEmpty()) return false;
        c->kind = k;
        return true;
    };
    auto setCompare = [&](Validation::Compare cmp, const QString &a, const QString &b) {
        if (c->hasCompare) return false;
        c->hasCompare = true;
        c->compare = cmp;
        c->first = a;
        c->second = b;
        return true;
    };
    auto between = [&](Validation::Compare cmp) {
        if (!rest.trimmed().isEmpty()) return false;
        QStringList args = splitTop(inner, QLatin1Char(';'));
        if (args.size() == 1) args = splitTop(inner, QLatin1Char(','));   // (the other spreadsheet program writes, and reads, the comma where the standard's text has a semicolon)
        if (args.size() != 2 || args[0].trimmed().isEmpty() || args[1].trimmed().isEmpty()) return false;
        return setCompare(cmp, args[0].trimmed(), args[1].trimmed());
    };
    if (name == QLatin1String("cell-content-is-whole-number")) return setKind(Condition::Whole);
    if (name == QLatin1String("cell-content-is-decimal-number")) return setKind(Condition::Decimal);
    if (name == QLatin1String("cell-content-is-date")) return setKind(Condition::Date);
    if (name == QLatin1String("cell-content-is-time")) return setKind(Condition::Time);
    if (name == QLatin1String("cell-content-is-between")) return between(Validation::Compare::Between);
    if (name == QLatin1String("cell-content-is-not-between")) return between(Validation::Compare::NotBetween);
    if (name == QLatin1String("cell-content-text-length-is-between") || name == QLatin1String("cell-content-text-length-is-not-between")) {
        if (c->kind != Condition::None) return false;
        c->kind = Condition::Length;
        return between(name.contains(QLatin1String("-not-")) ? Validation::Compare::NotBetween : Validation::Compare::Between);
    }
    if (name == QLatin1String("cell-content") || name == QLatin1String("cell-content-text-length")) {
        if (!inner.isEmpty()) return false;
        if (name != QLatin1String("cell-content")) {
            if (c->kind != Condition::None) return false;
            c->kind = Condition::Length;
        }
        Validation::Compare cmp;
        QString operand;
        return compareOf(rest, &cmp, &operand) && setCompare(cmp, operand, QString());
    }
    if (name == QLatin1String("cell-content-is-in-list")) {
        if (c->kind != Condition::None || !rest.trimmed().isEmpty() || inner.isEmpty()) return false;
        c->kind = Condition::List;
        c->items = splitTop(inner, QLatin1Char(';'));
        return true;
    }
    if (name == QLatin1String("is-true-formula")) {
        if (c->kind != Condition::None || !rest.trimmed().isEmpty() || inner.isEmpty()) return false;
        c->kind = Condition::Custom;
        c->first = inner;
        return true;
    }
    return false;
}

QString paragraphsCut(QString text, qsizetype most, bool *cut)
{
    if (text.size() > most) {
        *cut = true;
        text.truncate(most);
    }
    return text;
}

} // namespace

bool odsRuleToValidation(const OdsRule &rule, const OdsFormulaIn &convert, Validation *out, bool *cut)
{
    Validation v;
    if (rule.unreadable) return false;
    const QString text = rule.condition.trimmed();
    Condition c;
    if (!text.isEmpty()) {
        for (const QString &part : splitAnd(text))
            if (!onePart(part, &c)) return false;
    }
    using K = Condition;
    using T = Validation::Type;
    if (c.kind == K::List || c.kind == K::Custom) {
        if (c.hasCompare) return false;
    } else if (c.kind == K::None) {
        if (c.hasCompare) return false;   // (a comparison of a value of any kind: the model's rules compare a kind of value)
    } else if (!c.hasCompare) {
        return false;   // (a kind of value with no limit)
    }
    switch (c.kind) {
    case K::None: v.type = T::Any; break;
    case K::Whole: v.type = T::Whole; break;
    case K::Decimal: v.type = T::Decimal; break;
    case K::Date: v.type = T::Date; break;
    case K::Time: v.type = T::Time; break;
    case K::Length: v.type = T::TextLength; break;
    case K::List: v.type = T::List; break;
    case K::Custom: v.type = T::Custom; break;
    }
    if (c.hasCompare) {
        v.compare = c.compare;
        if (!convert(c.first, &v.formula1)) return false;
        if (!c.second.isEmpty() && !convert(c.second, &v.formula2)) return false;
    }
    if (c.kind == K::Custom && !convert(c.first, &v.formula1)) return false;
    if (c.kind == K::List) {
        bool literals = true;
        for (const QString &raw : c.items) {
            const QString a = raw.trimmed();
            bool number = false;
            a.toDouble(&number);
            if (!isStringLiteral(a) && !number) literals = false;
        }
        if (literals) {
            QStringList items;
            for (const QString &raw : c.items) {
                const QString a = raw.trimmed();
                const QString item = isStringLiteral(a) ? unquoted(a) : a;
                if (item.contains(QLatin1Char(','))) return false;   // (the .xlsx form's list is text with commas between the items)
                items << item;
            }
            QString joined = items.join(QLatin1Char(','));
            if (joined.size() > kMaxValidationList) return false;   // (a typed list that long is one the other spreadsheet program asks to repair)
            joined.replace(QLatin1String("\""), QLatin1String("\"\""));
            v.formula1 = QLatin1Char('"') + joined + QLatin1Char('"');
        } else if (c.items.size() == 1) {
            if (!convert(c.items.first().trimmed(), &v.formula1)) return false;
        } else {
            return false;
        }
    }
    v.allowBlank = rule.allowEmpty;
    v.dropDown = rule.listButton;
    v.showInput = rule.hasHelp && rule.helpShown;
    v.showError = rule.hasError && rule.errorShown;
    v.style = rule.errorKind == QLatin1String("warning") ? Validation::Style::Warning : rule.errorKind == QLatin1String("information") ? Validation::Style::Information : Validation::Style::Stop;
    v.promptTitle = paragraphsCut(rule.helpTitle, kMaxValidationTitle, cut);
    v.prompt = paragraphsCut(rule.helpText, kMaxValidationMessage, cut);
    v.errorTitle = paragraphsCut(rule.errorTitle, kMaxValidationTitle, cut);
    v.error = paragraphsCut(rule.errorText, kMaxValidationMessage, cut);
    *out = v;
    return true;
}

bool odsConditionOf(const Validation &v, const OdsFormulaOut &say, QString *condition)
{
    using T = Validation::Type;
    using C = Validation::Compare;
    condition->clear();
    if (v.type == T::Any) return true;
    QString a, b;
    auto first = [&]() { return say(v.formula1, &a); };
    if (v.type == T::Custom) {
        if (!first()) return false;
        *condition = QStringLiteral("of:is-true-formula(%1)").arg(a);
        return true;
    }
    if (v.type == T::List) {
        if (v.formula1.size() >= 2 && v.formula1.startsWith(QLatin1Char('"')) && v.formula1.endsWith(QLatin1Char('"'))) {
            QString inner = v.formula1.mid(1, v.formula1.size() - 2);
            inner.replace(QLatin1String("\"\""), QLatin1String("\""));
            QStringList out;
            for (const QString &item : inner.split(QLatin1Char(','))) {
                bool number = false;
                item.toDouble(&number);
                QString quoted = item;
                quoted.replace(QLatin1String("\""), QLatin1String("\"\""));
                out << (number && item.trimmed() == item ? item : QLatin1Char('"') + quoted + QLatin1Char('"'));
            }
            *condition = QStringLiteral("of:cell-content-is-in-list(%1)").arg(out.join(QLatin1Char(';')));
            return true;
        }
        if (!first()) return false;
        *condition = QStringLiteral("of:cell-content-is-in-list(%1)").arg(a);
        return true;
    }
    if (!first()) return false;
    const bool two = v.compare == C::Between || v.compare == C::NotBetween;
    if (two && !say(v.formula2, &b)) return false;
    const bool length = v.type == T::TextLength;
    QString part;
    if (two) {
        part = QStringLiteral("%1(%2,%3)").arg(length ? (v.compare == C::Between ? "cell-content-text-length-is-between" : "cell-content-text-length-is-not-between")
                                                      : (v.compare == C::Between ? "cell-content-is-between" : "cell-content-is-not-between"), a, b);
    } else {
        const char *op = v.compare == C::Equal ? "=" : v.compare == C::NotEqual ? "!=" : v.compare == C::Greater ? ">" : v.compare == C::Less ? "<" : v.compare == C::GreaterEqual ? ">=" : "<=";
        part = QStringLiteral("%1()%2%3").arg(length ? "cell-content-text-length" : "cell-content", QLatin1String(op), a);
    }
    const char *kind = v.type == T::Whole ? "cell-content-is-whole-number() and " : v.type == T::Decimal ? "cell-content-is-decimal-number() and " : v.type == T::Date ? "cell-content-is-date() and "
                       : v.type == T::Time ? "cell-content-is-time() and " : "";
    *condition = QStringLiteral("of:") + QLatin1String(kind) + part;
    return true;
}

} // namespace jp::office::sheet
