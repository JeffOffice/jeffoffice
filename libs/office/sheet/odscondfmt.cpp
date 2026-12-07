#include "sheet/odscondfmt.h"

#include "sheet/cellref.h"
#include "sheet/odsformula.h"

#include <QStringList>

#include <cmath>

namespace jp::office::sheet {

namespace {

// `text` cut at the top-level commas (not inside a string, a quoted name, a bracket, or a parenthesis); one pass, no backtracking.
QStringList splitTopCommas(const QString &text)
{
    QStringList out;
    int depth = 0;
    bool inString = false, inQuote = false;
    qsizetype from = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (inString) {
            if (c == QLatin1Char('"')) inString = false;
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
        else if (c == QLatin1Char(',') && depth == 0) {
            out << text.mid(from, i - from);
            from = i + 1;
        }
    }
    out << text.mid(from);
    return out;
}

// The words inside the parentheses of `name(...)`, when `text` is exactly that; false otherwise.
bool callOf(const QString &text, const char *name, QString *inside)
{
    const QLatin1String head(name);
    if (!text.startsWith(head) || text.size() < head.size() + 2 || text[head.size()] != QLatin1Char('(') || !text.endsWith(QLatin1Char(')'))) return false;
    *inside = text.mid(head.size() + 1, text.size() - head.size() - 2);
    return true;
}

bool colorOfText(const QString &text, quint32 *rgb)
{
    if (text.size() != 7 || text[0] != QLatin1Char('#')) return false;
    bool ok = false;
    const quint32 v = text.mid(1).toUInt(&ok, 16);
    if (!ok) return false;
    *rgb = v & 0xFFFFFF;
    return true;
}

QString colorText(const ColorSpec &c, const Styles &styles)
{
    const quint32 rgb = styles.resolve(c, 0x000000) & 0xFFFFFF;
    return QLatin1Char('#') + QString::number(rgb, 16).rightJustified(6, QLatin1Char('0'));
}

bool boolOf(const QString &text, bool fallback)
{
    if (text == QLatin1String("true")) return true;
    if (text == QLatin1String("false")) return false;
    return fallback;
}

bool numberOf(const QString &text, double *out = nullptr)
{
    bool ok = false;
    const double v = text.trimmed().toDouble(&ok);
    if (out) *out = v;
    return ok && std::isfinite(v);
}

struct StopName {
    const char *name;
    CondValue::Type type;
};
const StopName kStops[] = {{"minimum", CondValue::Type::Min}, {"maximum", CondValue::Type::Max}, {"percent", CondValue::Type::Percent}, {"percentile", CondValue::Type::Percentile},
                           {"number", CondValue::Type::Number}, {"formula", CondValue::Type::Formula}, {"auto-minimum", CondValue::Type::AutoMin}, {"auto-maximum", CondValue::Type::AutoMax}};

bool stopToValue(const OdsCondEntry::Stop &s, const OdsFormulaIn &convert, CondValue *out)
{
    for (const StopName &n : kStops) {
        if (s.type != QLatin1String(n.name)) continue;
        out->type = n.type;
        switch (n.type) {
        case CondValue::Type::Number:
        case CondValue::Type::Percent:
        case CondValue::Type::Percentile:
            if (!numberOf(s.value)) return false;
            out->value = s.value.trimmed();
            return true;
        case CondValue::Type::Formula: return convert(s.value, &out->value) && !out->value.isEmpty();
        default: out->value.clear(); return true;
        }
    }
    return false;
}

QString quotedText(const QString &text)
{
    QString q = text;
    q.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + q + QLatin1Char('"');
}

// The text a string in quotes holds ("a ""b""" is a "b"); false when `text` is not exactly one such string.
bool unquoted(const QString &text, QString *out)
{
    if (text.size() < 2 || text[0] != QLatin1Char('"') || !text.endsWith(QLatin1Char('"'))) return false;
    QString s;
    for (qsizetype i = 1; i < text.size() - 1; ++i) {
        if (text[i] == QLatin1Char('"')) {
            if (i + 1 < text.size() - 1 && text[i + 1] == QLatin1Char('"')) {
                s += QLatin1Char('"');
                ++i;
                continue;
            }
            return false;
        }
        s += text[i];
    }
    *out = s;
    return true;
}

struct DateName {
    const char *file, *model;
};
const DateName kDates[] = {{"today", "today"},         {"yesterday", "yesterday"},   {"tomorrow", "tomorrow"},   {"last-7-days", "last7Days"}, {"this-week", "thisWeek"},
                           {"last-week", "lastWeek"},  {"next-week", "nextWeek"},    {"this-month", "thisMonth"}, {"last-month", "lastMonth"},  {"next-month", "nextMonth"}};

} // namespace

bool odsCondRangeOf(const QString &text, CellRange *out)
{
    auto cellOf = [](const QString &side, quint32 *row, quint32 *col) {
        bool quoted = false;
        qsizetype dot = -1;
        for (qsizetype i = 0; i < side.size(); ++i) {
            if (side[i] == QLatin1Char('\'')) quoted = !quoted;
            else if (side[i] == QLatin1Char('.') && !quoted) dot = i;
        }
        return odfCellOf(dot >= 0 ? side.mid(dot + 1) : side, row, col);
    };
    bool quoted = false;
    qsizetype colon = -1;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i] == QLatin1Char('\'')) quoted = !quoted;
        else if (text[i] == QLatin1Char(':') && !quoted) {
            colon = i;
            break;
        }
    }
    quint32 r1 = 0, c1 = 0, r2 = 0, c2 = 0;
    if (colon < 0) {
        if (!cellOf(text, &r1, &c1)) return false;
        r2 = r1;
        c2 = c1;
    } else if (!cellOf(text.left(colon), &r1, &c1) || !cellOf(text.mid(colon + 1), &r2, &c2)) {
        return false;
    }
    CellRange r;
    r.row1 = std::min(r1, r2);
    r.row2 = std::max(r1, r2);
    r.col1 = std::min(c1, c2);
    r.col2 = std::max(c1, c2);
    r.valid = true;
    *out = r;
    return true;
}

