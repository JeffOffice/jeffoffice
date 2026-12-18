#include "sheetedit/sheetcommands.h"

#include "app/icons.h"
#include "app/plaintext.h"
#include "calc/parselimits.h"
#include "core/syslocale.h"
#include "grid/gridview.h"
#include "sheet/builtinstyles.h"
#include "sheet/cellref.h"
#include "sheetedit/formatcodes.h"

#include <QAction>
#include <QCoreApplication>
#include <QUndoStack>

#include <QLocale>

#include <algorithm>

namespace jp::crunch {

using namespace jp::office::sheet;
using MergeKind = EditSession::MergeKind;

namespace {

// The merge commands, the borders, and the accounting formats, as the table below and the plans name them.
constexpr int kBorderCommands = 16;

struct Money {
    const char *id;
    const char *symbol;
    bool first;
    int decimals;
};
const Money kMoneys[] = {{"usd", "$", true, 2}, {"gbp", "£", true, 2}, {"eur", "€", false, 2}, {"jpy", "¥", true, 0}, {"cny", "¥", true, 2}, {"chf", "Fr.", true, 2}};

const double kSizes[] = {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72};

CellRange cellsOf(const grid::GridRange &g)
{
    CellRange r;
    r.valid = true;
    r.row1 = quint32(std::max<qint64>(0, g.row1));
    r.col1 = quint32(std::max<qint64>(0, g.col1));
    r.row2 = quint32(std::max<qint64>(0, g.row2));
    r.col2 = quint32(std::max<qint64>(0, g.col2));
    return r;
}

} // namespace

SheetCommands::SheetCommands(SheetController *controller)
    : QObject(controller)
    , m_ctl(controller)
{
    build();
}

EditSession *SheetCommands::session() const
{
    return m_ctl->session();
}

int SheetCommands::sheet() const
{
    return m_sheetSource ? m_sheetSource() : m_ctl->sheet();
}

CellRange SheetCommands::selectedRange() const
{
    return cellsOf(m_ctl->view()->selection().range);
}

void SheetCommands::selectedLines(bool column, quint32 *first, quint32 *last) const
{
    const grid::GridRange r = m_ctl->view()->selection().range;
    *first = quint32(std::max<qint64>(0, column ? r.col1 : r.row1));
    *last = quint32(std::max<qint64>(0, column ? r.col2 : r.row2));
}

SheetCommands::Spec SheetCommands::spec(const QString &id) const
{
    const auto it = m_entries.constFind(id);
    if (it == m_entries.constEnd()) return Spec();
    Spec s = it->spec;
    s.text = QCoreApplication::translate("jp::CrunchWindow", it->source);
    return s;
}

void SheetCommands::add(const char *id, const char *text, const char *icon, const QKeySequence &key, const std::function<Result()> &run, bool checkable, const std::function<bool()> &checked)
{
    Entry e;
    e.spec.id = QString::fromLatin1(id);
    e.spec.icon = QString::fromLatin1(icon);
    e.spec.key = key;
    e.spec.checkable = checkable;
    e.source = text;
    e.run = run;
    e.checked = checked;
    m_order << e.spec.id;
    m_entries.insert(e.spec.id, e);
}

// ---------------------------------------------------------------- the table

void SheetCommands::build()
{
    // lines and sizes
    add("cells.insert.rows", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Insert Sheet Rows"), "", QKeySequence(), [this] { return lines(true, true); });
    add("cells.insert.columns", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Insert Sheet Columns"), "", QKeySequence(), [this] { return lines(false, true); });
    add("cells.delete.rows", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Delete Sheet Rows"), "", QKeySequence(), [this] { return lines(true, false); });
    add("cells.delete.columns", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Delete Sheet Columns"), "", QKeySequence(), [this] { return lines(false, false); });
    add("format.fitRow", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Fit Row Height"), "", QKeySequence(), [this] { return fit(false); });
    add("format.fitColumn", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Fit Column Width"), "", QKeySequence(), [this] { return fit(true); });
    add("format.hideRows", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Hide Rows"), "", QKeySequence(Qt::CTRL | Qt::Key_9), [this] { return hide(false, true); });
    add("format.hideColumns", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Hide Columns"), "", QKeySequence(Qt::CTRL | Qt::Key_0), [this] { return hide(true, true); });
    add("format.unhideRows", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Unhide Rows"), "", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_ParenLeft), [this] { return hide(false, false); });
    add("format.unhideColumns", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Unhide Columns"), "", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_ParenRight), [this] { return hide(true, false); });
    // fill
    add("fill.down", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Down"), "arrow-down-to-line", QKeySequence(Qt::CTRL | Qt::Key_D), [this] { return fill(EditSession::FillDirection::Down); });
    add("fill.right", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Right"), "arrow-right-to-line", QKeySequence(Qt::CTRL | Qt::Key_R), [this] { return fill(EditSession::FillDirection::Right); });
    add("fill.up", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Up"), "arrow-up-to-line", QKeySequence(), [this] { return fill(EditSession::FillDirection::Up); });
    add("fill.left", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Left"), "arrow-left-to-line", QKeySequence(), [this] { return fill(EditSession::FillDirection::Left); });
    add("edit.fill", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Fill"), "arrow-down-to-line", QKeySequence(), [this] { return fill(EditSession::FillDirection::Down); });
    // clear
    add("edit.clear.all", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Clear All"), "eraser", QKeySequence(), [this] { return clear(0); });
    add("edit.clear.formats", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Clear Formats"), "eraser", QKeySequence(), [this] { return clear(1); });
    add("edit.clear.contents", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Clear Contents"), "eraser", QKeySequence(), [this] { return clear(2); });
    add("edit.clear", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Clear"), "eraser", QKeySequence(), [this] { return clear(0); });
    // sheets
    add("sheet.insert", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Insert Sheet"), "plus", QKeySequence(Qt::SHIFT | Qt::Key_F11), [this] { return insertSheet(false); });
    add("sheet.insertEnd", QT_TRANSLATE_NOOP("jp::CrunchWindow", "New Sheet"), "plus", QKeySequence(), [this] { return insertSheet(true); });
    // the format of the cells
    const struct {
        const char *id;
        const char *text;
        const char *icon;
        int key;
        bool checkable;
    } formats[] = {
        {"fmt.bold", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Bold"), "bold", int(Qt::CTRL | Qt::Key_B), true},
        {"fmt.italic", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Italic"), "italic", int(Qt::CTRL | Qt::Key_I), true},
        {"fmt.underline", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Underline"), "underline", int(Qt::CTRL | Qt::Key_U), true},
        {"fmt.underline.single", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Underline"), "underline", 0, false},
        {"fmt.underline.double", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Double Underline"), "underline", 0, false},
        {"fmt.strike", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Strikethrough"), "strikethrough", int(Qt::CTRL | Qt::Key_5), true},
        {"fmt.growFont", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Increase Font Size"), "a-arrow-up", 0, false},
        {"fmt.shrinkFont", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Decrease Font Size"), "a-arrow-down", 0, false},
        {"fmt.alignLeft", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Align Left"), "align-left", 0, true},
        {"fmt.alignCenter", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Center"), "align-center", 0, true},
        {"fmt.alignRight", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Align Right"), "align-right", 0, true},
        {"fmt.alignTop", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Top Align"), "align-vertical-justify-start", 0, true},
        {"fmt.alignMiddle", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Middle Align"), "align-vertical-justify-center", 0, true},
        {"fmt.alignBottom", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Bottom Align"), "align-vertical-justify-end", 0, true},
        {"fmt.wrap", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Wrap Text"), "wrap-text", 0, true},
        {"fmt.indentInc", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Increase Indent"), "indent-increase", 0, false},
        {"fmt.indentDec", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Decrease Indent"), "indent-decrease", 0, false},
        {"fmt.currency", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Currency"), "dollar-sign", int(Qt::CTRL | Qt::SHIFT | Qt::Key_Dollar), false},
        {"fmt.percent", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Percent Style"), "percent", int(Qt::CTRL | Qt::SHIFT | Qt::Key_Percent), false},
        {"fmt.comma", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Comma Style"), "hash", 0, false},
        {"fmt.decimalInc", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Increase Decimal"), "arrow-up-0-1", 0, false},
        {"fmt.decimalDec", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Decrease Decimal"), "arrow-down-1-0", 0, false},
        {"fmt.numberGeneral", QT_TRANSLATE_NOOP("jp::CrunchWindow", "General"), "", int(Qt::CTRL | Qt::SHIFT | Qt::Key_AsciiTilde), false},
        {"fmt.turn.none", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Horizontal Text"), "rotate-ccw", 0, false},
        {"fmt.turn.ccw", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Angle Counterclockwise"), "rotate-ccw", 0, false},
        {"fmt.turn.cw", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Angle Clockwise"), "rotate-ccw", 0, false},
        {"fmt.turn.vertical", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Vertical Text"), "rotate-ccw", 0, false},
        {"fmt.turn.up", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Rotate Text Up"), "rotate-ccw", 0, false},
        {"fmt.turn.down", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Rotate Text Down"), "rotate-ccw", 0, false},
    };
    for (const auto &f : formats) {
        const QString id = QString::fromLatin1(f.id);
        std::function<bool()> checked;
        if (id == QLatin1String("fmt.bold")) checked = [this] { return lookOfActiveCell().bold; };
        else if (id == QLatin1String("fmt.italic")) checked = [this] { return lookOfActiveCell().italic; };
        else if (id == QLatin1String("fmt.underline")) checked = [this] { const Look v = lookOfActiveCell(); return v.underline == Underline::Single || v.underline == Underline::SingleAccounting; };
        else if (id == QLatin1String("fmt.strike")) checked = [this] { return lookOfActiveCell().strike; };
        else if (id == QLatin1String("fmt.alignLeft")) checked = [this] { return lookOfActiveCell().horizontal == HAlign::Left; };
        else if (id == QLatin1String("fmt.alignCenter")) checked = [this] { const Look v = lookOfActiveCell(); return v.horizontal == HAlign::Center || v.horizontal == HAlign::CenterContinuous; };
        else if (id == QLatin1String("fmt.alignRight")) checked = [this] { return lookOfActiveCell().horizontal == HAlign::Right; };
        else if (id == QLatin1String("fmt.alignTop")) checked = [this] { return lookOfActiveCell().vertical == VAlign::Top; };
        else if (id == QLatin1String("fmt.alignMiddle")) checked = [this] { return lookOfActiveCell().vertical == VAlign::Center; };
        else if (id == QLatin1String("fmt.alignBottom")) checked = [this] { return lookOfActiveCell().vertical == VAlign::Bottom; };
        else if (id == QLatin1String("fmt.wrap")) checked = [this] { return lookOfActiveCell().wrap; };
        add(f.id, f.text, f.icon, f.key ? QKeySequence(f.key) : QKeySequence(), [this, id] { return plan(id); }, f.checkable, checked);
    }
    // the merge commands
    const struct {
        const char *id;
        const char *text;
        const char *icon;
        MergeKind kind;
        bool checkable;
    } merges[] = {
        {"fmt.merge", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Merge and Center"), "table-cells-merge", MergeKind::MergeAndCenter, true},
        {"fmt.merge.center", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Merge and Center"), "table-cells-merge", MergeKind::MergeAndCenter, false},
        {"fmt.merge.across", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Merge Across"), "table-cells-merge", MergeKind::Across, false},
        {"fmt.merge.cells", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Merge Cells"), "table-cells-merge", MergeKind::Merge, false},
        {"fmt.merge.unmerge", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Unmerge Cells"), "table-cells-split", MergeKind::Unmerge, false},
    };
    for (const auto &m : merges) {
        const MergeKind kind = m.kind;
        add(m.id, m.text, m.icon, QKeySequence(), [this, kind] { return merge(kind); }, m.checkable, m.checkable ? std::function<bool()>([this] { return lookOfActiveCell().merged; }) : nullptr);
    }
    // the Accounting Number Format with a currency from the list
    const struct {
        const char *id;
        const char *text;
    } moneys[] = {{"fmt.accounting.usd", QT_TRANSLATE_NOOP("jp::CrunchWindow", "US dollar")},
                  {"fmt.accounting.gbp", QT_TRANSLATE_NOOP("jp::CrunchWindow", "British pound")},
                  {"fmt.accounting.eur", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Euro (after the number)")},
                  {"fmt.accounting.jpy", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Japanese yen")},
                  {"fmt.accounting.cny", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Chinese yuan")},
                  {"fmt.accounting.chf", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Swiss franc")}};
    for (const auto &m : moneys) {
        const QString id = QString::fromLatin1(m.id);
        add(m.id, m.text, "dollar-sign", QKeySequence(), [this, id] { return plan(id); });
    }
    // the borders, one command each
    const struct {
        const char *id;
        const char *text;
    } borderCommands[kBorderCommands] = {
        {"fmt.border.bottom", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Bottom Border")},
        {"fmt.border.top", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Top Border")},
        {"fmt.border.left", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Left Border")},
        {"fmt.border.right", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Right Border")},
        {"fmt.border.none", QT_TRANSLATE_NOOP("jp::CrunchWindow", "No Border")},
        {"fmt.border.all", QT_TRANSLATE_NOOP("jp::CrunchWindow", "All Borders")},
        {"fmt.border.outside", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Outside Borders")},
        {"fmt.border.thickOutside", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Thick Outside Borders")},
        {"fmt.border.bottomDouble", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Bottom Double Border")},
        {"fmt.border.thickBottom", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Thick Bottom Border")},
        {"fmt.border.topBottom", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Top and Bottom Border")},
        {"fmt.border.topThickBottom", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Top and Thick Bottom Border")},
        {"fmt.border.topDoubleBottom", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Top and Double Bottom Border")},
        {"fmt.border.insideH", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Inside Horizontal Border")},
        {"fmt.border.insideV", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Inside Vertical Border")},
        {"fmt.border.inside", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Inside Borders")}};
    for (int i = 0; i < kBorderCommands; ++i) add(borderCommands[i].id, borderCommands[i].text, "", QKeySequence(), [this, i] { return borders(i, m_lineStyle, m_lineColor); });
    add("fmt.borders", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Borders"), "", QKeySequence(), [this] { return borders(m_lastBorder, m_lineStyle, m_lineColor); });
    // Undo, Redo, and Select All
    add("edit.undo", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Undo"), "undo-2", QKeySequence(QKeySequence::Undo), [this] { return undoRedo(false); });
    add("edit.redo", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Redo"), "redo-2", QKeySequence(QKeySequence::Redo), [this] { return undoRedo(true); });
    add("edit.selectAll", QT_TRANSLATE_NOOP("jp::CrunchWindow", "Select All"), "", QKeySequence(), [this] { return selectAll(); });
}

// ---------------------------------------------------------------- actions

QAction *SheetCommands::action(const QString &id)
{
    const auto it = m_entries.constFind(id);
    if (it == m_entries.constEnd()) return nullptr;
    if (QAction *made = m_actions.value(id)) return made;
    const Spec s = spec(id);
    auto *a = new QAction(s.text, this);
    a->setObjectName(id);
    a->setProperty("iconName", s.icon);
    if (!s.icon.isEmpty()) a->setIcon(jp::icon(s.icon));
    if (!s.key.isEmpty()) a->setShortcut(s.key);
    a->setCheckable(s.checkable);
    connect(a, &QAction::triggered, this, [this, id] { run(id); });
    m_actions.insert(id, a);
    connectSignals();
    refresh();
    return a;
}

void SheetCommands::connectSignals()
{
    if (m_connected || !m_ctl->view()) return;
    m_connected = true;
    connect(m_ctl->view(), &grid::GridView::selectionChanged, this, &SheetCommands::refresh);
    connect(m_ctl, &SheetController::barsRefreshed, this, &SheetCommands::refresh);
    connect(m_ctl, &SheetController::sheetShown, this, &SheetCommands::refresh);
}

void SheetCommands::refresh()
{
    if (m_refreshing) return;
    m_refreshing = true;
    EditSession *s = session();
    const bool open = s && s->canEdit(nullptr);
    for (auto it = m_actions.cbegin(); it != m_actions.cend(); ++it) {
        QAction *a = it.value();
        if (!a) continue;
        const Entry &e = m_entries[it.key()];
        a->setEnabled(open);
        if (it.key() == QLatin1String("edit.undo")) a->setEnabled(open && s->canUndo());
        else if (it.key() == QLatin1String("edit.redo")) a->setEnabled(open && s->undoStack()->canRedo());
        if (e.checked) {
            const QSignalBlocker block(a);
            a->setChecked(open && e.checked());
        }
    }
    m_refreshing = false;
}

// ---------------------------------------------------------------- run, perform

// The ids that work on every range selected, or on none (the same list as JeffCrunch's window keeps for these ids: a test holds the two together).
bool SheetCommands::worksOnSeveralRanges(const QString &id)
{
    return id.startsWith(QLatin1String("sheet.")) || id == QLatin1String("edit.undo") || id == QLatin1String("edit.redo") || id == QLatin1String("edit.selectAll") || id == QLatin1String("edit.clear.contents");
}

EditSession::Outcome SheetCommands::run(const QString &id)
{
    EditSession::Outcome none;
    const auto it = m_entries.constFind(id);
    if (it == m_entries.constEnd() || !session()) return none;
    if (m_ctl->isEditing() && !m_ctl->commitEdit(CellEditor::Way::Stay)) return none;
    QString why;
    if (!m_ctl->mayEdit(&why)) {
        none.ok = false;
        none.problem = why;
        if (!why.isEmpty()) Q_EMIT m_ctl->refused(jp::withoutMnemonic(spec(id).text), why);
        return none;
    }
    if (m_ctl->view() && m_ctl->view()->hasSeveralRanges() && !worksOnSeveralRanges(id)) {
        // (the words of JeffCrunch's window: a command made for one range is never done on the last of several, or on part of them)
        none.ok = false;
        none.problem = QCoreApplication::translate("jp::CrunchWindow", "That can't be done on several ranges at once. Select one range, and try again.");
        Q_EMIT m_ctl->refused(jp::withoutMnemonic(spec(id).text).remove(QStringLiteral("\u2026")), none.problem);
        return none;
    }
    const Result r = it->run();
    if (!r.outcome.problem.isEmpty() && !r.outcome.confirm) Q_EMIT m_ctl->refused(r.title, r.outcome.problem);   // (a refusal, or a step made with a sentence to say)
    if (r.outcome.ok && r.made >= 0) {
        // (a sheet made is shown, with its tab)
        m_ctl->fillTabs();
        m_ctl->showSheet(r.made);
        m_ctl->fillTabs();
    }
    refresh();
    return r.outcome;
}

SheetCommands::Result SheetCommands::perform(const QString &id)
{
    const auto it = m_entries.constFind(id);
    if (it == m_entries.constEnd() || !session()) return Result();
    return it->run();
}

SheetCommands::Result SheetCommands::structural(const std::function<EditSession::Outcome()> &edit) const
{
    Result r;
    r.done = true;
    r.outcome = m_structural ? m_structural(edit) : edit();
    return r;
}

// ---------------------------------------------------------------- lines and sizes

SheetCommands::Result SheetCommands::lines(bool rows, bool insert)
{
    const CellRange r = selectedRange();
    const int sh = sheet();
    EditSession *s = session();
    Result res = structural([&] {
        if (insert) return rows ? s->insertRows(sh, r.row1, r.row2 - r.row1 + 1) : s->insertColumns(sh, r.col1, r.col2 - r.col1 + 1);
        return rows ? s->deleteRows(sh, r.row1, r.row2 - r.row1 + 1) : s->deleteColumns(sh, r.col1, r.col2 - r.col1 + 1);
    });
    res.title = insert ? QCoreApplication::translate("jp::CrunchWindow", "Insert") : QCoreApplication::translate("jp::CrunchWindow", "Delete");
    return res;
}

// Fit: the columns (rows) of the selection each get the size that holds what is in them (one that holds nothing keeps its size).
SheetCommands::Result SheetCommands::fit(bool column)
{
    Result res;
    res.title = column ? QCoreApplication::translate("jp::CrunchWindow", "Column Width") : QCoreApplication::translate("jp::CrunchWindow", "Row Height");
    quint32 first = 0, last = 0;
    selectedLines(column, &first, &last);
    const grid::GridSheet &gs = m_ctl->view()->sheet();
    const int mdw = gs.looks().maxDigitWidth();
    // (one walk over the cells of the selection: the work is what the used part holds, however many columns or rows the selection reaches; one that already has the size it needs is left as it is)
    std::vector<std::pair<quint32, double>> sizes;
    for (const auto &[i, size] : column ? gs.fitWidths(first, last) : gs.fitHeights(first, last)) {
        const int have = column ? gs.layout().cols.size(i) : gs.layout().rows.size(i);
        if (have != (column ? grid::GridSheet::columnPixels(size, mdw) : grid::GridSheet::rowPixels(size))) sizes.push_back({i, size});
    }
    if (sizes.empty()) return res;
    res.done = true;
    res.outcome = column ? session()->fitColumns(sheet(), sizes) : session()->fitRows(sheet(), sizes);
    return res;
}

SheetCommands::Result SheetCommands::hide(bool column, bool hidden)
{
    quint32 first = 0, last = 0;
    selectedLines(column, &first, &last);
    if (!hidden) {
        // the hidden ones around the selection show too: the unhiding is for what the selection covers and one more at each end
        if (first > 0) --first;
        if (last + 1 < (column ? jp::office::sheet::kMaxColumns : jp::office::sheet::kMaxRows)) ++last;
    }
    EditSession::SizeChange by;
    by.setHidden = true;
    by.hidden = hidden;
    Result res;
    res.done = true;
    res.title = column ? QCoreApplication::translate("jp::CrunchWindow", "Columns") : QCoreApplication::translate("jp::CrunchWindow", "Rows");
    res.outcome = column ? session()->resizeColumns(sheet(), first, last, by, hidden ? QCoreApplication::translate("jp::CrunchWindow", "Hiding columns") : QCoreApplication::translate("jp::CrunchWindow", "Unhiding columns"))
                         : session()->resizeRows(sheet(), first, last, by, hidden ? QCoreApplication::translate("jp::CrunchWindow", "Hiding rows") : QCoreApplication::translate("jp::CrunchWindow", "Unhiding rows"));
    return res;
}

// ---------------------------------------------------------------- fill, clear, sheets

// Ctrl+D, Ctrl+R, and Fill's menu: the cells of the selection are filled from the first row (column) of it, or the last for up (left); a single row (column) is filled from the cell above
// it (left of it, below it, right of it). A copy, not a series.
SheetCommands::Result SheetCommands::fill(EditSession::FillDirection direction)
{
    using Dir = EditSession::FillDirection;
    Result res;
    const grid::GridRange r = m_ctl->view()->selection().range;
    const bool vertical = direction == Dir::Down || direction == Dir::Up;
    const bool forward = direction == Dir::Down || direction == Dir::Right;
    CellRange source;
    source.valid = true;
    qint64 count = 0;
    if (vertical) {
        source.col1 = quint32(r.col1);
        source.col2 = quint32(r.col2);
        if (r.rows() > 1) {
            source.row1 = source.row2 = quint32(forward ? r.row1 : r.row2);
            count = r.rows() - 1;
        } else {
            const qint64 from = forward ? r.row1 - 1 : r.row1 + 1;
            if (from < 0 || from >= qint64(jp::calc::kGridRows)) return res;
            source.row1 = source.row2 = quint32(from);
            count = 1;
        }
    } else {
        source.row1 = quint32(r.row1);
        source.row2 = quint32(r.row2);
        if (r.cols() > 1) {
            source.col1 = source.col2 = quint32(forward ? r.col1 : r.col2);
            count = r.cols() - 1;
        } else {
            const qint64 from = forward ? r.col1 - 1 : r.col1 + 1;
            if (from < 0 || from >= qint64(jp::calc::kGridCols)) return res;
            source.col1 = source.col2 = quint32(from);
            count = 1;
        }
    }
    res.done = true;
    res.title = QCoreApplication::translate("jp::CrunchWindow", "Fill");
    EditSession::FillOptions options;
    options.kind = EditSession::FillKind::Copy;
    res.outcome = session()->fill(sheet(), source, direction, quint32(std::min<qint64>(count, 0x7FFFFFFF)), options);
    return res;
}

SheetCommands::Result SheetCommands::clear(int what)
{
    Result res;
    res.done = true;
    res.title = QCoreApplication::translate("jp::CrunchWindow", "Clear");
    if (what == 0) res.outcome = session()->clearAll(sheet(), selectedRange());
    else if (what == 1) res.outcome = session()->clearFormats(sheet(), selectedRange());
    else res.outcome = m_ctl->clearBlock(sheet());
    return res;
}

SheetCommands::Result SheetCommands::insertSheet(bool atEnd)
{
    Result res;
    res.done = true;
    res.title = QCoreApplication::translate("jp::CrunchWindow", "Insert Sheet");
    res.outcome = session()->insertSheet(atEnd ? -1 : sheet(), QString(), &res.made);
    return res;
}

SheetCommands::Result SheetCommands::undoRedo(bool redo)
{
    Result res;
    res.done = m_ctl->undoRedo(redo);
    return res;
}

SheetCommands::Result SheetCommands::selectAll()
{
    m_ctl->view()->selectAll();
    Result res;
    res.done = true;
    return res;
}

// ---------------------------------------------------------------- the format of the cells

SheetCommands::Look SheetCommands::lookOfActiveCell() const
{
    Look v;
    const std::shared_ptr<LoadedBook> &loaded = m_ctl->loaded();
    if (!loaded || !loaded->book || !m_ctl->view()) return v;
    const Styles &st = loaded->book->styles();
    const grid::Selection &sel = m_ctl->view()->selection();
    const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
    const grid::GridSheet &gs = m_ctl->view()->sheet();
    const quint32 xf = gs.styleOf(row, col, gs.cellAt(row, col));
    const CellFormat f = xf < quint32(st.formats.size()) ? st.formats[int(xf)] : CellFormat();
    const FontSpec &font = st.font(f.font);
    v.fontSize = font.size;
    v.bold = font.bold;
    v.italic = font.italic;
    v.strike = font.strike;
    v.underline = font.underline;
    v.horizontal = f.horizontal;
    v.vertical = f.vertical;
    v.wrap = f.wrap;
    v.indent = f.indent;
    v.merged = gs.layout().merges.count() > 0 && gs.layout().merges.at(row, col) >= 0;
    v.numberFormat = session() ? session()->formatCodeOf(sheet(), row, col) : QStringLiteral("General");
    return v;
}

std::optional<SheetCommands::FormatPlan> SheetCommands::formatPlan(const QString &id) const
{
    const Look v = lookOfActiveCell();
    FormatPlan p;
    FormatChange &c = p.change;
    QString &text = p.text;
    const QLocale locale = session() ? session()->locale() : jp::systemLocale().locale;
    auto number = [&](const QString &code) {
        c.numberFormat = code;
        text = QCoreApplication::translate("jp::CrunchWindow", "Number Format");
    };
    if (id == QLatin1String("fmt.bold")) {
        c.bold = !v.bold;
        text = QCoreApplication::translate("jp::CrunchWindow", "Bold");
    } else if (id == QLatin1String("fmt.italic")) {
        c.italic = !v.italic;
        text = QCoreApplication::translate("jp::CrunchWindow", "Italic");
    } else if (id == QLatin1String("fmt.underline") || id == QLatin1String("fmt.underline.single")) {
        c.underline = (v.underline == Underline::Single || v.underline == Underline::SingleAccounting) ? Underline::None : Underline::Single;
        text = QCoreApplication::translate("jp::CrunchWindow", "Underline");
    } else if (id == QLatin1String("fmt.underline.double")) {
        c.underline = (v.underline == Underline::Double || v.underline == Underline::DoubleAccounting) ? Underline::None : Underline::Double;
        text = QCoreApplication::translate("jp::CrunchWindow", "Double Underline");
    } else if (id == QLatin1String("fmt.strike")) {
        c.strike = !v.strike;
        text = QCoreApplication::translate("jp::CrunchWindow", "Strikethrough");
    } else if (id == QLatin1String("fmt.growFont") || id == QLatin1String("fmt.shrinkFont")) {
        // the next size of the list the size box has (or one point for a size past it)
        double size = v.fontSize;
        if (id == QLatin1String("fmt.growFont")) {
            double next = size + 1;
            for (double s : kSizes)
                if (s > size) {
                    next = s;
                    break;
                }
            size = next;
        } else {
            double next = std::max(1.0, size - 1);
            for (int i = int(sizeof(kSizes) / sizeof(kSizes[0])) - 1; i >= 0; --i)
                if (kSizes[i] < size) {
                    next = kSizes[i];
                    break;
                }
            size = next;
        }
        c.fontSize = size;
        text = QCoreApplication::translate("jp::CrunchWindow", "Font Size");
    } else if (id == QLatin1String("fmt.alignLeft")) {
        c.horizontal = v.horizontal == HAlign::Left ? HAlign::General : HAlign::Left;
        text = QCoreApplication::translate("jp::CrunchWindow", "Alignment");
    } else if (id == QLatin1String("fmt.alignCenter")) {
        c.horizontal = (v.horizontal == HAlign::Center) ? HAlign::General : HAlign::Center;
        text = QCoreApplication::translate("jp::CrunchWindow", "Alignment");
    } else if (id == QLatin1String("fmt.alignRight")) {
        c.horizontal = v.horizontal == HAlign::Right ? HAlign::General : HAlign::Right;
        text = QCoreApplication::translate("jp::CrunchWindow", "Alignment");
    } else if (id == QLatin1String("fmt.alignTop")) {
        c.vertical = v.vertical == VAlign::Top ? VAlign::Bottom : VAlign::Top;
        text = QCoreApplication::translate("jp::CrunchWindow", "Alignment");
    } else if (id == QLatin1String("fmt.alignMiddle")) {
        c.vertical = v.vertical == VAlign::Center ? VAlign::Bottom : VAlign::Center;
        text = QCoreApplication::translate("jp::CrunchWindow", "Alignment");
    } else if (id == QLatin1String("fmt.alignBottom")) {
        c.vertical = VAlign::Bottom;
        text = QCoreApplication::translate("jp::CrunchWindow", "Alignment");
    } else if (id == QLatin1String("fmt.wrap")) {
        c.wrap = !v.wrap;
        if (*c.wrap) c.shrink = false;
        text = QCoreApplication::translate("jp::CrunchWindow", "Wrap Text");
    } else if (id == QLatin1String("fmt.indentInc") || id == QLatin1String("fmt.indentDec")) {
        // a place more or less; text with the general alignment (or centered) is aligned to the left to be indented
        const int delta = id == QLatin1String("fmt.indentInc") ? 1 : -1;
        const int indent = std::max(0, std::min(250, v.indent + delta));
        if (indent == v.indent) return std::nullopt;
        c.indent = indent;
        if (delta > 0 && (v.horizontal == HAlign::General || v.horizontal == HAlign::Center || v.horizontal == HAlign::Fill || v.horizontal == HAlign::Justify || v.horizontal == HAlign::CenterContinuous))
            c.horizontal = HAlign::Left;
        if (indent == 0 && v.horizontal == HAlign::Left) c.horizontal = HAlign::General;
        text = delta > 0 ? QCoreApplication::translate("jp::CrunchWindow", "Increase Indent") : QCoreApplication::translate("jp::CrunchWindow", "Decrease Indent");
    } else if (id.startsWith(QLatin1String("fmt.turn."))) {
        // degrees counterclockwise (-90 to 90), or 1000 for the letters one under another
        const QString kind = id.mid(9);
        const int degrees = kind == QLatin1String("none") ? 0 : kind == QLatin1String("ccw") ? 45 : kind == QLatin1String("cw") ? -45 : kind == QLatin1String("vertical") ? 1000 : kind == QLatin1String("up") ? 90 : kind == QLatin1String("down") ? -90 : 0;
        if (kind != QLatin1String("none") && kind != QLatin1String("ccw") && kind != QLatin1String("cw") && kind != QLatin1String("vertical") && kind != QLatin1String("up") && kind != QLatin1String("down")) return std::nullopt;
        c.rotation = degrees == 1000 ? 255 : degrees >= 0 ? degrees : 90 - degrees;
        text = QCoreApplication::translate("jp::CrunchWindow", "Orientation");
    } else if (id == QLatin1String("fmt.numberGeneral")) {
        number(QStringLiteral("General"));
    } else if (id == QLatin1String("fmt.currency")) {
        number(jp::crunch::currencyCode(locale));
    } else if (id == QLatin1String("fmt.percent")) {
        number(v.numberFormat == jp::crunch::percentCode() ? QStringLiteral("General") : jp::crunch::percentCode());
    } else if (id == QLatin1String("fmt.comma")) {
        number(jp::crunch::commaCode());
    } else if (id.startsWith(QLatin1String("fmt.accounting."))) {
        const QString which = id.mid(15);
        const Money *money = nullptr;
        for (const Money &m : kMoneys)
            if (which == QLatin1String(m.id)) money = &m;
        if (!money) return std::nullopt;
        NumberOptions o;
        o.decimals = money->decimals;
        o.thousands = true;
        o.symbol = QString::fromUtf8(money->symbol);
        o.symbolFirst = money->first;
        number(jp::crunch::codeFor(NumberCategory::Accounting, o));
    } else if (id == QLatin1String("fmt.decimalInc") || id == QLatin1String("fmt.decimalDec")) {
        const int delta = id == QLatin1String("fmt.decimalInc") ? 1 : -1;
        const QString now = jp::crunch::withDecimals(v.numberFormat, delta);
        if (now == v.numberFormat) return std::nullopt;
        c.numberFormat = now;
        text = delta > 0 ? QCoreApplication::translate("jp::CrunchWindow", "Increase Decimal") : QCoreApplication::translate("jp::CrunchWindow", "Decrease Decimal");
    } else {
        return std::nullopt;
    }
    return p;
}

SheetCommands::Result SheetCommands::plan(const QString &id)
{
    Result res;
    const std::optional<FormatPlan> p = formatPlan(id);
    if (!p) return res;
    return formatCells(*p);
}

SheetCommands::Result SheetCommands::formatCells(const FormatPlan &change)
{
    Result res;
    res.done = true;
    res.title = QCoreApplication::translate("jp::CrunchWindow", "Format Cells");
    const int before = session()->undoStack()->index();
    const CellRange range = selectedRange();
    res.outcome = session()->formatCells(sheet(), range, change.change, change.text);
    // A number format can make the numbers longer: a column that was never sized widens to show them, in the step of the format (when the format made a step: otherwise the last step is another's).
    if (res.outcome.ok && change.change.numberFormat && session()->undoStack()->index() > before) m_ctl->widenForCells(sheet(), range);
    return res;
}

SheetCommands::Result SheetCommands::merge(MergeKind kind)
{
    Result res;
    res.done = true;
    res.title = QCoreApplication::translate("jp::CrunchWindow", "Merge Cells");
    const CellRange range = selectedRange();
    if (kind == MergeKind::MergeAndCenter && lookOfActiveCell().merged) kind = MergeKind::Unmerge;   // (the button turns off what it did)
    res.outcome = session()->mergeCells(sheet(), range, kind, false);
    if (!res.outcome.ok && res.outcome.confirm) {
        if (!m_asker) {
            // (a host with no question to ask: the merge is refused, and the sentence says what to do instead)
            res.outcome.confirm = false;
            res.outcome.problem = QCoreApplication::translate("jp::crunch::SheetCommands", "Merging these cells keeps only the top-left cell's contents. Clear the other cells first, and then merge them.");
            return res;
        }
        if (!m_asker(res.title, res.outcome.problem)) {
            res.outcome.problem.clear();   // (the answer was no: nothing is done, and nothing is said)
            return res;
        }
        res.outcome = session()->mergeCells(sheet(), range, kind, true);
    }
    return res;
}

// A border command: its edges and the line they are drawn with (the line given; thick or double where the command says); `kind` is the place in the order of the Borders menu.
SheetCommands::Result SheetCommands::borders(int kind, BorderStyle style, const ColorSpec &color)
{
    Result res;
    if (kind < 0 || kind >= kBorderCommands) return res;
    using E = EditSession;
    BorderSide line;
    line.style = style;
    line.color = color;
    BorderSide thick = line, dbl = line, none;
    thick.style = BorderStyle::Thick;
    dbl.style = BorderStyle::Double;
    const int outside = E::EdgeLeft | E::EdgeRight | E::EdgeTop | E::EdgeBottom;
    struct Op {
        int edges;
        BorderSide side;
    };
    QVector<Op> ops;
    switch (kind) {
    case 0: ops = {{E::EdgeBottom, line}}; break;
    case 1: ops = {{E::EdgeTop, line}}; break;
    case 2: ops = {{E::EdgeLeft, line}}; break;
    case 3: ops = {{E::EdgeRight, line}}; break;
    case 4: ops = {{outside | E::EdgeInsideHorizontal | E::EdgeInsideVertical | E::EdgeDiagonalUp | E::EdgeDiagonalDown, none}}; break;
    case 5: ops = {{outside | E::EdgeInsideHorizontal | E::EdgeInsideVertical, line}}; break;
    case 6: ops = {{outside, line}}; break;
    case 7: ops = {{outside, thick}}; break;
    case 8: ops = {{E::EdgeBottom, dbl}}; break;
    case 9: ops = {{E::EdgeBottom, thick}}; break;
    case 10: ops = {{E::EdgeTop | E::EdgeBottom, line}}; break;
    case 11: ops = {{E::EdgeTop, line}, {E::EdgeBottom, thick}}; break;
    case 12: ops = {{E::EdgeTop, line}, {E::EdgeBottom, dbl}}; break;
    case 13: ops = {{E::EdgeInsideHorizontal, line}}; break;
    case 14: ops = {{E::EdgeInsideVertical, line}}; break;
    case 15: ops = {{E::EdgeInsideHorizontal | E::EdgeInsideVertical, line}}; break;
    }
    m_lastBorder = kind;
    res.done = true;
    res.title = QCoreApplication::translate("jp::CrunchWindow", "Borders");
    const CellRange range = selectedRange();
    QUndoStack *u = session()->undoStack();
    const QString text = kind == 4 ? QCoreApplication::translate("jp::CrunchWindow", "Remove Borders") : QCoreApplication::translate("jp::CrunchWindow", "Borders");
    if (ops.size() > 1) u->beginMacro(text);
    for (const Op &op : ops) {
        res.outcome = session()->setBorders(sheet(), range, op.edges, op.side, text);
        if (!res.outcome.ok) break;
    }
    if (ops.size() > 1) u->endMacro();
    if (!res.outcome.ok && ops.size() > 1 && m_ctl->takesBatches() && u->index() > 0) {
        // (a hosted pane leaves nothing of a refused command: the macro, with what part of it was done, is taken back and dropped from the stack)
        const_cast<QUndoCommand *>(u->command(u->index() - 1))->setObsolete(true);
        u->undo();
    }
    return res;
}

} // namespace jp::crunch
