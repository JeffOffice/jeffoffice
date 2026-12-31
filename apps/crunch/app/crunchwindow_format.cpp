// The formatting commands of JeffCrunch's Home tab and the Format Cells dialog: the font, its size and color, bold, italic, and the underlines, the fill, the borders, the alignment
// (horizontal, vertical, wrap, indent, orientation), merging, the number format and its buttons, the cell styles, the Copy Formatting, and Clear. Each is one step of Undo (the edit
// session makes them; this part says what the buttons mean and keeps the buttons in step with the cell with the cursor).
#include "app/equationtab.h"
#include "app/shapetextedit.h"
#include "app/crunchwindow.h"
#include "sheetedit/formatfind.h"
#include "core/richadjust.h"
#include "app/plaintext.h"

#include "app/icons.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "core/cellstyles.h"
#include "sheetedit/formatcodes.h"
#include "sheet/builtinstyles.h"
#include "sheet/cellref.h"
#include "wml/wmlmathedit.h"

#include <QAction>
#include <QInputDialog>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QFontDatabase>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QTextEdit>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QPlainTextEdit>
#include <QUndoStack>
#include <QWidgetAction>

#include <algorithm>
#include <cmath>

namespace jp {

using namespace jp::office::sheet;
using jp::crunch::NumberCategory;
using jp::crunch::NumberOptions;
using MergeKind = crunch::EditSession::MergeKind;

namespace {

// The border commands of the Borders menu.
enum BorderCommand {
    BottomBorder, TopBorder, LeftBorder, RightBorder, NoBorder, AllBorders, OutsideBorders, ThickOutside, BottomDouble, ThickBottom, TopBottom, TopThickBottom, TopDoubleBottom,
    InsideHorizontal, InsideVertical, InsideBorders, BorderCommandCount
};

// The icon of a border command: a faint dotted block of cells with the command's edges drawn over it (thick or double where the command says).
QIcon borderIconOf(int kind)
{
    enum { Bottom = 1, Top = 2, Left = 4, Right = 8, InsideH = 16, InsideV = 32, Outside = Bottom | Top | Left | Right };
    struct Look {
        int edges, thick, dbl;
    };
    static const Look looks[BorderCommandCount] = {
        {Bottom, 0, 0}, {Top, 0, 0}, {Left, 0, 0}, {Right, 0, 0}, {0, 0, 0}, {Outside | InsideH | InsideV, 0, 0}, {Outside, 0, 0}, {Outside, Outside, 0},
        {Bottom, 0, Bottom}, {Bottom, Bottom, 0}, {Top | Bottom, 0, 0}, {Top | Bottom, Bottom, 0}, {Top | Bottom, 0, Bottom}, {InsideH, 0, 0}, {InsideV, 0, 0}, {InsideH | InsideV, 0, 0}};
    const Look look = looks[std::clamp(kind, 0, int(BorderCommandCount) - 1)];
    return jp::drawnIcon([look](QPainter *p, const QRectF &r) {
        const QRectF b = r.adjusted(r.width() * 0.15, r.height() * 0.15, -r.width() * 0.15, -r.height() * 0.15);
        const double w = std::max(1.0, r.width() / 16);
        // (at menu size a thin, pale dotted grid all but vanished, so a small icon gets a full-pixel, darker one)
        const bool small = r.width() < 24;
        QColor faint = jp::uiText();
        faint.setAlpha(small ? 150 : 90);
        QPen grid(faint, small ? 1.0 : std::max(0.5, w * 0.6), small ? Qt::CustomDashLine : Qt::DotLine);
        if (small) grid.setDashPattern({1.0, 1.0});
        p->setPen(grid);
        p->drawRect(b);
        p->drawLine(QPointF(b.center().x(), b.top()), QPointF(b.center().x(), b.bottom()));
        p->drawLine(QPointF(b.left(), b.center().y()), QPointF(b.right(), b.center().y()));
        auto edge = [&](int bit, const QPointF &a, const QPointF &z, const QPointF &inward) {
            if (!(look.edges & bit)) return;
            const bool thick = look.thick & bit, dbl = look.dbl & bit;
            p->setPen(QPen(jp::uiText(), thick ? w * 2.4 : w, Qt::SolidLine, Qt::FlatCap));
            p->drawLine(a, z);
            if (dbl) p->drawLine(a + inward * (w * 2.2), z + inward * (w * 2.2));
        };
        edge(Bottom, b.bottomLeft(), b.bottomRight(), QPointF(0, -1));
        edge(Top, b.topLeft(), b.topRight(), QPointF(0, 1));
        edge(Left, b.topLeft(), b.bottomLeft(), QPointF(1, 0));
        edge(Right, b.topRight(), b.bottomRight(), QPointF(-1, 0));
        edge(InsideH, QPointF(b.left(), b.center().y()), QPointF(b.right(), b.center().y()), QPointF(0, 1));
        edge(InsideV, QPointF(b.center().x(), b.top()), QPointF(b.center().x(), b.bottom()), QPointF(1, 0));
    });
}


QIcon styleIconOf(const crunch::StyleSample &s)
{
    QPixmap pm(44, 22);
    pm.fill(s.hasFill ? QColor::fromRgb(s.fillRgb) : QColor(Qt::white));
    QPainter p(&pm);
    p.setPen(s.hasBorder ? QColor::fromRgb(s.borderRgb) : QColor(0xC8, 0xC8, 0xC8));
    p.drawRect(0, 0, 43, 21);
    QFont f = p.font();
    f.setBold(s.bold);
    f.setItalic(s.italic);
    f.setUnderline(s.underline);
    f.setPixelSize(13);
    p.setFont(f);
    p.setPen(QColor::fromRgb(s.textRgb));
    p.drawText(QRect(0, 0, 44, 22), Qt::AlignCenter, QStringLiteral("AaBb"));
    return QIcon(pm);
}

} // namespace

// ---------------------------------------------------------------- the commands

void CrunchWindow::createFormatActions()
{
    auto add = [this](const QString &id, const QString &text, const char *iconName, const QKeySequence &key, const std::function<void()> &fn, bool checkable = false) {
        mk(id, text, QString::fromLatin1(iconName), key, fn, checkable, true);
        m_formatActions << id;
    };
    // (the text, icon, key, and checkable state of the commands the hosted grid has too are those of the shared table)
    auto addShared = [this](const char *id, const std::function<void()> &fn) {
        mkShared(id, fn);
        m_formatActions << QString::fromLatin1(id);
    };
    addShared("fmt.bold", [this] { toggleFont(0); });
    addShared("fmt.italic", [this] { toggleFont(1); });
    addShared("fmt.underline", [this] { toggleFont(2); });
    addShared("fmt.underline.single", [this] { toggleFont(2); });
    addShared("fmt.underline.double", [this] { toggleFont(3); });
    addShared("fmt.strike", [this] { toggleFont(4); });
    addShared("fmt.growFont", [this] { growFont(1); });
    addShared("fmt.shrinkFont", [this] { growFont(-1); });
    // alignment
    addShared("fmt.alignLeft", [this] { alignCommand(0); });
    addShared("fmt.alignCenter", [this] { alignCommand(1); });
    addShared("fmt.alignRight", [this] { alignCommand(2); });
    addShared("fmt.alignTop", [this] { alignCommand(3); });
    addShared("fmt.alignMiddle", [this] { alignCommand(4); });
    addShared("fmt.alignBottom", [this] { alignCommand(5); });
    addShared("fmt.wrap", [this] { alignCommand(6); });
    addShared("fmt.indentInc", [this] { indentCommand(1); });
    addShared("fmt.indentDec", [this] { indentCommand(-1); });
    addShared("fmt.merge", [this] { mergeCommand(MergeKind::MergeAndCenter); });
    addShared("fmt.merge.center", [this] { mergeCommand(MergeKind::MergeAndCenter); });
    addShared("fmt.merge.across", [this] { mergeCommand(MergeKind::Across); });
    addShared("fmt.merge.cells", [this] { mergeCommand(MergeKind::Merge); });
    addShared("fmt.merge.unmerge", [this] { mergeCommand(MergeKind::Unmerge); });
    // number
    addShared("fmt.currency", [this] { numberFormatCommand(2); });
    addShared("fmt.percent", [this] { numberFormatCommand(7); });
    add(QStringLiteral("style.new"), tr("New Cell Style…"), "palette", QKeySequence(), [this] { newCellStyleCommand(); });
    add(QStringLiteral("style.delete"), tr("Delete Cell Style…"), "trash", QKeySequence(), [this] { deleteCellStyleCommand(); });
    add(QStringLiteral("style.modify"), tr("Modify Cell Style…"), "palette", QKeySequence(), [this] { modifyCellStyleCommand(); });
    add(QStringLiteral("style.merge"), tr("Merge Styles…"), "palette", QKeySequence(), [this] { mergeStylesCommand(); });
    addShared("fmt.comma", [this] { numberFormatCommand(13); });
    // the Accounting Number Format with a currency from the list
    for (const char *id : {"fmt.accounting.usd", "fmt.accounting.gbp", "fmt.accounting.eur", "fmt.accounting.jpy", "fmt.accounting.cny", "fmt.accounting.chf"}) addShared(id, [this, id] { sharedFormat(id); });
    addShared("fmt.decimalInc", [this] { decimalsCommand(1); });
    addShared("fmt.decimalDec", [this] { decimalsCommand(-1); });
    addShared("fmt.numberGeneral", [this] { numberFormatCommand(0); });
    // the borders, one command each
    static const char *const borderIds[] = {"fmt.border.bottom", "fmt.border.top", "fmt.border.left", "fmt.border.right", "fmt.border.none", "fmt.border.all", "fmt.border.outside", "fmt.border.thickOutside",
                                            "fmt.border.bottomDouble", "fmt.border.thickBottom", "fmt.border.topBottom", "fmt.border.topThickBottom", "fmt.border.topDoubleBottom", "fmt.border.insideH",
                                            "fmt.border.insideV", "fmt.border.inside"};
    for (int i = 0; i < int(sizeof(borderIds) / sizeof(borderIds[0])); ++i) addShared(borderIds[i], [this, i] { borderCommand(i); });
    for (int i = 0; i < int(sizeof(borderIds) / sizeof(borderIds[0])); ++i) act(QString::fromLatin1(borderIds[i]))->setIcon(borderIconOf(i));
    addShared("fmt.borders", [this] { borderCommand(m_lastBorder); });
    act(QStringLiteral("fmt.borders"))->setIcon(borderIconOf(m_lastBorder));
    // Clear
    addShared("edit.clear.all", [this] { clearCommand(0); });
    addShared("edit.clear.formats", [this] { clearCommand(1); });
    addShared("edit.clear.contents", [this] { clearCommand(2); });
    addShared("edit.clear", [this] { clearCommand(0); });
    // the dialog, styles, the painter
    add(QStringLiteral("format.cells"), tr("Format Cells…"), "", QKeySequence(Qt::CTRL | Qt::Key_1), [this] { formatCellsDialog(0); });
    add(QStringLiteral("fmt.painter"), tr("Copy Formatting"), "paintbrush", QKeySequence(), [this] { formatPainterCommand(); }, true);
    act(QStringLiteral("fmt.painter"))->setToolTip(tr("Copy Formatting: copies the format of the selected cells to the cells you select next. Double-click to paint more than once."));
    add(QStringLiteral("fmt.fontDialog"), tr("Format Cells: Font"), "", QKeySequence(), [this] { formatCellsDialog(2); });
    add(QStringLiteral("fmt.alignDialog"), tr("Format Cells: Alignment"), "", QKeySequence(), [this] { formatCellsDialog(1); });
    add(QStringLiteral("fmt.numberDialog"), tr("More Number Formats…"), "", QKeySequence(), [this] { formatCellsDialog(0); });
    // the orientation commands
    for (const char *id : {"fmt.turn.none", "fmt.turn.ccw", "fmt.turn.cw", "fmt.turn.vertical", "fmt.turn.up", "fmt.turn.down"}) addShared(id, [this, id] { sharedFormat(id); });
    connect(m_view, &grid::GridView::selectionSettled, this, [this] { paintFormats(); });
}

// Whether a command of formatting may be used: the workbook is open and nothing is being saved.
void CrunchWindow::updateFormatState(bool force)
{
    if (!m_actions.contains(QStringLiteral("fmt.painter"))) return;   // (the commands are not made yet)
    const bool open = m_session && !m_saving && m_loaded && m_loaded->problem.isEmpty() && !m_chartSheetShown;   // (a chart sheet has no cells to format)
    if (force || int(open) != m_formatOpen) {
        m_formatOpen = int(open);
        for (const QString &id : m_formatActions)
            if (QAction *a = act(id)) a->setEnabled(open);
        for (const auto &c : m_fontCombos)
            if (c) c->setEnabled(open);
        for (const auto &c : m_sizeCombos)
            if (c) c->setEnabled(open);
        for (const QPointer<ColorButton> &b : {m_fillButton, m_fontColorButton})
            if (b) b->setEnabled(open);
        if (m_numberBox) m_numberBox->setEnabled(open);
    }
    if (m_shapeEditor) {   // (the words being typed in a shape: the buttons show theirs, not the cell's)
        reflectShapeEditor();
        return;
    }
    if (!open || m_formatting) return;
    // (the format the buttons show is that of the cell format of the cell with the cursor, with whether it is merged and what the Copy Formatting is doing: a cell that has the same as the
    // last one shown needs nothing done, and a person's edit, which keeps the cursor on cells of the same format, then costs the buttons nothing)
    FormatShown shown;
    shown.book = m_loaded ? m_loaded->book.get() : nullptr;
    if (m_loaded && m_loaded->book) {
        const grid::GridSheet &gs = m_view->sheet();
        const grid::Selection &sel = m_view->selection();
        const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
        shown.xf = gs.styleOf(row, col, gs.cellAt(row, col));
        const bool merged = gs.layout().merges.count() > 0 && gs.layout().merges.at(row, col) >= 0;
        shown.flags = (merged ? 1u : 0u) | (quint32(m_painter.mode) << 1) | (quint32(m_sheet + 1) << 8);
    }
    if (!force && shown == m_formatShown) return;
    m_formatShown = shown;
    ++m_formatStateRuns;
    const FormatView v = viewOfActiveCell();
    auto check = [this](const char *id, bool on) {
        if (QAction *a = act(QString::fromLatin1(id))) {
            const QSignalBlocker block(a);
            a->setChecked(on);
        }
    };
    check("fmt.bold", v.bold);
    check("fmt.italic", v.italic);
    check("fmt.underline", v.underline == Underline::Single || v.underline == Underline::SingleAccounting);
    check("fmt.strike", v.strike);
    check("fmt.alignLeft", v.horizontal == HAlign::Left);
    check("fmt.alignCenter", v.horizontal == HAlign::Center || v.horizontal == HAlign::CenterContinuous);
    check("fmt.alignRight", v.horizontal == HAlign::Right);
    check("fmt.alignTop", v.vertical == VAlign::Top);
    check("fmt.alignMiddle", v.vertical == VAlign::Center);
    check("fmt.alignBottom", v.vertical == VAlign::Bottom);
    check("fmt.wrap", v.wrap);
    check("fmt.merge", v.merged);
    check("review.noProof", v.noProof);
    for (const auto &c : m_fontCombos)
        if (c) c->setCurrentFamily(v.fontName);
    for (const auto &c : m_sizeCombos)
        if (c) c->setSize(v.fontSize);
    if (m_numberBox) {
        const QSignalBlocker block(m_numberBox);
        const NumberCategory category = jp::crunch::categoryOf(v.numberFormat);
        int index = m_numberBox->count() - 2;   // Custom
        switch (category) {
        case NumberCategory::General: index = 0; break;
        case NumberCategory::Number: index = 1; break;
        case NumberCategory::Currency: index = 2; break;
        case NumberCategory::Accounting: index = 3; break;
        case NumberCategory::Date: index = v.numberFormat.contains(QStringLiteral("dddd")) ? 5 : 4; break;
        case NumberCategory::Time: index = 6; break;
        case NumberCategory::Percentage: index = 7; break;
        case NumberCategory::Fraction: index = 8; break;
        case NumberCategory::Scientific: index = 9; break;
        case NumberCategory::Text: index = 10; break;
        default: break;
        }
        m_numberBox->setCurrentIndex(index);
    }
    act(QStringLiteral("fmt.painter"))->setChecked(m_painter.mode != PainterMode::Off);
}

bool CrunchWindow::confirm(const QString &title, const QString &text)
{
    if (m_confirmAsker) return m_confirmAsker(title, text);
    return plainBox(this, QMessageBox::Question, title, text, QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok) == QMessageBox::Ok;
}

// Gives the selected cells a change of format: one step of Undo called `text`. An entry in progress is finished first.
bool CrunchWindow::formatSelection(const FormatChange &change, const QString &text)
{
    if (m_shapeEditor && change.fontName) {
        m_shapeEditor->setFontFamilyName(*change.fontName);
        return true;
    }
    if (m_edit.active && applyRunFormat(change)) {
        updatePointViews();   // (the part shows its look at once, in the cell and in the bar)
        updateFormatState();
        return true;
    }
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return false;
    if (!editingAllowed()) return false;
    if (refuseSeveralRanges(tr("Format Cells"))) return false;
    m_formatting = true;
    const int stackBefore = m_session->undoStack()->index();
    const CellRange range = selectedRange();
    const crunch::EditSession::Outcome o = m_session->formatCells(m_sheet, range, change, text);
    // A number format can make the numbers longer: a column that was never sized widens to show them, in the step of the format (when the format made a step: otherwise the last step is another's).
    if (o.ok && change.numberFormat && m_session->undoStack()->index() > stackBefore) widenForCells(m_sheet, range);
    m_formatting = false;
    if (!o.ok) {
        notice(tr("Format Cells"), o.problem);
        return false;
    }
    m_repeat->record(text, [this, change, text] { formatSelection(change, text); });
    updateFormatState();
    return true;
}

// ---------------------------------------------------------------- the format of the cell with the cursor

namespace {

using crunch::themeIndexOfSlot;

} // namespace

ColorScheme CrunchWindow::workbookColors() const
{
    if (!m_loaded || !m_loaded->book) return builtinColorSchemes().first();
    return crunch::workbookColorScheme(m_loaded->book->styles());
}

ColorSpec CrunchWindow::colorSpecOf(const ColorRef &c) const
{
    if (c.isNone()) return ColorSpec();
    // (a color of the theme is stored as that color of the theme, with its tint, so that it follows a theme the workbook is given later)
    if (c.kind() == ColorRef::Scheme && m_loaded && m_loaded->book && m_loaded->book->hasTheme()) {
        const int index = themeIndexOfSlot(c.slot());
        if (index >= 0) {
            ColorSpec spec;
            spec.kind = ColorSpec::Kind::Theme;
            spec.index = index;
            spec.tint = c.lighten() > 0 ? c.lighten() / 100.0 : c.darken() > 0 ? -c.darken() / 100.0 : 0.0;
            return spec;
        }
    }
    return ColorSpec::fromRgb(quint32(c.resolve(workbookColors()).rgb() & 0xFFFFFF));
}

FormatView CrunchWindow::viewOfActiveCell() const
{
    if (!m_loaded || !m_loaded->book) return FormatView();
    const Styles &st = m_loaded->book->styles();
    const grid::Selection &sel = m_view->selection();
    const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
    const grid::GridSheet &gs = m_view->sheet();
    const quint32 xf = gs.styleOf(row, col, gs.cellAt(row, col));
    FormatView v = viewOfFormat(xf < quint32(st.formats.size()) ? st.formats[int(xf)] : CellFormat());
    v.merged = gs.layout().merges.count() > 0 && gs.layout().merges.at(row, col) >= 0;
    v.numberFormat = m_session ? m_session->formatCodeOf(m_sheet, row, col) : QStringLiteral("General");
    return v;
}

// A cell format (or a style's) as the Format Cells dialog starts from it.
FormatView CrunchWindow::viewOfFormat(const CellFormat &f) const
{
    FormatView v;
    if (!m_loaded || !m_loaded->book) return v;
    const Styles &st = m_loaded->book->styles();
    v.numberFormat = crunch::fullFormatChange(st, f).numberFormat.value_or(QStringLiteral("General"));
    const FontSpec &font = st.font(f.font);
    v.language = f.language;
    v.noProof = f.noProof;
    v.fontName = st.fontNameOf(font);
    if (v.fontName.isEmpty()) v.fontName = QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();   // (a workbook with no usual font: this computer's)
    v.fontSize = font.size;
    v.bold = font.bold;
    v.italic = font.italic;
    v.strike = font.strike;
    v.underline = font.underline;
    v.vertAlign = font.vertAlign;
    if (font.color.isSet() && font.color.kind != ColorSpec::Kind::Auto) v.fontColor = QColor::fromRgb(st.resolve(font.color, 0x000000));
    const FillSpec &fill = st.fill(f.fill);
    v.pattern = fill.pattern;
    if (fill.gradient && fill.stops.size() >= 2) {
        v.gradient = true;
        v.fillColor = QColor::fromRgb(st.resolve(fill.stops.first().color, 0xFFFFFF));
        v.gradientColor = QColor::fromRgb(st.resolve(fill.stops.last().color, 0xFFFFFF));
        v.gradientStyle = fill.path ? 4 : std::abs(fill.degree - 90) < 1 ? 1 : std::abs(fill.degree - 45) < 1 ? 2 : std::abs(fill.degree - 135) < 1 ? 3 : 0;
    } else if (fill.pattern == PatternKind::Solid) {
        v.fillColor = QColor::fromRgb(st.resolve(fill.fg, 0xFFFFFF));
    } else if (fill.pattern != PatternKind::None) {
        v.patternColor = QColor::fromRgb(st.resolve(fill.fg, 0x000000));
        v.fillColor = QColor::fromRgb(st.resolve(fill.bg, 0xFFFFFF));
    }
    BorderSpec b = st.border(f.border);
    for (BorderSide *s : {&b.left, &b.right, &b.top, &b.bottom, &b.diagonal})
        if (s->style != BorderStyle::None) s->color = ColorSpec::fromRgb(st.resolve(s->color, 0x000000));
    v.border = b;
    v.horizontal = f.horizontal;
    v.vertical = f.vertical;
    v.wrap = f.wrap;
    v.shrink = f.shrink;
    v.indent = f.indent;
    v.rotation = f.rotation;
    v.readingOrder = f.readingOrder;
    v.locked = f.locked;
    v.formulaHidden = f.formulaHidden;
    return v;
}

FormatCellsDialog::Input CrunchWindow::formatInput() const
{
    FormatCellsDialog::Input in;
    in.view = viewOfActiveCell();
    in.locale = m_session ? m_session->locale() : QLocale();
    if (m_loaded && m_loaded->book) {
        in.dateSystem = m_loaded->book->info().dateSystem;
        const Styles &st = m_loaded->book->styles();
        for (auto it = st.numFmts.constBegin(); it != st.numFmts.constEnd(); ++it)
            if (!in.customCodes.contains(it.value())) in.customCodes << it.value();
        std::sort(in.customCodes.begin(), in.customCodes.end());
    }
    const grid::Selection &sel = m_view->selection();
    in.oneCell = sel.range.row1 == sel.range.row2 && sel.range.col1 == sel.range.col2;
    if (m_session) {
        const jp::calc::Value v = m_session->valueAt(m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol)));
        if (v.isNumber()) {
            in.sampleIsNumber = true;
            in.sampleNumber = v.number();
        } else if (v.isText()) {
            in.sampleIsNumber = false;
            in.sampleText = v.text();
        }
    }
    const ColorScheme scheme = workbookColors();
    in.palette = {scheme.c[Main], scheme.c[Accent1], scheme.c[Accent2], scheme.c[Accent3], scheme.c[Accent4], scheme.c[Accent5], scheme.c[Hyperlink], scheme.c[Followed]};
    in.paletteShade = scheme.shade;
    return in;
}