QVector<CellRange> odsCondRanges(const QString &target, qsizetype most, bool *over, bool *bad)
{
    QVector<CellRange> out;
    qsizetype from = 0;
    bool quoted = false;
    auto take = [&](qsizetype to) {
        if (to <= from) return;
        CellRange r;
        if (!odsCondRangeOf(target.mid(from, to - from), &r)) *bad = true;
        else if (out.size() >= most) *over = true;
        else out.append(r);
    };
    for (qsizetype i = 0; i < target.size(); ++i) {
        const QChar c = target[i];
        if (c == QLatin1Char('\'')) quoted = !quoted;
        else if (c.isSpace() && !quoted) {
            take(i);
            from = i + 1;
        }
    }
    take(target.size());
    return out;
}

bool odsCondEntryToRule(const OdsCondEntry &e, const OdsFormulaIn &convert, CondRule *out)
{
    using T = CondRule::Type;
    using O = CondRule::Operator;
    if (e.unreadable) return false;
    CondRule r;
    switch (e.kind) {
    case OdsCondEntry::Kind::Date: {
        for (const DateName &d : kDates)
            if (e.value == QLatin1String(d.file)) {
                r.type = T::TimePeriod;
                r.timePeriod = QLatin1String(d.model);
                *out = r;
                return true;
            }
        return false;
    }
    case OdsCondEntry::Kind::ColorScale: {
        if (e.stops.size() != 2 && e.stops.size() != 3) return false;
        r.type = T::ColorScale;
        for (const OdsCondEntry::Stop &s : e.stops) {
            CondValue v;
            quint32 rgb = 0;
            if (!stopToValue(s, convert, &v) || !colorOfText(s.color, &rgb)) return false;
            r.values.append(v);
            r.colors.append(ColorSpec::fromRgb(rgb));
        }
        *out = r;
        return true;
    }
    case OdsCondEntry::Kind::DataBar: {
        if (e.stops.size() != 2) return false;
        r.type = T::DataBar;
        for (const OdsCondEntry::Stop &s : e.stops) {
            CondValue v;
            if (!stopToValue(s, convert, &v)) return false;
            r.values.append(v);
        }
        quint32 rgb = 0x638EC6;
        const QString positive = e.attributes.value(QStringLiteral("positive-color"));
        if (!positive.isEmpty() && !colorOfText(positive, &rgb)) return false;
        r.colors.append(ColorSpec::fromRgb(rgb));
        r.gradient = boolOf(e.attributes.value(QStringLiteral("gradient")), true);
        r.showValue = boolOf(e.attributes.value(QStringLiteral("show-value")), true);
        const QString axis = e.attributes.value(QStringLiteral("axis-position"));
        r.axis = axis == QLatin1String("middle") ? CondRule::Axis::Middle : axis == QLatin1String("none") ? CondRule::Axis::None : CondRule::Axis::Automatic;
        auto percent = [&](const char *name, int fallback) {
            bool ok = false;
            const double v = e.attributes.value(QLatin1String(name)).toDouble(&ok);
            return ok && std::isfinite(v) ? int(std::clamp(v, 0.0, 100.0)) : fallback;
        };
        r.minLength = percent("min-length", 0);
        r.maxLength = percent("max-length", 100);
        if (r.maxLength < r.minLength) std::swap(r.minLength, r.maxLength);
        const QString negative = e.attributes.value(QStringLiteral("negative-color"));
        if (!negative.isEmpty()) {
            if (!colorOfText(negative, &rgb)) return false;
            r.negativeColor = ColorSpec::fromRgb(rgb);
        }
        const QString axisColor = e.attributes.value(QStringLiteral("axis-color"));
        if (!axisColor.isEmpty() && colorOfText(axisColor, &rgb)) r.axisColor = ColorSpec::fromRgb(rgb);
        *out = r;
        return true;
    }
    case OdsCondEntry::Kind::IconSet: {
        const QString set = e.attributes.value(QStringLiteral("icon-set-type"));
        if (set.isEmpty() || set.size() > 40 || e.stops.size() < 2 || e.stops.size() > 5) return false;
        for (const QChar c : set)
            if (!c.isLetterOrNumber()) return false;
        r.type = T::IconSet;
        r.iconSet = set;
        for (const OdsCondEntry::Stop &s : e.stops) {
            CondValue v;
            if (!stopToValue(s, convert, &v)) return false;
            r.values.append(v);
        }
        r.showValue = boolOf(e.attributes.value(QStringLiteral("show-value")), true);
        r.reverse = boolOf(e.attributes.value(QStringLiteral("reverse")), false);
        *out = r;
        return true;
    }
    case OdsCondEntry::Kind::Condition: break;
    }
    const QString text = e.value.trimmed();
    QString inside;
    // a comparison
    static const struct {
        const char *sign;
        O op;
    } signs[] = {{">=", O::GreaterThanOrEqual}, {"<=", O::LessThanOrEqual}, {"!=", O::NotEqual}, {"<>", O::NotEqual}, {">", O::GreaterThan}, {"<", O::LessThan}, {"=", O::Equal}};
    for (const auto &s : signs) {
        if (!text.startsWith(QLatin1String(s.sign))) continue;
        r.type = T::CellIs;
        r.op = s.op;
        if (!convert(text.mid(qstrlen(s.sign)).trimmed(), &r.formula1) || r.formula1.isEmpty()) return false;
        *out = r;
        return true;
    }
    if (callOf(text, "between", &inside) || callOf(text, "not-between", &inside)) {
        const QStringList parts = splitTopCommas(inside);
        if (parts.size() != 2) return false;
        r.type = T::CellIs;
        r.op = text.startsWith(QLatin1String("not-")) ? O::NotBetween : O::Between;
        if (!convert(parts[0].trimmed(), &r.formula1) || !convert(parts[1].trimmed(), &r.formula2) || r.formula1.isEmpty() || r.formula2.isEmpty()) return false;
        *out = r;
        return true;
    }
    if (callOf(text, "formula-is", &inside) || callOf(text, "is-true-formula", &inside)) {
        r.type = T::Expression;
        if (!convert(inside.trimmed(), &r.formula1) || r.formula1.isEmpty()) return false;
        *out = r;
        return true;
    }
    static const struct {
        const char *name;
        bool bottom, percent;
    } tops[] = {{"top-elements", false, false}, {"bottom-elements", true, false}, {"top-percent", false, true}, {"bottom-percent", true, true}};
    for (const auto &t : tops) {
        if (!callOf(text, t.name, &inside)) continue;
        bool ok = false;
        const int n = inside.trimmed().toInt(&ok);
        if (!ok || n < 1 || n > (t.percent ? 100 : 1000)) return false;
        r.type = T::Top10;
        r.rank = n;
        r.bottom = t.bottom;
        r.percent = t.percent;
        *out = r;
        return true;
    }
    static const struct {
        const char *name;
        bool above, equal;
    } averages[] = {{"above-average", true, false}, {"below-average", false, false}, {"above-equal-average", true, true}, {"below-equal-average", false, true}};
    for (const auto &a : averages) {
        if (text != QLatin1String(a.name) && text != QLatin1String(a.name) + QLatin1String("()")) continue;
        r.type = T::AboveAverage;
        r.above = a.above;
        r.equalAverage = a.equal;
        *out = r;
        return true;
    }
    if (text == QLatin1String("duplicate") || text == QLatin1String("unique")) {
        r.type = text == QLatin1String("duplicate") ? T::DuplicateValues : T::UniqueValues;
        *out = r;
        return true;
    }
    if (text == QLatin1String("is-error") || text == QLatin1String("is-no-error")) {
        r.type = text == QLatin1String("is-error") ? T::ContainsErrors : T::NotContainsErrors;
        *out = r;
        return true;
    }
    static const struct {
        const char *name;
        T type;
    } words[] = {{"contains-text", T::ContainsText}, {"not-contains-text", T::NotContainsText}, {"begins-with", T::BeginsWith}, {"ends-with", T::EndsWith}};
    for (const auto &w : words) {
        if (!callOf(text, w.name, &inside)) continue;
        if (!unquoted(inside.trimmed(), &r.text) || r.text.isEmpty() || r.text.size() > 255) return false;   // (a cell or an expression to look for is not held)
        r.type = w.type;
        *out = r;
        return true;
    }
    return false;
}

