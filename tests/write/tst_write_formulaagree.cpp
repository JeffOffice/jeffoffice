// A table's formulas are worked out by JeffWrite's own formula code (libs/text/fields/fieldcode.cpp for the expression and the picture, apps/write/core/tableops.cpp for the cells
// that a name or a position word stands for). Moving them to the engine that JeffCrunch uses (libs/base/calc) is planned for after 1.0. Until then this test asks both the same
// questions and compares the answers, so that the two never drift apart unseen. Every difference is either gone or is listed in a table below with its reason; a listed difference is
// asserted, so the test fails (and someone looks) when either side changes.

#include "../isolatesettings.h"
#include "../localepin.h"
#include "calc/eval.h"
#include "calc/formula.h"
#include "calc/numfmt.h"
#include "calc/value.h"
#include "app/writeinfo.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "core/fieldops.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "fields/fieldcode.h"
#include "office/package.h"
#include <QTextBlock>

#include <QRegularExpression>
#include <QTest>
#include <QTextDocument>

#include <cmath>
#include <map>

using namespace jp;
using namespace jp::write;

namespace {

// ---- a table in a document

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray xml(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

QByteArray makeDocx(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"),
              xml(QByteArray("<w:styles ") + kNs + "><w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style></w:styles>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    return w.finish();
}

// The cells of a table, rows apart at "/" and cells apart at "|" ("5|x/|7": a number and a word, then an empty cell and a number). "@" is the cell that holds the formula. Every
// row has as many cells as the widest one.
using Rows = QVector<QStringList>;

Rows parseRows(const char *grid)
{
    Rows rows;
    for (const QString &row : QString::fromUtf8(grid).split(QLatin1Char('/'))) rows.push_back(row.split(QLatin1Char('|')));
    int wide = 0;
    for (const QStringList &r : std::as_const(rows)) wide = std::max(wide, int(r.size()));
    for (QStringList &r : rows)
        while (r.size() < wide) r << QString();
    return rows;
}

// The table as a document. With a `code`, the cell "@" holds a formula field of that code (its result "~" until it is worked out); else the cell holds "@" as words.
std::unique_ptr<WriteDoc> tableDoc(const Rows &rows, const QString &code = QString())
{
    QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>";
    for (int c = 0; c < rows[0].size(); ++c) body += "<w:gridCol w:w=\"1200\"/>";
    body += "</w:tblGrid>";
    for (const QStringList &r : rows) {
        body += "<w:tr>";
        for (const QString &cell : r) {
            const QByteArray text = cell.toHtmlEscaped().toUtf8();
            QByteArray paragraph = text.isEmpty() ? QByteArray("<w:p/>") : "<w:p><w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r></w:p>";
            if (!code.isNull() && cell == QLatin1String("@"))
                paragraph = "<w:p><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> =" + code.toHtmlEscaped().toUtf8() +
                            " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>~</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r></w:p>";
            body += "<w:tc><w:tcPr><w:tcW w:w=\"1200\" w:type=\"dxa\"/></w:tcPr>" + paragraph + "</w:tc>";
        }
        body += "</w:tr>";
    }
    body += "</w:tbl><w:p><w:r><w:t>after</w:t></w:r></w:p>";
    QString err;
    return WriteDoc::fromDocx(makeDocx(body), &err);
}

// ---- an answer

// What a formula came to: a number, or "an error" (any way of not giving a number: no value, an error value, a text).
struct Answer {
    bool error = true;
    double value = 0;
    QString shown() const { return error ? QStringLiteral("error") : QString::number(value, 'g', 15); }
};

Answer numberAnswer(double v)
{
    Answer a;
    a.error = !std::isfinite(v);
    a.value = v;
    return a;
}

// The listed answers of the known differences: "error", or a number.
Answer listed(const char *text)
{
    if (QLatin1String(text) == QLatin1String("error")) return Answer();
    return numberAnswer(QString::fromLatin1(text).toDouble());
}

// Two answers agree when both are errors, or both are numbers within a tolerance of one part in a billion (and 1e-9 near zero).
bool sameAnswer(const Answer &a, const Answer &b)
{
    if (a.error || b.error) return a.error == b.error;
    return std::fabs(a.value - b.value) <= 1e-9 * std::max(1.0, std::max(std::fabs(a.value), std::fabs(b.value)));
}

// ---- the table code's side

Answer tableCodeAnswer(WriteDoc &doc, int position, const QString &formula)
{
    auto cells = [&](const QString &name) { return tableCellValues(doc, position, name); };
    const std::optional<double> v = fields::evaluateFormula(formula, nullptr, nullptr, cells);
    return v ? numberAnswer(*v) : Answer();
}

// ---- the shared engine's side

class Grid : public calc::CellSource {
public:
    int sheetCount() const override { return 1; }
    int sheetIndex(const QString &name) const override { return name.compare(QLatin1String("Sheet1"), Qt::CaseInsensitive) == 0 ? 0 : -1; }
    calc::Value cell(int, quint32 row, quint32 col) const override
    {
        const auto f = m_cells.find({row, col});
        return f == m_cells.end() ? calc::Value() : f->second;
    }
    void visit(int, quint32 row1, quint32 col1, quint32 row2, quint32 col2, const std::function<bool(quint32, quint32, const calc::Value &)> &f) const override
    {
        for (const auto &[at, v] : m_cells)
            if (at.first >= row1 && at.first <= row2 && at.second >= col1 && at.second <= col2 && !f(at.first, at.second, v)) return;
    }
    void usedExtent(int, quint32 *rows, quint32 *cols) const override
    {
        *rows = *cols = 0;
        for (const auto &[at, v] : m_cells) {
            *rows = std::max(*rows, at.first + 1);
            *cols = std::max(*cols, at.second + 1);
        }
    }
    void set(quint32 row, quint32 col, const calc::Value &v) { m_cells[{row, col}] = v; }
    // A bookmark of the table code's is a defined name here.
    QString definedName(int, const QString &name) const override
    {
        const auto f = m_names.constFind(name.toLower());
        return f == m_names.constEnd() ? QString() : f.value();
    }
    void define(const QString &name, const QString &text) { m_names.insert(name.toLower(), text); }

private:
    std::map<std::pair<quint32, quint32>, calc::Value> m_cells;
    QHash<QString, QString> m_names;
};

// The way a cell's words become a value of the sheet: nothing for none, a number where the engine reads the words as one, else the words.
calc::Value valueOfWords(const QString &words)
{
    const QString t = words.trimmed();
    if (t.isEmpty()) return calc::Value();
    double n = 0;
    if (calc::textToNumber(t, calc::DateSystem::Date1900, &n)) return calc::Value::number(n);
    return calc::Value::text(t);
}

QString columnLetters(int col)
{
    QString s;
    for (int c = col + 1; c > 0; c = (c - 1) / 26) s.prepend(QChar('A' + (c - 1) % 26));
    return s;
}

QString cellName(int row, int col) { return columnLetters(col) + QString::number(row + 1); }

// The one helper that turns the table's question into the sheet's. A cell name (B2, A1:B3, in any case) is a sheet's own, as written. A position word (ABOVE, BELOW, LEFT, RIGHT) becomes
// the range of cells it stands for, by the rule of the specification (ECMA-376 17.16.3.5): the cells in that direction, nearest first, up to the first one that is blank or has no
// number in it; a direction with no cell (or one whose first cell is blank, which counts as 0 and adds nothing) is a cell far outside the table, which is empty. The table's own
// cell is left out of the grid, so a range that takes it in adds nothing for it, as the table code leaves it out.
QString sheetFormula(const QString &formula, const Rows &rows, int atRow, int atCol)
{
    const QString empty = QStringLiteral("ZZ500");
    auto numeric = [&](int r, int c) { return valueOfWords(rows[r][c]).isNumber(); };
    auto range = [&](int dr, int dc) {
        int r = atRow + dr, c = atCol + dc, last = 0;
        while (r >= 0 && c >= 0 && r < rows.size() && c < rows[0].size() && numeric(r, c)) {
            ++last;
            r += dr;
            c += dc;
        }
        if (last == 0) return empty;
        const int r1 = atRow + dr, c1 = atCol + dc, r2 = atRow + dr * last, c2 = atCol + dc * last;
        return cellName(std::min(r1, r2), std::min(c1, c2)) + QLatin1Char(':') + cellName(std::max(r1, r2), std::max(c1, c2));
    };
    static const QRegularExpression word(QStringLiteral("\\b(ABOVE|BELOW|LEFT|RIGHT)\\b"), QRegularExpression::CaseInsensitiveOption);
    QString out;
    qsizetype from = 0;
    for (QRegularExpressionMatchIterator it = word.globalMatch(formula); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += formula.mid(from, m.capturedStart() - from);
        const QString w = m.captured(1).toUpper();
        out += range(w == QLatin1String("ABOVE") ? -1 : w == QLatin1String("BELOW") ? 1 : 0, w == QLatin1String("LEFT") ? -1 : w == QLatin1String("RIGHT") ? 1 : 0);
        from = m.capturedEnd();
    }
    return out + formula.mid(from);
}

Answer sharedEngineAnswer(const Rows &rows, int atRow, int atCol, const QString &formula, const QMap<QString, QString> &bookmarks = QMap<QString, QString>())
{
    Grid grid;
    for (auto it = bookmarks.begin(); it != bookmarks.end(); ++it) grid.define(it.key(), it.value());
    for (int r = 0; r < rows.size(); ++r)
        for (int c = 0; c < rows[r].size(); ++c)
            if (!(r == atRow && c == atCol)) {
                const calc::Value v = valueOfWords(rows[r][c]);
                if (!v.isEmpty()) grid.set(quint32(r), quint32(c), v);
            }
    calc::ParseOptions options;
    options.row = quint32(atRow);
    options.col = quint32(atCol);
    const calc::ParseResult parsed = calc::parseFormula(sheetFormula(formula, rows, atRow, atCol), options);
    if (!parsed.ok()) return Answer();
    calc::Evaluator evaluator;
    calc::EvalContext context;
    context.source = &grid;
    context.row = quint32(atRow);
    context.col = quint32(atCol);
    context.now = 45366.5;
    calc::Value v = evaluator.evaluate(*parsed.program, context);
    if (v.isArray()) v = v.at(0, 0);
    // (a true or false is the 1 or 0 that the table's comparisons give)
    if (v.isNumber() || v.isBool()) return numberAnswer(v.number());
    return Answer();
}

// ---- the cases of the formulas

// A difference that stays: what each side answers, and why. The table code's answer is `table`, the shared engine's `shared`; `reference` says which one the specification (ECMA-376
// 17.16.3 and 17.16.4) agrees with: "table", "shared", "neither", or "unclear" where it says nothing.
struct Known {
    const char *table;
    const char *shared;
    const char *reference;
    const char *why;
};

struct Case {
    const char *name;
    const char *grid;      // the table; "@" is the cell with the formula
    const char *formula;   // as the table code writes it
    const char *sharedAs;  // the shared engine's formula where it is not the same text ("" for the same, position words turned into ranges)
    const Known *known;    // null where the two agree
};

#define KNOWN(name, table, shared, reference, why) static const Known name = {table, shared, reference, why}

KNOWN(kTextBreaksRun, "12", "3", "shared", "table code passes over a cell of words in a direction; the specification ends the run there");
KNOWN(kPowerRight, "512", "64", "shared", "table code takes 2^3^2 from the right; the specification groups operators of one precedence from the left");
KNOWN(kPowerMinus, "-4", "4", "shared", "table code takes -2^2 as -(2^2); the specification gives unary minus the highest precedence");
KNOWN(kWholeColumn, "error", "9", "shared", "table code does not know a whole column (B:B); the specification has it");
KNOWN(kWholeRow, "error", "6", "shared", "table code does not know a whole row (1:1); the specification has it");
KNOWN(kExponent, "error", "1000", "table", "table code has no exponent in a number; the specification says exponents are not supported");
KNOWN(kDefined, "0", "error", "shared-neither", "the shared engine has no DEFINED; the table code gives 0 for every argument (the specification asks 1 for a well formed one)");
KNOWN(kMaxNothing, "error", "0", "unclear", "MAX of no cells: table code has no answer, the shared engine gives 0");
KNOWN(kMinNothing, "error", "0", "unclear", "MIN of no cells: table code has no answer, the shared engine gives 0");
KNOWN(kSemicolon, "10", "error", "table", "the table code takes a semicolon between arguments as well as a comma (the specification says the document's list separator); the shared engine's formulas have the comma only");
KNOWN(kSumNothing, "0", "error", "unclear", "SUM() with no argument is 0 in the table code and a mistake in the shared engine");
KNOWN(kSpaceBeforeList, "3", "error", "table", "the table code allows a space between a function's name and its arguments, as the specification says; the shared engine does not");
KNOWN(kEuro, "5", "error", "unclear", "a cell with a euro sign counts as a number in the table code only");
KNOWN(kAndNothing, "0", "error", "unclear", "AND of nothing is 0 in the table code, an error in the shared engine");
KNOWN(kIfTwo, "error", "7", "table", "IF takes three arguments in the table code (the specification lists no IF); the shared engine accepts two");

KNOWN(kCommaInCell, "17", "error", "unclear", "the table code drops every comma in a cell's number (1,5 is 15); the shared engine reads commas only as groups of three");
KNOWN(kSpacePercent, "2.05", "error", "unclear", "a space before the percent sign in a cell is allowed by the table code only");
KNOWN(kPound, "5", "error", "unclear", "a cell with a pound sign counts as a number in the table code only");
KNOWN(kBareWord, "error", "5", "table", "a position word alone in an expression is no list for the table code (the specification allows it only as a function's one argument); the shared engine takes its first cell");
KNOWN(kChain, "error", "0", "neither", "the table code takes one comparison only; the shared engine puts true above every number, so 1<2<3 is false (the specification groups from the left: 1)");
KNOWN(kExactCompare, "0", "1", "unclear", "the table code compares the two doubles exactly; the shared engine compares them to 15 digits");
KNOWN(kDollar, "error", "6", "unclear", "the table code has no dollar sign in a cell name");
KNOWN(kNoSuchCell, "error", "1", "unclear", "a cell the table does not have is a mistake in the table code and an empty cell in the shared engine");
KNOWN(kNoSuchCellInCall, "error", "0", "unclear", "a cell the table does not have is a mistake in the table code and an empty cell in the shared engine");
KNOWN(kWordsByName, "error", "0", "unclear", "a cell of words named alone is a mistake in the table code; the shared engine passes over words in a call");

#undef KNOWN

const Case kCases[] = {
    // position words
    {"sum above", "10|2/20.5|4/@|", "SUM(ABOVE)", "", nullptr},
    {"sum left", "1|2.5|@", "SUM(LEFT)", "", nullptr},
    {"sum right", "@|4|5", "SUM(RIGHT)", "", nullptr},
    {"sum below", "@/4/5", "SUM(BELOW)", "", nullptr},
    {"above ends at an empty cell", "9/ /3/@", "SUM(ABOVE)", "", nullptr},
    {"above passes over words", "9/x/3/@", "SUM(ABOVE)", "", &kTextBreaksRun},
    {"left ends at words", "x|2|@", "SUM(LEFT)", "", nullptr},
    {"first cell blank adds nothing", "5/ /@", "SUM(ABOVE)", "", nullptr},
    {"no cell above", "@|1/3|4", "SUM(ABOVE)", "", nullptr},
    {"no cell right", "1|@", "SUM(RIGHT)", "", nullptr},
    {"position word in lower case", "4/5/@", "sum(above)", "", nullptr},
    {"position word in mixed case", "4/5/@", "Sum(Above)", "", nullptr},
    {"average above", "2/3/@", "AVERAGE(ABOVE)", "", nullptr},
    {"count below", "@|10/|20/|30/|xx", "COUNT(BELOW)", "", nullptr},
    {"max above", "4/9/-2/@", "MAX(ABOVE)", "", nullptr},
    {"min left", "4|9|-2|@", "MIN(LEFT)", "", nullptr},
    {"product left", "2|3|4|@", "PRODUCT(LEFT)", "", nullptr},
    {"count above", "1/2/3/@", "COUNT(ABOVE)", "", nullptr},
    {"position word in a sum", "1|2/3|4/@|", "SUM(ABOVE)+SUM(ABOVE)", "", nullptr},
    {"position word with arithmetic", "1|2|@", "SUM(LEFT)*10-1", "", nullptr},
    {"two position words", "1|2|@/3|4|5", "SUM(LEFT)+SUM(BELOW)", "", nullptr},
    {"max of nothing", "@|1", "MAX(ABOVE)", "", &kMaxNothing},
    {"min of nothing", "@|1", "MIN(LEFT)", "", &kMinNothing},
    {"average of nothing", "@|1", "AVERAGE(ABOVE)", "", nullptr},
    // spec example table, three of its formulas
    {"specification: average above", "12||/|10|/2|20|/3|xxx|/@||", "AVERAGE(ABOVE)", "", nullptr},
    {"specification: count below", "12|@/|10/2|20", "COUNT(BELOW)", "", nullptr},
    {"specification: sum left", "12||/|10|/2|20|@", "SUM(LEFT)", "", nullptr},
    // cell names and ranges
    {"cell name", "3|4/5|@", "A1+B1", "", nullptr},
    {"cell name in lower case", "3|4/5|@", "a2*b1", "", nullptr},
    {"sum of a list of cells", "1|2/3|4/5|@", "SUM(A1,B2,A3)", "", nullptr},
    {"list with semicolons", "1|2/3|4/5|@", "SUM(A1;B2;A3)", "", &kSemicolon},
    {"range in a column", "1|2/3|4/5|@", "SUM(A1:A3)", "", nullptr},
    {"range in a row", "1|2|3/4|5|6/7|8|@", "SUM(A1:C1)", "", nullptr},
    {"range over rows and columns", "1|2|3/4|5|6/7|8|@", "SUM(A1:B3)", "", nullptr},
    {"range written backwards", "1|2|3/4|5|6/7|8|@", "SUM(B2:A1)", "", nullptr},
    {"range with the formula's own cell", "1|2/3|@", "SUM(A1:B2)", "", nullptr},
    {"range past the table", "1|2/3|@", "SUM(A1:D9)", "", nullptr},
    {"range with an empty cell", "1|2/|4/5|@", "SUM(A1:B3)", "", nullptr},
    {"range with words", "1|x/3|4/5|@", "SUM(A1:B3)", "", nullptr},
    {"count of a range with words", "1|x/3|4/5|@", "COUNT(A1:B3)", "", nullptr},
    {"average of a range", "1|2/3|4/5|@", "AVERAGE(A1:B2)", "", nullptr},
    {"max of a range", "1|-7/3|4/5|@", "MAX(A1:B3)", "", nullptr},
    {"min of a range", "1|-7/3|4/5|@", "MIN(A1:B3)", "", nullptr},
    {"product of a range", "1|2/3|4/5|@", "PRODUCT(A1:B2)", "", nullptr},
    {"range in arithmetic", "1|2/3|4/5|@", "SUM(A1:A3)/COUNT(A1:A3)", "", nullptr},
    {"empty cell by name", "|2/3|@", "A1+1", "", nullptr},
    {"words by name", "x|2/3|@", "A1+1", "", nullptr},
    {"whole column", "1|2/3|4/5|@", "SUM(A:A)", "", &kWholeColumn},
    {"whole row", "1|2|3/4|5|@", "SUM(1:1)", "", &kWholeRow},
    // what a cell's words are
    {"currency and groups", "$1,200.50|2/@|", "A1+B1", "", nullptr},
    {"parentheses are negative", "(3)|2/@|", "A1+B1", "", nullptr},
    {"percent in a cell", "20%|2/@|", "A1+B1", "", nullptr},
    {"spaces around a number", " 7 |2/@|", "A1+B1", "", nullptr},
    {"euro sign in a cell", "€5|2/@|", "A1*1", "", &kEuro},
    {"minus sign in a cell", "-5|2/@|", "A1+B1", "", nullptr},
    {"decimal point in a cell", "0.25|2/@|", "A1+B1", "", nullptr},
    // operators
    {"add", "@", "2+3", "", nullptr},
    {"subtract", "@", "2-3", "", nullptr},
    {"multiply and add", "@", "2+3*4", "", nullptr},
    {"divide", "@", "7/2", "", nullptr},
    {"parentheses", "@", "(2+3)*4", "", nullptr},
    {"left to right division", "@", "100/10/5", "", nullptr},
    {"power", "@", "2^10", "", nullptr},
    {"power twice", "@", "2^3^2", "", &kPowerRight},
    {"power of a negative", "@", "-2^2", "", &kPowerMinus},
    {"fraction power", "@", "9^0.5", "", nullptr},
    {"unary minus", "@", "-3+5", "", nullptr},
    {"unary plus", "@", "+3*2", "", nullptr},
    {"double minus", "@", "5--3", "", nullptr},
    {"percent", "@", "50%", "", nullptr},
    {"percent of a product", "@", "200*15%", "", nullptr},
    {"equal", "@", "2=2", "", nullptr},
    {"not equal", "@", "2<>2", "", nullptr},
    {"less", "@", "1<2", "", nullptr},
    {"less or equal", "@", "2<=1", "", nullptr},
    {"greater", "@", "3>2", "", nullptr},
    {"greater or equal", "@", "2>=3", "", nullptr},
    {"comparison of sums", "1|2/3|4/@|", "SUM(A1:B1)<SUM(A2:B2)", "", nullptr},
    // functions
    {"ABS", "@", "ABS(-4.5)", "", nullptr},
    {"AND true", "@", "AND(1,2,3)", "", nullptr},
    {"AND false", "@", "AND(1,0)", "", nullptr},
    {"AND of nothing", "@", "AND()", "", &kAndNothing},
    {"DEFINED", "@", "DEFINED(5)", "", &kDefined},
    {"FALSE", "@", "FALSE", "", nullptr},
    {"TRUE", "@", "TRUE", "", nullptr},
    {"INT of a positive", "@", "INT(2.7)", "", nullptr},
    {"INT of a negative", "@", "INT(-2.5)", "", nullptr},
    {"MAX of numbers", "@", "MAX(3,9,-2)", "", nullptr},
    {"MIN of numbers", "@", "MIN(3,9,-2)", "", nullptr},
    {"MOD", "@", "MOD(21,5)", "", nullptr},
    {"MOD of a negative divisor", "@", "MOD(21,-5)", "", nullptr},
    {"MOD of a negative number", "@", "MOD(-21,5)", "", nullptr},
    {"MOD of two negatives", "@", "MOD(-21,-5)", "", nullptr},
    {"MOD with a fraction", "@", "MOD(7.5,2)", "", nullptr},
    {"MOD by zero", "@", "MOD(5,0)", "", nullptr},
    {"NOT of zero", "@", "NOT(0)", "", nullptr},
    {"NOT of a number", "@", "NOT(3)", "", nullptr},
    {"OR true", "@", "OR(0,0,2)", "", nullptr},
    {"OR false", "@", "OR(0,0)", "", nullptr},
    {"PRODUCT", "@", "PRODUCT(2,3,4)", "", nullptr},
    {"ROUND to places", "@", "ROUND(3.14159,2)", "", nullptr},
    {"ROUND half up", "@", "ROUND(2.5,0)", "", nullptr},
    {"ROUND half of a negative", "@", "ROUND(-2.5,0)", "", nullptr},
    {"ROUND to tens", "@", "ROUND(1234.5678,-2)", "", nullptr},
    {"ROUND of a decimal half", "@", "ROUND(2.675,2)", "", nullptr},
    {"SIGN positive", "@", "SIGN(12)", "", nullptr},
    {"SIGN negative", "@", "SIGN(-12)", "", nullptr},
    {"SIGN zero", "@", "SIGN(0)", "", nullptr},
    {"SUM of numbers", "@", "SUM(1,2,3)", "", nullptr},
    {"SUM of nothing", "@", "SUM()", "", &kSumNothing},
    {"IF true", "@", "IF(2>1,10,20)", "", nullptr},
    {"IF false", "@", "IF(2<1,10,20)", "", nullptr},
    {"IF with two arguments", "@", "IF(1,7)", "", &kIfTwo},
    {"function in lower case", "@", "abs(-2)", "", nullptr},
    {"space before the argument list", "@", "SUM (1,2)", "", &kSpaceBeforeList},
    // more of what a cell holds and how a formula is written
    {"group mark in a cell", "1,234|2/@|", "A1+B1", "", nullptr},
    {"one comma in a cell", "1,5|2/@|", "A1+B1", "", &kCommaInCell},
    {"exponent in a cell", "1e3|2/@|", "A1+B1", "", nullptr},
    {"space before a percent in a cell", "5 %|2/@|", "A1+B1", "", &kSpacePercent},
    {"word true in a cell", "TRUE|2/@|", "A1+B1", "", nullptr},
    {"word inf in a cell", "inf|2/@|", "A1+B1", "", nullptr},
    {"hex in a cell", "0x10|2/@|", "A1+B1", "", nullptr},
    {"plus sign in a cell", "+5|2/@|", "A1+B1", "", nullptr},
    {"date in a cell", "3/15/2024|2/@|", "A1+B1", "", nullptr},
    {"pound sign in a cell", "\u00a35|2/@|", "A1*1", "", &kPound},
    {"percent twice", "@", "50%%", "", nullptr},
    {"power of a negative exponent", "@", "2^-1", "", nullptr},
    {"minus before a bracket power", "@", "-(2)^2", "", &kPowerMinus},
    {"multiply by a negative", "@", "2*-3", "", nullptr},
    {"percent then multiply", "@", "10%*2", "", nullptr},
    {"thirds", "@", "1/3*3", "", nullptr},
    {"two position words in one call", "1|2/3|@/5|", "SUM(ABOVE,BELOW)", "", nullptr},
    {"range and a number in one call", "1|2/3|@", "SUM(A1:A2,5)", "", nullptr},
    {"two names in one call", "1|2/3|@", "AVERAGE(A1,B1)", "", nullptr},
    {"position word alone", "4/@", "ABOVE+1", "", &kBareWord},
    {"position word among numbers", "4/@", "MAX(ABOVE,10)", "", nullptr},
    {"fraction of places in ROUND", "@", "ROUND(1.2345,1.9)", "", nullptr},
    {"ROUND to many places", "@", "ROUND(1/3,20)", "", nullptr},
    {"INT of a large number", "@", "INT(123456789012.99)", "", nullptr},
    {"MOD of a large number", "@", "MOD(1000000000001,7)", "", nullptr},
    {"AVERAGE of a decimal", "@", "AVERAGE(0.1,0.2,0.3)", "", nullptr},
    {"AND with a comparison", "5|@", "AND(A1>1,A1<9)", "", nullptr},
    {"NOT of a comparison", "5|@", "NOT(A1=5)", "", nullptr},
    {"comparison in arithmetic", "5|@", "(A1>1)+(A1>9)", "", nullptr},
    {"chained comparison", "@", "1<2<3", "", &kChain},
    {"equal to a sum of decimals", "@", "0.1+0.2=0.3", "", &kExactCompare},
    {"cell name with a dollar sign", "5|@", "$A$1+1", "", &kDollar},
    {"cell name past the table", "5|@", "C9+1", "", &kNoSuchCell},
    {"cell name past the table in a call", "5|@", "SUM(C9)", "", &kNoSuchCellInCall},
    {"cell name of words in a call", "x|@", "SUM(A1)", "", &kWordsByName},
    {"cell name of nothing in a call", "|@", "SUM(A1)", "", nullptr},
    {"count of words by name", "x|@", "COUNT(A1)", "", &kWordsByName},
    {"tab", "@", "SUM(1,\t2)", "", nullptr},
    // numbers and troubles
    {"decimals", "@", "0.1+0.2", "", nullptr},
    {"negative results", "@", "-1.5*-2", "", nullptr},
    {"large number", "@", "123456789012*1000", "", nullptr},
    {"very large product", "@", "999999999999*999999999999", "", nullptr},
    {"overflow", "@", "9^999^2", "", nullptr},
    {"exponent in a number", "@", "1e3", "", &kExponent},
    {"number with a point only", "@", "5.+1", "", nullptr},
    {"number starting with a point", "@", ".5*2", "", nullptr},
    {"division by zero", "@", "1/0", "", nullptr},
    {"division by an empty cell", "5|@/|", "A1/B2", "", nullptr},
    {"zero over zero", "@", "0/0", "", nullptr},
    {"nested functions", "@", "ABS(MIN(3,-8,5))+MAX(ROUND(2.4,0),1)", "", nullptr},
    {"function of a position word in a function", "1|2|3|@", "ROUND(AVERAGE(LEFT)/3,2)", "", nullptr},
    {"nested if", "5|@", "IF(A1>3,IF(A1>4,1,2),3)", "", nullptr},
    {"unknown function", "@", "FROBNICATE(1)", "", nullptr},
    {"missing bracket", "@", "SUM(1,2", "", nullptr},
    {"word as a name", "@", "Total+1", "", nullptr},
    {"nothing", "@", " ", "", nullptr},
    {"words in arithmetic by name", "x|@", "A1*2", "", nullptr},
    {"average of nothing by function", "@", "AVERAGE()", "", nullptr},
    {"max of nothing by function", "@", "MAX()", "", nullptr},
};

constexpr int kCaseCount = int(sizeof(kCases) / sizeof(kCases[0]));

} // namespace

class FormulaAgreeTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        jp::initCore();
    }

