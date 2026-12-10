#pragma once
// What a rule for what may be entered needs so that every reader keeps all of it: its formulas are written for the first cell of its first range, and a rule has at most kMaxValidationRanges
// ranges. Both the .ods reader and the edits that make rules (a paste, a move) use these.

#include "sheet/sheetmodel.h"

#include <QVector>

namespace jp::office::sheet {

// The rule's formulas as they read for a first cell that is `dRow` rows and `dCol` columns from the one they were written for (a reference without "$" moves with it). A rule that has no
// formulas to move (type Any, or a list written out in quotes) is left as it is.
void moveRuleFormulas(Validation *rule, qint32 dRow, qint32 dCol);

// The rule (of validation or of conditional formatting) now kept for `rule->ranges` instead of `was`: when the first cell of the first range is not the one it was, the formulas are written again
// for the first cell that is first now, so every cell left reads what it read before. The ranges of the rule are the new ones (set before the call).
void followFirstCell(Validation *rule, const QVector<CellRange> &was);
void followFirstCell(CondRule *rule, const QVector<CellRange> &was);

// `range` put at the end of `ranges`, joined to the last one when it is next to it (the same rows and the next column, or the same columns and the next row).
void addJoinedRange(QVector<CellRange> *ranges, const CellRange &range);

// `ranges` with each range that is next to the one before it (the same rows and the next column, or the same columns and the next row) joined to it. The first range keeps its first cell.
QVector<CellRange> joinedRanges(const QVector<CellRange> &ranges);

// The rule as one rule when its ranges (joined) are no more than kMaxValidationRanges, else as several that share them out in order; each has formulas for its own first cell.
QVector<Validation> fittedRule(const Validation &rule);

} // namespace jp::office::sheet