// ---------------------------------------------------------------- font, fill

// What the buttons of the font do: bold, italic, underline, double underline, strikethrough. The state of the cell with the cursor decides whether the command puts the style on or takes it
// off (for all the cells selected).
void CrunchWindow::toggleFont(int what)
{
    if (m_shapeEditor) {
        if (what == 0) m_shapeEditor->toggleBold();
        else if (what == 1) m_shapeEditor->toggleItalic();
        else if (what == 2 || what == 3) m_shapeEditor->toggleUnderline();
        return;
    }
    static const char *const ids[] = {"fmt.bold", "fmt.italic", "fmt.underline", "fmt.underline.double", "fmt.strike"};
    if (what < 0 || what > 4) return;
    sharedFormat(ids[what]);
    updateFormatState();
}

// A format command of the shared table (libs/shell/sheetedit/sheetcommands.cpp) for the selected cells, as one step of Undo (an entry in progress is finished first).
void CrunchWindow::sharedFormat(const char *id)
{
    const std::optional<crunch::SheetCommands::FormatPlan> plan = m_ctl.commands()->formatPlan(QString::fromLatin1(id));
    if (plan) formatSelection(plan->change, plan->text);
}

void CrunchWindow::setFontSize(double size)
{
    if (m_shapeEditor) {
        m_shapeEditor->setFontSizePt(size);
        return;
    }
    FormatChange c;
    c.fontSize = size;
    formatSelection(c, tr("Font Size"));
}