    // Every case gives the same answer on both sides, or is a listed difference whose two answers are exactly as listed.
    void tableFormulasAgree_data()
    {
        QTest::addColumn<int>("index");
        for (int i = 0; i < kCaseCount; ++i) QTest::newRow(kCases[i].name) << i;
    }
    void tableFormulasAgree()
    {
        QFETCH(int, index);
        const Case &c = kCases[index];
        const Rows rows = parseRows(c.grid);
        int atRow = -1, atCol = -1;
        for (int r = 0; r < rows.size(); ++r)
            for (int k = 0; k < rows[r].size(); ++k)
                if (rows[r][k] == QLatin1String("@")) atRow = r, atCol = k;
        QVERIFY2(atRow >= 0, "the case has no cell with the formula");
        auto doc = tableDoc(rows);
        QVERIFY(doc);
        const QTextCursor found = doc->story()->find(QStringLiteral("@"));
        QVERIFY(!found.isNull());
        const QString formula = QString::fromUtf8(c.formula);
        const Answer table = tableCodeAnswer(*doc, found.selectionStart(), formula);
        const Answer shared = sharedEngineAnswer(rows, atRow, atCol, QString::fromUtf8(*c.sharedAs ? c.sharedAs : c.formula));
        // The field that holds the formula shows what the table code worked out: the number as a formula shows it with no picture, or its old result where there is none.
        {
            auto fieldDoc = tableDoc(rows, formula);
            QVERIFY(fieldDoc);
            updateFields(*fieldDoc);
            const QTextBlock cellBlock = fieldDoc->story()->findBlockByNumber(atRow * int(rows[0].size()) + atCol);
            const QString shownInCell = QString(cellBlock.text()).remove(QChar::ObjectReplacementCharacter);
            const QString wanted = table.error ? QStringLiteral("~") : fields::plainNumber(table.value);
            QVERIFY2(shownInCell == wanted, qPrintable(QStringLiteral("the field shows \"%1\", the table code's answer is \"%2\"").arg(shownInCell, wanted)));
        }
        const QString said = QStringLiteral("table code: %1, shared engine: %2").arg(table.shown(), shared.shown());
        if (!c.known) {
            QVERIFY2(sameAnswer(table, shared), qPrintable(said));
            return;
        }
        QVERIFY2(!sameAnswer(table, shared), qPrintable(QStringLiteral("the listed difference is gone (%1 / %2): %3").arg(QLatin1String(c.known->why), QLatin1String(c.known->reference), said)));
        QVERIFY2(sameAnswer(table, listed(c.known->table)), qPrintable(QStringLiteral("the table code's answer changed: ") + said));
        QVERIFY2(sameAnswer(shared, listed(c.known->shared)), qPrintable(QStringLiteral("the shared engine's answer changed: ") + said));
    }

