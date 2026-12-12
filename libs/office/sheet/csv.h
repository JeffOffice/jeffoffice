#pragma once
// A text file of delimited values (.csv, .tsv, .txt), read as a workbook of one sheet. The file is taken as it is found:
//  - its encoding is UTF-8 (with or without the byte order mark) or UTF-16 (with the mark, either byte order); a file that is not valid UTF-8 is in the code page of the person's
//    language (Windows-1252 unless the language is one with its own: Japanese, Chinese, Korean, the Cyrillic, Greek, Turkish, Hebrew, Arabic, Baltic, Vietnamese, Thai, and
//    Central European ones);
//  - its delimiter is the comma, semicolon, tab, or vertical bar that splits the first lines into the same number of fields most often (a first line `sep=;` says it);
//  - fields in quotes may hold the delimiter, line breaks, and quotes (a quote written twice); a quote that is never closed makes the rest of the file one field;
//  - each field is read as a person would type it into a cell, in the person's locale (read through readEntry, entry.h): a number (1.234,5 in German), a percent, an amount of money,
//    a date or time, TRUE or FALSE, an error; a field that begins with "=" is text, unless the person chose to read formulas (CsvImport::readFormulas), when it is a formula; anything else is text, as is a field that begins with an apostrophe (kept as it is).
//    Three choices keep what a number or a date would lose: a field of digits only that begins with a zero (a postal code, an identifier: 007) and one of more than 15 digits (a card or
//    an account number) stay text, which the common spreadsheet program turns into a number and so drops the zeros and the digits after the 15th; and a text that only looks like a date
//    stays text (two small numbers with a dash or slash, 1-2 or 3/4, and a month's name joined to a number, as the gene MARCH1 is named).
// The sheet limits are enforced: what is past the last row or column of a sheet, a field longer than a cell holds, is not read, and the sheet says so (Sheet::error).
// The file is read in pieces as it is scanned, so a file far larger than the memory its cells take is read in the memory its cells take, and the first rows can be had at once.

#include "sheet/csvimport.h"
#include "sheet/foreignbook.h"

#include <QByteArray>
#include <QHash>
#include <QLocale>
#include "sheet/entry.h"
#include <QSet>
#include <QString>

#include <memory>

namespace jp::office::sheet {


// What the first bytes of a file say about its form.
struct CsvForm {
    CsvEncoding encoding = CsvEncoding::Utf8;
    QChar delimiter = QLatin1Char(',');
    bool sepLine = false;      // the first line is `sep=x`: it names the delimiter and holds no data
    int codePage = 1252;       // for Legacy
    QString lineEnd = QStringLiteral("\r\n");   // the lines end as the first one of the file does: "\r\n", "\n", or "\r"
};

// Whether the file name ends as a file of delimited values does (.csv, .tsv, .txt, any case).
bool isDelimitedName(const QString &path);

// The form of a file from its bytes (as much as is needed) and its name (.tsv says tab when the lines don't).
CsvForm detectCsvForm(const QByteArray &bytes, const QString &fileName, const EntryLocale &locale);

// The code page of the person's language, for a file that is not Unicode.
int legacyCodePageFor(const QLocale &locale);

// The first rows of the file as the choices would read them, for the preview that is shown before the file is opened: the text of each field (cut to kCsvPreviewFieldChars), and for a
// column read as a date, the date as year-month-day (or the text, if it is no date in that order). At most kCsvPreviewRows rows and kCsvPreviewColumns columns, from the first
// kCsvPreviewBytes of the file. `form`, if given, gets the form the choices (or the file) come to; `columns` the number of columns the widest row has.
QVector<QStringList> csvPreview(const QByteArray &file, const QString &fileName, const CsvImport &choices, const EntryLocale &locale, CsvForm *form = nullptr, int *columns = nullptr);

// The text of the file as `choices` (and, for what they leave open, the file's own form) say it is encoded, without its byte order mark or a `sep=` line, for text that is split by something other than
// the file reader (a file brought into cells that are already there). At most `maxBytes` of the file are decoded; when more was there, `cut` is set and the text ends at a line end. Empty when the file is empty
// or is no text.
QString decodeDelimitedText(const QByteArray &file, const QString &fileName, const CsvImport &choices, const EntryLocale &locale, qint64 maxBytes, bool *cut);

// The kind each column of a file should be read as, guessed from its first kCsvGuessRows rows (not the row of names when `firstRowNames`), for the import preview to propose. Only what the data proves:
//  - As typed (a number) only when every value that is there is a number in the marks `choices` names, with no plus sign, no zero in front of more digits, no more than 15 digits, and no exponent (1E5);
//  - a date in an order only when every value is three numbers with a slash, dash, dot, or space between that read as a date in that order and in no other; a column whose dates fit more than one order
//    (05/06/2024) is Text, and `dateOrderUnclear` says so for it, so the preview can offer the choice;
//  - Text for everything else: words, a mix of kinds, any other way of writing a date or time, and a column with no value.
// The columns past kCsvPreviewColumns are not looked at (the caller reads them as text). The work is bounded by the first kCsvPreviewBytes of the file and kCsvGuessRows rows of kCsvPreviewColumns columns.
struct CsvGuess {
    QVector<CsvColumn> columns;       // one for each column found, in order
    QVector<bool> dateOrderUnclear;   // the column's dates fit more than one order, so it is Text for now
    bool namesFound = false;          // the first row looks like names: text over values that are all numbers or dates
    bool columnsCut = false;          // there are more than kCsvPreviewColumns columns
    qint64 fieldsLooked = 0;          // the fields that were looked at (for tests)
};
CsvGuess guessCsvColumns(const QByteArray &file, const QString &fileName, const CsvImport &choices, const EntryLocale &locale, bool firstRowNames);

class CsvBook : public ForeignBook {
public:
    // The most characters of one field (a cell holds 32,767).
    static constexpr int kMaxFieldChars = 32767;
    // Reads the file's form and makes the sheet's name and the formats the typed entry asks for. False, with a message, if the file is empty or holds no text this can read.
    static std::shared_ptr<const CsvBook> open(const QByteArray &file, const QString &fileName, const Limits &limits, const EntryLocale &locale, WorkbookInfo *info,
                                               SharedStrings *shared, Styles *styles, QString *error);
    bool readSheet(int index, const Limits &limits, const std::function<bool(qint64)> &progress, qint64 stopAfterRow, qint64 screenRows, Sheet *out) const override;
    QStringList skipped() const override { return QStringList(); }
    QString kind() const override { return QStringLiteral(".csv"); }
    const CsvForm &form() const { return m_form; }
    // The file as it was read, and the quote it was read with (null for none): what a save of the sheet unchanged is made from.
    const QByteArray &bytes() const { return m_data; }
    QChar quote() const { return m_import.quote; }

private:
    CsvBook() = default;
    QByteArray m_data;
    CsvForm m_form;
    CsvImport m_import;
    EntryLocale m_locale;
    qint64 m_skip = 0;                  // bytes before the data: the byte order mark and the `sep=` line
    QHash<QString, quint32> m_formats;  // the cell format of each number format code a typed entry asks for
    QSet<QString> m_words;              // the words a number, a date, or a time may have in it
    QSet<QString> m_months;             // of them, the names of the months
};

} // namespace jp::office::sheet
