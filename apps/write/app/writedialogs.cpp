#include "app/writedialogs.h"

#include "app/icons.h"
#include "app/uistyle.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "core/homeops.h"
#include "app/normaltemplateui.h"
#include "app/opentypebox.h"
#include "core/normaltemplate.h"
#include "app/userdefaults.h"
#include "flow/flowdocument.h"
#include "app/widgets.h"
#include "core/editops.h"
#include "core/findops.h"
#include "core/rulerops.h"
#include "core/styleops.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textprops.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QPainter>
#include <QRadioButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextFragment>
#include <QVariant>
#include <QVBoxLayout>
#include <initializer_list>
#include <iterator>
#include <optional>
#include "app/plaintext.h"

namespace jp::write {

namespace {

// The looks of the characters selected, one for each run of them that looks alike, without the pieces kept as XML (a bookmark, a field's code, a note's mark);
// the look of the text typed next, with none selected. The first is that of the first characters.
QVector<QTextCharFormat> selectedFormats(const QTextCursor &c)
{
    QVector<QTextCharFormat> out;
    if (c.hasSelection()) {
        const int from = c.selectionStart(), to = c.selectionEnd();
        for (QTextBlock b = c.document()->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
            if (isLocked(b)) continue;   // (the endnotes the pages set are not the text: the dialog shows, and changes, the text's looks)
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (f.position() + f.length() <= from || f.position() >= to || isAtom(f.charFormat())) continue;
                out.push_back(f.charFormat());
            }
        }
    }
    if (out.isEmpty()) {
        QTextCharFormat cf = c.charFormat();
        if (isAtom(cf) || cf.fontPointSize() <= 0) cf = markFormat(c.block());
        out.push_back(cf);
    }
    return out;
}

// Whether `key` says the same of all the formats (of those it gives a value for: an invalid one is for a format it does not apply to).
bool agree(const QVector<QTextCharFormat> &formats, const std::function<QVariant(const QTextCharFormat &)> &key)
{
    QVariant first;
    for (const QTextCharFormat &f : formats) {
        const QVariant k = key(f);
        if (!k.isValid()) continue;
        if (!first.isValid()) first = k;
        else if (k != first) return false;
    }
    return true;
}

// A color box that can say that the colors of the selection differ: it is drawn with nothing in it until a color is chosen.
class MixedColorButton : public ColorButton {
public:
    using ColorButton::ColorButton;
    bool mixed() const { return m_mixed; }
    void setMixed(bool on)
    {
        m_mixed = on;
        update();
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        if (!m_mixed) return ColorButton::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dk = uiDark();
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        p.setPen(QPen(underMouse() || isDown() || hasFocus() ? uiAccent() : (dk ? QColor(0x4A, 0x52, 0x5E) : QColor(0xC9, 0xCD, 0xD4)), 1));
        p.setBrush(dk ? QColor(0x2B, 0x30, 0x38) : QColor(Qt::white));
        p.drawRoundedRect(r, 6, 6);
        const QPointF c(r.right() - 14, r.center().y());
        p.setPen(QPen(uiText(), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({c + QPointF(-4, -2), c + QPointF(0, 2), c + QPointF(4, -2)}));
    }

private:
    bool m_mixed = false;
};

// Each choice of underline: Qt's line style and the tp::UnderlineKind flags beside it (as the file's reading and writing map them).
struct UnderlineChoice {
    const char *name;
    QTextCharFormat::UnderlineStyle style;
    int kind;
};
const UnderlineChoice kUnderlines[] = {
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "(none)"), QTextCharFormat::NoUnderline, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Single"), QTextCharFormat::SingleUnderline, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Words only"), QTextCharFormat::SingleUnderline, 2},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Double"), QTextCharFormat::SingleUnderline, 1},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Thick"), QTextCharFormat::SingleUnderline, 4},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Dotted"), QTextCharFormat::DotLine, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Dashed"), QTextCharFormat::DashUnderline, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Long dash"), QTextCharFormat::DashUnderline, 8},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Dot dash"), QTextCharFormat::DashDotLine, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Dot dot dash"), QTextCharFormat::DashDotDotLine, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Wave"), QTextCharFormat::WaveUnderline, 0},
    {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Double wave"), QTextCharFormat::WaveUnderline, 1},
};

// What the dialog's box for an effect was when it opened, and what it says now: -1 for unchanged (or left partly checked), else 0 for off and 1 for on.
struct Effect {
    QCheckBox *box = nullptr;
    Qt::CheckState was = Qt::Unchecked;
    int change() const { return box->checkState() == was || box->checkState() == Qt::PartiallyChecked ? -1 : box->checkState() == Qt::Checked ? 1 : 0; }
};

// The document's Normal style takes the font, size, emphasis, and color given (what is empty or zero is left as the style has it): Set as Default in the Font box.
void setDefaultFont(WriteDoc &doc, const QString &family, double size, int styleIndex, const ColorRef &color, const ColorScheme &colors)
{
    const QString id = doc.defaultParagraphStyle();
    const std::optional<office::wml::Style> now = styleOfDocument(doc, id);
    if (!now) return;
    office::wml::Style def = *now;
    if (!family.isEmpty() && !family.startsWith(QLatin1Char('+'))) {
        office::wml::Fonts fonts = def.rPr.fonts.value_or(office::wml::Fonts());
        fonts.ascii = fonts.hAnsi = family;
        fonts.asciiTheme.clear();
        fonts.hAnsiTheme.clear();
        def.rPr.fonts = fonts;
    }
    if (size > 0) def.rPr.size = std::clamp(int(std::lround(size * 2)), 1, 4000);
    if (styleIndex >= 0) {
        def.rPr.bold = styleIndex >= 2;
        def.rPr.italic = styleIndex % 2 == 1;
    }
    if (!color.isNone()) {
        const QColor rgb = color.resolve(colors);
        office::wml::Color c;
        c.val = QStringLiteral("%1").arg(rgb.rgb() & 0xFFFFFF, 6, 16, QLatin1Char('0')).toUpper();
        def.rPr.color = c;
    }
    QTextCursor at(doc.story());
    QString problem;
    modifyStyle(doc, at, id, def, &problem);
}

// What the Paragraph box sets besides its checkboxes: Set as Default gives it to the Normal style.
struct ParagraphDefaults {
    int align = 0;                          // the alignment box's index: left, centered, right, justified
    double left = 0, right = 0, first = 0;   // points; `first` is negative for a hanging indent
    double before = 0, after = 0;           // points
    int lineKind = 0;                       // the line spacing box's index: single, 1.5 lines, double, at least, exactly, multiple
    double lineValue = 1;                   // the "at" points (at least, exactly) or the multiple
};

// The document's Normal style takes the paragraph settings given: Set as Default in the Paragraph box.
void setDefaultParagraph(WriteDoc &doc, const ParagraphDefaults &p)
{
    const QString id = doc.defaultParagraphStyle();
    const std::optional<office::wml::Style> now = styleOfDocument(doc, id);
    if (!now) return;
    office::wml::Style def = *now;
    static const char *const jc[] = {"left", "center", "right", "both"};
    def.pPr.jc = QString::fromLatin1(jc[std::clamp(p.align, 0, 3)]);
    def.pPr.indLeft = int(std::lround(p.left * 20));
    def.pPr.indRight = int(std::lround(p.right * 20));
    def.pPr.indFirst = int(std::lround(p.first * 20));
    def.pPr.before = int(std::lround(p.before * 20));
    def.pPr.after = int(std::lround(p.after * 20));
    def.pPr.beforeAuto = def.pPr.afterAuto = std::nullopt;
    if (p.lineKind <= 2) {
        def.pPr.line = p.lineKind == 0 ? 240 : p.lineKind == 1 ? 360 : 480;
        def.pPr.lineRule = QStringLiteral("auto");
    } else if (p.lineKind <= 4) {
        def.pPr.line = int(std::lround(p.lineValue * 20));
        def.pPr.lineRule = p.lineKind == 3 ? QStringLiteral("atLeast") : QStringLiteral("exact");
    } else {
        def.pPr.line = int(std::lround(p.lineValue * 240));
        def.pPr.lineRule = QStringLiteral("auto");
    }
    QTextCursor at(doc.story());
    QString problem;
    modifyStyle(doc, at, id, def, &problem);
}

} // namespace

// The ranges a box is for: every range selected in the view (those that share a paragraph as one, for a box of paragraphs), else the cursor's selection.
static QVector<QTextCursor> rangesOf(PageView *view, const QTextCursor &cursor, bool byParagraph)
{
    return view ? view->rangeCursors(byParagraph) : QVector<QTextCursor>{cursor};
}

// The change made to every range of the view as one step, or to the cursor alone.
static void onEach(PageView *view, QTextCursor &cursor, bool byParagraph, const std::function<void(QTextCursor &)> &fn)
{
    if (view) view->forEachRange(fn, byParagraph);
    else fn(cursor);
}

// The paragraphs of the ranges (made one where they share a paragraph), each once.
static QVector<QTextBlock> blocksOf(const QVector<QTextCursor> &ranges)
{
    QVector<QTextBlock> out;
    for (const QTextCursor &c : ranges) out += selectedBlocks(c);
    return out;
}

void fontDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view)
{
    if (!doc || !cursor) return;
    QTextCursor &c = *cursor;
    // (With the numbers of a list picked out, the box is for them: how they look now, and what is set goes to them. Else it is for the characters of every range.)
    QVector<QTextCharFormat> formats;
    if (!numberedParagraphs(*doc).isEmpty()) formats = {numbersLook(*doc)};
    else
        for (const QTextCursor &r : rangesOf(view, c, false)) formats += selectedFormats(r);
    const QTextCharFormat first = formats.first();
    const FontScheme &fonts = doc->flow().env.fonts;
    const ColorScheme &colors = doc->flow().env.colors;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("fontDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Font"));
    auto *v = new QVBoxLayout(&dlg);
    // Two pages: the font and its effects, and the Advanced page (the spacing of the characters and the OpenType choices); the preview is below them both.
    auto *tabs = new QTabWidget(&dlg);
    tabs->setObjectName(QStringLiteral("fontTabs"));
    v->addWidget(tabs);
    auto *fontPage = new QWidget(tabs), *advancedPage = new QWidget(tabs);
    auto *fv = new QVBoxLayout(fontPage), *av = new QVBoxLayout(advancedPage);
    tabs->addTab(fontPage, QCoreApplication::translate("jp::write::Dialogs", "Font"));
    tabs->addTab(advancedPage, QCoreApplication::translate("jp::write::Dialogs", "Advanced"));
    auto *grid = new QGridLayout;
    fv->addLayout(grid);

    // Font, style, and size. Where the characters selected differ, a box shows nothing (and an unchanged box leaves each of them as it is); what the person sets
    // then goes to all of them.
    auto familyOf = [&](const QTextCharFormat &f) {
        return f.hasProperty(QTextFormat::FontFamilies) && !f.fontFamilies().toStringList().isEmpty() ? f.fontFamilies().toStringList().first()
               : f.stringProperty(tp::ThemeFont) == QLatin1String("major") ? fonts.heading
                                                                           : fonts.body;
    };
    auto styleOf = [](const QTextCharFormat &f) { return (f.fontWeight() >= QFont::DemiBold ? 2 : 0) + (f.fontItalic() ? 1 : 0); };
    auto sizeOf = [](const QTextCharFormat &f) { return f.fontPointSize() > 0 ? f.fontPointSize() : 11.0; };
    auto colorOf = [](const QTextCharFormat &f) { return f.hasProperty(QTextFormat::ForegroundBrush) && f.foreground().style() != Qt::NoBrush ? ColorRef::rgb(f.foreground().color()) : ColorRef::none(); };
    auto underlineOf = [](const QTextCharFormat &f) {
        int pick = -1;
        for (int i = 0; i < int(std::size(kUnderlines)) && pick < 0; ++i)
            if (kUnderlines[i].style == f.underlineStyle() && kUnderlines[i].kind == f.intProperty(tp::UnderlineKind)) pick = i;
        for (int i = 0; i < int(std::size(kUnderlines)) && pick < 0; ++i)
            if (kUnderlines[i].style == f.underlineStyle()) pick = i;
        return std::max(0, pick);
    };
    const bool familyMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(familyOf(f)); });
    const bool styleMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(styleOf(f)); });
    const bool sizeMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(qRound(sizeOf(f) * 1000)); });
    const bool colorMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(colorOf(f).toString()); });
    const bool underlineMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(underlineOf(f)); });
    // (The colors of the lines are of the characters that have a line.)
    auto lineColorOf = [](const QTextCharFormat &f) { return f.hasProperty(QTextFormat::TextUnderlineColor) ? ColorRef::rgb(f.underlineColor()) : ColorRef::none(); };
    const bool underlineColorMixed = !agree(formats, [&](const QTextCharFormat &f) { return f.underlineStyle() == QTextCharFormat::NoUnderline ? QVariant() : QVariant(lineColorOf(f).toString()); });

    auto *font = new FontCombo(&dlg);
    font->setObjectName(QStringLiteral("fontName"));
    font->setSchemeFonts(fonts.heading, fonts.body);
    const QString family = familyOf(first);
    font->setCurrentFamily(familyMixed ? QString() : family);
    const QString familyShown = font->currentText();
    QString chosenFamily;
    auto *style = new QComboBox(&dlg);
    style->setObjectName(QStringLiteral("fontStyle"));
    style->addItems({QCoreApplication::translate("jp::write::Dialogs", "Regular"), QCoreApplication::translate("jp::write::Dialogs", "Italic"), QCoreApplication::translate("jp::write::Dialogs", "Bold"),
                     QCoreApplication::translate("jp::write::Dialogs", "Bold Italic")});
    const int styleFirst = styleOf(first), style0 = styleMixed ? -1 : styleFirst;
    style->setCurrentIndex(style0);
    auto *size = new DecimalSpin(&dlg);
    size->setObjectName(QStringLiteral("fontSize"));
    const double sizeFirst = sizeOf(first), size0 = sizeMixed ? 0 : sizeFirst;
    if (sizeMixed) {
        // (The least value is shown as nothing: a size that has not been set.)
        size->setRange(0, 1638);
        size->setSpecialValueText(QStringLiteral(" "));
    } else {
        size->setRange(1, 1638);
    }
    size->setValue(size0);

    // Color, and the underline's style and color.
    auto *color = new MixedColorButton(QStringLiteral("square"), QString(), true, QCoreApplication::translate("jp::write::Dialogs", "Automatic"), &dlg);
    color->setObjectName(QStringLiteral("fontColor"));
    color->setScheme(colors);
    color->setPopupMode(QToolButton::InstantPopup);
    color->setWell(true);
    const ColorRef color0 = colorMixed ? ColorRef::none() : colorOf(first);
    color->setCurrent(color0);
    color->setMixed(colorMixed);
    QObject::connect(color, &ColorButton::colorPicked, color, [color] { color->setMixed(false); });
    auto *underline = new QComboBox(&dlg);
    underline->setObjectName(QStringLiteral("underlineStyle"));
    for (const UnderlineChoice &u : kUnderlines) underline->addItem(QCoreApplication::translate("jp::write::Dialogs", u.name));
    const int underlineFirst = underlineOf(first), underline0 = underlineMixed ? -1 : underlineFirst;
    underline->setCurrentIndex(underline0);
    auto *underlineColor = new MixedColorButton(QStringLiteral("square"), QString(), true, QCoreApplication::translate("jp::write::Dialogs", "Automatic"), &dlg);
    underlineColor->setObjectName(QStringLiteral("underlineColor"));
    underlineColor->setScheme(colors);
    underlineColor->setPopupMode(QToolButton::InstantPopup);
    underlineColor->setWell(true);
    ColorRef underlineColor0;
    if (!underlineColorMixed)
        for (const QTextCharFormat &f : formats)
            if (f.underlineStyle() != QTextCharFormat::NoUnderline) {
                underlineColor0 = lineColorOf(f);
                break;
            }
    underlineColor->setCurrent(underlineColor0);
    underlineColor->setMixed(underlineColorMixed);
    QObject::connect(underlineColor, &ColorButton::colorPicked, underlineColor, [underlineColor] { underlineColor->setMixed(false); });
    underlineColor->setEnabled(underline0 != 0);
    QObject::connect(underline, &QComboBox::currentIndexChanged, &dlg, [underlineColor](int i) { underlineColor->setEnabled(i != 0); });

    auto place = [&](const QString &text, QWidget *box, int row, int column) {
        auto *label = plainLabel(new QLabel(text, &dlg));
        label->setBuddy(box);
        grid->addWidget(label, row, column);
        grid->addWidget(box, row + 1, column);
    };
    place(QCoreApplication::translate("jp::write::Dialogs", "Font:"), font, 0, 0);
    place(QCoreApplication::translate("jp::write::Dialogs", "Font style:"), style, 0, 1);
    place(QCoreApplication::translate("jp::write::Dialogs", "Size:"), size, 0, 2);
    place(QCoreApplication::translate("jp::write::Dialogs", "Font color:"), color, 2, 0);
    place(QCoreApplication::translate("jp::write::Dialogs", "Underline style:"), underline, 2, 1);
    place(QCoreApplication::translate("jp::write::Dialogs", "Underline color:"), underlineColor, 2, 2);

    // The effects: checked when all of the selection has one, clear when none does, and partly when some does.
    auto *effects = new jp::Section(QCoreApplication::translate("jp::write::Dialogs", "Effects"), &dlg);
    auto *eg = new QGridLayout(effects);
    int slot = 0;
    auto effect = [&](const char *name, const QString &text, const std::function<bool(const QTextCharFormat &)> &has) {
        Effect e;
        e.box = new QCheckBox(text, effects);
        e.box->setObjectName(QString::fromLatin1(name));
        bool all = true, none = true;
        for (const QTextCharFormat &f : formats) {
            const bool is = has(f);
            all = all && is;
            none = none && !is;
        }
        e.was = all ? Qt::Checked : none ? Qt::Unchecked : Qt::PartiallyChecked;
        e.box->setTristate(e.was == Qt::PartiallyChecked);
        e.box->setCheckState(e.was);
        eg->addWidget(e.box, slot % 4, slot / 4);
        ++slot;
        return e;
    };
    const auto isDouble = [](const QTextCharFormat &f) { return f.fontStrikeOut() && f.boolProperty(prop::DoubleStrike); };
    const Effect strike = effect("strikethrough", QCoreApplication::translate("jp::write::Dialogs", "Strikethrough"), [&](const QTextCharFormat &f) { return f.fontStrikeOut() && !isDouble(f); });
    const Effect doubleStrike = effect("doubleStrikethrough", QCoreApplication::translate("jp::write::Dialogs", "Double strikethrough"), isDouble);
    const Effect superscript = effect("superscript", QCoreApplication::translate("jp::write::Dialogs", "Superscript"), [](const QTextCharFormat &f) { return f.verticalAlignment() == QTextCharFormat::AlignSuperScript; });
    const Effect subscript = effect("subscript", QCoreApplication::translate("jp::write::Dialogs", "Subscript"), [](const QTextCharFormat &f) { return f.verticalAlignment() == QTextCharFormat::AlignSubScript; });
    const Effect smallCaps = effect("smallCaps", QCoreApplication::translate("jp::write::Dialogs", "Small caps"), [](const QTextCharFormat &f) { return f.fontCapitalization() == QFont::SmallCaps; });
    const Effect allCaps = effect("allCaps", QCoreApplication::translate("jp::write::Dialogs", "All caps"), [](const QTextCharFormat &f) { return f.fontCapitalization() == QFont::AllUppercase; });
    const Effect hidden = effect("hidden", QCoreApplication::translate("jp::write::Dialogs", "Hidden"), [](const QTextCharFormat &f) { return f.boolProperty(tp::HiddenText); });
    // Two of a kind are not both on: choosing one clears the other.
    auto either = [](const Effect &a, const Effect &b) {
        QObject::connect(a.box, &QCheckBox::checkStateChanged, b.box, [a, b](Qt::CheckState state) {
            if (state == Qt::Checked) b.box->setCheckState(Qt::Unchecked);
        });
        QObject::connect(b.box, &QCheckBox::checkStateChanged, a.box, [a, b](Qt::CheckState state) {
            if (state == Qt::Checked) a.box->setCheckState(Qt::Unchecked);
        });
    };
    either(strike, doubleStrike);
    either(superscript, subscript);
    either(smallCaps, allCaps);
    fv->addWidget(effects);
    fv->addStretch(1);

    // Character spacing: expanded or condensed, raised or lowered, and the size from which pairs of letters are kerned. A box that the selection does not agree on shows "(mixed)" and, left alone, changes nothing.
    auto *spacingBox = new jp::Section(QCoreApplication::translate("jp::write::Dialogs", "Character spacing"), &dlg);
    auto *sg = new QGridLayout(spacingBox);
    auto spacingOf = [](const QTextCharFormat &f) { return f.hasProperty(QTextFormat::FontLetterSpacing) && f.fontLetterSpacingType() == QFont::AbsoluteSpacing ? f.fontLetterSpacing() : 0.0; };
    auto raisedOf = [](const QTextCharFormat &f) { return f.intProperty(prop::Raised) / 2.0; };   // (half points in the file)
    auto kernOf = [](const QTextCharFormat &f) { return f.hasProperty(tp::KernAbove) ? f.property(tp::KernAbove).toDouble() : 0.0; };
    const bool spacingMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(qRound(spacingOf(f) * 100)); });
    const bool raisedMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(qRound(raisedOf(f) * 100)); });
    auto scaleOf = [](const QTextCharFormat &f) { return f.hasProperty(QTextFormat::FontStretch) && f.fontStretch() > 0 ? f.fontStretch() : 100; };
    const bool scaleMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(scaleOf(f)); });
    const bool kernMixed = !agree(formats, [&](const QTextCharFormat &f) { return QVariant(qRound(kernOf(f) * 100)); });
    auto kindCombo = [&](const char *name, const QString &a, const QString &b, int index, bool mixed) {
        auto *combo = new QComboBox(spacingBox);
        combo->setObjectName(QString::fromLatin1(name));
        combo->addItems({QCoreApplication::translate("jp::write::Dialogs", "Normal"), a, b});
        if (mixed) {
            combo->addItem(QCoreApplication::translate("jp::write::Dialogs", "(mixed)"));
            combo->setCurrentIndex(3);
        } else {
            combo->setCurrentIndex(index);
        }
        return combo;
    };
    const double spacing0 = spacingOf(first), raised0 = raisedOf(first), kern0 = kernOf(first);
    auto *spacingKind = kindCombo("spacingKind", QCoreApplication::translate("jp::write::Dialogs", "Expanded"), QCoreApplication::translate("jp::write::Dialogs", "Condensed"), spacing0 > 0.001 ? 1 : spacing0 < -0.001 ? 2 : 0, spacingMixed);
    auto *spacingBy = new DecimalSpin(spacingBox);
    spacingBy->setObjectName(QStringLiteral("spacingBy"));
    spacingBy->setAccessibleName(QCoreApplication::translate("ScreenReader", "Tracking amount"));   // (the box beside the Spacing choice; its own heading is the section's)
    spacingBy->setRange(0, 1584);
    spacingBy->setSuffix(QCoreApplication::translate("jp::write::Dialogs", " pt"));
    spacingBy->setValue(std::abs(spacing0));
    auto *raisedKind = kindCombo("positionKind", QCoreApplication::translate("jp::write::Dialogs", "Raised"), QCoreApplication::translate("jp::write::Dialogs", "Lowered"), raised0 > 0.001 ? 1 : raised0 < -0.001 ? 2 : 0, raisedMixed);
    auto *raisedBy = new DecimalSpin(spacingBox);
    raisedBy->setObjectName(QStringLiteral("positionBy"));
    raisedBy->setAccessibleName(QCoreApplication::translate("jp::write::Inspector", "Raised or lowered"));
    raisedBy->setRange(0, 1584);
    raisedBy->setSuffix(QCoreApplication::translate("jp::write::Dialogs", " pt"));
    raisedBy->setValue(std::abs(raised0));
    auto *kern = new QCheckBox(QCoreApplication::translate("jp::write::Dialogs", "Kerning for fonts of this size and above"), spacingBox);
    kern->setObjectName(QStringLiteral("kerning"));
    kern->setTristate(kernMixed);
    kern->setCheckState(kernMixed ? Qt::PartiallyChecked : kern0 > 0.001 ? Qt::Checked : Qt::Unchecked);
    auto *kernFrom = new DecimalSpin(spacingBox);
    kernFrom->setObjectName(QStringLiteral("kerningFrom"));
    kernFrom->setRange(1, 1638);
    kernFrom->setSuffix(QCoreApplication::translate("jp::write::Dialogs", " pt"));
    kernFrom->setValue(kern0 > 0.001 ? kern0 : 12);
    sg->addWidget(plainLabel(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "Spacing"), spacingBox)), 0, 0);
    sg->addWidget(spacingKind, 0, 1);
    sg->addWidget(plainLabel(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "By"), spacingBox)), 0, 2);
    sg->addWidget(spacingBy, 0, 3);
    sg->addWidget(plainLabel(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "Position"), spacingBox)), 1, 0);
    sg->addWidget(raisedKind, 1, 1);
    sg->addWidget(plainLabel(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "By"), spacingBox)), 1, 2);
    sg->addWidget(raisedBy, 1, 3);
    sg->addWidget(kern, 2, 0, 1, 3);
    sg->addWidget(kernFrom, 2, 3);
    // Scaling: how wide the letters are drawn, in percent of their own width (a box that the selection does not agree on shows "(mixed)").
    const int scale0 = scaleOf(first);
    auto *scaling = new QSpinBox(spacingBox);
    scaling->setObjectName(QStringLiteral("scaling"));
    scaling->setAccessibleName(QCoreApplication::translate("jp::write::Dialogs", "Scale"));
    scaling->setRange(scaleMixed ? 0 : 1, 600);
    scaling->setSuffix(QCoreApplication::translate("jp::write::Dialogs", "%"));
    scaling->setSpecialValueText(QCoreApplication::translate("jp::write::Dialogs", "(mixed)"));
    scaling->setValue(scaleMixed ? 0 : std::clamp(scale0, 1, 600));
    sg->addWidget(plainLabel(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "Scale"), spacingBox)), 3, 0);
    sg->addWidget(scaling, 3, 3);
    auto syncSpacing = [=] {
        spacingBy->setEnabled(spacingKind->currentIndex() == 1 || spacingKind->currentIndex() == 2);
        raisedBy->setEnabled(raisedKind->currentIndex() == 1 || raisedKind->currentIndex() == 2);
        kernFrom->setEnabled(kern->checkState() == Qt::Checked);
    };
    syncSpacing();
    QObject::connect(spacingKind, &QComboBox::currentIndexChanged, &dlg, syncSpacing);
    QObject::connect(raisedKind, &QComboBox::currentIndexChanged, &dlg, syncSpacing);
    QObject::connect(kern, &QCheckBox::checkStateChanged, &dlg, syncSpacing);
    av->addWidget(spacingBox);
    // The OpenType choices: what the whole selection has is shown, and what is left alone stays.
    auto *openType = new OpenTypeBox(advancedPage);
    openType->setFormats(formats);
    av->addWidget(openType);
    av->addStretch(1);

    // The preview shows the look the boxes describe.
    auto *preview = new QLabel(QCoreApplication::translate("jp::write::Dialogs", "AaBbYyZz"), &dlg);
    preview->setObjectName(QStringLiteral("preview"));
    preview->setAccessibleName(QCoreApplication::translate("jp::write::Dialogs", "Preview"));
    preview->setMinimumHeight(56);
    preview->setAlignment(Qt::AlignCenter);
    jp::softPanel(preview);
    auto updatePreview = [&] {
        QString f = chosenFamily.isEmpty() ? family : chosenFamily;
        if (f == QLatin1String("+Heading")) f = fonts.heading;
        else if (f == QLatin1String("+Body")) f = fonts.body;
        QFont pf(f);
        pf.setPointSizeF(std::min(size->value() > 0 ? size->value() : sizeFirst, 28.0));
        const int st = style->currentIndex() >= 0 ? style->currentIndex() : styleFirst;
        pf.setBold(st >= 2);
        pf.setItalic(st % 2);
        pf.setUnderline((underline->currentIndex() >= 0 ? underline->currentIndex() : underlineFirst) > 0);
        pf.setStrikeOut(strike.box->isChecked() || doubleStrike.box->isChecked());
        pf.setCapitalization(smallCaps.box->isChecked() ? QFont::SmallCaps : allCaps.box->isChecked() ? QFont::AllUppercase : QFont::MixedCase);
        const QMap<QFont::Tag, quint32> asked = openType->features();
        for (const auto &[tag, on] : asked.asKeyValueRange()) pf.setFeature(tag, on);
        preview->setText(asked.isEmpty() ? QCoreApplication::translate("jp::write::Dialogs", "AaBbYyZz") : QCoreApplication::translate("jp::write::Dialogs", "AaBbYyZz fi ffl 0123456789"));
        preview->setFont(pf);
        QPalette pal = dlg.palette();
        const ColorRef shown = color->mixed() ? colorOf(first) : color->current();
        if (!shown.isNone()) pal.setColor(QPalette::WindowText, shown.resolve(colors));
        preview->setPalette(pal);
    };
    QObject::connect(font, &FontCombo::familyChosen, &dlg, [&](const QString &f) {
        chosenFamily = f;
        updatePreview();
    });
    QObject::connect(style, &QComboBox::currentIndexChanged, &dlg, updatePreview);
    QObject::connect(size, &QDoubleSpinBox::valueChanged, &dlg, updatePreview);
    QObject::connect(underline, &QComboBox::currentIndexChanged, &dlg, updatePreview);
    QObject::connect(color, &ColorButton::colorPicked, &dlg, updatePreview);
    for (const Effect &e : {strike, doubleStrike, superscript, subscript, smallCaps, allCaps, hidden}) QObject::connect(e.box, &QCheckBox::checkStateChanged, &dlg, updatePreview);
    QObject::connect(openType, &OpenTypeBox::edited, &dlg, updatePreview);
    updatePreview();
    v->addWidget(preview);

    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    auto *setDefault = buttons->addButton(QCoreApplication::translate("jp::write::Dialogs", "Set as Default…"), QDialogButtonBox::ResetRole);
    setDefault->setObjectName(QStringLiteral("setAsDefault"));
    v->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    DefaultScope makeDefault = DefaultScope::Cancel;
    QObject::connect(setDefault, &QPushButton::clicked, &dlg, [&] {
        makeDefault = askDefaultScope(&dlg, QCoreApplication::translate("jp::write::Dialogs", "the font, size, and look chosen here"));
        if (makeDefault != DefaultScope::Cancel) dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return;

    // Only what the person changed goes to the characters: what they left alone stays as each character had it.
    QString chosen = chosenFamily;
    if (chosen.isEmpty()) {
        const QString typed = font->currentText().trimmed();
        if (typed != familyShown) chosen = typed;
    }
    if (chosen.contains(QLatin1String(" (Headings)"))) chosen = QStringLiteral("+Heading");
    else if (chosen.contains(QLatin1String(" (Body)"))) chosen = QStringLiteral("+Body");
    size->interpretText();
    const bool familyChanged = !chosen.isEmpty() && (familyMixed || chosen.startsWith(QLatin1Char('+')) || chosen != family);
    const bool styleChanged = style->currentIndex() != style0;
    const bool sizeChanged = sizeMixed ? size->value() > 0 : std::abs(size->value() - size0) > 0.0001;
    const bool colorChanged = colorMixed ? (!color->mixed() || !color->current().isNone()) : color->current() != color0;
    const bool underlineChanged = underline->currentIndex() != underline0;
    const bool underlineColorChanged = underlineColorMixed ? (!underlineColor->mixed() || !underlineColor->current().isNone()) : underlineColor->current() != underlineColor0;
    const int strikeChange = strike.change(), doubleChange = doubleStrike.change(), upChange = superscript.change(), downChange = subscript.change();
    const int smallChange = smallCaps.change(), allChange = allCaps.change(), hiddenChange = hidden.change();
    const bool spacingChanged = spacingKind->currentIndex() != 3 && (spacingKind->currentIndex() != (spacing0 > 0.001 ? 1 : spacing0 < -0.001 ? 2 : 0) || (spacingKind->currentIndex() != 0 && std::abs(spacingBy->value() - std::abs(spacing0)) > 0.001) || spacingMixed);
    const bool raisedChanged = raisedKind->currentIndex() != 3 && (raisedKind->currentIndex() != (raised0 > 0.001 ? 1 : raised0 < -0.001 ? 2 : 0) || (raisedKind->currentIndex() != 0 && std::abs(raisedBy->value() - std::abs(raised0)) > 0.001) || raisedMixed);
    const bool scaleChanged = scaleMixed ? scaling->value() != 0 : scaling->value() != std::clamp(scale0, 1, 600);
    const bool kernChanged = kern->checkState() != Qt::PartiallyChecked && (kernMixed || (kern->checkState() == Qt::Checked) != (kern0 > 0.001) || (kern->checkState() == Qt::Checked && std::abs(kernFrom->value() - kern0) > 0.001));
    const OpenTypeBox::Change openTypeChange = openType->change();
    onEach(view, c, false, [&](QTextCursor &r) {
        r.beginEditBlock();   // (one step for all of it)
        if (familyChanged) setFontFamily(*doc, r, chosen);
        if (sizeChanged) setFontSize(*doc, r, size->value());
        if (colorChanged) setTextColor(*doc, r, color->current().isNone() ? QColor() : color->current().resolve(colors));
        changeCharFormat(*doc, r, [&](QTextCharFormat &f) {
            if (styleChanged) {
                f.setFontWeight(style->currentIndex() >= 2 ? QFont::Bold : QFont::Normal);
                f.setFontItalic(style->currentIndex() % 2);
            }
            if (underlineChanged && underline->currentIndex() >= 0) {
                const UnderlineChoice &u = kUnderlines[underline->currentIndex()];
                f.setUnderlineStyle(u.style);
                f.clearProperty(QTextFormat::FontUnderline);
                if (u.kind) f.setProperty(tp::UnderlineKind, u.kind);
                else f.clearProperty(tp::UnderlineKind);
                f.clearProperty(prop::UnderlineAttrs);
                if (u.style == QTextCharFormat::NoUnderline) f.clearProperty(QTextFormat::TextUnderlineColor);
            }
            if (underlineColorChanged && f.underlineStyle() != QTextCharFormat::NoUnderline) {   // (a color is for a line there is)
                f.clearProperty(prop::UnderlineAttrs);
                if (underlineColor->current().isNone()) f.clearProperty(QTextFormat::TextUnderlineColor);
                else f.setUnderlineColor(underlineColor->current().resolve(colors));
            }
            if (strikeChange >= 0 || doubleChange >= 0) {
                bool single = f.fontStrikeOut() && !isDouble(f), twice = isDouble(f);
                if (strikeChange >= 0) {
                    single = strikeChange == 1;
                    if (single) twice = false;
                }
                if (doubleChange >= 0) {
                    twice = doubleChange == 1;
                    if (twice) single = false;
                }
                f.setFontStrikeOut(single || twice);
                if (twice) f.setProperty(prop::DoubleStrike, true);
                else f.clearProperty(prop::DoubleStrike);
            }
            if (upChange >= 0 || downChange >= 0) {
                bool up = f.verticalAlignment() == QTextCharFormat::AlignSuperScript, down = f.verticalAlignment() == QTextCharFormat::AlignSubScript;
                if (upChange >= 0) {
                    up = upChange == 1;
                    if (up) down = false;
                }
                if (downChange >= 0) {
                    down = downChange == 1;
                    if (down) up = false;
                }
                f.setVerticalAlignment(up ? QTextCharFormat::AlignSuperScript : down ? QTextCharFormat::AlignSubScript : QTextCharFormat::AlignNormal);
            }
            if (smallChange >= 0 || allChange >= 0) {
                bool small = f.fontCapitalization() == QFont::SmallCaps, all = f.fontCapitalization() == QFont::AllUppercase;
                if (smallChange >= 0) {
                    small = smallChange == 1;
                    if (small) all = false;
                }
                if (allChange >= 0) {
                    all = allChange == 1;
                    if (all) small = false;
                }
                if (all) f.setFontCapitalization(QFont::AllUppercase);
                else if (small) f.setFontCapitalization(QFont::SmallCaps);
                else f.clearProperty(QTextFormat::FontCapitalization);
            }
            if (hiddenChange == 1) f.setProperty(tp::HiddenText, true);
            else if (hiddenChange == 0) f.clearProperty(tp::HiddenText);
            if (spacingChanged) {
                const double by = spacingKind->currentIndex() == 0 ? 0.0 : (spacingKind->currentIndex() == 1 ? 1 : -1) * spacingBy->value();
                if (std::abs(by) < 0.001) {
                    f.clearProperty(QTextFormat::FontLetterSpacing);
                    f.clearProperty(QTextFormat::FontLetterSpacingType);
                } else {
                    f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
                    f.setFontLetterSpacing(by);
                }
            }
            if (raisedChanged) {
                const double by = raisedKind->currentIndex() == 0 ? 0.0 : (raisedKind->currentIndex() == 1 ? 1 : -1) * raisedBy->value();
                if (std::abs(by) < 0.001) f.clearProperty(prop::Raised);
                else f.setProperty(prop::Raised, int(std::lround(by * 2)));
            }
            if (scaleChanged) {
                if (scaling->value() == 100) f.clearProperty(QTextFormat::FontStretch);
                else f.setFontStretch(scaling->value());
            }
            if (kernChanged) {
                if (kern->checkState() == Qt::Checked) f.setProperty(tp::KernAbove, kernFrom->value());
                else f.clearProperty(tp::KernAbove);
            }
            OpenTypeBox::apply(openTypeChange, &f);
        });
        r.endEditBlock();
    });
    // Set as Default: the Normal style takes the font, size, and look chosen (the characters selected took them above): the document's, or the Normal template's for all new documents.
    if (makeDefault != DefaultScope::Cancel) {
        const QString defFamily = familyChanged ? chosen : (familyMixed ? QString() : family);
        const double defSize = sizeMixed ? 0 : size->value();
        const int defStyle = style->currentIndex();
        const ColorRef defColor = color->mixed() ? ColorRef::none() : color->current();
        auto apply = [=](WriteDoc &target) { setDefaultFont(target, defFamily, defSize, defStyle, defColor, colors); };
        if (makeDefault == DefaultScope::AllNew) setNormalTemplate(&dlg, apply);
        else apply(*doc);
    }
}

namespace {

// What the Tabs box was closed with: the stops for every paragraph (when the list was changed) and the document's distance of the default stops (when it was changed).
struct TabsChoice {
    bool setStops = false;
    QVector<TabStopEntry> stops;
    std::optional<double> defaultStop;

    // A later choice on top of this one: what it changed replaces what this one had.
    void add(const TabsChoice &later)
    {
        if (later.setStops) {
            setStops = true;
            stops = later.stops;
        }
        if (later.defaultStop) defaultStop = later.defaultStop;
    }
};

// The Tabs box, which changes nothing itself: what was chosen, or nothing when it was canceled. With `pending`, it shows that choice (one made before, not yet in the document) instead of the
// paragraphs' own stops.
std::optional<TabsChoice> askTabs(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view, const TabsChoice *pending = nullptr)
{
    // (A bar is a kind of stop in the box's list of kinds, though it is no kind of Qt's tab: the stop has `bar` set and the kind left.)
    constexpr int kBarKind = 100;
    // The stops every paragraph has are listed. Where the paragraphs differ, they keep their own unless the list is changed; then each has the list.
    const QVector<QTextBlock> blocks = blocksOf(rangesOf(view, *cursor, true));
    const QVector<TabStopEntry> first = tabStopsOf(blocks.first().blockFormat());
    QVector<TabStopEntry> shared;
    bool mixed = false;
    if (pending && pending->setStops) shared = pending->stops;   // (every paragraph will have these)
    else {
        for (const QTextBlock &b : blocks) mixed = mixed || tabStopsOf(b.blockFormat()) != first;
        for (const TabStopEntry &t : first)
            if (std::all_of(blocks.cbegin(), blocks.cend(), [&](const QTextBlock &b) { return tabStopsOf(b.blockFormat()).contains(t); })) shared.push_back(t);
    }
    const double defaultShown = pending && pending->defaultStop ? *pending->defaultStop : doc->defaultTabStop() / 20.0;
    QVector<TabStopEntry> stops = shared;
    bool edited = false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("tabsDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Tabs"));
    auto *v = new QVBoxLayout(&dlg);
    auto *position = new MeasureSpin(&dlg);
    position->setObjectName(QStringLiteral("tabPosition"));
    position->setRange(0, kMostTabPosition);
    auto *list = new QListWidget(&dlg);
    list->setObjectName(QStringLiteral("tabList"));
    auto *type = new QComboBox(&dlg);
    type->setObjectName(QStringLiteral("tabType"));
    type->addItem(QCoreApplication::translate("jp::write::Dialogs", "Left"), int(QTextOption::LeftTab));
    type->addItem(QCoreApplication::translate("jp::write::Dialogs", "Center"), int(QTextOption::CenterTab));
    type->addItem(QCoreApplication::translate("jp::write::Dialogs", "Right"), int(QTextOption::RightTab));
    type->addItem(QCoreApplication::translate("jp::write::Dialogs", "Decimal"), int(QTextOption::DelimiterTab));
    type->addItem(QCoreApplication::translate("jp::write::Dialogs", "Bar"), kBarKind);
    auto *leader = new QComboBox(&dlg);
    leader->setObjectName(QStringLiteral("tabLeader"));
    leader->addItem(QCoreApplication::translate("jp::write::Dialogs", "None"), QChar(QLatin1Char(' ')));
    leader->addItem(QCoreApplication::translate("jp::write::Dialogs", "Dots"), QChar(QLatin1Char('.')));
    leader->addItem(QCoreApplication::translate("jp::write::Dialogs", "Dashes"), QChar(QLatin1Char('-')));
    leader->addItem(QCoreApplication::translate("jp::write::Dialogs", "Line"), QChar(QLatin1Char('_')));
    auto describe = [](const TabStopEntry &t) {
        const char *kinds[] = {QT_TRANSLATE_NOOP("jp::write::Dialogs", "left"), QT_TRANSLATE_NOOP("jp::write::Dialogs", "right"), QT_TRANSLATE_NOOP("jp::write::Dialogs", "center"), QT_TRANSLATE_NOOP("jp::write::Dialogs", "decimal"), QT_TRANSLATE_NOOP("jp::write::Dialogs", "bar")};
        const int k = t.bar ? 4 : t.type == QTextOption::LeftTab ? 0 : t.type == QTextOption::RightTab ? 1 : t.type == QTextOption::CenterTab ? 2 : 3;
        return QCoreApplication::translate("jp::write::Dialogs", "%1, %2%3").arg(Settings::get().format(t.position, 3)).arg(QCoreApplication::translate("jp::write::Dialogs", kinds[k]), t.leader == QLatin1Char(' ') ? QString() : QCoreApplication::translate("jp::write::Dialogs", ", with a leader"));
    };
    auto refill = [&] {
        list->clear();
        for (const TabStopEntry &t : std::as_const(stops)) list->addItem(describe(t));
    };
    refill();
    auto *form = new QFormLayout;
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Tab stop position"), position);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Tab stops to clear"), list);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Alignment"), type);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Leader"), leader);
    // The distance of the default stops is the document's, not the paragraph's.
    auto *defaultStops = new MeasureSpin(&dlg);
    defaultStops->setObjectName(QStringLiteral("defaultTabStop"));
    defaultStops->setRange(1, kMostTabPosition);
    defaultStops->setPoints(defaultShown);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Default tab stops"), defaultStops);
    v->addLayout(form);
    auto *row = new QHBoxLayout;
    auto *set = new QPushButton(QCoreApplication::translate("jp::write::Dialogs", "Set"), &dlg);
    set->setObjectName(QStringLiteral("tabSet"));
    auto *clear = new QPushButton(QCoreApplication::translate("jp::write::Dialogs", "Clear"), &dlg);
    clear->setObjectName(QStringLiteral("tabClear"));
    auto *clearAll = new QPushButton(QCoreApplication::translate("jp::write::Dialogs", "Clear All"), &dlg);
    clearAll->setObjectName(QStringLiteral("tabClearAll"));
    row->addWidget(set);
    row->addWidget(clear);
    row->addWidget(clearAll);
    v->addLayout(row);
    // (Said when a stop is refused.)
    auto *note = new QLabel(&dlg);
    note->setObjectName(QStringLiteral("tabNote"));
    note->setTextFormat(Qt::PlainText);
    note->setWordWrap(true);
    v->addWidget(note);
    QObject::connect(set, &QPushButton::clicked, &dlg, [&] {
        note->clear();
        edited = true;
        TabStopEntry t;
        t.position = position->value();
        t.bar = type->currentData().toInt() == kBarKind;
        t.type = t.bar ? QTextOption::LeftTab : QTextOption::TabType(type->currentData().toInt());
        t.leader = t.bar ? QChar(QLatin1Char(' ')) : leader->currentData().toChar();
        for (TabStopEntry &e : stops)
            if (e.bar == t.bar && std::abs(e.position - t.position) < 0.5) {
                e = t;
                refill();
                return;
            }
        if (t.bar && std::count_if(stops.cbegin(), stops.cend(), [](const TabStopEntry &e) { return e.bar; }) >= kMostBarStops) {
            note->setText(QCoreApplication::translate("jp::write::Dialogs", "A paragraph keeps up to 64 bar stops."));
            return;
        }
        if (stops.size() >= kMostTabStops) return;
        stops.push_back(t);
        std::sort(stops.begin(), stops.end(), [](const TabStopEntry &a, const TabStopEntry &b) { return a.position < b.position; });
        refill();
    });
    QObject::connect(clear, &QPushButton::clicked, &dlg, [&] {
        edited = true;
        const int i = list->currentRow();
        if (i >= 0 && i < stops.size()) stops.removeAt(i);
        refill();
    });
    QObject::connect(clearAll, &QPushButton::clicked, &dlg, [&] {
        edited = true;
        stops.clear();
        refill();
    });
    QObject::connect(list, &QListWidget::currentRowChanged, &dlg, [&](int i) {
        if (i < 0 || i >= stops.size()) return;
        position->setPoints(stops.at(i).position);
        type->setCurrentIndex(std::max(0, type->findData(stops.at(i).bar ? kBarKind : int(stops.at(i).type))));
        leader->setCurrentIndex(std::max(0, leader->findData(QChar(stops.at(i).leader))));
    });
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted) return std::nullopt;
    TabsChoice out;
    out.setStops = mixed ? edited : stops != shared;
    out.stops = stops;
    if (std::abs(defaultStops->value() - defaultShown) > 0.01) out.defaultStop = defaultStops->value();
    return out;
}

