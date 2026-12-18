#pragma once
// What a person types into a cell, read as a spreadsheet reads it: a leading "=" starts a formula (checked here, with a plain message when it is not one); a number, a percent, an
// amount of money, a date, or a time is read in the person's own locale (its decimal mark, its separator of thousands, its currency sign, the order of day and month in its dates)
// and comes with the number format that shows it as it was typed (5% is 0.05 shown as 5%); TRUE, FALSE, and the errors are those; anything else is text. A cell holds 32,767
// characters, and a formula 8,192. No GUI.

#include "calc/dates.h"
#include "calc/value.h"
#include "core/syslocale.h"

#include <QDate>
#include <QLocale>
#include <QString>
#include <QStringList>

#include <functional>

namespace jp::office::sheet {

// The most characters a cell's text, and a formula, may have.
constexpr int kMaxCellChars = 32767;
constexpr int kMaxFormulaTypedChars = 8192;
constexpr int kMaxFormulaTypedDepth = 64;

struct Entry {
    enum class Kind : quint8 { Empty, Number, Text, Bool, Error, Formula } kind = Kind::Empty;
    double number = 0;                  // Number; 1 or 0 for Bool
    QString text;                       // Text; the formula for Formula, with no "=" in front
    jp::calc::ErrorKind error = jp::calc::ErrorKind::Null;
    // The number format the entry asks for, as a code ("0%", "$#,##0.00", "m/d/yyyy"); empty for none (General). The window gives it to a cell whose format is General.
    QString formatCode;
};

// The person's own signs and formats, which a QLocale made from a language cannot hold (a decimal mark or a short date set in the system's settings). Empty: the locale's own.
// What a worker thread reads a file with (it must not ask the system): jp::systemLocale() has them as text.
struct LocaleSigns {
    QString decimal, group, shortDate, currency, amText, pmText;
    static LocaleSigns of(const jp::SystemLocale &s) { return {s.decimalPoint, s.groupSeparator, s.shortDate, s.currencySign, s.amText, s.pmText}; }
};

// A locale object and the person's signs beside it. A QLocale converts to one with no signs (the locale's own are used), so the callers that pass QLocale() are as before.
struct EntryLocale {
    QLocale locale;
    LocaleSigns signs;
    // The language the names of functions, the errors, and TRUE and FALSE of a formula are written in (a column of the table in fnnames.h: "de"); empty: the English ones, and the file's
    // own array separators. `definedName` says whether a word is a name the workbook defines (it is then not TRUE or FALSE of the language).
    QString language;
    std::function<bool(const QString &)> definedName;
    EntryLocale() = default;
    EntryLocale(const QLocale &l, const LocaleSigns &s = LocaleSigns()) : locale(l), signs(s) {}
    static EntryLocale ofSystem()
    {
        const jp::SystemLocale s = jp::systemLocale();
        return EntryLocale(s.locale, LocaleSigns::of(s));
    }
    QString decimalPoint() const { return signs.decimal.isEmpty() ? locale.decimalPoint() : signs.decimal; }
    QString groupSeparator() const { return signs.group.isEmpty() ? locale.groupSeparator() : signs.group; }
    QString shortDateFormat() const { return signs.shortDate.isEmpty() ? locale.dateFormat(QLocale::ShortFormat) : signs.shortDate; }
    QString currencySymbol() const { return signs.currency.isEmpty() ? locale.currencySymbol(QLocale::CurrencySymbol) : signs.currency; }
    QString amText() const { return signs.amText.isEmpty() ? locale.amText() : signs.amText; }
    QString pmText() const { return signs.pmText.isEmpty() ? locale.pmText() : signs.pmText; }
};

struct EntryOptions {
    QLocale locale;                                                 // the person's
    LocaleSigns signs;                                              // and the signs and formats the locale object cannot hold
    jp::calc::DateSystem dateSystem = jp::calc::DateSystem::Date1900;
    QDate today;                                                    // the year of a date written without one; the current date when not valid
    bool textFormat = false;                                        // the cell's format is Text: everything but a formula stays as typed
    QString formulaLanguage;                                        // the language of the names in a formula (EntryLocale::language); empty: English
    std::function<bool(const QString &)> definedName;               // and whether a word is a name the workbook defines
    std::function<QString(const QString &)> definedNameCase;        // a name the workbook defines, as it is defined (any case in); empty for a word that is none
};

struct EntryResult {
    bool ok = true;
    Entry entry;
    QString problem;      // when not ok: what is wrong, in a sentence the person can read
    int problemAt = -1;   // and where in what was typed (a character), or -1
};

// Reads what was typed.
EntryResult readEntry(const QString &typed, const EntryOptions &options);
// Whether readEntry takes what was typed for a formula (it starts with =, or with a sign and then something that is not a number, a date, and the like), whether or not the formula can be read.
bool isFormulaEntry(const QString &typed, const EntryOptions &options = EntryOptions());

// A formula as a person types it, written as a file writes it: the names of functions in capitals, and the prefix "_xlfn." put before those that were added after the first release of the
// file format (without it the other programs take the name for a function of someone's own: STDEV.S is _xlfn.STDEV.S in a file). Text in quotes, names of sheets, and names a function
// does not have are left as they are. Reading a formula back for a person (displayFormula in grid/text.h) takes the prefixes away.
// Cell names and whole columns typed in lower case ("a1", "b:c") are written in capitals, TRUE and FALSE too, and a name `nameCase` knows (it gives the name as defined, or empty) as it is defined.
QString toFileFormula(const QString &typed, const std::function<QString(const QString &)> &nameCase = nullptr);
// The mark @ (one value of a block, the old rule of implicit intersection) and the function a file writes for it, _xlfn.SINGLE(...): `AtToCall` turns "@A1:A3" into "SINGLE(A1:A3)" (typed text, before the
// prefix is put on), `CallToAt` turns the call back into the mark (for a person to read), and `CallDropped` takes the call away (a copy as .xls or .ods, which have no such function: the formula there
// works by the old rule as it is).
enum class SingleMode { AtToCall, CallToAt, CallDropped };
QString singleCalls(const QString &s, SingleMode mode);
// The names (in capitals, sorted) of the functions that the file format writes with the prefix _xlfn. (those added after the format's first edition): what toFileFormula puts it before, whether or not
// this program has the function. FILTER and SORT are written with _xlfn._xlws.
const QStringList &prefixedFunctionNames();

// Formulas in a locale that writes a comma for the decimal point (German, French, Spanish, and many more): there the arguments of a function are separated by a semicolon, and a number
// has a comma in it ("=SUM(A1;A2)*0,5"). The file always has the format's own (commas between arguments, dots in numbers). `formulaFromLocale` turns what was typed into the file's,
// `formulaToLocale` the file's into what is typed; text in quotes, names of sheets, brackets, and braces are left as they are, and so is a formula in any other locale.
// With a language in the EntryLocale (fnnames.h), the names of functions, the errors, and TRUE and FALSE are the language's as well (English ones are read too), and in a locale with a
// decimal comma the constants of an array are written {1;2\3;4} (columns apart by a semicolon, rows by a backslash).
QString formulaFromLocale(const QString &typed, const QLocale &locale);
QString formulaFromLocale(const QString &typed, const EntryLocale &locale);
QString formulaToLocale(const QString &formula, const QLocale &locale);
QString formulaToLocale(const QString &formula, const EntryLocale &locale);

// What a cell is shown as when it is edited: the value as it would be typed to give the same value (a percent with its "%", a date in the locale's short form), not cut to the
// width of the cell. A text that would be read as something else (a number, a date, TRUE, a formula) has an apostrophe put in front.
// `formatCode` is the cell's number format.
QString editTextOfValue(const jp::calc::Value &value, const QString &formatCode, const EntryOptions &options);

} // namespace jp::office::sheet
