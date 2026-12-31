#include "app/equationtab.h"
#include <QPointer>

#include "app/icons.h"
#include "app/plaintext.h"
#include "app/ribbonbuilder.h"
#include "app/settings.h"
#include "app/uistyle.h"
#include "io/blocklibrary.h"
#include "wml/wmlmathedit.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMessageBox>
#include <QMouseEvent>
#include <QGridLayout>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>
#include <QWidgetAction>

namespace jp {

namespace {

constexpr QChar kOpenMark(0x2039), kCloseMark(0x203A);

// A place to fill, with its sample text.
QString fill(const QString &sample) { return QString(kOpenMark) + sample + QString(kCloseMark); }

QVector<EquationCategory> makeCategories()
{
    const QString a = fill(QStringLiteral("a")), b = fill(QStringLiteral("b")), x = fill(QStringLiteral("x")), n = fill(QStringLiteral("n")), i = fill(QStringLiteral("i"));
    const QString y = fill(QStringLiteral("y")), c = fill(QStringLiteral("c")), d = fill(QStringLiteral("d")), m1 = fill(QStringLiteral("1")), m0 = fill(QStringLiteral("0"));
    auto v = [](const char *id, const QString &name, const QString &line, const QString &uni, const QString &latex) { return EquationVariant{QString::fromLatin1(id), name, line, uni, latex}; };
    QVector<EquationCategory> all;
    all.push_back({QStringLiteral("fraction"), QCoreApplication::translate("EquationTab", "Fraction"), QStringLiteral("divide"),
                   {v("stacked", QCoreApplication::translate("EquationTab", "Stacked Fraction"), a + QStringLiteral("/") + b, a + QStringLiteral("/") + b, QStringLiteral("\\frac{") + a + QStringLiteral("}{") + b + QStringLiteral("}")),
                    v("derivative", QCoreApplication::translate("EquationTab", "Derivative"), QStringLiteral("d") + y + QStringLiteral("/d") + x, QStringLiteral("d") + y + QStringLiteral("/d") + x,
                      QStringLiteral("\\frac{d") + y + QStringLiteral("}{d") + x + QStringLiteral("}")),
                    v("reciprocal", QCoreApplication::translate("EquationTab", "Reciprocal"), QStringLiteral("1/") + x, QStringLiteral("1/") + x, QStringLiteral("\\frac{1}{") + x + QStringLiteral("}"))}});
    all.push_back({QStringLiteral("script"), QCoreApplication::translate("EquationTab", "Script"), QStringLiteral("superscript"),
                   {v("sup", QCoreApplication::translate("EquationTab", "Superscript"), x + QStringLiteral("^") + n, x + QStringLiteral("^") + n, x + QStringLiteral("^{") + n + QStringLiteral("}")),
                    v("sub", QCoreApplication::translate("EquationTab", "Subscript"), x + QStringLiteral("_") + i, x + QStringLiteral("_") + i, x + QStringLiteral("_{") + i + QStringLiteral("}")),
                    v("supsub", QCoreApplication::translate("EquationTab", "Subscript and Superscript"), x + QStringLiteral("_") + i + QStringLiteral("^") + n, x + QStringLiteral("_") + i + QStringLiteral("^") + n,
                      x + QStringLiteral("_{") + i + QStringLiteral("}^{") + n + QStringLiteral("}"))}});
    all.push_back({QStringLiteral("radical"), QCoreApplication::translate("EquationTab", "Radical"), QStringLiteral("radical"),
                   {v("sqrt", QCoreApplication::translate("EquationTab", "Square Root"), QStringLiteral("sqrt(") + x + QStringLiteral(")"), QString(QChar(0x221A)) + QStringLiteral("(") + x + QStringLiteral(")"),
                      QStringLiteral("\\sqrt{") + x + QStringLiteral("}")),
                    v("root", QCoreApplication::translate("EquationTab", "Root with Degree"), QStringLiteral("sqrt[") + n + QStringLiteral("](") + x + QStringLiteral(")"), QString(QChar(0x221A)) + QStringLiteral("(") + n + QStringLiteral("&") + x + QStringLiteral(")"),
                      QStringLiteral("\\sqrt[") + n + QStringLiteral("]{") + x + QStringLiteral("}"))}});
    all.push_back({QStringLiteral("integral"), QCoreApplication::translate("EquationTab", "Integral"), QStringLiteral("square-function"),
                   {v("limits", QCoreApplication::translate("EquationTab", "Integral with Limits"), QStringLiteral("\\int_") + a + QStringLiteral("^") + b + QStringLiteral(" ") + x, QString(QChar(0x222B)) + QStringLiteral("_") + a + QStringLiteral("^") + b + QStringLiteral(" ") + x,
                      QStringLiteral("\\int_{") + a + QStringLiteral("}^{") + b + QStringLiteral("} ") + x),
                    v("plain", QCoreApplication::translate("EquationTab", "Integral"), QStringLiteral("\\int ") + x, QString(QChar(0x222B)) + QStringLiteral(" ") + x, QStringLiteral("\\int ") + x)}});
    all.push_back({QStringLiteral("operator"), QCoreApplication::translate("EquationTab", "Large Operator"), QStringLiteral("sigma"),
                   {v("sum", QCoreApplication::translate("EquationTab", "Sum"), QStringLiteral("\\sum_(") + i + QStringLiteral("=1)^") + n + QStringLiteral(" ") + x, QString(QChar(0x2211)) + QStringLiteral("_(") + i + QStringLiteral("=1)^") + n + QStringLiteral(" ") + x,
                      QStringLiteral("\\sum_{") + i + QStringLiteral("=1}^{") + n + QStringLiteral("} ") + x),
                    v("product", QCoreApplication::translate("EquationTab", "Product"), QStringLiteral("\\prod_(") + i + QStringLiteral("=1)^") + n + QStringLiteral(" ") + x, QString(QChar(0x220F)) + QStringLiteral("_(") + i + QStringLiteral("=1)^") + n + QStringLiteral(" ") + x,
                      QStringLiteral("\\prod_{") + i + QStringLiteral("=1}^{") + n + QStringLiteral("} ") + x),
                    v("sumPlain", QCoreApplication::translate("EquationTab", "Sum without Limits"), QStringLiteral("\\sum ") + x, QString(QChar(0x2211)) + QStringLiteral(" ") + x, QStringLiteral("\\sum ") + x)}});
    all.push_back({QStringLiteral("bracket"), QCoreApplication::translate("EquationTab", "Bracket"), QStringLiteral("parentheses"),
                   {v("round", QCoreApplication::translate("EquationTab", "Parentheses"), QStringLiteral("\\left( ") + x + QStringLiteral(" \\right)"), QStringLiteral("(") + x + QStringLiteral(")"), QStringLiteral("\\left( ") + x + QStringLiteral(" \\right)")),
                    v("square", QCoreApplication::translate("EquationTab", "Square Brackets"), QStringLiteral("\\left[ ") + x + QStringLiteral(" \\right]"), QStringLiteral("[") + x + QStringLiteral("]"), QStringLiteral("\\left[ ") + x + QStringLiteral(" \\right]")),
                    v("curly", QCoreApplication::translate("EquationTab", "Braces"), QStringLiteral("\\left\\{ ") + x + QStringLiteral(" \\right\\}"), QStringLiteral("{") + x + QStringLiteral("}"), QStringLiteral("\\left\\{ ") + x + QStringLiteral(" \\right\\}"))}});
    all.push_back({QStringLiteral("function"), QCoreApplication::translate("EquationTab", "Function"), QStringLiteral("variable"),
                   {v("sin", QCoreApplication::translate("EquationTab", "Sine"), QStringLiteral("sin(") + x + QStringLiteral(")"), QStringLiteral("sin(") + x + QStringLiteral(")"), QStringLiteral("\\sin(") + x + QStringLiteral(")")),
                    v("cos", QCoreApplication::translate("EquationTab", "Cosine"), QStringLiteral("cos(") + x + QStringLiteral(")"), QStringLiteral("cos(") + x + QStringLiteral(")"), QStringLiteral("\\cos(") + x + QStringLiteral(")")),
                    v("tan", QCoreApplication::translate("EquationTab", "Tangent"), QStringLiteral("tan(") + x + QStringLiteral(")"), QStringLiteral("tan(") + x + QStringLiteral(")"), QStringLiteral("\\tan(") + x + QStringLiteral(")")),
                    v("log", QCoreApplication::translate("EquationTab", "Logarithm"), QStringLiteral("log(") + x + QStringLiteral(")"), QStringLiteral("log(") + x + QStringLiteral(")"), QStringLiteral("\\log(") + x + QStringLiteral(")")),
                    v("ln", QCoreApplication::translate("EquationTab", "Natural Logarithm"), QStringLiteral("ln(") + x + QStringLiteral(")"), QStringLiteral("ln(") + x + QStringLiteral(")"), QStringLiteral("\\ln(") + x + QStringLiteral(")"))}});
    all.push_back({QStringLiteral("accent"), QCoreApplication::translate("EquationTab", "Accent"), QStringLiteral("chevron-up"),
                   {v("hat", QCoreApplication::translate("EquationTab", "Hat"), QStringLiteral("\\hat{") + x + QStringLiteral("}"), QStringLiteral("\\hat(") + x + QStringLiteral(")"), QStringLiteral("\\hat{") + x + QStringLiteral("}")),
                    v("bar", QCoreApplication::translate("EquationTab", "Bar"), QStringLiteral("\\bar{") + x + QStringLiteral("}"), QStringLiteral("\\bar(") + x + QStringLiteral(")"), QStringLiteral("\\bar{") + x + QStringLiteral("}")),
                    v("vec", QCoreApplication::translate("EquationTab", "Vector"), QStringLiteral("\\vec{") + x + QStringLiteral("}"), QStringLiteral("\\vec(") + x + QStringLiteral(")"), QStringLiteral("\\vec{") + x + QStringLiteral("}")),
                    v("tilde", QCoreApplication::translate("EquationTab", "Tilde"), QStringLiteral("\\tilde{") + x + QStringLiteral("}"), QStringLiteral("\\tilde(") + x + QStringLiteral(")"), QStringLiteral("\\tilde{") + x + QStringLiteral("}")),
                    v("over", QCoreApplication::translate("EquationTab", "Overbar"), QStringLiteral("\\overline{") + x + QStringLiteral("}"), QStringLiteral("\\overline(") + x + QStringLiteral(")"), QStringLiteral("\\overline{") + x + QStringLiteral("}"))}});
    all.push_back({QStringLiteral("limit"), QCoreApplication::translate("EquationTab", "Limit"), QStringLiteral("arrow-right"),
                   {v("lim", QCoreApplication::translate("EquationTab", "Limit"), QStringLiteral("lim_(") + x + QStringLiteral("\\to ") + a + QStringLiteral(") ") + y, QStringLiteral("lim_(") + x + QStringLiteral("\\to ") + a + QStringLiteral(") ") + y,
                      QStringLiteral("\\lim_{") + x + QStringLiteral("\\to ") + a + QStringLiteral("} ") + y),
                    v("max", QCoreApplication::translate("EquationTab", "Maximum"), QStringLiteral("max_(") + x + QStringLiteral(") ") + y, QStringLiteral("max_(") + x + QStringLiteral(") ") + y, QStringLiteral("\\max_{") + x + QStringLiteral("} ") + y),
                    v("min", QCoreApplication::translate("EquationTab", "Minimum"), QStringLiteral("min_(") + x + QStringLiteral(") ") + y, QStringLiteral("min_(") + x + QStringLiteral(") ") + y, QStringLiteral("\\min_{") + x + QStringLiteral("} ") + y)}});
    auto op = [&](const char *id, const QString &name, const char *symbol) {
        const QString s = QString::fromLatin1(symbol);
        return v(id, name, a + QStringLiteral(" \\") + s + QStringLiteral(" ") + b, a + QStringLiteral(" \\") + s + QStringLiteral(" ") + b, a + QStringLiteral(" \\") + s + QStringLiteral(" ") + b);
    };
    all.push_back({QStringLiteral("op"), QCoreApplication::translate("EquationTab", "Operator"), QStringLiteral("equal"),
                   {op("times", QCoreApplication::translate("EquationTab", "Times"), "times"), op("pm", QCoreApplication::translate("EquationTab", "Plus or Minus"), "pm"), op("neq", QCoreApplication::translate("EquationTab", "Not Equal"), "neq"), op("approx", QCoreApplication::translate("EquationTab", "Approximately Equal"), "approx"), op("to", QCoreApplication::translate("EquationTab", "Arrow"), "to")}});
    all.push_back({QStringLiteral("matrix"), QCoreApplication::translate("EquationTab", "Matrix"), QStringLiteral("grid-2x2"),
                   {v("two", QCoreApplication::translate("EquationTab", "2 by 2 Matrix"), QStringLiteral("\\pmatrix{") + a + QStringLiteral(" & ") + b + QStringLiteral(" \\\\ ") + c + QStringLiteral(" & ") + d + QStringLiteral("}"),
                      QStringLiteral("(\\matrix(") + a + QStringLiteral("&") + b + QStringLiteral("@") + c + QStringLiteral("&") + d + QStringLiteral("))"),
                      QStringLiteral("\\begin{pmatrix} ") + a + QStringLiteral(" & ") + b + QStringLiteral(" \\\\ ") + c + QStringLiteral(" & ") + d + QStringLiteral(" \\end{pmatrix}")),
                    v("identity", QCoreApplication::translate("EquationTab", "Identity Matrix"), QStringLiteral("\\pmatrix{") + m1 + QStringLiteral(" & ") + m0 + QStringLiteral(" \\\\ ") + m0 + QStringLiteral(" & ") + m1 + QStringLiteral("}"),
                      QStringLiteral("(\\matrix(") + m1 + QStringLiteral("&") + m0 + QStringLiteral("@") + m0 + QStringLiteral("&") + m1 + QStringLiteral("))"),
                      QStringLiteral("\\begin{pmatrix} ") + m1 + QStringLiteral(" & ") + m0 + QStringLiteral(" \\\\ ") + m0 + QStringLiteral(" & ") + m1 + QStringLiteral(" \\end{pmatrix}")),
                    v("column", QCoreApplication::translate("EquationTab", "Column of Two"), QStringLiteral("\\pmatrix{") + a + QStringLiteral(" \\\\ ") + b + QStringLiteral("}"), QStringLiteral("(\\matrix(") + a + QStringLiteral("@") + b + QStringLiteral("))"),
                      QStringLiteral("\\begin{pmatrix} ") + a + QStringLiteral(" \\\\ ") + b + QStringLiteral(" \\end{pmatrix}"))}});
    return all;
}

QString textOf(const EquationVariant &variant, EquationSyntax syntax)
{
    switch (syntax) {
    case EquationSyntax::UnicodeMath: return variant.unicode;
    case EquationSyntax::Latex: return variant.latex;
    default: return variant.line;
    }
}

QString cleaned(QString text)
{
    text.remove(kOpenMark);
    text.remove(kCloseMark);
    return text;
}

} // namespace

const QVector<EquationCategory> &equationCategories()
{
    static const QVector<EquationCategory> all = makeCategories();
    return all;
}

const QVector<EquationSymbolGroup> &equationSymbolGroups()
{
    static const QVector<EquationSymbolGroup> all = [] {
        QVector<EquationSymbolGroup> g;
        g.push_back({QStringLiteral("greek"), QCoreApplication::translate("EquationTab", "Greek Letters"),
                     QString::fromUtf8("αβγδεζηθικλμνξοπρστυφχψω" "ΓΔΘΛΞΠΣΦΨΩ" "ϵϑϖϱϕ")});
        g.push_back({QStringLiteral("operators"), QCoreApplication::translate("EquationTab", "Operators"), QString::fromUtf8("±∓×÷·∘∗⊕⊗∧∨∩∪∖⋅∙")});
        g.push_back({QStringLiteral("relations"), QCoreApplication::translate("EquationTab", "Relations"), QString::fromUtf8("≠≈≡≤≥≪≫∝∈∉⊂⊆⊃⊇∼≅∣⊥∥")});
        g.push_back({QStringLiteral("arrows"), QCoreApplication::translate("EquationTab", "Arrows"), QString::fromUtf8("←→↔⇐⇒⇔↑↓↦⟵⟶⟷")});
        g.push_back({QStringLiteral("others"), QCoreApplication::translate("EquationTab", "Sets and Logic"), QString::fromUtf8("∅∞∀∃¬∴∵∂∇ℏℕℤℚℝℂ°′″…⋯⋮⋱")});
        // The four groups below hold only symbols no group above has, and only those the bundled fonts draw (resources/fonts: Caladea and DejaVu Sans). Left out for that reason: the script
        // and fraktur letters of the supplementary plane, U+210A, U+2312, U+2313, U+2316, U+299B, and U+299C.
        g.push_back({QStringLiteral("letterlike"), QCoreApplication::translate("EquationTab", "Letter-Like Symbols"), QString::fromUtf8("ℜℑℵℶℷℸℓ℘ℎℯℴ℧℩ⅅⅆⅇⅈⅉ℃℉")});
        g.push_back({QStringLiteral("negated"), QCoreApplication::translate("EquationTab", "Negated Relations"), QString::fromUtf8("≮≯≰≱≴≵≁≄≆≇≉≭≢⊀⊁⋠⋡⊄⊅⊈⊉⊊⊋⋢⋣∌∄∤∦⊬⊭≨≩")});
        g.push_back({QStringLiteral("scripts"), QCoreApplication::translate("EquationTab", "Scripts"), QString::fromUtf8("ℬℰℱℋℐℒℳℛℭℌℨ" "𝔸𝔹𝔻𝔼𝔽𝔾ℍ𝕀𝕁𝕂𝕃𝕄ℙ𝕆𝕊𝕋𝕌𝕍𝕎𝕏𝕐" "𝟘𝟙")});
        g.push_back({QStringLiteral("geometry"), QCoreApplication::translate("EquationTab", "Geometry"), QString::fromUtf8("∠∡∢∟⊾⊿△▽▲▼□▭▱◇○●⬠⬡⌀")});
        return g;
    }();
    return all;
}

QString equationSymbolName(const QString &symbol)
{
    if (symbol.isEmpty()) return QString();
    const char32_t cp = symbol.size() == 2 && symbol[0].isHighSurrogate() ? QChar::surrogateToUcs4(symbol[0], symbol[1]) : symbol[0].unicode();
    // The letters of the three alphabets: the capital the character is a form of is its compatibility decomposition.
    static const QString script = QString::fromUtf8("ℬℰℱℋℐℒℳℛ"), fraktur = QString::fromUtf8("ℭℌℨ");
    const QString base = QString::fromUcs4(&cp, 1).normalized(QString::NormalizationForm_KC);
    if (base.size() == 1 && base[0].isLetter() && base[0].isUpper()) {
        if (script.contains(symbol[0])) return QCoreApplication::translate("EquationTab", "Script Capital %1").arg(base);
        if (fraktur.contains(symbol[0])) return QCoreApplication::translate("EquationTab", "Fraktur Capital %1").arg(base);
        if (cp >= 0x1D538 && cp <= 0x1D56B) return QCoreApplication::translate("EquationTab", "Double-Struck Capital %1").arg(base);
        if (cp == 0x210D || cp == 0x2119) return QCoreApplication::translate("EquationTab", "Double-Struck Capital %1").arg(base);
    }
    struct Named {
        char32_t cp;
        const char *name;
    };
    static const Named table[] = {
        {0x211C, QT_TRANSLATE_NOOP("EquationTab", "Real Part")}, {0x2111, QT_TRANSLATE_NOOP("EquationTab", "Imaginary Part")}, {0x2135, QT_TRANSLATE_NOOP("EquationTab", "Aleph")},
        {0x2136, QT_TRANSLATE_NOOP("EquationTab", "Beth")}, {0x2137, QT_TRANSLATE_NOOP("EquationTab", "Gimel")}, {0x2138, QT_TRANSLATE_NOOP("EquationTab", "Daleth")},
        {0x2113, QT_TRANSLATE_NOOP("EquationTab", "Script Small L")}, {0x2118, QT_TRANSLATE_NOOP("EquationTab", "Weierstrass P")}, {0x210E, QT_TRANSLATE_NOOP("EquationTab", "Planck Constant")},
        {0x212F, QT_TRANSLATE_NOOP("EquationTab", "Script Small E")}, {0x2134, QT_TRANSLATE_NOOP("EquationTab", "Script Small O")}, {0x2127, QT_TRANSLATE_NOOP("EquationTab", "Inverted Ohm Sign")},
        {0x2129, QT_TRANSLATE_NOOP("EquationTab", "Turned Iota")}, {0x2145, QT_TRANSLATE_NOOP("EquationTab", "Double-Struck Italic Capital D")}, {0x2146, QT_TRANSLATE_NOOP("EquationTab", "Differential D")},
        {0x2147, QT_TRANSLATE_NOOP("EquationTab", "Exponential E")}, {0x2148, QT_TRANSLATE_NOOP("EquationTab", "Imaginary I")}, {0x2149, QT_TRANSLATE_NOOP("EquationTab", "Imaginary J")},
        {0x2103, QT_TRANSLATE_NOOP("EquationTab", "Degrees Celsius")}, {0x2109, QT_TRANSLATE_NOOP("EquationTab", "Degrees Fahrenheit")},
        {0x226E, QT_TRANSLATE_NOOP("EquationTab", "Not Less Than")}, {0x226F, QT_TRANSLATE_NOOP("EquationTab", "Not Greater Than")}, {0x2270, QT_TRANSLATE_NOOP("EquationTab", "Not Less Than or Equal To")},
        {0x2271, QT_TRANSLATE_NOOP("EquationTab", "Not Greater Than or Equal To")}, {0x2274, QT_TRANSLATE_NOOP("EquationTab", "Not Less Than or Equivalent To")},
        {0x2275, QT_TRANSLATE_NOOP("EquationTab", "Not Greater Than or Equivalent To")}, {0x2241, QT_TRANSLATE_NOOP("EquationTab", "Not Similar To")},
        {0x2244, QT_TRANSLATE_NOOP("EquationTab", "Not Asymptotically Equal To")}, {0x2246, QT_TRANSLATE_NOOP("EquationTab", "Approximately but Not Actually Equal To")},
        {0x2247, QT_TRANSLATE_NOOP("EquationTab", "Not Congruent To")}, {0x2249, QT_TRANSLATE_NOOP("EquationTab", "Not Almost Equal To")}, {0x226D, QT_TRANSLATE_NOOP("EquationTab", "Not Equivalent To")},
        {0x2262, QT_TRANSLATE_NOOP("EquationTab", "Not Identical To")}, {0x2280, QT_TRANSLATE_NOOP("EquationTab", "Does Not Precede")}, {0x2281, QT_TRANSLATE_NOOP("EquationTab", "Does Not Follow")},
        {0x22E0, QT_TRANSLATE_NOOP("EquationTab", "Does Not Precede or Equal")}, {0x22E1, QT_TRANSLATE_NOOP("EquationTab", "Does Not Follow or Equal")},
        {0x2284, QT_TRANSLATE_NOOP("EquationTab", "Not a Subset Of")}, {0x2285, QT_TRANSLATE_NOOP("EquationTab", "Not a Superset Of")},
        {0x2288, QT_TRANSLATE_NOOP("EquationTab", "Not a Subset Of or Equal To")}, {0x2289, QT_TRANSLATE_NOOP("EquationTab", "Not a Superset Of or Equal To")},
        {0x228A, QT_TRANSLATE_NOOP("EquationTab", "Subset Of, Not Equal To")}, {0x228B, QT_TRANSLATE_NOOP("EquationTab", "Superset Of, Not Equal To")},
        {0x22E2, QT_TRANSLATE_NOOP("EquationTab", "Not a Square Subset Of or Equal To")}, {0x22E3, QT_TRANSLATE_NOOP("EquationTab", "Not a Square Superset Of or Equal To")},
        {0x220C, QT_TRANSLATE_NOOP("EquationTab", "Does Not Contain")}, {0x2204, QT_TRANSLATE_NOOP("EquationTab", "There Does Not Exist")}, {0x2224, QT_TRANSLATE_NOOP("EquationTab", "Does Not Divide")},
        {0x2226, QT_TRANSLATE_NOOP("EquationTab", "Not Parallel To")}, {0x22AC, QT_TRANSLATE_NOOP("EquationTab", "Does Not Prove")}, {0x22AD, QT_TRANSLATE_NOOP("EquationTab", "Not True")},
        {0x2268, QT_TRANSLATE_NOOP("EquationTab", "Less Than, Not Equal To")}, {0x2269, QT_TRANSLATE_NOOP("EquationTab", "Greater Than, Not Equal To")},
        {0x2220, QT_TRANSLATE_NOOP("EquationTab", "Angle")}, {0x2221, QT_TRANSLATE_NOOP("EquationTab", "Measured Angle")}, {0x2222, QT_TRANSLATE_NOOP("EquationTab", "Spherical Angle")},
        {0x221F, QT_TRANSLATE_NOOP("EquationTab", "Right Angle")}, {0x22BE, QT_TRANSLATE_NOOP("EquationTab", "Right Angle with Arc")}, {0x22BF, QT_TRANSLATE_NOOP("EquationTab", "Right Triangle")},
        {0x25B3, QT_TRANSLATE_NOOP("EquationTab", "Triangle")}, {0x25BD, QT_TRANSLATE_NOOP("EquationTab", "Downward Triangle")}, {0x25B2, QT_TRANSLATE_NOOP("EquationTab", "Filled Triangle")},
        {0x25BC, QT_TRANSLATE_NOOP("EquationTab", "Filled Downward Triangle")}, {0x25A1, QT_TRANSLATE_NOOP("EquationTab", "Square")},
        {0x25AD, QT_TRANSLATE_NOOP("EquationTab", "Rectangle")}, {0x25B1, QT_TRANSLATE_NOOP("EquationTab", "Parallelogram")}, {0x25C7, QT_TRANSLATE_NOOP("EquationTab", "Diamond")},
        {0x25CB, QT_TRANSLATE_NOOP("EquationTab", "Circle")}, {0x25CF, QT_TRANSLATE_NOOP("EquationTab", "Filled Circle")}, {0x2B20, QT_TRANSLATE_NOOP("EquationTab", "Pentagon")},
        {0x2B21, QT_TRANSLATE_NOOP("EquationTab", "Hexagon")}, {0x2300, QT_TRANSLATE_NOOP("EquationTab", "Diameter")},
        {0x1D7D8, QT_TRANSLATE_NOOP("EquationTab", "Double-Struck Zero")}, {0x1D7D9, QT_TRANSLATE_NOOP("EquationTab", "Double-Struck One")}};
    for (const Named &n : table)
        if (n.cp == cp) return QCoreApplication::translate("EquationTab", n.name);
    return QString();
}

QString equationPickText(const QString &pick, EquationSyntax syntax)
{
    if (pick == QLatin1String("text")) return syntax == EquationSyntax::Latex ? QStringLiteral("\\text{") + fill(QStringLiteral("text")) + QStringLiteral("}") : QStringLiteral("\"") + fill(QStringLiteral("text")) + QStringLiteral("\"");
    if (pick.startsWith(QLatin1String("symbol:"))) {
        const QString symbol = pick.mid(7);
        return symbol.size() == 1 || (symbol.size() == 2 && symbol[0].isHighSurrogate()) ? symbol : QString();
    }
    if (!pick.startsWith(QLatin1String("structure:"))) return QString();
    const QString which = pick.mid(10);
    const int dot = which.indexOf(QLatin1Char('.'));
    if (dot < 0) return QString();
    for (const EquationCategory &c : equationCategories()) {
        if (c.id != which.left(dot)) continue;
        for (const EquationVariant &variant : c.variants)
            if (variant.id == which.mid(dot + 1)) return textOf(variant, syntax);
    }
    return QString();
}

QString equationUnmarked(const QString &marked) { return cleaned(marked); }

bool insertIntoEquationLine(QLineEdit *line, const QString &marked)
{
    if (!line || marked.isEmpty()) return false;
    const QString selected = line->selectedText();
    const int from = line->hasSelectedText() ? line->selectionStart() : line->cursorPosition();
    const int to = from + selected.size();
    QString put = marked;
    // What was selected is the first place to fill.
    const int open = put.indexOf(kOpenMark), close = open < 0 ? -1 : put.indexOf(kCloseMark, open);
    if (open >= 0 && close > open && !selected.isEmpty()) put.replace(open + 1, close - open - 1, selected);
    const int firstFrom = open >= 0 && close > open ? open : -1;
    const int firstLength = firstFrom < 0 ? 0 : put.indexOf(kCloseMark, open) - open - 1;
    put = cleaned(put);
    QString text = line->text();
    text.replace(from, to - from, put);
    if (text.size() > office::wml::kMostEquationInput) return false;
    line->setText(text);
    if (firstFrom >= 0) line->setSelection(from + firstFrom, firstLength);
    else line->setCursorPosition(from + put.size());
    line->setFocus();
    return true;
}

EquationSyntax equationSyntaxSetting()
{
    const int v = Settings::get().value(QStringLiteral("equation/syntax"), 0).toInt();
    return v == 1 ? EquationSyntax::UnicodeMath : v == 2 ? EquationSyntax::Latex : EquationSyntax::Line;
}

namespace {
QList<std::pair<QPointer<QObject>, std::function<void()>>> &choiceListeners()
{
    static QList<std::pair<QPointer<QObject>, std::function<void()>>> listeners;
    return listeners;
}
void choicesChanged()
{
    auto &all = choiceListeners();
    all.removeIf([](const auto &l) { return l.first.isNull(); });
    const auto copy = all;
    for (const auto &l : copy)
        if (l.first) l.second();
}
} // namespace

void onEquationChoicesChanged(QObject *context, const std::function<void()> &fn) { choiceListeners().append({QPointer<QObject>(context), fn}); }

void setEquationSyntaxSetting(EquationSyntax syntax)
{
    Settings::get().setValue(QStringLiteral("equation/syntax"), int(syntax));
    choicesChanged();
}

bool equationLinearSetting() { return Settings::get().value(QStringLiteral("equation/linear"), false).toBool(); }

void setEquationLinearSetting(bool linear)
{
    Settings::get().setValue(QStringLiteral("equation/linear"), linear);
    choicesChanged();
}

void createEquationTabActions(const EquationActionMaker &make, const EquationTabHandlers &h)
{
    const auto edit = h.edit;
    make(QStringLiteral("equation.edit"), QCoreApplication::translate("EquationTab", "Edit Equation"), QStringLiteral("square-pi"), [edit] { if (edit) edit(QString()); }, false);
    make(QStringLiteral("equation.professional"), QCoreApplication::translate("EquationTab", "Professional"), QStringLiteral("square-pi"), [h] { if (h.setLinear) h.setLinear(false); }, true);
    make(QStringLiteral("equation.linear"), QCoreApplication::translate("EquationTab", "Linear"), QStringLiteral("text"), [h] { if (h.setLinear) h.setLinear(true); }, true);
    make(QStringLiteral("equation.normalText"), QCoreApplication::translate("EquationTab", "Normal Text"), QStringLiteral("type"), [edit] { if (edit) edit(QStringLiteral("text")); }, false);
    make(QStringLiteral("equation.syntaxLine"), QCoreApplication::translate("EquationTab", "Simple Line"), QStringLiteral("code"), [h] { if (h.setSyntax) h.setSyntax(EquationSyntax::Line); }, true);
    make(QStringLiteral("equation.syntaxUnicode"), QStringLiteral("UnicodeMath"), QStringLiteral("languages"), [h] { if (h.setSyntax) h.setSyntax(EquationSyntax::UnicodeMath); }, true);
    make(QStringLiteral("equation.syntaxLatex"), QStringLiteral("LaTeX"), QStringLiteral("code-xml"), [h] { if (h.setSyntax) h.setSyntax(EquationSyntax::Latex); }, true);
    for (const EquationCategory &c : equationCategories()) {
        const QString first = QStringLiteral("structure:") + c.id + QLatin1Char('.') + c.variants.first().id;
        make(QStringLiteral("equation.structure.") + c.id, c.name, c.icon, [edit, first] { if (edit) edit(first); }, false);
        for (const EquationVariant &v : c.variants) {
            const QString pick = QStringLiteral("structure:") + c.id + QLatin1Char('.') + v.id;
            make(QStringLiteral("equation.pick.") + c.id + QLatin1Char('.') + v.id, v.name, c.icon, [edit, pick] { if (edit) edit(pick); }, false);
        }
    }
}

QMenu *equationSymbolMenu(QWidget *owner, const EquationSymbolGroup &group, const std::function<void(const QString &pick)> &pick)
{
    auto *menu = new QMenu(owner);
    auto *host = new QWidget(menu);
    auto *grid = new QGridLayout(host);
    grid->setContentsMargins(4, 4, 4, 4);
    grid->setSpacing(2);
    int at = 0;
    for (int i = 0; i < group.symbols.size(); ++i) {
        QString symbol(group.symbols[i]);
        if (group.symbols[i].isHighSurrogate() && i + 1 < group.symbols.size()) symbol += group.symbols[++i];
        auto *b = new QToolButton(host);
        b->setText(symbol);
        b->setAutoRaise(true);
        b->setFixedSize(30, 30);
        const QString name = equationSymbolName(symbol);
        b->setToolTip(jp::plainToolTip(name.isEmpty() ? symbol : name));
        b->setAccessibleName(name.isEmpty() ? symbol : name);
        b->setObjectName(QStringLiteral("equationSymbol"));
        QObject::connect(b, &QToolButton::clicked, menu, [menu, pick, symbol] {
            menu->close();
            if (pick) pick(QStringLiteral("symbol:") + symbol);
        });
        grid->addWidget(b, at / 8, at % 8);
        ++at;
    }
    auto *wa = new QWidgetAction(menu);
    wa->setDefaultWidget(host);
    menu->addAction(wa);
    return menu;
}

void addEquationTabMenus(RibbonParts &parts, const std::function<QAction *(const QString &id)> &act, const std::function<void(const QString &pick)> &edit)
{
    parts.colors[QString::fromLatin1(kEquationColor)] = QColor(0x3A, 0x6E, 0xA5);
    for (const EquationCategory &c : equationCategories()) {
        const QString id = c.id;
        parts.menus[QStringLiteral("equationStructure.") + id] = [act, id](QWidget *owner) {
            auto *m = new QMenu(owner);
            for (const EquationCategory &cat : equationCategories()) {
                if (cat.id != id) continue;
                for (const EquationVariant &v : cat.variants)
                    if (QAction *a = act(QStringLiteral("equation.pick.") + cat.id + QLatin1Char('.') + v.id)) m->addAction(a);
            }
            return m;
        };
    }
    for (const EquationSymbolGroup &g : equationSymbolGroups()) {
        const QString id = g.id;
        parts.menus[QStringLiteral("equationSymbols.") + id] = [id, edit](QWidget *owner) {
            for (const EquationSymbolGroup &group : equationSymbolGroups())
                if (group.id == id) return equationSymbolMenu(owner, group, edit);
            return new QMenu(owner);
        };
    }
}

void showEquationTabChoices(const std::function<QAction *(const QString &id)> &act, bool linear, EquationSyntax syntax)
{
    const struct {
        const char *id;
        bool on;
    } choices[] = {{"equation.professional", !linear}, {"equation.linear", linear}, {"equation.syntaxLine", syntax == EquationSyntax::Line},
                   {"equation.syntaxUnicode", syntax == EquationSyntax::UnicodeMath}, {"equation.syntaxLatex", syntax == EquationSyntax::Latex}};
    for (const auto &c : choices)
        if (QAction *a = act(QString::fromLatin1(c.id))) a->setChecked(c.on);
}

// ---------------------------------------------------------------- the person's own equations

const QString kEquationsGallery = QStringLiteral("equations");

namespace {
const QString kOwnEquationFormat = QStringLiteral("omml");

// Markup that may be kept: not past the size limit, an m:oMath element, and one that reads as an equation with something in it.
bool keepableMarkup(const QByteArray &markup)
{
    if (markup.isEmpty() || markup.size() > kMostOwnEquationBytes || !markup.startsWith("<m:oMath")) return false;
    return !office::wml::equationLine(markup).isEmpty();
}
} // namespace

QVector<OwnEquation> ownEquations()
{
    QVector<OwnEquation> out;
    BlockLibrary &lib = BlockLibrary::shared();
    if (!lib.loaded()) lib.load();
    for (const BlockInfo &info : lib.list(kEquationsGallery)) {
        if (out.size() >= kMostOwnEquations) break;
        if (info.format != kOwnEquationFormat || info.size > kMostOwnEquationBytes) continue;
        const QByteArray bytes = lib.data(info.id);
        if (!keepableMarkup(bytes)) continue;
        out.push_back({info.id, info.name.left(kMostOwnEquationNameChars), bytes});
    }
    return out;
}

OwnEquationSave saveOwnEquationAs(const QByteArray &markup, const QString &name, bool replace, QString *error)
{
    auto fail = [&](OwnEquationSave why, const QString &text) {
        if (error) *error = text;
        return why;
    };
    if (markup.size() > kMostOwnEquationBytes) return fail(OwnEquationSave::TooLarge, QCoreApplication::translate("EquationTab", "This equation is too large to keep in the gallery. Make it shorter, then save it again."));
    if (!keepableMarkup(markup)) return fail(OwnEquationSave::NotAnEquation, QCoreApplication::translate("EquationTab", "This equation can't be saved to the gallery."));
    BlockInfo info;
    info.name = BlockLibrary::cleanName(name).left(kMostOwnEquationNameChars).trimmed();
    if (info.name.isEmpty()) return fail(OwnEquationSave::Failed, QCoreApplication::translate("EquationTab", "An equation needs a name."));
    info.gallery = kEquationsGallery;
    info.format = kOwnEquationFormat;
    BlockLibrary &lib = BlockLibrary::shared();
    lib.load();
    const auto same = lib.findByName(kEquationsGallery, info.name);
    if (same && !replace) return fail(OwnEquationSave::NameTaken, QCoreApplication::translate("EquationTab", "An equation with this name is already in your gallery."));
    if (!same && ownEquations().size() >= kMostOwnEquations)
        return fail(OwnEquationSave::Full, QCoreApplication::translate("EquationTab", "Your gallery holds as many equations as it can. Remove one to save this one."));
    BlockEntry entry;
    entry.info = info;
    entry.data = markup;
    QString why;
    if (!lib.add(entry, nullptr, &why, replace)) return fail(OwnEquationSave::Failed, why);
    return OwnEquationSave::Saved;
}

bool saveOwnEquation(QWidget *parent, const QByteArray &markup)
{
    const QString title = QCoreApplication::translate("EquationTab", "Save to Equation Gallery");
    QString name = QCoreApplication::translate("EquationTab", "My Equation");
    for (;;) {
        QDialog dlg(parent);
        dlg.setObjectName(QStringLiteral("saveEquationBox"));
        dlg.setWindowTitle(title);
        auto *form = new QFormLayout(&dlg);
        auto *edit = new QLineEdit(name, &dlg);
        edit->setObjectName(QStringLiteral("equationName"));
        edit->setMaxLength(kMostOwnEquationNameChars);
        edit->setAccessibleName(QCoreApplication::translate("EquationTab", "Name"));
        edit->selectAll();
        form->addRow(QCoreApplication::translate("EquationTab", "Name"), edit);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        buttons->button(QDialogButtonBox::Ok)->setText(QCoreApplication::translate("EquationTab", "Save"));
        form->addRow(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        auto check = [&] { buttons->button(QDialogButtonBox::Ok)->setEnabled(!BlockLibrary::cleanName(edit->text()).isEmpty()); };
        QObject::connect(edit, &QLineEdit::textChanged, &dlg, check);
        check();
        if (dlg.exec() != QDialog::Accepted) return false;
        name = BlockLibrary::cleanName(edit->text());
        QString why;
        OwnEquationSave result = saveOwnEquationAs(markup, name, false, &why);
        if (result == OwnEquationSave::NameTaken) {
            if (plainQuestion(parent, title, QCoreApplication::translate("EquationTab", "An equation named \"%1\" is already in your gallery. Choose Yes to replace it with this one, or No to give this one another name.").arg(name)) != QMessageBox::Yes) continue;
            result = saveOwnEquationAs(markup, name, true, &why);
        }
        if (result == OwnEquationSave::Saved) return true;
        plainWarning(parent, title, why);
        return false;
    }
}

bool removeOwnEquation(const QString &id)
{
    BlockLibrary &lib = BlockLibrary::shared();
    lib.load();
    const auto info = lib.find(id);
    if (!info || info->gallery != kEquationsGallery) return false;
    return lib.remove({id}, nullptr);
}

namespace {

// The right-click menu of a person's own equation in a gallery menu: Remove from Equation Gallery.
class OwnEquationMenuFilter : public QObject {
public:
    explicit OwnEquationMenuFilter(QMenu *menu) : QObject(menu), m_menu(menu) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if ((e->type() != QEvent::MouseButtonPress && e->type() != QEvent::MouseButtonRelease) || static_cast<QMouseEvent *>(e)->button() != Qt::RightButton) return false;
        auto *m = static_cast<QMouseEvent *>(e);
        QAction *hit = m_menu->actionAt(m->position().toPoint());
        const QString id = hit ? hit->property("ownEquationId").toString() : QString();
        if (id.isEmpty()) return false;
        if (e->type() == QEvent::MouseButtonRelease) {
            QMenu context(m_menu);
            context.setObjectName(QStringLiteral("ownEquationContext"));
            QAction *remove = context.addAction(QCoreApplication::translate("EquationTab", "Remove from Equation Gallery"));
            if (context.exec(m->globalPosition().toPoint()) == remove) {
                removeOwnEquation(id);
                m_menu->close();
            }
        }
        return true;
    }

private:
    QMenu *m_menu;
};

} // namespace

void addOwnEquationsToMenu(QMenu *menu, QAction *save, const std::function<void(const OwnEquation &)> &insert)
{
    QAction *heading = menu->addSection(QCoreApplication::translate("EquationTab", "Your Equations"));
    heading->setObjectName(QStringLiteral("ownEquationsHeading"));
    QAction *tail = menu->addSeparator();
    if (save) menu->addAction(save);
    menu->installEventFilter(new OwnEquationMenuFilter(menu));
    // (made again each time the menu opens, so one saved or removed since is seen)
    auto fill = [menu, heading, tail, insert] {
        const QList<QAction *> all = menu->actions();
        for (QAction *a : all)
            if (!a->property("ownEquationId").toString().isEmpty()) {
                menu->removeAction(a);
                a->deleteLater();
            }
        const QVector<OwnEquation> own = ownEquations();
        heading->setVisible(!own.isEmpty());
        for (const OwnEquation &eq : own) {
            auto *a = new QAction(eq.name, menu);
            a->setProperty("ownEquationId", eq.id);
            a->setObjectName(QStringLiteral("ownEquation"));
            QObject::connect(a, &QAction::triggered, menu, [insert, eq] { if (insert) insert(eq); });
            menu->insertAction(tail, a);
        }
    };
    fill();
    QObject::connect(menu, &QMenu::aboutToShow, menu, fill);
}

} // namespace jp