// The default stops' distance chosen, to the document.
void applyDefaultStop(WriteDoc &doc, const TabsChoice &choice)
{
    if (choice.defaultStop && std::abs(*choice.defaultStop - doc.defaultTabStop() / 20.0) > 0.01) doc.setDefaultTabStop(*choice.defaultStop);
}

} // namespace

void tabsDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view)
{
    if (!doc || !cursor) return;
    const std::optional<TabsChoice> choice = askTabs(parent, doc, cursor, view);
    if (!choice) return;
    if (choice->setStops) onEach(view, *cursor, true, [&](QTextCursor &r) { setTabStops(*doc, r, choice->stops); });
    applyDefaultStop(*doc, *choice);
}

bool paragraphBordersDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view)
{
    if (!doc || !cursor) return false;
    const QVector<QTextCursor> ranges = rangesOf(view, *cursor, true);
    const tp::ParaBox before = paragraphBoxAt(ranges.first());
    // A side or the fill that the selected paragraphs (of every range) do not all have the same is mixed: shown as partly ticked, and left as it is unless the person sets it.
    QVector<tp::ParaBox> boxes;
    for (const QTextCursor &r : ranges) boxes += paragraphBoxesOf(r);
    int mixed = 0;
    for (const tp::ParaBox &b : std::as_const(boxes)) {
        if (!(b.top == before.top)) mixed |= boxpart::Top;
        if (!(b.left == before.left)) mixed |= boxpart::Left;
        if (!(b.bottom == before.bottom)) mixed |= boxpart::Bottom;
        if (!(b.right == before.right)) mixed |= boxpart::Right;
        if (!(b.between == before.between)) mixed |= boxpart::Between;
        if (!(b.fill == before.fill)) mixed |= boxpart::Fill;
    }
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("paragraphBordersDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Borders and Shading"));
    auto *v = new QVBoxLayout(&dlg);
    auto *sides = new jp::Section(QCoreApplication::translate("jp::write::Dialogs", "Borders"), &dlg);
    auto *sv = new QHBoxLayout(sides);
    const tp::BoxSide *firstSide = nullptr;
    for (const tp::BoxSide *s : {&before.top, &before.left, &before.bottom, &before.right, &before.between})
        if (!firstSide && s->visible()) firstSide = s;
    const tp::BoxSide shown = firstSide ? *firstSide : tp::BoxSide{QStringLiteral("single"), 4, 1, QColor()};
    auto side = [&](const char *name, const QString &text, const tp::BoxSide &now, int part) {
        auto *c = new QCheckBox(text, sides);
        c->setObjectName(QString::fromLatin1(name));
        if (mixed & part) {
            c->setTristate(true);
            c->setCheckState(Qt::PartiallyChecked);
        } else c->setChecked(now.visible());
        sv->addWidget(c);
        return c;
    };
    QCheckBox *top = side("top", QCoreApplication::translate("jp::write::Dialogs", "Top"), before.top, boxpart::Top), *left = side("left", QCoreApplication::translate("jp::write::Dialogs", "Left"), before.left, boxpart::Left),
              *bottom = side("bottom", QCoreApplication::translate("jp::write::Dialogs", "Bottom"), before.bottom, boxpart::Bottom), *right = side("right", QCoreApplication::translate("jp::write::Dialogs", "Right"), before.right, boxpart::Right);
    QCheckBox *between = side("between", QCoreApplication::translate("jp::write::Dialogs", "Between"), before.between, boxpart::Between);
    auto *box = new QPushButton(QCoreApplication::translate("jp::write::Dialogs", "Box"), sides);
    box->setObjectName(QStringLiteral("box"));
    auto *none = new QPushButton(QCoreApplication::translate("jp::write::Dialogs", "None"), sides);
    none->setObjectName(QStringLiteral("none"));
    sv->addWidget(box);
    sv->addWidget(none);
    QObject::connect(box, &QPushButton::clicked, &dlg, [=] {
        for (QCheckBox *c : {top, left, bottom, right}) {
            c->setTristate(false);
            c->setChecked(true);
        }
    });
    QObject::connect(none, &QPushButton::clicked, &dlg, [=] {
        for (QCheckBox *c : {top, left, bottom, right, between}) {
            c->setTristate(false);
            c->setChecked(false);
        }
    });
    v->addWidget(sides);
    auto *form = new QFormLayout;
    auto *style = new QComboBox(&dlg);
    style->setObjectName(QStringLiteral("style"));
    const QList<QPair<QString, QString>> styles = {{QCoreApplication::translate("jp::write::Dialogs", "Single line"), QStringLiteral("single")}, {QCoreApplication::translate("jp::write::Dialogs", "Double line"), QStringLiteral("double")},
                                                   {QCoreApplication::translate("jp::write::Dialogs", "Thick line"), QStringLiteral("thick")}, {QCoreApplication::translate("jp::write::Dialogs", "Dotted"), QStringLiteral("dotted")},
                                                   {QCoreApplication::translate("jp::write::Dialogs", "Dashed"), QStringLiteral("dashed")},
                                                   {QCoreApplication::translate("jp::write::Dialogs", "Short dashes"), QStringLiteral("dashSmallGap")}, {QCoreApplication::translate("jp::write::Dialogs", "Dash-dot"), QStringLiteral("dotDash")},
                                                   {QCoreApplication::translate("jp::write::Dialogs", "Dash-dot-dot"), QStringLiteral("dotDotDash")}};
    for (const auto &s : styles) style->addItem(s.first, s.second);
    style->setCurrentIndex(std::max(0, style->findData(shown.style)));
    // The widths a line can have, in eighths of a point as the file counts them.
    auto *width = new QComboBox(&dlg);
    width->setObjectName(QStringLiteral("width"));
    for (const int eighths : {2, 4, 6, 8, 12, 18, 24, 36, 48}) width->addItem(QCoreApplication::translate("jp::write::Dialogs", "%1 pt").arg(eighths / 8.0), eighths);
    int widthAt = 0;
    for (int i = 0; i < width->count(); ++i)
        if (width->itemData(i).toInt() <= std::max(2, shown.eighths)) widthAt = i;
    width->setCurrentIndex(widthAt);
    auto *color = new ColorButton(QStringLiteral("square"), QString(), true, QCoreApplication::translate("jp::write::Dialogs", "Automatic"), &dlg);
    color->setObjectName(QStringLiteral("color"));
    color->setScheme(doc->flow().env.colors);
    color->setPopupMode(QToolButton::InstantPopup);
    color->setWell(true);
    color->setCurrent(shown.color.isValid() ? ColorRef::rgb(shown.color) : ColorRef::none());
    auto *space = new QSpinBox(&dlg);
    space->setObjectName(QStringLiteral("space"));
    space->setRange(0, 31);
    space->setSuffix(QStringLiteral(" pt"));
    space->setValue(std::clamp(shown.space, 0, 31));
    auto *fill = new ColorButton(QStringLiteral("paint-bucket"), QString(), true, QCoreApplication::translate("jp::write::Dialogs", "No Color"), &dlg);
    fill->setObjectName(QStringLiteral("shading"));
    fill->setScheme(doc->flow().env.colors);
    fill->setPopupMode(QToolButton::InstantPopup);
    fill->setWell(true);
    fill->setCurrent(before.fill.isValid() && !(mixed & boxpart::Fill) ? ColorRef::rgb(before.fill) : ColorRef::none());
    const ColorRef initialLineColor = color->current(), initialFill = fill->current();
    const int initialStyle = style->currentIndex(), initialWidth = width->currentIndex(), initialSpace = space->value();
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Style"), style);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Width"), width);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Color"), color);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Distance from text"), space);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Shading"), fill);
    v->addLayout(form);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    const ColorRef lineColor = color->current(), fillColor = fill->current();
    tp::BoxSide line;
    line.style = style->currentData().toString();
    line.eighths = width->currentData().toInt();
    line.space = space->value();
    line.color = lineColor.isNone() ? QColor() : lineColor.resolve(doc->flow().env.colors);
    // What the person changed: the line the sides are drawn with, and the fill.
    const bool lineSet = style->currentIndex() != initialStyle || width->currentIndex() != initialWidth || space->value() != initialSpace || !(color->current() == initialLineColor);
    const bool fillSet = !(fill->current() == initialFill);
    // Only what the person set is set: a side that was ticked and still is keeps its own line unless the line was changed, and a mixed side stays as each paragraph has it.
    tp::ParaBox after;
    int parts = 0;
    auto decide = [&](QCheckBox *c, int part, const tp::BoxSide &was, tp::BoxSide *out) {
        const bool untouched = (mixed & part) ? c->checkState() == Qt::PartiallyChecked : c->isChecked() == was.visible();
        if (untouched && !(lineSet && c->checkState() == Qt::Checked && !(mixed & part))) return;
        if (c->checkState() == Qt::PartiallyChecked) return;
        parts |= part;
        if (c->isChecked()) *out = line;
    };
    decide(top, boxpart::Top, before.top, &after.top);
    decide(left, boxpart::Left, before.left, &after.left);
    decide(bottom, boxpart::Bottom, before.bottom, &after.bottom);
    decide(right, boxpart::Right, before.right, &after.right);
    decide(between, boxpart::Between, before.between, &after.between);
    if (fillSet) {
        parts |= boxpart::Fill;
        after.fill = fillColor.isNone() ? QColor() : fillColor.resolve(doc->flow().env.colors);
    }
    if (parts) onEach(view, *cursor, true, [&](QTextCursor &r) { setParagraphBox(*doc, r, after, parts); });
    return true;
}

void paragraphDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view)
{
    if (!doc || !cursor) return;
    // The paragraphs of every range. Where they differ, a box shows nothing (a check box is partly checked), and left so changes nothing; what the person sets goes to all of them.
    const QVector<QTextBlock> blocks = blocksOf(rangesOf(view, *cursor, true));
    const QTextBlockFormat start = blocks.first().blockFormat();
    const auto mixedIn = [&](const std::function<QVariant(const QTextBlockFormat &)> &key) {
        const QVariant first = key(start);
        return std::any_of(blocks.cbegin(), blocks.cend(), [&](const QTextBlock &b) { return key(b.blockFormat()) != first; });
    };
    const auto points = [](double v) { return QVariant(qRound64(v * 1000)); };
    // (A measure that differs shows the box's least value as nothing.)
    const auto showMeasure = [](MeasureSpin *box, bool mixed, double value) {
        if (!mixed) {
            box->setPoints(value);
            return;
        }
        box->setMinimum(-1);
        box->setSpecialValueText(QStringLiteral(" "));
        box->setValue(-1);
    };
    const auto measureChanged = [](MeasureSpin *box, bool mixed, double was) { return mixed ? box->value() >= 0 : std::abs(box->value() - was) > 0.001; };
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("paragraphDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Paragraph"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    v->addLayout(form);

    auto *align = new QComboBox(&dlg);
    align->setObjectName(QStringLiteral("alignment"));
    align->addItem(QCoreApplication::translate("jp::write::Dialogs", "Left"), int(Qt::AlignLeft));
    align->addItem(QCoreApplication::translate("jp::write::Dialogs", "Centered"), int(Qt::AlignHCenter));
    align->addItem(QCoreApplication::translate("jp::write::Dialogs", "Right"), int(Qt::AlignRight));
    align->addItem(QCoreApplication::translate("jp::write::Dialogs", "Justified"), int(Qt::AlignJustify));
    const auto alignOf = [](const QTextBlockFormat &bf) {
        const Qt::Alignment al = bf.alignment() & Qt::AlignHorizontal_Mask;
        return al == Qt::AlignHCenter ? 1 : (al == Qt::AlignRight || al == Qt::AlignTrailing) ? 2 : al == Qt::AlignJustify ? 3 : 0;
    };
    const int align0 = alignOf(start);
    const bool alignMixed = mixedIn([&](const QTextBlockFormat &bf) { return QVariant(alignOf(bf)); });
    align->setCurrentIndex(alignMixed ? -1 : align0);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Alignment"), align);

    auto *left = new MeasureSpin(&dlg), *right = new MeasureSpin(&dlg), *by = new MeasureSpin(&dlg);
    left->setObjectName(QStringLiteral("left"));
    right->setObjectName(QStringLiteral("right"));
    by->setObjectName(QStringLiteral("by"));
    by->setAccessibleName(QCoreApplication::translate("ScreenReader", "Special amount"));
    const bool leftMixed = mixedIn([&](const QTextBlockFormat &bf) { return points(bf.leftMargin()); }), rightMixed = mixedIn([&](const QTextBlockFormat &bf) { return points(bf.rightMargin()); });
    showMeasure(left, leftMixed, start.leftMargin());
    showMeasure(right, rightMixed, start.rightMargin());
    auto *special = new QComboBox(&dlg);
    special->setObjectName(QStringLiteral("special"));
    special->addItems({QCoreApplication::translate("jp::write::Dialogs", "(none)"), QCoreApplication::translate("jp::write::Dialogs", "First line"), QCoreApplication::translate("jp::write::Dialogs", "Hanging")});
    const bool firstMixed = mixedIn([&](const QTextBlockFormat &bf) { return points(bf.textIndent()); });
    special->setCurrentIndex(firstMixed ? -1 : start.textIndent() > 0.01 ? 1 : start.textIndent() < -0.01 ? 2 : 0);
    showMeasure(by, firstMixed, std::abs(start.textIndent()));
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Indentation, left"), left);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Indentation, right"), right);
    auto *row = new QHBoxLayout;
    row->addWidget(special);
    row->addWidget(by);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Special"), row);

    auto *before = new MeasureSpin(&dlg), *after = new MeasureSpin(&dlg), *at = new MeasureSpin(&dlg);
    before->setObjectName(QStringLiteral("before"));
    after->setObjectName(QStringLiteral("after"));
    at->setObjectName(QStringLiteral("at"));
    const bool beforeMixed = mixedIn([&](const QTextBlockFormat &bf) { return points(bf.topMargin()); }), afterMixed = mixedIn([&](const QTextBlockFormat &bf) { return points(bf.bottomMargin()); });
    showMeasure(before, beforeMixed, start.topMargin());
    showMeasure(after, afterMixed, start.bottomMargin());
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Spacing, before"), before);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Spacing, after"), after);
    auto *lineType = new QComboBox(&dlg);
    lineType->setObjectName(QStringLiteral("lineSpacing"));
    lineType->addItems({QCoreApplication::translate("jp::write::Dialogs", "Single"), QCoreApplication::translate("jp::write::Dialogs", "1.5 lines"), QCoreApplication::translate("jp::write::Dialogs", "Double"), QCoreApplication::translate("jp::write::Dialogs", "At least"), QCoreApplication::translate("jp::write::Dialogs", "Exactly"), QCoreApplication::translate("jp::write::Dialogs", "Multiple")});
    auto *multiple = new QDoubleSpinBox(&dlg);
    multiple->setObjectName(QStringLiteral("multiple"));
    multiple->setAccessibleName(QCoreApplication::translate("ScreenReader", "Line spacing amount"));
    multiple->setRange(0.1, 20);
    multiple->setDecimals(2);
    multiple->setSingleStep(0.05);
    // The line spacing's kind (the box's index) and its value: the "at" points, or the multiple.
    const auto lineOf = [](const QTextBlockFormat &bf) -> std::pair<int, double> {
        if (bf.lineHeightType() == QTextBlockFormat::FixedHeight) return {4, bf.lineHeight()};
        if (bf.lineHeightType() == QTextBlockFormat::MinimumHeight) return {3, bf.lineHeight()};
        if (bf.lineHeightType() == QTextBlockFormat::ProportionalHeight) {
            const double m = bf.lineHeight() / 100.0;
            return {std::abs(m - 1) < 0.01 ? 0 : std::abs(m - 1.5) < 0.01 ? 1 : std::abs(m - 2) < 0.01 ? 2 : 5, m};
        }
        return {0, 1.0};
    };
    const auto [lineKind, lineValue] = lineOf(start);
    const bool lineMixed = mixedIn([&](const QTextBlockFormat &bf) {
        const auto [kind, value] = lineOf(bf);
        return QVariant(QStringLiteral("%1 %2").arg(kind).arg(qRound64(value * 1000)));
    });
    lineType->setCurrentIndex(lineMixed ? -1 : lineKind);
    multiple->setValue(lineKind >= 3 && lineKind < 5 ? 1.0 : lineValue);
    at->setPoints(lineKind == 3 || lineKind == 4 ? lineValue : 12);
    auto *lineRow = new QHBoxLayout;
    lineRow->addWidget(lineType);
    lineRow->addWidget(at);
    lineRow->addWidget(multiple);
    form->addRow(QCoreApplication::translate("jp::write::Dialogs", "Line spacing"), lineRow);
    auto show = [=] {
        const int k = lineType->currentIndex();
        at->setVisible(k == 3 || k == 4);
        multiple->setVisible(k == 5);
        by->setEnabled(special->currentIndex() > 0);
    };
    show();
    QObject::connect(lineType, &QComboBox::currentIndexChanged, &dlg, show);
    QObject::connect(special, &QComboBox::currentIndexChanged, &dlg, show);

    // Line and page breaks.
    auto *breaks = new jp::Section(QCoreApplication::translate("jp::write::Dialogs", "Line and page breaks"), &dlg);
    auto *bg = new QGridLayout(breaks);
    struct Flag {
        QCheckBox *box = nullptr;
        bool was = false, mixed = false;
        // Whether the person set it: to checked or clear, from partly or from what all had.
        bool changed() const { return box->checkState() != Qt::PartiallyChecked && (mixed || box->isChecked() != was); }
    };
    auto flag = [&](const char *name, const QString &text, const std::function<bool(const QTextBlockFormat &)> &has, int row, int column) {
        Flag f;
        f.box = new QCheckBox(text, breaks);
        f.box->setObjectName(QString::fromLatin1(name));
        f.was = has(start);
        f.mixed = mixedIn([&](const QTextBlockFormat &bf) { return QVariant(has(bf)); });
        f.box->setTristate(f.mixed);
        f.box->setCheckState(f.mixed ? Qt::PartiallyChecked : f.was ? Qt::Checked : Qt::Unchecked);
        bg->addWidget(f.box, row, column);
        return f;
    };
    const Flag widow = flag("widowControl", QCoreApplication::translate("jp::write::Dialogs", "Widow and orphan control"), [](const QTextBlockFormat &bf) { return bf.boolProperty(tp::WidowControl); }, 0, 0);
    const Flag keepNext = flag("keepWithNext", QCoreApplication::translate("jp::write::Dialogs", "Keep with next"), [](const QTextBlockFormat &bf) { return bf.boolProperty(tp::KeepWithNext); }, 0, 1);
    const Flag keepLines = flag("keepLinesTogether", QCoreApplication::translate("jp::write::Dialogs", "Keep lines together"), [](const QTextBlockFormat &bf) { return bf.boolProperty(tp::KeepTogether); }, 1, 0);
    const Flag pageBefore = flag("pageBreakBefore", QCoreApplication::translate("jp::write::Dialogs", "Page break before"), [](const QTextBlockFormat &bf) { return (bf.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) != 0; }, 1, 1);
    const Flag noHyphen = flag("dontHyphenate", QCoreApplication::translate("jp::write::Dialogs", "Don't hyphenate"), [](const QTextBlockFormat &bf) { return bf.boolProperty(tp::NoAutoHyphen); }, 2, 0);
    const Flag contextual = flag("contextualSpacing", QCoreApplication::translate("jp::write::Dialogs", "Don't add space between paragraphs of the same style"), [](const QTextBlockFormat &bf) { return bf.boolProperty(tp::ContextualSpacing); }, 3, 0);
    bg->addWidget(contextual.box, 3, 0, 1, 2);
    const Flag noNumbers = flag("suppressLineNumbers", QCoreApplication::translate("jp::write::Dialogs", "Suppress line numbers"), [](const QTextBlockFormat &bf) { return bf.boolProperty(flow::fp::SuppressLineNumbers); }, 4, 0);
    bg->addWidget(noNumbers.box, 4, 0, 1, 2);
    auto *outline = new QComboBox(breaks);
    outline->setObjectName(QStringLiteral("outlineLevel"));
    outline->addItem(QCoreApplication::translate("jp::write::Dialogs", "Body text"), 9);
    for (int level = 1; level <= 9; ++level) outline->addItem(QCoreApplication::translate("jp::write::Dialogs", "Level %1").arg(level), level - 1);
    const auto outlineOf = [](const QTextBlockFormat &bf) { return bf.hasProperty(prop::Outline) ? bf.intProperty(prop::Outline) : 9; };
    const int outline0 = outlineOf(start);
    const bool outlineMixed = mixedIn([&](const QTextBlockFormat &bf) { return QVariant(outlineOf(bf)); });
    outline->setCurrentIndex(outlineMixed ? -1 : std::clamp(outline0 == 9 ? 0 : outline0 + 1, 0, 9));
    auto *outlineRow = new QHBoxLayout;
    outlineRow->addWidget(plainLabel(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "Outline level"), breaks)));
    outlineRow->addWidget(outline, 1);
    bg->addLayout(outlineRow, 2, 1);
    v->addWidget(breaks);

    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    auto *tabs = buttons->addButton(QCoreApplication::translate("jp::write::Dialogs", "Tabs…"), QDialogButtonBox::ActionRole);
    tabs->setObjectName(QStringLiteral("tabsButton"));
    // (The Tabs box's choice is kept until this box is closed: with OK it goes in with the rest, and Cancel drops it.)
    TabsChoice tabsChosen;
    QObject::connect(tabs, &QPushButton::clicked, &dlg, [&] {
        if (const std::optional<TabsChoice> c = askTabs(&dlg, doc, cursor, view, &tabsChosen)) tabsChosen.add(*c);
    });
    auto *setDefault = buttons->addButton(QCoreApplication::translate("jp::write::Dialogs", "Set as Default…"), QDialogButtonBox::ResetRole);
    setDefault->setObjectName(QStringLiteral("setAsDefault"));
    DefaultScope makeDefault = DefaultScope::Cancel;
    QObject::connect(setDefault, &QPushButton::clicked, &dlg, [&] {
        makeDefault = askDefaultScope(&dlg, QCoreApplication::translate("jp::write::Dialogs", "the alignment, indents, and spacing chosen here"));
        if (makeDefault != DefaultScope::Cancel) dlg.accept();
    });
    v->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;

    // Only what the person changed goes to the paragraphs.
    const double byNow = std::max(0.0, by->value());
    const double firstNow = special->currentIndex() <= 0 ? 0 : special->currentIndex() == 1 ? byNow : -byNow;
    const bool alignChanged = align->currentIndex() >= 0 && (alignMixed || align->currentIndex() != align0);
    const bool leftChanged = measureChanged(left, leftMixed, start.leftMargin()), rightChanged = measureChanged(right, rightMixed, start.rightMargin());
    const bool firstChanged = firstMixed ? special->currentIndex() >= 0 : std::abs(firstNow - start.textIndent()) > 0.001;
    const bool beforeChanged = measureChanged(before, beforeMixed, start.topMargin()), afterChanged = measureChanged(after, afterMixed, start.bottomMargin());
    const int k = lineType->currentIndex();
    const bool lineChanged = k >= 0 && (lineMixed || k != lineKind || (k == 5 && std::abs(multiple->value() - lineValue) > 0.001) || ((k == 3 || k == 4) && std::abs(at->value() - lineValue) > 0.001));
    const Qt::Alignment chosen = Qt::Alignment(align->currentData().toInt());
    const int outlineNow = outline->currentData().toInt();
    const bool outlineChanged = outline->currentIndex() >= 0 && (outlineMixed || outlineNow != outline0);
    const WriteDoc::StepGroup step(*doc);   // (with the default stops' distance, if the Tabs box changed it)
    onEach(view, *cursor, true, [&](QTextCursor &r) {
        changeBlockFormat(*doc, r, [&](QTextBlockFormat &bf) {
            if (tabsChosen.setStops) setTabStopsOf(bf, tabsChosen.stops);
            if (widow.changed()) {
                if (widow.box->isChecked()) bf.setProperty(tp::WidowControl, true);
                else bf.setProperty(tp::WidowControl, false);
            }
            if (keepNext.changed()) {
                if (keepNext.box->isChecked()) bf.setProperty(tp::KeepWithNext, true);
                else bf.clearProperty(tp::KeepWithNext);
            }
            if (keepLines.changed()) {
                if (keepLines.box->isChecked()) bf.setProperty(tp::KeepTogether, true);
                else bf.clearProperty(tp::KeepTogether);
            }
            if (pageBefore.changed()) bf.setPageBreakPolicy(pageBefore.box->isChecked() ? QTextFormat::PageBreak_AlwaysBefore : QTextFormat::PageBreak_Auto);
            if (noHyphen.changed()) {
                if (noHyphen.box->isChecked()) bf.setProperty(tp::NoAutoHyphen, true);
                else bf.clearProperty(tp::NoAutoHyphen);
            }
            if (contextual.changed()) {
                if (contextual.box->isChecked()) bf.setProperty(tp::ContextualSpacing, true);
                else bf.clearProperty(tp::ContextualSpacing);
            }
            if (noNumbers.changed()) write::setSuppressLineNumbers(bf, noNumbers.box->isChecked());
            if (outlineChanged) {
                if (outlineNow == 9) bf.clearProperty(prop::Outline);
                else bf.setProperty(prop::Outline, outlineNow);
            }
            if (alignChanged) {
                bf.setAlignment(chosen);
                bf.clearProperty(prop::JcRaw);
            }
            if (leftChanged) bf.setLeftMargin(left->value());
            if (rightChanged) bf.setRightMargin(right->value());
            if (firstChanged) bf.setTextIndent(firstNow);
            if (beforeChanged) write::setSpaceBefore(bf, before->value());
            if (afterChanged) write::setSpaceAfter(bf, after->value());
            if (lineChanged) {
                if (k == 0) bf.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
                else if (k == 1) bf.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
                else if (k == 2) bf.setLineHeight(200, QTextBlockFormat::ProportionalHeight);
                else if (k == 3) bf.setLineHeight(at->value(), QTextBlockFormat::MinimumHeight);
                else if (k == 4) bf.setLineHeight(at->value(), QTextBlockFormat::FixedHeight);
                else bf.setLineHeight(multiple->value() * 100, QTextBlockFormat::ProportionalHeight);
            }
        });
    });
    applyDefaultStop(*doc, tabsChosen);
    if (makeDefault != DefaultScope::Cancel) {
        // (A box left blank gives what the first paragraph has.)
        const auto measure = [](MeasureSpin *box, double was) { return box->value() >= 0 ? box->value() : was; };
        ParagraphDefaults d;
        d.align = align->currentIndex() >= 0 ? align->currentIndex() : align0;
        d.left = measure(left, start.leftMargin());
        d.right = measure(right, start.rightMargin());
        d.first = special->currentIndex() >= 0 ? firstNow : start.textIndent();
        d.before = measure(before, start.topMargin());
        d.after = measure(after, start.bottomMargin());
        d.lineKind = k >= 0 ? k : lineKind;
        d.lineValue = k < 0 ? lineValue : k == 5 ? multiple->value() : at->value();
        if (makeDefault == DefaultScope::AllNew) setNormalTemplate(&dlg, [d](WriteDoc &target) { setDefaultParagraph(target, d); });
        else setDefaultParagraph(*doc, d);
    }
}

