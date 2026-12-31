#include "app/equationtab.h"
#include <QPointer>

#include "app/blockgallery.h"
#include "app/icons.h"
#include "app/plaintext.h"
#include "app/ribbonbuilder.h"
#include "app/settings.h"
#include "app/uistyle.h"
#include "io/blocklibrary.h"
#include "wml/wmlmathedit.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QHash>
#include <QKeyEvent>
#include <QTextBoundaryFinder>
#include <atomic>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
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
        if (cp == 0x210D || cp == 0x2119 || cp == 0x2102 || cp == 0x2115 || cp == 0x211A || cp == 0x211D || cp == 0x2124) return QCoreApplication::translate("EquationTab", "Double-Struck Capital %1").arg(base);
    }
    // The Greek letters: "Greek Small Alpha" and the rest (the letters' names are one list, so that a translation names each once).
    static const char *const letters[] = {QT_TRANSLATE_NOOP("EquationTab", "Alpha"), QT_TRANSLATE_NOOP("EquationTab", "Beta"), QT_TRANSLATE_NOOP("EquationTab", "Gamma"),
        QT_TRANSLATE_NOOP("EquationTab", "Delta"), QT_TRANSLATE_NOOP("EquationTab", "Epsilon"), QT_TRANSLATE_NOOP("EquationTab", "Zeta"), QT_TRANSLATE_NOOP("EquationTab", "Eta"),
        QT_TRANSLATE_NOOP("EquationTab", "Theta"), QT_TRANSLATE_NOOP("EquationTab", "Iota"), QT_TRANSLATE_NOOP("EquationTab", "Kappa"), QT_TRANSLATE_NOOP("EquationTab", "Lambda"),
        QT_TRANSLATE_NOOP("EquationTab", "Mu"), QT_TRANSLATE_NOOP("EquationTab", "Nu"), QT_TRANSLATE_NOOP("EquationTab", "Xi"), QT_TRANSLATE_NOOP("EquationTab", "Omicron"),
        QT_TRANSLATE_NOOP("EquationTab", "Pi"), QT_TRANSLATE_NOOP("EquationTab", "Rho"), QT_TRANSLATE_NOOP("EquationTab", "Sigma"), QT_TRANSLATE_NOOP("EquationTab", "Tau"),
        QT_TRANSLATE_NOOP("EquationTab", "Upsilon"), QT_TRANSLATE_NOOP("EquationTab", "Phi"), QT_TRANSLATE_NOOP("EquationTab", "Chi"), QT_TRANSLATE_NOOP("EquationTab", "Psi"),
        QT_TRANSLATE_NOOP("EquationTab", "Omega")};
    static const QString smallGreek = QString::fromUtf8("αβγδεζηθικλμνξοπρστυφχψω"), capitalGreek = QString::fromUtf8("ΓΔΘΛΞΠΣΦΨΩ"), variantGreek = QString::fromUtf8("ϵϑϖϱϕ");
    if (symbol.size() == 1) {
        const int small = smallGreek.indexOf(symbol[0]), capital = capitalGreek.indexOf(symbol[0]), variant = variantGreek.indexOf(symbol[0]);
        static const int capitalAt[] = {2, 3, 7, 10, 13, 15, 17, 20, 22, 23};   // (the letter of each capital, in `letters`)
        static const int variantAt[] = {4, 7, 15, 16, 20};
        if (small >= 0) return QCoreApplication::translate("EquationTab", "Greek Small %1").arg(QCoreApplication::translate("EquationTab", letters[small]));
        if (capital >= 0) return QCoreApplication::translate("EquationTab", "Greek Capital %1").arg(QCoreApplication::translate("EquationTab", letters[capitalAt[capital]]));
        if (variant >= 0) return QCoreApplication::translate("EquationTab", "Greek %1 Variant").arg(QCoreApplication::translate("EquationTab", letters[variantAt[variant]]));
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
        {0xB1, QT_TRANSLATE_NOOP("EquationTab", "Plus or Minus")},
        {0x2213, QT_TRANSLATE_NOOP("EquationTab", "Minus or Plus")},
        {0xD7, QT_TRANSLATE_NOOP("EquationTab", "Multiplication")},
        {0xF7, QT_TRANSLATE_NOOP("EquationTab", "Division")},
        {0xB7, QT_TRANSLATE_NOOP("EquationTab", "Middle Dot")},
        {0x2218, QT_TRANSLATE_NOOP("EquationTab", "Ring Operator")},
        {0x2217, QT_TRANSLATE_NOOP("EquationTab", "Asterisk Operator")},
        {0x2295, QT_TRANSLATE_NOOP("EquationTab", "Circled Plus")},
        {0x2297, QT_TRANSLATE_NOOP("EquationTab", "Circled Times")},
        {0x2227, QT_TRANSLATE_NOOP("EquationTab", "Logical And")},
        {0x2228, QT_TRANSLATE_NOOP("EquationTab", "Logical Or")},
        {0x2229, QT_TRANSLATE_NOOP("EquationTab", "Intersection")},
        {0x222A, QT_TRANSLATE_NOOP("EquationTab", "Union")},
        {0x2216, QT_TRANSLATE_NOOP("EquationTab", "Set Minus")},
        {0x22C5, QT_TRANSLATE_NOOP("EquationTab", "Dot Operator")},
        {0x2219, QT_TRANSLATE_NOOP("EquationTab", "Bullet Operator")},
        {0x2260, QT_TRANSLATE_NOOP("EquationTab", "Not Equal To")},
        {0x2248, QT_TRANSLATE_NOOP("EquationTab", "Almost Equal To")},
        {0x2261, QT_TRANSLATE_NOOP("EquationTab", "Identical To")},
        {0x2264, QT_TRANSLATE_NOOP("EquationTab", "Less Than or Equal To")},
        {0x2265, QT_TRANSLATE_NOOP("EquationTab", "Greater Than or Equal To")},
        {0x226A, QT_TRANSLATE_NOOP("EquationTab", "Much Less Than")},
        {0x226B, QT_TRANSLATE_NOOP("EquationTab", "Much Greater Than")},
        {0x221D, QT_TRANSLATE_NOOP("EquationTab", "Proportional To")},
        {0x2208, QT_TRANSLATE_NOOP("EquationTab", "Element Of")},
        {0x2209, QT_TRANSLATE_NOOP("EquationTab", "Not an Element Of")},
        {0x2282, QT_TRANSLATE_NOOP("EquationTab", "Subset Of")},
        {0x2286, QT_TRANSLATE_NOOP("EquationTab", "Subset Of or Equal To")},
        {0x2283, QT_TRANSLATE_NOOP("EquationTab", "Superset Of")},
        {0x2287, QT_TRANSLATE_NOOP("EquationTab", "Superset Of or Equal To")},
        {0x223C, QT_TRANSLATE_NOOP("EquationTab", "Similar To")},
        {0x2245, QT_TRANSLATE_NOOP("EquationTab", "Congruent To")},
        {0x2223, QT_TRANSLATE_NOOP("EquationTab", "Divides")},
        {0x22A5, QT_TRANSLATE_NOOP("EquationTab", "Perpendicular To")},
        {0x2225, QT_TRANSLATE_NOOP("EquationTab", "Parallel To")},
        {0x2190, QT_TRANSLATE_NOOP("EquationTab", "Left Arrow")},
        {0x2192, QT_TRANSLATE_NOOP("EquationTab", "Right Arrow")},
        {0x2194, QT_TRANSLATE_NOOP("EquationTab", "Left Right Arrow")},
        {0x21D0, QT_TRANSLATE_NOOP("EquationTab", "Left Double Arrow")},
        {0x21D2, QT_TRANSLATE_NOOP("EquationTab", "Right Double Arrow")},
        {0x21D4, QT_TRANSLATE_NOOP("EquationTab", "Left Right Double Arrow")},
        {0x2191, QT_TRANSLATE_NOOP("EquationTab", "Up Arrow")},
        {0x2193, QT_TRANSLATE_NOOP("EquationTab", "Down Arrow")},
        {0x21A6, QT_TRANSLATE_NOOP("EquationTab", "Maps To")},
        {0x27F5, QT_TRANSLATE_NOOP("EquationTab", "Long Left Arrow")},
        {0x27F6, QT_TRANSLATE_NOOP("EquationTab", "Long Right Arrow")},
        {0x27F7, QT_TRANSLATE_NOOP("EquationTab", "Long Left Right Arrow")},
        {0x2205, QT_TRANSLATE_NOOP("EquationTab", "Empty Set")},
        {0x221E, QT_TRANSLATE_NOOP("EquationTab", "Infinity")},
        {0x2200, QT_TRANSLATE_NOOP("EquationTab", "For All")},
        {0x2203, QT_TRANSLATE_NOOP("EquationTab", "There Exists")},
        {0xAC, QT_TRANSLATE_NOOP("EquationTab", "Not")},
        {0x2234, QT_TRANSLATE_NOOP("EquationTab", "Therefore")},
        {0x2235, QT_TRANSLATE_NOOP("EquationTab", "Because")},
        {0x2202, QT_TRANSLATE_NOOP("EquationTab", "Partial Differential")},
        {0x2207, QT_TRANSLATE_NOOP("EquationTab", "Nabla")},
        {0x210F, QT_TRANSLATE_NOOP("EquationTab", "Reduced Planck Constant")},
        {0xB0, QT_TRANSLATE_NOOP("EquationTab", "Degree")},
        {0x2032, QT_TRANSLATE_NOOP("EquationTab", "Prime")},
        {0x2033, QT_TRANSLATE_NOOP("EquationTab", "Double Prime")},
        {0x2026, QT_TRANSLATE_NOOP("EquationTab", "Horizontal Ellipsis")},
        {0x22EF, QT_TRANSLATE_NOOP("EquationTab", "Midline Horizontal Ellipsis")},
        {0x22EE, QT_TRANSLATE_NOOP("EquationTab", "Vertical Ellipsis")},
        {0x22F1, QT_TRANSLATE_NOOP("EquationTab", "Down Right Diagonal Ellipsis")},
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
std::atomic<qint64> g_ownParses{0};

// The one equation the bytes hold, re-made from the validated element (empty when they hold anything else). Every parse of a kept equation is here, and is counted.
QByteArray validatedEquation(const QByteArray &bytes)
{
    ++g_ownParses;
    return office::wml::equationSingle(bytes, kMostOwnEquationBytes);
}

// What the person's list was made from: the file's size and time of change (the stamp), the names in it, and, for each entry made so far, whether it holds an equation (an entry
// never changes its bytes, so its mark is kept while the file changes around it).
struct OwnCache {
    QString path;
    qint64 size = -2, changed = 0;
    QVector<OwnEquation> list;
    QHash<QString, bool> valid;
};
OwnCache &ownCache()
{
    static OwnCache cache;
    return cache;
}

// The name to show and to keep: no control character or line break, trimmed, and cut to its limit at the end of a whole character (never inside a surrogate pair, never between
// a letter and the marks that go with it).
QString ownName(const QString &name)
{
    QString s = BlockLibrary::cleanName(name);
    for (QChar &c : s)
        if (c.category() == QChar::Other_Control || c == QChar(0x2028) || c == QChar(0x2029)) c = QLatin1Char(' ');
    s = s.simplified();
    if (s.size() > kMostOwnEquationNameChars) {
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, s);
        finder.setPosition(kMostOwnEquationNameChars);
        int cut = finder.isAtBoundary() ? kMostOwnEquationNameChars : finder.toPreviousBoundary();
        if (cut < 0) cut = 0;
        s = s.left(cut).trimmed();
    }
    return s;
}