bool odsCondEntryXml(const CondRule &r, const QString &style, const QString &base, const Styles &styles, const OdsFormulaOut &say, QString *xml, QString *lost)
{
    using T = CondRule::Type;
    using O = CondRule::Operator;
    auto esc = [](const QString &s) {
        QString o = s.toHtmlEscaped();
        o.replace(QLatin1Char('"'), QLatin1String("&quot;"));
        return o;
    };
    auto stopXml = [&](const CondValue &v, const char *element, bool withColor, const ColorSpec &color) {
        const char *type = "number";
        switch (v.type) {
        case CondValue::Type::Number: type = "number"; break;
        case CondValue::Type::Percent: type = "percent"; break;
        case CondValue::Type::Max: type = "maximum"; break;
        case CondValue::Type::Min: type = "minimum"; break;
        case CondValue::Type::Formula: type = "formula"; break;
        case CondValue::Type::Percentile: type = "percentile"; break;
        case CondValue::Type::AutoMin: type = "auto-minimum"; break;
        case CondValue::Type::AutoMax: type = "auto-maximum"; break;
        }
        QString value = v.value;
        if (v.type == CondValue::Type::Formula) {
            if (!say(v.value, &value)) return QString();
        } else if (v.type == CondValue::Type::Max || v.type == CondValue::Type::Min || v.type == CondValue::Type::AutoMax || v.type == CondValue::Type::AutoMin) {
            value = QStringLiteral("0");
        }
        QString e = QStringLiteral("<calcext:%1 calcext:value=\"%2\" calcext:type=\"%3\"").arg(QLatin1String(element), esc(value), QLatin1String(type));
        if (withColor) e += QStringLiteral(" calcext:color=\"%1\"").arg(colorText(color, styles));
        return e + QStringLiteral("/>");
    };
    auto formulaOut = [&](const QString &model, QString *out) { return say(model, out); };
    QString body;
    QString condition;
    switch (r.type) {
    case T::CellIs: {
        static const char *signs[] = {"<", "<=", "=", "!=", ">=", ">"};
        QString f1, f2;
        if (!formulaOut(r.formula1, &f1)) return false;
        if (r.op == O::Between || r.op == O::NotBetween) {
            if (!formulaOut(r.formula2, &f2)) return false;
            condition = QStringLiteral("%1(%2,%3)").arg(r.op == O::Between ? QStringLiteral("between") : QStringLiteral("not-between"), f1, f2);
        } else {
            condition = QLatin1String(signs[int(r.op)]) + f1;
        }
        break;
    }
    case T::Expression: {
        QString f;
        if (!formulaOut(r.formula1, &f)) return false;
        condition = QStringLiteral("formula-is(%1)").arg(f);
        break;
    }
    case T::ContainsBlanks:
    case T::NotContainsBlanks:
    case T::ContainsText:
    case T::NotContainsText:
    case T::BeginsWith:
    case T::EndsWith:
    case T::ContainsErrors:
    case T::NotContainsErrors: {
        if (r.type == T::ContainsErrors || r.type == T::NotContainsErrors) {
            condition = r.type == T::ContainsErrors ? QStringLiteral("is-error") : QStringLiteral("is-no-error");
        } else if (r.type == T::ContainsBlanks || r.type == T::NotContainsBlanks) {
            const QString f = r.formula1.isEmpty() ? QStringLiteral("LEN(TRIM(%1))%2").arg(base.mid(base.lastIndexOf(QLatin1Char('.')) + 1), r.type == T::ContainsBlanks ? QStringLiteral("=0") : QStringLiteral(">0")) : r.formula1;
            QString out;
            if (!formulaOut(f, &out)) return false;
            condition = QStringLiteral("formula-is(%1)").arg(out);
        } else {
            const char *name = r.type == T::ContainsText ? "contains-text" : r.type == T::NotContainsText ? "not-contains-text" : r.type == T::BeginsWith ? "begins-with" : "ends-with";
            condition = QStringLiteral("%1(%2)").arg(QLatin1String(name), quotedText(r.text));
        }
        break;
    }
    case T::Top10: condition = QStringLiteral("%1-%2(%3)").arg(r.bottom ? QStringLiteral("bottom") : QStringLiteral("top"), r.percent ? QStringLiteral("percent") : QStringLiteral("elements")).arg(r.rank); break;
    case T::AboveAverage:
        if (r.stdDev > 0) {
            if (lost) *lost = QStringLiteral("standard deviations");
            return false;
        }
        condition = QStringLiteral("%1-%2average").arg(r.above ? QStringLiteral("above") : QStringLiteral("below"), r.equalAverage ? QStringLiteral("equal-") : QString());
        break;
    case T::DuplicateValues: condition = QStringLiteral("duplicate"); break;
    case T::UniqueValues: condition = QStringLiteral("unique"); break;
    case T::TimePeriod: {
        for (const DateName &d : kDates)
            if (r.timePeriod == QLatin1String(d.model)) {
                *xml = QStringLiteral("<calcext:date-is calcext:date=\"%1\" calcext:style=\"%2\"/>").arg(QLatin1String(d.file), esc(style));
                return true;
            }
        if (lost) *lost = QStringLiteral("dates");
        return false;
    }
    case T::ColorScale: {
        if (r.values.size() != 2 && r.values.size() != 3) return false;
        if (r.colors.size() != r.values.size()) return false;
        body = QStringLiteral("<calcext:color-scale>");
        for (qsizetype i = 0; i < r.values.size(); ++i) {
            const QString s = stopXml(r.values[i], "color-scale-entry", true, r.colors[i]);
            if (s.isEmpty()) return false;
            body += s;
        }
        *xml = body + QStringLiteral("</calcext:color-scale>");
        return true;
    }
    case T::DataBar: {
        if (r.values.size() != 2) return false;
        body = QStringLiteral("<calcext:data-bar");
        body += QStringLiteral(" calcext:positive-color=\"%1\"").arg(colorText(r.colors.isEmpty() ? ColorSpec::fromRgb(0x638EC6) : r.colors.first(), styles));
        if (r.negativeColor.isSet()) body += QStringLiteral(" calcext:negative-color=\"%1\"").arg(colorText(r.negativeColor, styles));
        if (!r.gradient) body += QStringLiteral(" calcext:gradient=\"false\"");
        body += QStringLiteral(" calcext:axis-position=\"%1\"").arg(r.axis == CondRule::Axis::Middle ? QStringLiteral("middle") : r.axis == CondRule::Axis::None ? QStringLiteral("none") : QStringLiteral("automatic"));
        if (r.axisColor.isSet()) body += QStringLiteral(" calcext:axis-color=\"%1\"").arg(colorText(r.axisColor, styles));
        body += QStringLiteral(" calcext:min-length=\"%1\" calcext:max-length=\"%2\"").arg(r.minLength).arg(r.maxLength);
        if (!r.showValue) body += QStringLiteral(" calcext:show-value=\"false\"");
        body += QLatin1Char('>');
        for (const CondValue &v : r.values) {
            const QString s = stopXml(v, "formatting-entry", false, ColorSpec());
            if (s.isEmpty()) return false;
            body += s;
        }
        *xml = body + QStringLiteral("</calcext:data-bar>");
        return true;
    }
    case T::IconSet: {
        if (r.values.size() < 2 || r.values.size() > 5) return false;
        body = QStringLiteral("<calcext:icon-set calcext:icon-set-type=\"%1\"").arg(esc(r.iconSet));
        if (!r.showValue) body += QStringLiteral(" calcext:show-value=\"false\"");
        if (r.reverse) body += QStringLiteral(" calcext:reverse=\"true\"");
        body += QLatin1Char('>');
        for (const CondValue &v : r.values) {
            const QString s = stopXml(v, "formatting-entry", false, ColorSpec());
            if (s.isEmpty()) return false;
            body += s;
        }
        *xml = body + QStringLiteral("</calcext:icon-set>");
        return true;
    }
    }
    *xml = QStringLiteral("<calcext:condition calcext:apply-style-name=\"%1\" calcext:value=\"%2\" calcext:base-cell-address=\"%3\"/>").arg(esc(style), esc(condition), esc(base));
    return true;
}

} // namespace jp::office::sheet