void zoomDialog(QWidget *parent, PageView *view)
{
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("zoomDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Zoom"));
    auto *v = new QVBoxLayout(&dlg);
    auto *box = new jp::Section(QCoreApplication::translate("jp::write::Dialogs", "Zoom to"), &dlg);
    auto *bv = new QVBoxLayout(box);
    auto *group = new QButtonGroup(&dlg);
    struct Choice { const char *name; int id; };
    QVector<QRadioButton *> radios;
    const Choice choices[] = {{"200%", 200}, {"100%", 100}, {"75%", 75}, {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Page width"), -1}, {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Whole page"), -2},
                              {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Many pages"), -3}, {QT_TRANSLATE_NOOP("jp::write::Dialogs", "Percent:"), 0}};
    for (const Choice &c : choices) {
        auto *r = new QRadioButton(QCoreApplication::translate("jp::write::Dialogs", c.name), box);
        r->setProperty("zoomChoice", c.id);
        group->addButton(r);
        bv->addWidget(r);
        radios << r;
    }
    auto *percent = new QSpinBox(box);
    percent->setObjectName(QStringLiteral("percent"));
    percent->setAccessibleName(jp::fieldName(QCoreApplication::translate("jp::write::Dialogs", "Percent:")));
    percent->setRange(10, 500);
    percent->setSuffix(QStringLiteral("%"));
    percent->setValue(std::clamp(int(std::lround(view->zoom() * 100)), 10, 500));
    bv->addWidget(percent);
    auto *across = new QSpinBox(box);
    across->setObjectName(QStringLiteral("across"));
    across->setRange(1, 4);
    across->setValue(std::max(2, view->pagesAcross()));
    auto *acrossRow = new QHBoxLayout;
    acrossRow->addWidget(new QLabel(QCoreApplication::translate("jp::write::Dialogs", "Pages across"), box));
    acrossRow->addWidget(across);
    bv->addLayout(acrossRow);
    v->addWidget(box);
    // The choice that fits now.
    int now = 0;
    if (view->zoomMode() == PageView::ZoomMode::PageWidth) now = -1;
    else if (view->zoomMode() == PageView::ZoomMode::OnePage) now = -2;
    else if (view->zoomMode() == PageView::ZoomMode::ManyPages) now = -3;
    else if (std::abs(view->zoom() - 2) < 0.005) now = 200;
    else if (std::abs(view->zoom() - 1) < 0.005) now = 100;
    else if (std::abs(view->zoom() - 0.75) < 0.005) now = 75;
    for (QRadioButton *r : std::as_const(radios))
        if (r->property("zoomChoice").toInt() == now) r->setChecked(true);
    auto sync = [=] {
        const int c = group->checkedButton() ? group->checkedButton()->property("zoomChoice").toInt() : 0;
        percent->setEnabled(c == 0);
        across->setEnabled(c == -3);
    };
    sync();
    QObject::connect(group, &QButtonGroup::buttonToggled, &dlg, sync);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted || !group->checkedButton()) return;
    const int c = group->checkedButton()->property("zoomChoice").toInt();
    if (c == -1) view->setZoomMode(PageView::ZoomMode::PageWidth);
    else if (c == -2) view->setZoomMode(PageView::ZoomMode::OnePage);
    else if (c == -3) view->setZoomMode(PageView::ZoomMode::ManyPages, across->value(), 1);
    else if (c == 0) view->setZoom(percent->value() / 100.0);
    else view->setZoom(c / 100.0);
}