    // A bookmark that holds a number is a name in a formula: the specification's own examples, and a name nothing holds.
    void bookmarksAreDefinedNames_data()
    {
        QTest::addColumn<QString>("formula");
        QTest::addColumn<bool>("works");
        QTest::newRow("percent of a price") << "Price*15%" << true;
        QTest::newRow("specification example") << "((-1+X^2)*3-Y)/2" << true;
        QTest::newRow("name in a call") << "SUM(X,Y,Price)" << true;
        QTest::newRow("name in lower case") << "price+1" << true;
        QTest::newRow("name of nothing") << "Nothing+1" << false;
    }
    void bookmarksAreDefinedNames()
    {
        QFETCH(QString, formula);
        QFETCH(bool, works);
        const QMap<QString, QString> held = {{QStringLiteral("Price"), QStringLiteral("26.5")}, {QStringLiteral("X"), QStringLiteral("4")}, {QStringLiteral("Y"), QStringLiteral("2")}};
        auto names = [&](const QString &name) -> std::optional<double> {
            for (auto it = held.begin(); it != held.end(); ++it)
                if (it.key().compare(name, Qt::CaseInsensitive) == 0) return it.value().toDouble();
            return std::nullopt;
        };
        const std::optional<double> v = fields::evaluateFormula(formula, names);
        const Answer table = v ? numberAnswer(*v) : Answer();
        const Answer shared = sharedEngineAnswer(parseRows("@"), 0, 0, formula, held);
        QCOMPARE(!table.error, works);
        QVERIFY2(sameAnswer(table, shared), qPrintable(QStringLiteral("table code: %1, shared engine: %2").arg(table.shown(), shared.shown())));
    }

