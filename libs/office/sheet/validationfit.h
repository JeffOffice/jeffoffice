#pragma once
// What a rule for what may be entered needs so that every reader keeps all of it: its formulas are written for the first cell of its first range, and a rule has at most kMaxValidationRanges
// ranges. Both the .ods reader and the edits that make rules (a paste, a move) use these.

#include "sheet/sheetmodel.h"

#include <QVector>

namespace jp::office::sheet {

// The rule's formulas as they read for a first cell that is `dRow` rows and `dCol` columns from the one they were written for (a reference without "$" moves with it). A rule that has no
// formulas to move (type Any, or a list written out in quotes) is left as it is.
void moveRuleFormulas(Validation *rule, qint32 dRow, qint32 dCol);

// `range` put at the end of `ranges`, joined to the last one when it is next to it (the same rows and the next column, or the same columns and the next row).
void addJoinedRange(QVector<CellRange> *ranges, const CellRange &range);

// `ranges` with each range that is next to the one before it (the same rows and the next column, or the same columns and the next row) joined to it. The first range keeps its first cell.
QVector<CellRange> joinedRanges(const QVector<CellRange> &ranges);

// The rule as one rule when its ranges (joined) are no more than kMaxValidationRanges, else as several that share them out in order; each has formulas for its own first cell.
QVector<Validation> fittedRule(const Validation &rule);

} // namespace jp::office::sheet