// Increase and Decrease Font Size: the next size of the list the size box has (or one point for a size past it).
void CrunchWindow::growFont(int steps)
{
    if (m_shapeEditor) {
        m_shapeEditor->growFont(steps);
        return;
    }
    sharedFormat(steps > 0 ? "fmt.growFont" : "fmt.shrinkFont");
}

void CrunchWindow::chooseFillColor(const ColorRef &c)
{
    FormatChange change;
    FillSpec fill;
    if (!c.isNone()) {
        fill.pattern = PatternKind::Solid;
        fill.fg = colorSpecOf(c);
        fill.bg.kind = ColorSpec::Kind::Indexed;
        fill.bg.index = 64;
    }
    change.fill = fill;
    formatSelection(change, c.isNone() ? tr("No Fill") : tr("Fill Color"));
}

void CrunchWindow::chooseFontColor(const ColorRef &c)
{
    if (m_shapeEditor) {
        m_shapeEditor->setColor(c.isNone() ? QColor(Qt::black) : c.resolve(workbookColors()));
        return;
    }
    FormatChange change;
    change.fontColor = colorSpecOf(c);
    formatSelection(change, tr("Font Color"));
}

// ---------------------------------------------------------------- alignment

// 0 left, 1 center, 2 right, 3 top, 4 middle, 5 bottom, 6 wrap text: a button that is on turns off what it set (the general alignment, the bottom).
void CrunchWindow::alignCommand(int kind)
{
    if (m_shapeEditor) {
        if (kind == 0) m_shapeEditor->setAlign(Qt::AlignLeft);
        else if (kind == 1) m_shapeEditor->setAlign(Qt::AlignHCenter);
        else if (kind == 2) m_shapeEditor->setAlign(Qt::AlignRight);
        return;
    }
    static const char *const ids[] = {"fmt.alignLeft", "fmt.alignCenter", "fmt.alignRight", "fmt.alignTop", "fmt.alignMiddle", "fmt.alignBottom", "fmt.wrap"};
    if (kind < 0 || kind > 6) return;
    sharedFormat(ids[kind]);
    updateFormatState();
}