void refreshOwn()
{
    BlockLibrary &lib = BlockLibrary::shared();
    OwnCache &cache = ownCache();
    const QFileInfo file(lib.path());
    const qint64 size = file.exists() ? file.size() : -1, changed = file.exists() ? file.lastModified().toMSecsSinceEpoch() : 0;   // (read before the file is, so a change in between is seen next time)
    if (lib.loaded() && cache.path == lib.path() && cache.size == size && cache.changed == changed) return;
    lib.load();
    if (cache.path != lib.path()) cache.valid.clear();
    cache.path = lib.path();
    cache.size = size;
    cache.changed = changed;
    cache.list.clear();
    QHash<QString, bool> valid;
    int own = 0;
    for (const BlockInfo &info : lib.list(kEquationsGallery)) {
        if (info.format != kOwnEquationFormat || info.size > kMostOwnEquationBytes) continue;
        bool ok;
        const auto known = cache.valid.constFind(info.id);
        if (known != cache.valid.cend()) {
            ok = *known;
        } else {
            ok = !validatedEquation(lib.data(info.id)).isEmpty();
        }
        valid.insert(info.id, ok);
        if (ok && own < kMostOwnEquations) {
            const QString name = ownName(info.name);
            cache.list.push_back({info.id, name.isEmpty() ? QCoreApplication::translate("EquationTab", "My Equation") : name, QByteArray()});
            ++own;
        }
    }
    cache.valid = valid;
}

} // namespace

