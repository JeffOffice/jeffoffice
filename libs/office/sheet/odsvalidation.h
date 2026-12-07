#pragma once
// The rules of data validation of an OpenDocument spreadsheet (table:content-validation) and the model's rule (Validation, the one the .xlsx reader fills). A rule's condition is a text
// ("of:cell-content-is-whole-number() and cell-content-is-between(1;10)"); the cells that name the rule (table:content-validation-name) are the ranges it is for.

#include "sheet/sheetmodel.h"

#include <QString>

#include <functional>

namespace jp::office::sheet {

// A rule as the document defines it, before it is turned into the model's.
struct OdsRule {
    QString name, condition, baseCell;   // baseCell: the cell the references of the condition are relative to ("Sheet1.B2"), as written
    bool allowEmpty = true;
    bool listButton = true;   // display-list is not "none" (nor "no", which another program writes)
    bool unreadable = false;  // the condition was longer than any formula may be, and is not kept
    bool hasHelp = false, helpShown = true;
    QString helpTitle, helpText;
    bool hasError = false, errorShown = true;
    QString errorKind;   // stop, warning, or information
    QString errorTitle, errorText;
};

// A formula of the condition (OpenFormula, no "of:=") as the model's text; false if it cannot be converted.
using OdsFormulaIn = std::function<bool(const QString &, QString *)>;
// The model's text as OpenFormula, with no "of:=" in front; false if it cannot be said.
using OdsFormulaOut = std::function<bool(const QString &, QString *)>;

// The model's rule for `rule`, without its ranges. False when the model cannot hold the condition (a kind of value with no limit, a comparison with no kind of value, a list with an item that
// has a comma in it or one longer than a typed list may be, a formula that cannot be converted). `cut` is set when a title or a message was longer than the .xlsx form's.
bool odsRuleToValidation(const OdsRule &rule, const OdsFormulaIn &convert, Validation *out, bool *cut);

// The condition and the messages of the model's rule as the standard's. False when a formula cannot be said. The text of a rule that has no condition is empty (a rule of any value).
bool odsConditionOf(const Validation &rule, const OdsFormulaOut &say, QString *condition);

} // namespace jp::office::sheet