// Increase and Decrease Indent: a place more or less; text with the general alignment (or centered) is aligned to the left to be indented.
void CrunchWindow::indentCommand(int delta)
{
    sharedFormat(delta > 0 ? "fmt.indentInc" : "fmt.indentDec");
}

// The orientation menu: the shared command of the id.
void CrunchWindow::orientationCommand(const char *id)
{
    sharedFormat(id);
}

void CrunchWindow::mergeCommand(MergeKind kind)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    if (refuseSeveralRanges(tr("Merge Cells"))) return;
    const crunch::SheetCommands::Result r = m_ctl.commands()->merge(kind);
    if (!r.outcome.ok && r.outcome.problem.isEmpty()) return;   // (a question was answered with no)
    if (!r.outcome.ok) notice(r.title, r.outcome.problem);
    updateFormatState();
}

// ---------------------------------------------------------------- numbers

// 0 General, 1 Number, 2 Currency, 3 Accounting, 4 Short Date, 5 Long Date, 6 Time, 7 Percentage, 8 Fraction, 9 Scientific, 10 Text; 13 Comma Style.
void CrunchWindow::numberFormatCommand(int kind)
{
    // (General, Currency, Percent, and Comma are commands of the shared table)
    switch (kind) {
    case 0: sharedFormat("fmt.numberGeneral"); return;
    case 2: sharedFormat("fmt.currency"); return;
    case 7: sharedFormat("fmt.percent"); return;
    case 13: sharedFormat("fmt.comma"); return;
    default: break;
    }
    const QLocale locale = m_session ? m_session->locale() : QLocale();
    QString code;
    switch (kind) {
    case 1: code = QStringLiteral("0.00"); break;
    case 3: {
        NumberOptions o;
        o.decimals = 2;
        o.thousands = true;
        o.symbol = jp::crunch::currencySymbolOf(locale, &o.symbolFirst);
        code = jp::crunch::codeFor(NumberCategory::Accounting, o);
        break;
    }
    case 4: code = jp::calc::shortDateFormatCode(locale); break;
    case 5: code = QStringLiteral("dddd, mmmm d, yyyy"); break;
    case 6: code = QStringLiteral("h:mm:ss"); break;
    case 8: code = QStringLiteral("# ?/?"); break;
    case 9: code = QStringLiteral("0.00E+00"); break;
    case 10: code = QStringLiteral("@"); break;
    default: return;
    }
    FormatChange c;
    c.numberFormat = code;
    formatSelection(c, tr("Number Format"));
}

void CrunchWindow::decimalsCommand(int delta)
{
    sharedFormat(delta > 0 ? "fmt.decimalInc" : "fmt.decimalDec");
}

// ---------------------------------------------------------------- borders

void CrunchWindow::borderCommand(int kind)
{
    if (kind < 0 || kind >= BorderCommandCount) return;
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    if (refuseSeveralRanges(tr("Borders"))) return;
    m_lastBorder = kind;
    act(QStringLiteral("fmt.borders"))->setIcon(borderIconOf(kind));
    const crunch::SheetCommands::Result r = m_ctl.commands()->borders(kind, m_lineStyle, m_lineColor);
    if (!r.outcome.ok) notice(r.title, r.outcome.problem);
    updateFormatState();
}