    // Neither side reads the language of the person: a number in a cell, a decimal point in a formula, and a list separator mean the same in a language with a comma for the decimal.
    void answersDoNotDependOnTheLanguage()
    {
        auto answers = [](QLocale::Language language) {
            PinnedLocale pinned{QLocale(language)};
            QStringList out;
            for (const Case &c : kCases) {
                const Rows rows = parseRows(c.grid);
                int atRow = 0, atCol = 0;
                for (int r = 0; r < rows.size(); ++r)
                    for (int k = 0; k < rows[r].size(); ++k)
                        if (rows[r][k] == QLatin1String("@")) atRow = r, atCol = k;
                auto doc = tableDoc(rows);
                const QTextCursor found = doc->story()->find(QStringLiteral("@"));
                out << tableCodeAnswer(*doc, found.selectionStart(), QString::fromUtf8(c.formula)).shown() +
                           QLatin1Char('/') + sharedEngineAnswer(rows, atRow, atCol, QString::fromUtf8(c.formula)).shown();
            }
            return out;
        };
        QCOMPARE(answers(QLocale::German), answers(QLocale::English));
    }

    // The table is a list, not the whole story: the cases cover what the table code supports.
    void theCasesAreMany()
    {
        QVERIFY(kCaseCount >= 60);
        int known = 0;
        for (const Case &c : kCases) known += c.known ? 1 : 0;
        QVERIFY(known < kCaseCount / 4);
    }
};

QTEST_MAIN(FormulaAgreeTests)
#include "tst_write_formulaagree.moc"