qint64 ownEquationParsesForTest() { return g_ownParses; }

QVector<OwnEquation> ownEquations()
{
    refreshOwn();
    return ownCache().list;
}

QByteArray ownEquationMarkup(const QString &id)
{
    refreshOwn();
    BlockLibrary &lib = BlockLibrary::shared();
    const auto info = lib.find(id);
    if (!info || info->gallery != kEquationsGallery || info->format != kOwnEquationFormat || info->size > kMostOwnEquationBytes) return {};
    return validatedEquation(lib.data(id));
}

OwnEquationSave saveOwnEquationAs(const QByteArray &markup, const QString &name, bool replace, QString *error) { return saveOwnEquationIn(BlockLibrary::shared(), markup, name, replace, error); }

OwnEquationSave saveOwnEquationIn(BlockLibrary &lib, const QByteArray &markup, const QString &name, bool replace, QString *error)
{
    auto fail = [&](OwnEquationSave why, const QString &text) {
        if (error) *error = text;
        return why;
    };
    if (markup.size() > kMostOwnEquationBytes) return fail(OwnEquationSave::TooLarge, QCoreApplication::translate("EquationTab", "This equation is too large to keep in the gallery. Make it shorter, then save it again."));
    const QByteArray kept = validatedEquation(markup);
    if (kept.isEmpty()) return fail(OwnEquationSave::NotAnEquation, QCoreApplication::translate("EquationTab", "This isn't a single equation, so it can't be saved to the gallery. Select one equation and try again."));
    BlockEntry entry;
    entry.info.name = ownName(name);
    if (entry.info.name.isEmpty()) return fail(OwnEquationSave::NoName, QCoreApplication::translate("EquationTab", "Type a name for the equation."));
    entry.info.gallery = kEquationsGallery;
    entry.info.format = kOwnEquationFormat;
    entry.data = kept;
    // (The name and the count are checked under the library's lock, on the file as it is then: two programs cannot both pass.)
    OwnEquationSave refused = OwnEquationSave::Saved;
    QString why;
    const bool ok = lib.add(entry, nullptr, &why, replace, [&](const QVector<BlockEntry> &all, QString *) {
        int count = 0;
        bool same = false;
        for (const BlockEntry &e : all) {
            if (e.info.gallery != kEquationsGallery) continue;
            if (e.info.name.compare(entry.info.name, Qt::CaseInsensitive) == 0) same = true;
            if (e.info.format == kOwnEquationFormat && e.info.size <= kMostOwnEquationBytes) ++count;
        }
        if (same && !replace) refused = OwnEquationSave::NameTaken;
        else if (!same && count >= kMostOwnEquations) refused = OwnEquationSave::Full;
        return refused == OwnEquationSave::Saved;
    });
    if (ok) return OwnEquationSave::Saved;
    if (refused == OwnEquationSave::NameTaken) return fail(refused, QCoreApplication::translate("EquationTab", "An equation with this name is already in your gallery. Type a different name."));
    if (refused == OwnEquationSave::Full) return fail(refused, QCoreApplication::translate("EquationTab", "Your equation gallery is full. Remove one of your equations from it, then save this one again."));
    return fail(OwnEquationSave::Failed, QCoreApplication::translate("EquationTab", "The equation could not be saved. Another window may be changing the gallery, or the folder it is kept in may not allow writing. Wait a moment, then try again."));
}