QMenu *CrunchWindow::buildBordersMenu(QWidget *owner)
{
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("bordersMenu"));
    const struct {
        const char *id;
    } order[] = {{"fmt.border.bottom"},       {"fmt.border.top"},        {"fmt.border.left"},         {"fmt.border.right"},
                 {nullptr},                    {"fmt.border.none"},       {"fmt.border.all"},          {"fmt.border.outside"},
                 {"fmt.border.thickOutside"}, {nullptr},                 {"fmt.border.bottomDouble"}, {"fmt.border.thickBottom"},
                 {"fmt.border.topBottom"},    {"fmt.border.topThickBottom"}, {"fmt.border.topDoubleBottom"}, {nullptr},
                 {"fmt.border.insideH"},      {"fmt.border.insideV"},    {"fmt.border.inside"}};
    for (const auto &o : order) {
        if (!o.id) menu->addSeparator();
        else menu->addAction(act(QString::fromLatin1(o.id)));
    }
    menu->addSeparator();
    // the color and style of the lines the commands draw
    QMenu *colorMenu = menu->addMenu(icon(QStringLiteral("palette")), tr("Line Color"));
    auto *colorAction = new QWidgetAction(colorMenu);
    colorAction->setDefaultWidget(colorGridWidget(workbookColors(), [this, colorMenu](const ColorRef &c) {
        m_lineColor = colorSpecOf(c);
        colorMenu->close();
        if (QMenu *parent = qobject_cast<QMenu *>(colorMenu->parentWidget())) parent->close();
    }, colorMenu));
    colorMenu->addAction(colorAction);
    QMenu *styleMenu = menu->addMenu(icon(QStringLiteral("minus")), tr("Line Style"));
    auto *group = new QActionGroup(styleMenu);
    const struct {
        BorderStyle style;
        const char *name;
    } styles[] = {{BorderStyle::Thin, QT_TR_NOOP("Thin")},     {BorderStyle::Medium, QT_TR_NOOP("Medium")}, {BorderStyle::Thick, QT_TR_NOOP("Thick")},
                  {BorderStyle::Dashed, QT_TR_NOOP("Dashed")}, {BorderStyle::Dotted, QT_TR_NOOP("Dotted")}, {BorderStyle::Double, QT_TR_NOOP("Double")}, {BorderStyle::Hair, QT_TR_NOOP("Hairline")}};
    for (const auto &s : styles) {
        QAction *a = styleMenu->addAction(tr(s.name));
        a->setCheckable(true);
        a->setActionGroup(group);
        a->setChecked(s.style == m_lineStyle);
        const BorderStyle style = s.style;
        connect(a, &QAction::triggered, this, [this, style] { m_lineStyle = style; });
    }
    menu->addSeparator();
    for (const char *id : {"fmt.border.draw", "fmt.border.drawGrid", "fmt.border.erase"}) menu->addAction(act(QString::fromLatin1(id)));
    menu->addSeparator();
    menu->addAction(tr("More Borders…"), this, [this] { formatCellsDialog(3); });
    return menu;
}

QMenu *CrunchWindow::buildOrientationMenu(QWidget *owner)
{
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("orientationMenu"));
    for (const char *id : {"fmt.turn.none", "fmt.turn.ccw", "fmt.turn.cw", "fmt.turn.vertical", "fmt.turn.up", "fmt.turn.down"}) menu->addAction(act(QString::fromLatin1(id)));
    menu->addSeparator();
    menu->addAction(act(QStringLiteral("fmt.alignDialog")));
    return menu;
}

// ---------------------------------------------------------------- clear, styles, the painter

// Clear All, Clear Formats, Clear Contents (the Delete key).
void CrunchWindow::clearCommand(int what)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    crunch::EditSession::Outcome o;
    const qint64 before = m_loader.changesMade();
    if (what == 0 || what == 1) o = m_ctl.commands()->perform(what == 0 ? QStringLiteral("edit.clear.all") : QStringLiteral("edit.clear.formats")).outcome;
    else {
        clearSelection();
        return;
    }
    if (!o.ok) notice(tr("Clear"), o.problem);
    else if (!o.problem.isEmpty()) notice(tr("Clear"), o.problem, false);   // (something was left, and is said)
    if (o.ok && what == 0 && m_loader.changesMade() != before) m_calculating = true;
    if (o.ok) m_repeat->record(what == 0 ? tr("Clear All") : tr("Clear Formats"), [this, what] { clearCommand(what); });
    updateFormatState();
}

// New Cell Style: the look of the cell with the cursor, kept under a name the person gives; the selected cells are given it.
void CrunchWindow::newCellStyleCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || m_sheet < 0) return;
    if (refuseSeveralRanges(tr("New Cell Style"))) return;
    QString name;
    if (m_styleNameAsker) {
        if (!m_styleNameAsker(&name)) return;
    } else {
        bool ok = false;
        name = QInputDialog::getText(this, tr("New Cell Style"), tr("Style name:"), QLineEdit::Normal, QString(), &ok);
        if (!ok) return;
    }
    const grid::Selection &sel = m_view->selection();
    const crunch::EditSession::Outcome o = m_session->newCellStyle(m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol)), selectedRange(), name);
    if (!o.ok) notice(tr("New Cell Style"), o.problem);
    updateFormatState();
}

// Modify Cell Style: the person picks a style, changes its look in the Format Cells dialog, and the style and every cell that follows it take the change, as one step.
void CrunchWindow::modifyCellStyleCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || !m_loaded || !m_loaded->book) return;
    // (a workbook read from a file of another form is given its Normal style, which can be changed as any other)
    if (auto hold = m_loader.hold()) m_loaded->book->makeStyleTables();
    QString name;
    if (m_styleNameAsker) {
        if (!m_styleNameAsker(&name)) return;
    } else {
        QStringList names;
        for (const crunch::StyleSample &s : crunch::styleSamples(m_loaded->book->styles()))
            if (s.inFile) names << s.name;
        if (names.isEmpty()) {
            notice(tr("Modify Cell Style"), tr("This workbook has no styles yet. Give a cell a style from the gallery first."));
            return;
        }
        bool ok = false;
        name = QInputDialog::getItem(this, tr("Modify Cell Style"), tr("Style to change:"), names, 0, false, &ok);
        if (!ok) return;
    }
    const Styles &styles = m_loaded->book->styles();
    CellFormat look;
    bool have = false;
    for (const CellStyleName &n : styles.cellStyles)
        if (n.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0 && n.xfId < quint32(styles.styleXfs.size())) {
            look = styles.styleXfs[int(n.xfId)];
            have = true;
        }
    if (!have) {
        notice(tr("Modify Cell Style"), tr("This workbook has no style called \"%1\". A style the gallery offers is in the workbook once a cell has used it.").arg(name.trimmed()));
        return;
    }
    FormatCellsDialog::Input in = formatInput();
    in.view = viewOfFormat(look);
    in.oneCell = true;
    FormatCellsDialog::Result result;
    if (m_formatAsker) {
        if (!m_formatAsker(in, &result)) return;
    } else {
        FormatCellsDialog dialog(in, this);
        dialog.setWindowTitle(tr("Modify Cell Style"));
        if (dialog.exec() != QDialog::Accepted) return;
        result = dialog.result();
    }
    const jp::office::sheet::FormatChange change = result.wholeChange();
    if (crunch::formatIsEmpty(change)) return;
    const crunch::EditSession::Outcome o = m_session->modifyCellStyle(name, change);
    if (!o.ok) notice(tr("Modify Cell Style"), o.problem);
    updateFormatState();
}

// Merge Styles: the styles of another open workbook are brought into this one. A style this workbook has by the same name, with another look, is replaced only when the person says so.
void CrunchWindow::mergeStylesCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || !m_loaded || !m_loaded->book) return;
    QList<CrunchWindow *> others;
    for (CrunchWindow *w : crunchWindows() + hiddenWindows())
        if (w != this && w->m_session && w->m_loaded && w->m_loaded->book && !others.contains(w)) others << w;
    if (others.isEmpty()) {
        notice(tr("Merge Styles"), tr("Open the workbook that has the styles first. Merge Styles brings the styles of another open workbook into this one."));
        return;
    }
    QStringList titles;
    for (CrunchWindow *w : others) {
        QString title = w->displayName();
        for (int n = 2; titles.contains(title); ++n) title = tr("%1 (%2)").arg(w->displayName()).arg(n);
        titles << title;
    }
    int pick = 0;
    if (m_windowPicker) {
        pick = m_windowPicker(titles);
    } else {
        bool ok = false;
        const QString chosen = QInputDialog::getItem(this, tr("Merge Styles"), tr("Workbook to take the styles from:"), titles, 0, false, &ok);
        pick = ok ? int(titles.indexOf(chosen)) : -1;
    }
    if (pick < 0 || pick >= others.size()) return;
    const crunch::EditSession::StyleLooks looks = others[pick]->m_session->namedStyleLooks();
    if (looks.busy) {
        notice(tr("Merge Styles"), tr("%1 is busy. Try again in a moment.").arg(titles[pick]));
        return;
    }
    if (looks.styles.empty()) {
        notice(tr("Merge Styles"), tr("%1 has no styles of its own to bring in.").arg(titles[pick]));
        return;
    }
    crunch::EditSession::MergeReport report;
    crunch::EditSession::Outcome o = m_session->mergeStyles(looks, crunch::EditSession::Same::Ask, &report);
    if (!o.ok && o.confirm) {
        const int count = report.conflicts;
        const bool replace = m_styleMergeAsker ? m_styleMergeAsker(count) : confirm(tr("Merge Styles"), tr("%n style(s) here have the same names as styles in %1, with another look. Replace them with the ones from %1?", nullptr, count).arg(titles[pick]));
        o = m_session->mergeStyles(looks, replace ? crunch::EditSession::Same::Replace : crunch::EditSession::Same::Keep, &report);
    }
    if (!o.ok) {
        notice(tr("Merge Styles"), o.problem);
        return;
    }
    if (report.added == 0 && report.replaced == 0) setStatus(tr("No style was brought in: the styles of %1 are here already, or were kept as they are.").arg(titles[pick]));
    else setStatus(tr("Merge Styles: %1 added, %2 replaced.").arg(report.added).arg(report.replaced));
    updateFormatState();
}

