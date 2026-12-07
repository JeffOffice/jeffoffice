#pragma once
// The conditional formats of an OpenDocument spreadsheet (the calcext:conditional-formats of a sheet) and the model's rules (CondRule, the ones the .xlsx reader fills). A format has a
// target (the ranges it is for) and entries: conditions (a comparison, a formula, the top or bottom, the average, duplicates, text, errors), a kind of date, a color scale, a data bar,
// or an icon set. The condition of an entry is a text ("between(1,5)", "formula-is(MOD([.A1];2)=0)", "top-elements(3)"). The format a rule applies is a cell style, by name.

#include "sheet/odsvalidation.h"
#include "sheet/sheetmodel.h"
#include "sheet/styles.h"

#include <QHash>
#include <QString>
#include <QVector>

namespace jp::office::sheet {

// An entry as the document has it, before it is turned into the model's rule.
struct OdsCondEntry {
    enum class Kind : quint8 { Condition, Date, ColorScale, DataBar, IconSet } kind = Kind::Condition;
    QString value;        // the condition text, or the kind of date
    QString style;        // the cell style it applies
    QString base;         // the cell the references of the condition are relative to, as written ("Sheet1.B2")
    struct Stop {
        QString type, value, color;
    };
    QVector<Stop> stops;                 // a color scale's colors, a data bar's two ends, an icon set's cuts
    QHash<QString, QString> attributes;  // the other attributes of a data bar or an icon set, by local name
    bool unreadable = false;             // the condition was longer than any formula may be
};

struct OdsCondFormat {
    QString target;   // the ranges, as written (separated by spaces)
    QVector<OdsCondEntry> entries;
};

// The most stops a color scale, data bar, or icon set keeps (an icon set has up to five icons).
constexpr qsizetype kMaxOdsCondStops = 8;

// A range of the target as the model's ("Sheet1.A1:Sheet1.A8", "$Sheet1.$A$1:.$A$8", "Sheet1.C3"); false if it is none.
bool odsCondRangeOf(const QString &text, CellRange *out);
// The ranges of a target (at most `most`; `over` is set when there were more). Words that are no range are skipped, and `bad` is set.
QVector<CellRange> odsCondRanges(const QString &target, qsizetype most, bool *over, bool *bad);

// The model's rule for `entry`, without its ranges, priority, and differential format. False when the model cannot hold it (a kind of condition it has no rule for, a number that is no
// number, a formula that cannot be converted, a color scale with other than two or three colors).
bool odsCondEntryToRule(const OdsCondEntry &entry, const OdsFormulaIn &convert, CondRule *out);

// The entry the model's rule is written as. False when the standard's form cannot say it (a rule of a number of standard deviations, an unknown kind of date), with the words for what is
// left out in `lost` (empty when there is nothing). `first` is the first cell of the rule's first range ("A1"), `sheetName` the sheet it is on.
bool odsCondEntryXml(const CondRule &rule, const QString &style, const QString &base, const Styles &styles, const OdsFormulaOut &say, QString *xml, QString *lost);

} // namespace jp::office::sheet