// Find > Format > Paragraph: the indents, spacing, and line spacing a paragraph must have. Each is asked only when its box is checked; the words, units, and limits are the Paragraph box's.
bool findParagraphDialog(QWidget *parent, FormatFilter *filter)
{
    if (!filter) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("findParagraphDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Find Paragraph"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    v->addLayout(form);
    // A row: a check box that says what is asked, and the boxes that give it (open only while it is checked).
    const auto row = [&](const char *name, const QString &text, bool on, const QList<QWidget *> &boxes) {
        auto *check = new QCheckBox(text, &dlg);
        check->setObjectName(QString::fromLatin1(name));
        check->setChecked(on);
        auto *line = new QHBoxLayout;
        for (QWidget *b : boxes) {
            line->addWidget(b);
            b->setEnabled(on);
            QObject::connect(check, &QCheckBox::toggled, b, &QWidget::setEnabled);
        }
        form->addRow(check, line);
        return check;
    };
    const auto measure = [&](const char *name, double value) {
        auto *box = new MeasureSpin(&dlg);
        box->setObjectName(QString::fromLatin1(name));
        box->setRange(0, FormatFilter::kMostLength);
        box->setPoints(std::max(0.0, value));
        return box;
    };
    const FormatFilter &f = *filter;
    auto *left = measure("left", f.left), *right = measure("right", f.right);
    auto *by = measure("by", f.firstBy);
    auto *special = new QComboBox(&dlg);
    special->setObjectName(QStringLiteral("special"));
    special->addItems({QCoreApplication::translate("jp::write::Dialogs", "(none)"), QCoreApplication::translate("jp::write::Dialogs", "First line"), QCoreApplication::translate("jp::write::Dialogs", "Hanging")});
    special->setCurrentIndex(std::max(0, f.first));
    auto *before = measure("before", f.before), *after = measure("after", f.after), *at = measure("at", f.lineKind == 3 || f.lineKind == 4 ? f.lineAmount : 12);
    auto *lineType = new QComboBox(&dlg);
    lineType->setObjectName(QStringLiteral("lineSpacing"));
    lineType->addItems({QCoreApplication::translate("jp::write::Dialogs", "Single"), QCoreApplication::translate("jp::write::Dialogs", "1.5 lines"), QCoreApplication::translate("jp::write::Dialogs", "Double"), QCoreApplication::translate("jp::write::Dialogs", "At least"), QCoreApplication::translate("jp::write::Dialogs", "Exactly"), QCoreApplication::translate("jp::write::Dialogs", "Multiple")});
    lineType->setCurrentIndex(std::max(0, f.lineKind));
    auto *multiple = new QDoubleSpinBox(&dlg);
    multiple->setObjectName(QStringLiteral("multiple"));
    multiple->setRange(0.1, 20);
    multiple->setDecimals(2);
    multiple->setSingleStep(0.05);
    multiple->setValue(f.lineKind == 5 ? f.lineAmount : 1.0);
    QCheckBox *useLeft = row("useLeft", QCoreApplication::translate("jp::write::Dialogs", "Indentation, left"), f.left >= 0, {left});
    QCheckBox *useRight = row("useRight", QCoreApplication::translate("jp::write::Dialogs", "Indentation, right"), f.right >= 0, {right});
    QCheckBox *useSpecial = row("useSpecial", QCoreApplication::translate("jp::write::Dialogs", "Special"), f.first >= 0, {special, by});
    QCheckBox *useBefore = row("useBefore", QCoreApplication::translate("jp::write::Dialogs", "Spacing, before"), f.before >= 0, {before});
    QCheckBox *useAfter = row("useAfter", QCoreApplication::translate("jp::write::Dialogs", "Spacing, after"), f.after >= 0, {after});
    QCheckBox *useLine = row("useLine", QCoreApplication::translate("jp::write::Dialogs", "Line spacing"), f.lineKind >= 0, {lineType, at, multiple});
    const auto show = [=] {
        const int k = lineType->currentIndex();
        at->setVisible(k == 3 || k == 4);
        multiple->setVisible(k == 5);
        by->setEnabled(useSpecial->isChecked() && special->currentIndex() > 0);
    };
    show();
    QObject::connect(lineType, &QComboBox::currentIndexChanged, &dlg, show);
    QObject::connect(special, &QComboBox::currentIndexChanged, &dlg, show);
    QObject::connect(useSpecial, &QCheckBox::toggled, &dlg, show);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    filter->left = useLeft->isChecked() ? left->value() : -1;
    filter->right = useRight->isChecked() ? right->value() : -1;
    filter->first = useSpecial->isChecked() ? special->currentIndex() : -1;
    filter->firstBy = by->value();
    filter->before = useBefore->isChecked() ? before->value() : -1;
    filter->after = useAfter->isChecked() ? after->value() : -1;
    filter->lineKind = useLine->isChecked() ? lineType->currentIndex() : -1;
    filter->lineAmount = lineType->currentIndex() == 5 ? multiple->value() : at->value();
    filter->clampParagraphChoices();
    return true;
}

// Find > Format > Tabs: a tab stop a paragraph must have, by its position, alignment, and leader; each is asked only when its box is checked. The words are the Tabs box's.
bool findTabsDialog(QWidget *parent, FormatFilter *filter)
{
    if (!filter) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("findTabsDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::Dialogs", "Find Tabs"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    v->addLayout(form);
    const FormatFilter &f = *filter;
    auto *position = new MeasureSpin(&dlg);
    position->setObjectName(QStringLiteral("tabPosition"));
    position->setRange(0, kMostTabPosition);
    position->setPoints(std::max(0.0, f.tabAt));
    auto *type = new QComboBox(&dlg);
    type->setObjectName(QStringLiteral("tabType"));
    type->addItems({QCoreApplication::translate("jp::write::Dialogs", "Left"), QCoreApplication::translate("jp::write::Dialogs", "Center"), QCoreApplication::translate("jp::write::Dialogs", "Right"), QCoreApplication::translate("jp::write::Dialogs", "Decimal"), QCoreApplication::translate("jp::write::Dialogs", "Bar")});
    type->setCurrentIndex(std::max(0, f.tabKind));
    auto *leader = new QComboBox(&dlg);
    leader->setObjectName(QStringLiteral("tabLeader"));
    leader->addItems({QCoreApplication::translate("jp::write::Dialogs", "None"), QCoreApplication::translate("jp::write::Dialogs", "Dots"), QCoreApplication::translate("jp::write::Dialogs", "Dashes"), QCoreApplication::translate("jp::write::Dialogs", "Line")});
    leader->setCurrentIndex(std::max(0, f.tabLeader));
    const auto row = [&](const char *name, const QString &text, bool on, QWidget *box) {
        auto *check = new QCheckBox(text, &dlg);
        check->setObjectName(QString::fromLatin1(name));
        check->setChecked(on);
        box->setEnabled(on);
        QObject::connect(check, &QCheckBox::toggled, box, &QWidget::setEnabled);
        form->addRow(check, box);
        return check;
    };
    QCheckBox *usePosition = row("usePosition", QCoreApplication::translate("jp::write::Dialogs", "Tab stop position"), f.tabAt >= 0, position);
    QCheckBox *useType = row("useType", QCoreApplication::translate("jp::write::Dialogs", "Alignment"), f.tabKind >= 0, type);
    QCheckBox *useLeader = row("useLeader", QCoreApplication::translate("jp::write::Dialogs", "Leader"), f.tabLeader >= 0, leader);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    filter->tabAt = usePosition->isChecked() ? position->value() : -1;
    filter->tabKind = useType->isChecked() ? type->currentIndex() : -1;
    filter->tabLeader = useLeader->isChecked() ? leader->currentIndex() : -1;
    filter->clampParagraphChoices();
    return true;
}

} // namespace jp::write