// Delete Cell Style: the person picks a style of the workbook (not Normal); the cells that use it go back to Normal.
void CrunchWindow::deleteCellStyleCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || !m_loaded || !m_loaded->book) return;
    QString name;
    if (m_styleNameAsker) {
        if (!m_styleNameAsker(&name)) return;
    } else {
        QStringList names;
        for (const jp::office::sheet::CellStyleName &n : m_loaded->book->styles().cellStyles)
            if (!n.hidden && n.builtin != 0) names << n.name;
        if (names.isEmpty()) {
            notice(tr("Delete Cell Style"), tr("This workbook has no style to delete besides Normal."));
            return;
        }
        bool ok = false;
        name = QInputDialog::getItem(this, tr("Delete Cell Style"), tr("Style to delete:"), names, 0, false, &ok);
        if (!ok) return;
    }
    const crunch::EditSession::Outcome o = m_session->deleteCellStyle(name);
    if (!o.ok) notice(tr("Delete Cell Style"), o.problem);
    updateFormatState();
}

void CrunchWindow::applyCellStyle(const QString &name)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    if (refuseSeveralRanges(tr("Cell Style"))) return;
    m_formatting = true;
    const crunch::EditSession::Outcome o = m_session->applyStyleNamed(m_sheet, selectedRange(), name, tr("Cell Style"));
    m_formatting = false;
    if (!o.ok) notice(tr("Cell Styles"), o.problem);
    else m_repeat->record(tr("Cell Style"), [this, name] { applyCellStyle(name); });
    updateFormatState();
}

QMenu *CrunchWindow::buildStylesMenu(QWidget *owner)
{
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("stylesMenu"));
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        if (!m_loaded || !m_loaded->book) return;
        int group = -1;
        for (const crunch::StyleSample &s : crunch::styleSamples(m_loaded->book->styles())) {
            if (s.group != group) {
                group = s.group;
                menu->addSection(crunch::styleGroupName(group));
            }
            QAction *a = menu->addAction(styleIconOf(s), s.name);
            const QString name = s.name;
            connect(a, &QAction::triggered, this, [this, name] { applyCellStyle(name); });
        }
        menu->addSeparator();
        menu->addAction(act(QStringLiteral("style.new")));
        menu->addAction(act(QStringLiteral("style.modify")));
        menu->addAction(act(QStringLiteral("style.merge")));
        menu->addAction(act(QStringLiteral("style.delete")));
    });
    return menu;
}

// Copy Formatting: the first click takes the format of the cells selected and waits; the cells selected next are given it (and the painter is done); a second click soon after the first
// (a double click) keeps it on until it is clicked again or Esc is pressed.
void CrunchWindow::formatPainterCommand()
{
    const bool quick = m_painter.mode == PainterMode::Once && m_painter.started.isValid() && m_painter.started.elapsed() <= QApplication::doubleClickInterval();
    if (quick) {
        m_painter.mode = PainterMode::Locked;
        m_view->viewport()->setCursor(Qt::CrossCursor);
        updateFormatState();
        return;
    }
    if (m_painter.mode != PainterMode::Off) {
        cancelFormatPainter();
        return;
    }
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) {
        act(QStringLiteral("fmt.painter"))->setChecked(false);
        return;
    }
    if (!editingAllowed()) {
        act(QStringLiteral("fmt.painter"))->setChecked(false);
        return;
    }
    m_painter.clip = m_session->copyCells(m_sheet, selectedRange(), false);
    if (!m_painter.clip.valid()) {
        act(QStringLiteral("fmt.painter"))->setChecked(false);
        notice(tr("Copy Formatting"), tr("Those cells are too many to copy the format of."));
        return;
    }
    m_painter.mode = PainterMode::Once;
    m_painter.started.start();
    m_view->viewport()->setCursor(Qt::CrossCursor);
    setStatus(tr("Select the cells to give this format to."));
    updateFormatState();
}

void CrunchWindow::cancelFormatPainter()
{
    if (m_painter.mode == PainterMode::Off) return;
    m_painter.mode = PainterMode::Off;
    m_painter.clip = crunch::ClipData();
    m_view->viewport()->unsetCursor();
    setStatus(tr("Ready"));
    updateFormatState();
}

// The selection was settled with the painter waiting: the cells get the format that was taken.
void CrunchWindow::paintFormats()
{
    if (m_painter.mode == PainterMode::Off || !m_session) return;
    if (m_painter.started.isValid() && m_painter.mode == PainterMode::Once && m_painter.started.elapsed() < 0) return;
    using Options = crunch::EditSession::PasteOptions;
    Options o;
    o.what = Options::What::Formats;
    const crunch::EditSession::Outcome out = m_session->paste(m_sheet, selectedRange(), m_painter.clip, o);
    if (!out.ok) notice(tr("Copy Formatting"), out.problem);
    if (m_painter.mode == PainterMode::Once) cancelFormatPainter();
    updateFormatState();
}

// ---------------------------------------------------------------- Format Cells

void CrunchWindow::formatCellsDialog(int tab)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    const FormatCellsDialog::Input in = formatInput();
    FormatCellsDialog::Result result;
    if (m_formatAsker) {
        if (!m_formatAsker(in, &result)) return;
    } else {
        FormatCellsDialog dialog(in, this);
        dialog.showTab(tab);
        if (dialog.exec() != QDialog::Accepted) return;
        result = dialog.result();
    }
    applyFormatResult(result);
}

// What the dialog changed, made as one step of Undo: the format of the cells, the lines on the edges of the block, and the merge.
bool CrunchWindow::applyFormatResult(const FormatCellsDialog::Result &result)
{
    if (result.isEmpty()) return true;
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return false;
    if (!editingAllowed()) return false;
    if (refuseSeveralRanges(tr("Format Cells"))) return false;
    const CellRange range = selectedRange();
    QUndoStack *u = m_session->undoStack();
    FormatCellsDialog::Result r = result;
    const bool hasChange = [&] {
        FormatCellsDialog::Result only;
        only.change = r.change;
        return !only.isEmpty();
    }();
    const int steps = (hasChange ? 1 : 0) + int(r.borders.size()) + (r.merge ? 1 : 0);
    const QString text = tr("Format Cells");
    if (steps > 1) u->beginMacro(text);
    bool ok = true;
    m_formatting = true;
    if (hasChange) {
        const crunch::EditSession::Outcome o = m_session->formatCells(m_sheet, range, r.change, text);
        if (!o.ok) {
            notice(tr("Format Cells"), o.problem);
            ok = false;
        }
    }
    for (const FormatCellsDialog::BorderOp &op : r.borders) {
        if (!ok) break;
        const crunch::EditSession::Outcome o = m_session->setBorders(m_sheet, range, op.edges, op.line, text);
        if (!o.ok) {
            notice(tr("Format Cells"), o.problem);
            ok = false;
        }
    }
    if (ok && r.merge) {
        MergeKind kind = *r.merge ? MergeKind::Merge : MergeKind::Unmerge;
        crunch::EditSession::Outcome o = m_session->mergeCells(m_sheet, range, kind, false);
        if (!o.ok && o.confirm) {
            if (confirm(tr("Merge Cells"), o.problem)) o = m_session->mergeCells(m_sheet, range, kind, true);
            else o.ok = true;
        }
        if (!o.ok) {
            notice(tr("Format Cells"), o.problem);
            ok = false;
        }
    }
    m_formatting = false;
    if (steps > 1) u->endMacro();
    updateFormatState();
    return ok;
}

