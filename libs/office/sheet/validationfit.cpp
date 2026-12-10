#include "sheet/validationfit.h"

#include "sheet/refshift.h"

namespace jp::office::sheet {

void moveRuleFormulas(Validation *rule, qint32 dRow, qint32 dCol)
{
    if (dRow == 0 && dCol == 0) return;
    if (rule->type == Validation::Type::Any || (rule->type == Validation::Type::List && rule->formula1.startsWith(QLatin1Char('"')))) return;
    rule->formula1 = offsetFormula(rule->formula1, dRow, dCol);
    if (!rule->formula2.isEmpty()) rule->formula2 = offsetFormula(rule->formula2, dRow, dCol);
}

namespace {

bool firstCellMoved(const QVector<CellRange> &was, const QVector<CellRange> &now, qint32 *dRow, qint32 *dCol)
{
    if (was.isEmpty() || now.isEmpty() || !was.front().valid || !now.front().valid) return false;
    if (now.front().row1 == was.front().row1 && now.front().col1 == was.front().col1) return false;
    *dRow = qint32(qint64(now.front().row1) - qint64(was.front().row1));
    *dCol = qint32(qint64(now.front().col1) - qint64(was.front().col1));
    return true;
}

}   // namespace

void followFirstCell(Validation *rule, const QVector<CellRange> &was)
{
    qint32 dRow = 0, dCol = 0;
    if (firstCellMoved(was, rule->ranges, &dRow, &dCol)) moveRuleFormulas(rule, dRow, dCol);
}

void followFirstCell(CondRule *rule, const QVector<CellRange> &was)
{
    qint32 dRow = 0, dCol = 0;
    if (!firstCellMoved(was, rule->ranges, &dRow, &dCol)) return;
    rule->formula1 = offsetFormula(rule->formula1, dRow, dCol);
    if (!rule->formula2.isEmpty()) rule->formula2 = offsetFormula(rule->formula2, dRow, dCol);
    for (CondValue &v : rule->values)
        if (v.type == CondValue::Type::Formula) v.value = offsetFormula(v.value, dRow, dCol);
}

void addJoinedRange(QVector<CellRange> *ranges, const CellRange &r)
{
    if (!ranges->isEmpty() && r.valid && ranges->back().valid) {
        CellRange &last = ranges->back();
        if (last.col1 == r.col1 && last.col2 == r.col2 && quint64(last.row2) + 1 == r.row1) {
            last.row2 = r.row2;
            return;
        }
        if (last.row1 == r.row1 && last.row2 == r.row2 && quint64(last.col2) + 1 == r.col1) {
            last.col2 = r.col2;
            return;
        }
    }
    ranges->push_back(r);
}

QVector<CellRange> joinedRanges(const QVector<CellRange> &ranges)
{
    QVector<CellRange> out;
    out.reserve(ranges.size());
    for (const CellRange &r : ranges) addJoinedRange(&out, r);
    return out;
}

QVector<Validation> fittedRule(const Validation &rule)
{
    QVector<Validation> out;
    const QVector<CellRange> ranges = joinedRanges(rule.ranges);
    if (ranges.isEmpty() || !ranges.front().valid) {
        out.push_back(rule);
        return out;
    }
    for (qsizetype from = 0; from < ranges.size(); from += kMaxValidationRanges) {
        Validation one = rule;
        one.ranges = ranges.mid(from, kMaxValidationRanges);
        if (from > 0 && one.ranges.front().valid) moveRuleFormulas(&one, qint32(qint64(one.ranges.front().row1) - qint64(ranges.front().row1)), qint32(qint64(one.ranges.front().col1) - qint64(ranges.front().col1)));
        out.push_back(one);
    }
    return out;
}

} // namespace jp::office::sheet