bool saveOwnEquation(QWidget *parent, const QByteArray &markup)
{
    const QString title = QCoreApplication::translate("EquationTab", "Save to Equation Gallery");
    if (markup.size() > kMostOwnEquationBytes || validatedEquation(markup).isEmpty()) {
        QString why;
        saveOwnEquationAs(markup, QStringLiteral("x"), false, &why);
        plainWarning(parent, title, why);
        return false;
    }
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
        auto check = [&] { buttons->button(QDialogButtonBox::Ok)->setEnabled(!ownName(edit->text()).isEmpty()); };
        QObject::connect(edit, &QLineEdit::textChanged, &dlg, check);
        check();
        if (dlg.exec() != QDialog::Accepted) return false;
        name = ownName(edit->text());
        QString why;
        OwnEquationSave result = saveOwnEquationAs(markup, name, false, &why);
        if (result == OwnEquationSave::NameTaken) {
            jp::MessageBox ask(QMessageBox::Question, title, QCoreApplication::translate("EquationTab", "An equation named \"%1\" is already in your gallery. Replace it with this one?").arg(name),
                               QMessageBox::Yes | QMessageBox::Cancel, parent);
            ask.setTextFormat(Qt::PlainText);
            ask.button(QMessageBox::Yes)->setText(QCoreApplication::translate("EquationTab", "Replace"));
            ask.setDefaultButton(QMessageBox::Yes);
            ask.exec();
            if (ask.standardButton(ask.clickedButton()) != QMessageBox::Yes) continue;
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

// Asks to remove one of the person's own equations (the small menu a right click, the menu key, or Shift+F10 opens); a removal that fails says why and what to do.
void offerRemoval(QMenu *menu, const QString &id, const QPoint &at)
{
    QMenu context(menu);
    context.setObjectName(QStringLiteral("ownEquationContext"));
    QAction *remove = context.addAction(QCoreApplication::translate("EquationTab", "Remove from Equation Gallery"));
    if (context.exec(at) != remove) return;
    if (removeOwnEquation(id)) {
        menu->close();
        return;
    }
    plainWarning(menu, QCoreApplication::translate("EquationTab", "Remove from Equation Gallery"),
                 QCoreApplication::translate("EquationTab", "The equation could not be removed. Another window may be changing the gallery, or the folder it is kept in may not allow writing. Wait a moment, then try again."));
}

class OwnEquationMenuFilter : public QObject {
public:
    explicit OwnEquationMenuFilter(QMenu *menu) : QObject(menu), m_menu(menu) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::KeyPress) {
            const auto *k = static_cast<QKeyEvent *>(e);
            if (k->key() != Qt::Key_Menu && !(k->key() == Qt::Key_F10 && (k->modifiers() & Qt::ShiftModifier))) return false;
            QAction *hit = m_menu->activeAction();
            const QString id = hit ? hit->property("ownEquationId").toString() : QString();
            if (id.isEmpty()) return false;
            offerRemoval(m_menu, id, m_menu->mapToGlobal(m_menu->actionGeometry(hit).center()));
            return true;
        }
        if ((e->type() != QEvent::MouseButtonPress && e->type() != QEvent::MouseButtonRelease) || static_cast<QMouseEvent *>(e)->button() != Qt::RightButton) return false;
        auto *m = static_cast<QMouseEvent *>(e);
        QAction *hit = m_menu->actionAt(m->position().toPoint());
        const QString id = hit ? hit->property("ownEquationId").toString() : QString();
        if (id.isEmpty()) return false;
        if (e->type() == QEvent::MouseButtonRelease) offerRemoval(m_menu, id, m->globalPosition().toPoint());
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
    // (made again each time the menu opens, from the names alone, so one saved or removed since, here or in another program, is seen; an equation is read when it is put in)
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
            QString shown = menu->fontMetrics().elidedText(eq.name, Qt::ElideRight, blockGalleryNameWidth());
            shown.replace(QLatin1Char('&'), QLatin1String("&&"));   // (a name shows as typed: its "&" is no shortcut mark)
            auto *a = new QAction(menuText(shown), menu);
            a->setProperty("ownEquationId", eq.id);
            a->setProperty("ownEquationName", eq.name);
            a->setToolTip(plainToolTip(eq.name));
            a->setObjectName(QStringLiteral("ownEquation"));
            QObject::connect(a, &QAction::triggered, menu, [menu, insert, eq] {
                OwnEquation whole = eq;
                whole.markup = ownEquationMarkup(eq.id);
                if (whole.markup.isEmpty()) {
                    plainWarning(menu, QCoreApplication::translate("EquationTab", "Your Equations"),
                                 QCoreApplication::translate("EquationTab", "This equation in your gallery is damaged and can't be put in. Remove it from the gallery, then save it again."));
                    return;
                }
                if (insert) insert(whole);
            });
            menu->insertAction(tail, a);
        }
    };
    fill();
    QObject::connect(menu, &QMenu::aboutToShow, menu, fill);
}

} // namespace jp