// ---------------------------------------------------------------- the ribbon's controls

void CrunchWindow::formatRibbonParts(RibbonParts &parts)
{
    parts.widgets[QStringLiteral("fontCombo")] = [this]() -> QWidget * {
        auto *font = new FontCombo();
        font->setObjectName(QStringLiteral("fmt.fontName"));
        connect(font, &FontCombo::familyChosen, this, [this](const QString &family) {
            FormatChange c;
            c.fontName = family;
            formatSelection(c, tr("Font"));
            focusText();
        });
        m_fontCombos << font;
        return font;
    };
    parts.widgets[QStringLiteral("sizeCombo")] = [this]() -> QWidget * {
        auto *size = new SizeCombo();
        size->setObjectName(QStringLiteral("fmt.fontSize"));
        connect(size, &SizeCombo::sizeChosen, this, [this](double s) {
            if (s >= 1 && s <= 409) setFontSize(s);
            focusText();
        });
        m_sizeCombos << size;
        return size;
    };
    parts.widgets[QStringLiteral("fillColor")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("paint-bucket"), tr("Fill Color"), true, tr("No Fill"));
        b->setObjectName(QStringLiteral("fmt.fillColor"));
        b->setCurrent(ColorRef::rgb(QColor(0xFF, 0xFF, 0x00)));
        connect(b, &ColorButton::colorPicked, this, [this, b](const ColorRef &c) {
            b->setCurrent(c);
            chooseFillColor(c);
        });
        m_fillButton = b;
        return b;
    };
    parts.widgets[QStringLiteral("fontColor")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("baseline"), tr("Font Color"), true, tr("Automatic"));
        b->setObjectName(QStringLiteral("fmt.fontColor"));
        b->setCurrent(ColorRef::rgb(QColor(0xFF, 0x00, 0x00)));
        connect(b, &ColorButton::colorPicked, this, [this, b](const ColorRef &c) {
            b->setCurrent(c);
            chooseFontColor(c);
        });
        m_fontColorButton = b;
        return b;
    };
    parts.widgets[QStringLiteral("numberFormat")] = [this]() -> QWidget * {
        auto *box = new QComboBox();
        box->setObjectName(QStringLiteral("fmt.numberFormat"));
        box->setAccessibleName(tr("Number Format"));
        box->addItems({tr("General"), tr("Number"), tr("Currency"), tr("Accounting"), tr("Short Date"), tr("Long Date"), tr("Time"), tr("Percentage"), tr("Fraction"), tr("Scientific"), tr("Text"),
                       tr("Custom"), tr("More Number Formats…")});
        box->setMinimumContentsLength(14);
        connect(box, qOverload<int>(&QComboBox::activated), this, [this, box](int index) {
            if (index == box->count() - 1) {
                formatCellsDialog(0);
                updateFormatState();
            } else if (index == box->count() - 2) {
                formatCellsDialog(0);
                updateFormatState();
            } else {
                numberFormatCommand(index);
            }
            m_view->setFocus();
        });
        m_numberBox = box;
        return box;
    };
    parts.menus[QStringLiteral("tabColors")] = [this](QWidget *owner) { return buildTabColorMenu(owner); };
    parts.menus[QStringLiteral("condDataBars")] = [this](QWidget *owner) { return buildCondGalleryMenu(0, owner); };
    parts.menus[QStringLiteral("condColorScales")] = [this](QWidget *owner) { return buildCondGalleryMenu(1, owner); };
    parts.menus[QStringLiteral("condIconSets")] = [this](QWidget *owner) { return buildCondGalleryMenu(2, owner); };
    parts.menus[QStringLiteral("unhideSheets")] = [this](QWidget *owner) { return buildUnhideMenu(owner); };
    parts.menus[QStringLiteral("equationGallery")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (int i = 0; i < office::wml::equationGallery().size(); ++i) m->addAction(act(QStringLiteral("insert.equationDesign%1").arg(i)));
        jp::addOwnEquationsToMenu(m, act("equation.saveToGallery"), [this](const jp::OwnEquation &eq) { insertEquationMarkup(eq.markup); });
        return m;
    };
    addEquationTabMenus(parts, [this](const QString &id) { return act(id); }, [this](const QString &pick) { equationDialog(pick); });
    parts.menus[QStringLiteral("borders")] = [this](QWidget *owner) { return buildBordersMenu(owner); };
    parts.menus[QStringLiteral("orientation")] = [this](QWidget *owner) { return buildOrientationMenu(owner); };
    parts.menus[QStringLiteral("cellStyles")] = [this](QWidget *owner) { return buildStylesMenu(owner); };
    parts.menus[QStringLiteral("undoHistory")] = [this](QWidget *owner) { return buildHistoryMenu(owner, false); };
    parts.menus[QStringLiteral("redoHistory")] = [this](QWidget *owner) { return buildHistoryMenu(owner, true); };
    parts.launchers[QStringLiteral("font")] = [this] { formatCellsDialog(2); };
    parts.launchers[QStringLiteral("clipboard")] = [this] { act("edit.clipboardPane")->trigger(); };
    parts.launchers[QStringLiteral("alignment")] = [this] { formatCellsDialog(1); };
    parts.launchers[QStringLiteral("number")] = [this] { formatCellsDialog(0); };
}

} // namespace jp

namespace jp {

// The runs of an entry after the text changed from what they were made for to `now`: a run that begins in text that went begins where it was; runs after it move by what was added and taken.
void CrunchWindow::adjustEditRuns(const QString &now) { crunch::adjustRuns(&m_editRich, now); }

// Bold, italic, underline, strikethrough, a font, a size, or a color, on the text selected in the entry (the cell editor or the formula bar): that stretch gets runs of its own. False when no
// text is selected, or when the change is of more than the font: the entry is then put in the cell as always. (`into` is the line the text is selected in, when that is not the one with the focus.)
// What one part of an entry looks like, as a line or a box takes it: the part's own font, size (in proportion to the size of the cell's font, so the entry keeps the size it has at this zoom), bold, italic,
// lines, shift, and color. Only what differs from the cell's font is set.
QTextCharFormat CrunchWindow::entryLookOf(const FontSpec &f, const QFont &lineFont) const
{
    QTextCharFormat fmt;
    const FormatView v = viewOfActiveCell();
    if (!f.name.isEmpty() && f.name != v.fontName) fmt.setFontFamilies({f.name});
    const double base = v.fontSize > 0 ? v.fontSize : 11;
    const double ratio = (f.size > 0 ? f.size : base) / base * (f.vertAlign ? 0.65 : 1.0);
    if (ratio != 1.0) {
        if (lineFont.pixelSize() > 0) fmt.setFontPointSize(std::max(1.0, lineFont.pixelSize() * 0.75 * ratio));
        else fmt.setFontPointSize(std::max(1.0, lineFont.pointSizeF() * ratio));
    }
    if (f.bold != v.bold) fmt.setFontWeight(f.bold ? QFont::Bold : QFont::Normal);
    if (f.italic != v.italic) fmt.setFontItalic(f.italic);
    if (f.underline != v.underline) fmt.setFontUnderline(f.underline != jp::office::sheet::Underline::None);
    if (f.strike != v.strike) fmt.setFontStrikeOut(f.strike);
    if (f.vertAlign) fmt.setVerticalAlignment(f.vertAlign == 1 ? QTextCharFormat::AlignSuperScript : QTextCharFormat::AlignSubScript);
    if (f.color.isSet() && f.color.kind != jp::office::sheet::ColorSpec::Kind::Auto && m_loaded && m_loaded->book) fmt.setForeground(QColor::fromRgb(m_loaded->book->styles().resolve(f.color, 0x000000)));
    return fmt;
}

QList<QInputMethodEvent::Attribute> CrunchWindow::entryLookAttributes(int caret) const
{
    QList<QInputMethodEvent::Attribute> attrs;
    if (!m_edit.active || m_editRich.isEmpty() || m_editRich.text.size() > 20000) return attrs;   // (a longer entry shows in one look: the work is bounded)
    const QFont lineFont = m_cellEditor->font();
    for (int i = 0; i < m_editRich.runs.size(); ++i) {
        const quint32 font = m_editRich.runs[i].font;
        if (font == jp::office::sheet::RichRun::kCellFont || font >= quint32(m_editRich.fonts.size())) continue;
        const int from = int(std::min<qsizetype>(m_editRich.runs[i].start, m_editRich.text.size()));
        const int to = i + 1 < m_editRich.runs.size() ? int(std::min<qsizetype>(m_editRich.runs[i + 1].start, m_editRich.text.size())) : int(m_editRich.text.size());
        if (to > from) attrs.append(QInputMethodEvent::Attribute(QInputMethodEvent::TextFormat, from - caret, to - from, entryLookOf(m_editRich.fonts[int(font)], lineFont)));
    }
    return attrs;
}

// The box of the expanded bar shows the same looks (it is a text box, so the parts are given their formats in its document; formatting it is not typing, so what the box tells the bar is left alone).
void CrunchWindow::showEntryLooksInBox()
{
    if (!m_formulaBox) return;
    const bool want = m_edit.active && !m_editRich.isEmpty() && m_formulaBox->toPlainText() == m_editRich.text && m_editRich.text.size() <= 20000 && !m_editRich.text.startsWith(QLatin1Char('='));
    if (!want && !m_boxLooked) return;
    m_syncingBox = true;
    QTextCursor all(m_formulaBox->document());
    all.select(QTextCursor::Document);
    all.setCharFormat(QTextCharFormat());
    if (want) {
        for (int i = 0; i < m_editRich.runs.size(); ++i) {
            const quint32 font = m_editRich.runs[i].font;
            if (font == jp::office::sheet::RichRun::kCellFont || font >= quint32(m_editRich.fonts.size())) continue;
            const int from = int(std::min<qsizetype>(m_editRich.runs[i].start, m_editRich.text.size()));
            const int to = i + 1 < m_editRich.runs.size() ? int(std::min<qsizetype>(m_editRich.runs[i + 1].start, m_editRich.text.size())) : int(m_editRich.text.size());
            if (to <= from) continue;
            QTextCursor c(m_formulaBox->document());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            c.mergeCharFormat(entryLookOf(m_editRich.fonts[int(font)], m_formulaBox->font()));
        }
    }
    m_syncingBox = false;
    m_boxLooked = want;
}

bool CrunchWindow::applyRunFormat(const FormatChange &c, QLineEdit *into)
{
    using jp::office::sheet::RichRun;
    if (!c.touchesFont() || c.fill || c.left || c.right || c.top || c.bottom || c.diagonal || c.diagonalUp || c.diagonalDown || c.numberFormat || c.horizontal || c.vertical || c.wrap || c.shrink
        || c.indent || c.rotation || c.readingOrder || c.locked || c.formulaHidden || c.namedStyle)
        return false;
    QLineEdit *line = into ? into : m_formulaBar->hasFocus() ? static_cast<QLineEdit *>(m_formulaBar) : static_cast<QLineEdit *>(m_cellEditor);
    if (!line->hasSelectedText() || line->text().startsWith(QLatin1Char('='))) return false;
    const QString text = line->text();
    const qsizetype from = line->selectionStart(), to = from + line->selectedText().size();
    if (from < 0 || to > text.size() || to <= from) return false;
    if (m_editRich.text != text) {
        m_editRich.text = text;
        m_editRich.runs.clear();
    }
    const FormatView v = viewOfActiveCell();
    FontSpec base;
    base.name = v.fontName;
    base.size = v.fontSize;
    base.bold = v.bold;
    base.italic = v.italic;
    base.strike = v.strike;
    base.underline = v.underline;
    base.vertAlign = v.vertAlign;
    if (v.fontColor.isValid()) base.color = ColorSpec::fromRgb(quint32(v.fontColor.rgb() & 0xFFFFFF));
    if (m_editRich.runs.isEmpty()) {
        m_editRich.runs = {RichRun{0, RichRun::kCellFont}};
        m_editRich.fonts.clear();
    }
    auto fontOf = [&](const RichRun &r) { return r.font == RichRun::kCellFont || r.font >= quint32(m_editRich.fonts.size()) ? base : m_editRich.fonts[int(r.font)]; };
    // a run begins at `at`
    auto split = [&](qsizetype at) {
        if (at <= 0 || at >= text.size()) return;
        int i = 0;
        while (i + 1 < m_editRich.runs.size() && qsizetype(m_editRich.runs[i + 1].start) <= at) ++i;
        if (qsizetype(m_editRich.runs[i].start) == at) return;
        RichRun again = m_editRich.runs[i];
        again.start = quint32(at);
        m_editRich.runs.insert(i + 1, again);
    };
    split(from);
    split(to);
    auto inside = [&](int i) {
        const qsizetype start = m_editRich.runs[i].start, end = i + 1 < m_editRich.runs.size() ? qsizetype(m_editRich.runs[i + 1].start) : text.size();
        return start >= from && end <= to;
    };
    // a toggle decides by the selection: all of it is on, so it goes off; else it comes on
    auto allOn = [&](auto get) {
        bool all = true;
        for (int i = 0; i < m_editRich.runs.size(); ++i)
            if (inside(i) && !get(fontOf(m_editRich.runs[i]))) all = false;
        return all;
    };
    const bool bold = c.bold ? !allOn([](const FontSpec &f) { return f.bold; }) : false, italic = c.italic ? !allOn([](const FontSpec &f) { return f.italic; }) : false;
    const bool strike = c.strike ? !allOn([](const FontSpec &f) { return f.strike; }) : false;
    const bool underline = c.underline && *c.underline != Underline::None ? !allOn([&](const FontSpec &f) { return f.underline == *c.underline; }) : false;
    for (int i = 0; i < m_editRich.runs.size(); ++i) {
        if (!inside(i)) continue;
        FontSpec f = fontOf(m_editRich.runs[i]);
        if (c.bold) f.bold = bold;
        if (c.italic) f.italic = italic;
        if (c.strike) f.strike = strike;
        if (c.underline) f.underline = *c.underline == Underline::None ? Underline::None : (underline ? *c.underline : Underline::None);
        if (c.fontName) f.name = *c.fontName;
        if (c.fontSize) f.size = *c.fontSize;
        if (c.vertAlign) f.vertAlign = *c.vertAlign;
        if (c.fontColor) f.color = *c.fontColor;
        if (f == base) {
            m_editRich.runs[i].font = RichRun::kCellFont;
            continue;
        }
        int at = int(m_editRich.fonts.indexOf(f));
        if (at < 0) {
            m_editRich.fonts.append(f);
            at = int(m_editRich.fonts.size() - 1);
        }
        m_editRich.runs[i].font = quint32(at);
    }
    // (neighbors in one font are one run; a text all in the cell's font has none)
    QVector<RichRun> merged;
    for (const RichRun &r : std::as_const(m_editRich.runs))
        if (merged.isEmpty() || merged.last().font != r.font) merged.append(r);
    m_editRich.runs = merged;
    bool plain = true;
    for (const RichRun &r : std::as_const(m_editRich.runs)) plain = plain && r.font == RichRun::kCellFont;
    if (plain) m_editRich.runs.clear();
    return true;
}

} // namespace jp
