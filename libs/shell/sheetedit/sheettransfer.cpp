// A sheet copied to ANOTHER workbook: the first workbook's session takes a snapshot of the sheet (plain data), and the second's puts it in as a new sheet, in one step of Undo. The two
// stores are never touched together: the snapshot is made with the first held back (and let go of), and the new sheet is made with the second held back. The formulas of the copy that read
// other sheets of the first workbook become links to its file (read by the links' own thread, as any link is); those that read the copied sheet itself stay on it.
#include "sheetedit/editsession.h"

#include "core/syslocale.h"
#include "sheetedit/formatfind.h"
#include "sheet/externalbooks.h"
#include "sheet/namerefs.h"
#include "sheet/refshift.h"
#include "sheet/structref.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

#include <set>
#include <unordered_set>

#include <algorithm>
#include <atomic>
#include <limits>
#include <unordered_map>

namespace jp::crunch {

using namespace jp::office::sheet;
using jp::calc::Value;

namespace {

std::atomic<qint64> g_transferCap{0};

// Whether a formula that refers to the columns of tables (Sales[Amount]) or to a spilled range (A1#) names only tables of `own` (lower case): no spilled range, and each name in front of a bracket is one.
bool namesOnlyTables(const QString &formula, const QSet<QString> &own)
{
    static const QRegularExpression spill(QStringLiteral("[A-Za-z0-9$]#"));
    static const QRegularExpression named(QStringLiteral("([\\p{L}_\\\\][\\p{L}\\p{N}_.\\\\]*)\\["));
    if (own.isEmpty() || formula.contains(spill)) return false;
    bool any = false;
    for (auto it = named.globalMatch(formula); it.hasNext();) {
        any = true;
        if (!own.contains(it.next().captured(1).toCaseFolded())) return false;
    }
    return any;
}

qint64 transferCap() { return g_transferCap.load() > 0 ? g_transferCap.load() : kMaxCellsPerEdit; }

quint64 placeOf(quint32 row, quint32 col) { return (quint64(row) << 32) | col; }

// A list joined with the forms of this program ("A and B", "A, B, and C"), not the system's, which may leave out the last comma.
QString joinedList(const QStringList &items)
{
    if (items.isEmpty()) return QString();
    if (items.size() == 1) return items.first();
    if (items.size() == 2) return QCoreApplication::translate("jp::crunch::EditSession", "%1 and %2").arg(items[0], items[1]);
    QString head = items.first();
    for (int i = 1; i < items.size() - 1; ++i) head = QCoreApplication::translate("jp::crunch::EditSession", "%1, %2", "the first items of a list of three or more").arg(head, items[i]);
    return QCoreApplication::translate("jp::crunch::EditSession", "%1, and %2", "the last item of a list of three or more").arg(head, items.last());
}

bool linkable(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QLatin1String("xlsx") || suffix == QLatin1String("xlsm") || suffix == QLatin1String("xltx") || suffix == QLatin1String("xltm");
}

// Whether a formula of a rule, a validation, a name, or a link reads anything that stays behind: another sheet, another workbook, a table, a block of sheets, or a name of the first workbook.
bool readsOutside(const QString &formula, const QString &own, const QSet<QString> &names, const QHash<QString, QString> &mates)
{
    if (formula.isEmpty()) return false;
    if (formula.contains(QLatin1Char('['))) return true;
    SheetLinkFacts facts;
    linkSheetsInFormula(formula, own, own, 1, &facts, jp::calc::ParseLimits(), &mates);
    if (facts.threeD || facts.readsOthers || facts.readsLinks || facts.unreadable) return true;
    if (names.isEmpty()) return false;
    static const QRegularExpression word(QStringLiteral("[\\p{L}_\\\\][\\p{L}\\p{N}_.\\\\]*"));
    for (auto it = word.globalMatch(formula); it.hasNext();) {
        const QString w = it.next().captured(0);
        if (names.contains(w.toCaseFolded()) && formulaUsesName(formula, w)) return true;
    }
    return false;
}

void resolveColor(const Styles &source, ColorSpec &c)
{
    if (c.kind == ColorSpec::Kind::Theme || c.kind == ColorSpec::Kind::Indexed) c = ColorSpec::fromRgb(source.resolve(c, 0));
}

DifferentialFormat resolvedDxf(const Styles &source, DifferentialFormat d)
{
    resolveColor(source, d.fontColor);
    resolveColor(source, d.fill.fg);
    resolveColor(source, d.fill.bg);
    for (GradientStop &g : d.fill.stops) resolveColor(source, g.color);
    for (BorderSide *side : {&d.border.left, &d.border.right, &d.border.top, &d.border.bottom, &d.border.diagonal}) resolveColor(source, side->color);
    return d;
}

CondRule resolvedRule(const Styles &source, CondRule r)
{
    for (ColorSpec &c : r.colors) resolveColor(source, c);
    for (ColorSpec *c : {&r.negativeColor, &r.borderColor, &r.negativeBorderColor, &r.axisColor}) resolveColor(source, *c);
    return r;
}

// The runs of a cell's text with only the fonts they name (renumbered), and the same with the colors of those fonts given as the colors they show.
void carryRuns(const Styles &styles, const RichText &in, RichText *plain, RichText *resolved)
{
    QHash<quint32, quint32> renumbered;
    plain->text = in.text;
    for (RichRun r : in.runs) {
        if (r.font != RichRun::kCellFont) {
            if (r.font >= quint32(in.fonts.size())) {
                r.font = RichRun::kCellFont;
            } else {
                auto found = renumbered.constFind(r.font);
                if (found == renumbered.constEnd()) found = renumbered.insert(r.font, quint32(plain->fonts.size()));
                if (found.value() == quint32(plain->fonts.size())) plain->fonts.push_back(in.fonts[int(r.font)]);
                r.font = found.value();
            }
        }
        plain->runs.push_back(r);
    }
    *resolved = *plain;
    for (FontSpec &f : resolved->fonts) resolveColor(styles, f.color);
}

// A reason that ends a sentence, as it reads inside parentheses (no full stop before the closing one).
QString inParentheses(QString why)
{
    while (why.endsWith(QLatin1Char('.'))) why.chop(1);
    return why;
}

} // namespace

// The parts of a sheet's snapshot that go on a sheet as steps of their own, one function each so that a copy inside the workbook puts them in as a copy to another workbook does. `own` turns a
// formula of the first sheet into the one for the new sheet; what could not be put in is added to `notPut`, in words.
void EditSession::putSparks(QVector<SparklineGroup> groups, int sheet, const std::function<QString(const QString &)> &own, const QString &text, QStringList *notPut)
{
    if (groups.isEmpty()) return;
    for (SparklineGroup &g : groups) {
        g.dateRange = own(g.dateRange);
        for (Sparkline &sp : g.sparklines) sp.source = own(sp.source);
    }
    const Outcome done = setSparklines(sheet, groups, text);
    if (!done.ok) *notPut << tr("sparklines (%1)").arg(inParentheses(done.problem));
}

void EditSession::putNotesAndLinks(const SheetExport &data, int sheet, const std::function<QString(const QString &)> &own, const QString &text, QStringList *notPut)
{
    if (data.notes.empty() && data.links.empty()) return;
    QString noteWhy;
    if (!canEditNotes(sheet, &noteWhy)) {
        *notPut << tr("notes and links (%1)").arg(inParentheses(noteWhy));
        return;
    }
    SideEdit side;
    side.sheet = sheet;
    for (const auto &[place, note] : data.notes) {
        SideEdit::Note n;
        n.row = quint32(place >> 32);
        n.col = quint32(place & 0xFFFFFFFFu);
        n.after = note;
        side.notes.push_back(std::move(n));
    }
    for (const LinkSpec &l : data.links) {
        LinkSpec c = l;
        if (!c.location.isEmpty()) c.location = own(c.location);
        side.linksAdded.push_back(std::move(c));
    }
    Step notesStep;
    notesStep.sides.push_back(std::move(side));
    pushNoGrowth(std::move(notesStep), text);
}

void EditSession::putOwnNames(const SheetExport &data, int sheet, const std::function<QString(const QString &)> &own, QStringList *notPut)
{
    for (const SheetExport::OwnName &n : data.ownNames) {
        NameDraft d;
        d.name = n.name;
        d.scope = sheet;
        d.text = QLatin1Char('=') + formulaToLocale(own(n.text), formulaLocale());
        d.comment = n.comment;
        d.hidden = n.hidden;
        const Outcome done = defineName(d);
        if (!done.ok) *notPut << tr("the name %1 (%2)").arg(n.name, inParentheses(done.problem));
    }
}

QStringList EditSession::putExtrasOfCopy(const SheetExport &data, int sheet, const QString &name, bool sparklines)
{
    QStringList notPut;
    auto own = [&](const QString &formula) { return formula.isEmpty() ? formula : jp::office::sheet::renameSheetInFormula(formula, data.sheetName, name); };
    const QString text = tr("Copy Sheet");
    putNotesAndLinks(data, sheet, own, text, &notPut);
    putOwnNames(data, sheet, [&](const QString &f) { return f.isEmpty() ? f : jp::office::sheet::renameSheetInFormula(f, data.sheetName, name, nullptr, true); }, &notPut);
    if (sparklines) putSparks(m_book->calc->sheet(sheet).sparklineGroups, sheet, own, text, &notPut);   // (the copy holds the first sheet's groups already, those that read other sheets too)
    return notPut;
}

void EditSession::setTransferCapForTest(qint64 cells) { g_transferCap.store(cells); }

EditSession::SheetExport EditSession::exportSheet(int sheet, const QString &filePath, const QStringList &drawn, const QStringList &together, bool extrasOnly) const
{
    SheetExport out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    if (!m_book || !m_book->book || !m_book->calc) return refuse(tr("The workbook is still being opened. It can be copied from when it is open."));
    QString why;
    if (!canEditSheet(sheet, &why)) return refuse(why);
    const Workbook &book = *m_book->book;
    const Calculation *calc = m_book->calc.get();
    const Styles &styles = book.styles();
    out.sheetName = book.info().sheets[sheet].name;
    out.together = together;
    // (the sheets that travel with this one: a reference to them is a reference to their copies, so it is no link and no reason to keep the file)
    QHash<QString, QString> mates;
    for (const QString &mate : together)
        if (mate.compare(out.sheetName, Qt::CaseInsensitive) != 0) mates.insert(mate.toCaseFolded(), mate);
    out.bookPath = filePath;
    out.bookName = filePath.isEmpty() ? QString() : QFileInfo(filePath).fileName();
    out.themeKey = themeKeyOf(styles);
    out.date1904 = book.info().dateSystem == DateSystem::Date1904;
    out.bookChanged = isModified();
    // the tables on the sheet come with it (their parts and ids are made in the other workbook); a formula that names one of them follows its new name there, and one that names the table of another
    // sheet comes as the value it shows
    QSet<QString> ownTables;
    for (const Table &t : book.tables())
        if (t.sheet == sheet) {
            Table c = t;
            c.part.clear();
            c.copyOfPart.clear();
            c.fileSignature.clear();
            c.sheet = -1;
            // (written in the other workbook from the model, as a table made there is: what the file had of its own is not carried)
            c.fileRow1 = c.fileCol1 = c.fileRow2 = c.fileCol2 = 0;
            c.fileTotalsRows = 0;
            c.fileColumns.clear();
            for (TableColumnInfo &ci : c.info) ci.src = -1;
            ownTables.insert(t.name.toCaseFolded());
            out.tables.push_back(std::move(c));
        }
    const std::shared_ptr<void> held = holdForReads();   // (the nodes of the cells are read: a result a formula keeps)
    const Sheet &s = calc->sheet(sheet);
    const qint64 cap = transferCap();
    if (s.merges.size() > cap) return refuse(tr("This sheet has more merged cells than JeffCrunch copies to another workbook at once."));
    std::unordered_map<quint32, qint32> lookOf;
    auto lookFor = [&](quint32 xf) -> qint32 {
        if (xf == 0) return -1;
        const auto found = lookOf.find(xf);
        if (found != lookOf.end()) return found->second;
        FormatChange look = fullFormatChange(styles, xf);
        look.namedStyle.reset();   // (the look is carried, not the style it follows: that one is the other workbook's)
        const BorderSpec &border = styles.border(styles.format(xf).border);
        look.diagonalUp = border.diagonalUp;   // (which way a diagonal line runs is part of the border)
        look.diagonalDown = border.diagonalDown;
        out.resolvedLooks.push_back(withColorsResolved(styles, look));
        out.looks.push_back(std::move(look));
        return lookOf[xf] = qint32(out.looks.size() - 1);
    };
    QSet<QString> names;
    for (const DefinedName &n : book.info().definedNames) names.insert(n.name.toCaseFolded());
    bool followsStyle = false;
    bool kindNames = false, kindTables = false, kindLinks = false, kindArrays = false, kindHidden = false, kindUnreadable = false;
    qint64 visited = 0;
    bool tooMany = false;
    std::unordered_set<quint64> taken;
    std::vector<std::pair<quint32, quint32>> spillers;
    // One cell of the sheet as the snapshot holds it: `member` is a cell a spill fills, which comes as the value it shows.
    auto take = [&](quint32 row, quint32 col, bool member) {
        TransferCell tc;
        tc.row = row;
        tc.col = col;
        tc.content = calc->content(sheet, row, col);
        if (member) tc.content.exists = true;
        if (!tc.content.exists) return true;
        taken.insert(placeOf(row, col));
        tc.shown = valueAt(sheet, row, col);
        Calculation::CellContent &c = tc.content;
        const bool arrayPart = !c.editable || c.arrayRange.valid || c.dataTable;
        if (c.isFormula && c.dynamic) spillers.emplace_back(row, col);
        if (member || c.spilled) {
            tc.freeze = true;
            kindArrays = true;
        } else if (c.isFormula && formulaHidden(sheet, c.style)) {
            kindHidden = true;
            tc.freeze = true;
        } else if (arrayPart || (c.isFormula && c.dynamic)) {
            tc.freeze = c.isFormula || !c.editable;
            kindArrays = kindArrays || tc.freeze;
        }
        if (c.isFormula && !tc.freeze) {
            // (the formula is read, not searched: a "[" in a text in quotes is no table and no other workbook)
            jp::calc::ParseOptions po;
            po.row = row;
            po.col = col;
            const jp::calc::ParseResult parsed = jp::calc::parseFormula(c.formula, po);
            if (!parsed.ok()) {
                tc.freeze = kindUnreadable = true;
            } else if (parsed.program->external) {
                tc.freeze = kindLinks = true;   // (a link to a third workbook: its value comes, the link does not yet)
            } else if (parsed.program->structured && !namesOnlyTables(c.formula, ownTables)) {
                tc.freeze = kindTables = true;
            } else if (!names.isEmpty()) {
                // (each word of the formula is looked up among the names: the work is the formula's length, not the number of names)
                static const QRegularExpression word(QStringLiteral("[\\p{L}_\\\\][\\p{L}\\p{N}_.\\\\]*"));
                for (auto it = word.globalMatch(c.formula); !tc.freeze && it.hasNext();) {
                    const QString w = it.next().captured(0);
                    tc.freeze = names.contains(w.toCaseFolded()) && formulaUsesName(c.formula, w);
                }
                kindNames = kindNames || tc.freeze;
            }
            if (!tc.freeze) {
                SheetLinkFacts facts;
                linkSheetsInFormula(c.formula, out.sheetName, out.sheetName, 1, &facts, jp::calc::ParseLimits(), &mates);
                if (facts.threeD) {
                    out.ok = false;
                    out.problem = tr("A formula of this sheet adds up a block of sheets (such as Sheet1:Sheet3). JeffCrunch does not yet copy such a sheet to another workbook.");
                    return false;
                }
                tc.link = facts.readsOthers;
                out.readsOtherSheets = out.readsOtherSheets || facts.readsOthers;
                for (const QString &name : facts.sheets)
                    if (!out.linkedSheets.contains(name, Qt::CaseInsensitive)) out.linkedSheets << name;
            }
        }
        if (tc.freeze) {
            c.isFormula = false;
            c.dynamic = false;
            c.formula.clear();
            c.value = tc.shown;
            c.arrayRange = CellRange();
            c.dataTable = false;
            c.hasStored = false;
            c.spilled = false;
            c.editable = true;
            ++out.frozen;
        }
        if (!tc.freeze && !c.isFormula && c.value.isText()) {
            // (formatting inside the text: carried with the cell)
            if (const std::optional<RichText> runs = richOf(sheet, row, col); runs && !runs->isEmpty()) {
                RichText plain, resolved;
                carryRuns(styles, *runs, &plain, &resolved);
                if (resolved.fonts != plain.fonts) tc.richResolved = std::move(resolved);
                tc.rich = std::move(plain);
            }
        }
        c.hasHeld = false;
        c.copied = false;
        c.sharedString = -1;
        if (c.style != 0 && styles.format(c.style).xfId != 0) followsStyle = true;
        tc.look = lookFor(c.style);
        out.cells.push_back(std::move(tc));
        return true;
    };
    // (the cells that hold something are counted, not the rows and columns they reach: a sheet with one far cell is one cell)
    if (!extrasOnly && s.extentRows > 0 && s.extentCols > 0)
        s.cells.forEachInRange(0, 0, s.extentRows - 1, s.extentCols - 1, [&](quint32 row, quint32 col, const Cell &) {
            if (++visited > cap) {
                tooMany = true;
                return false;
            }
            return take(row, col, false);
        });
    // the cells a spill fills (held apart from the store when the workbook keeps them as blocks): each comes as the value it shows
    for (size_t i = 0; i < spillers.size() && out.ok && !tooMany; ++i) {
        const CellRange block = calc->spillBlock(sheet, spillers[i].first, spillers[i].second);
        if (!block.valid) continue;
        if (visited + qint64(block.row2 - block.row1 + 1) * qint64(block.col2 - block.col1 + 1) > cap + 1) {
            tooMany = true;
            break;
        }
        for (quint32 r = block.row1; r <= block.row2 && out.ok; ++r)
            for (quint32 c = block.col1; c <= block.col2 && out.ok; ++c) {
                if (taken.count(placeOf(r, c))) continue;
                ++visited;
                take(r, c, true);
            }
    }
    if (!out.ok) return out;
    if (tooMany) return refuse(tr("This sheet has more cells than JeffCrunch copies to another workbook at once (%1). Copy part of it with Copy and Paste.").arg(jp::systemLocale().toString(cap)));
    // with changes not saved, the link's cache holds what the other sheets show now: those values are taken here, where the workbook is held
    if (out.bookChanged && out.readsOtherSheets) {
        constexpr size_t kMostLinkedCells = 500000;
        for (const QString &name : out.linkedSheets)
            for (int other = 0; other < int(book.info().sheets.size()); ++other) {
                if (other == sheet || book.info().sheets[other].deleted || book.info().sheets[other].name.compare(name, Qt::CaseInsensitive) != 0) continue;
                const Sheet &os = calc->sheet(other);
                if (os.extentRows == 0 || os.extentCols == 0) continue;
                os.cells.forEachInRange(0, 0, os.extentRows - 1, os.extentCols - 1, [&](quint32 row, quint32 col, const Cell &) {
                    if (out.linkedValues.size() >= kMostLinkedCells) return false;
                    const jp::calc::Value v = valueAt(other, row, col);
                    jp::office::sheet::SaveChanges::ExternalCachedCell e;
                    e.sheet = book.info().sheets[other].name;
                    e.row = row;
                    e.col = col;
                    switch (v.kind()) {
                    case jp::calc::Value::Kind::Number: e.number = v.number(); break;
                    case jp::calc::Value::Kind::Bool: e.kind = 'b'; e.number = v.boolean() ? 1 : 0; break;
                    case jp::calc::Value::Kind::Text: e.kind = 's'; e.text = v.text(); break;
                    case jp::calc::Value::Kind::Error: e.kind = 'e'; e.text = jp::calc::errorKindText(v.errorKind()); break;
                    default: return true;
                    }
                    out.linkedValues.push_back(std::move(e));
                    return true;
                });
            }
    }
    out.merges = s.merges;
    out.columns = calc->columnRuns(sheet, 0, kMaxColumns - 1);
    out.rows = calc->rowSpecsIn(sheet, 0, kMaxRows - 1);
    if (qint64(out.rows.size()) > cap) return refuse(tr("This sheet has more rows with a size of their own than JeffCrunch copies to another workbook at once."));
    for (const ColumnSpan &c : out.columns) out.columnLook.push_back(lookFor(c.style));
    for (const RowSpec &r : out.rows) out.rowLook.push_back(r.customFormat ? lookFor(r.style) : -1);
    // how the sheet is shown: the panes and the way it reads are the window's (the session keeps them), the rest is the sheet's; the cell the cursor is on and what is scrolled to are not kept
    out.view = s.view;
    if (sheet >= 0 && sheet < m_pages.sheetCount()) {
        const jp::office::sheet::SheetView &pane = m_pages.pane(sheet);
        out.view.frozen = pane.frozen;
        out.view.frozenRows = pane.frozenRows;
        out.view.frozenCols = pane.frozenCols;
        out.view.split = pane.split;
        out.view.splitX = pane.splitX;
        out.view.splitY = pane.splitY;
        out.view.rightToLeft = pane.rightToLeft;
        out.view.showZeros = pane.showZeros;
        out.view.showGridLines = pane.showGridLines;
        out.view.showHeadings = pane.showHeadings;
        out.view.zoom = m_pages.normalZoom(sheet);
    }
    out.view.kind = jp::office::sheet::SheetView::Kind::Normal;
    out.view.normalZoom = out.view.zoom;
    out.view.tabSelected = false;
    out.view.activeRow = out.view.activeCol = 0;
    out.view.topRow = out.view.leftCol = 0;
    out.view.paneRow = out.view.frozen ? out.view.frozenRows : 0;
    out.view.paneCol = out.view.frozen ? out.view.frozenCols : 0;
    out.format = s.format;
    out.format.summaryEdited = !out.format.summaryBelow || !out.format.summaryRight || out.format.applyStyles;
    // what the copy will not have
    QStringList left = notCopiedKinds(sheet);
    left.removeAll(tr("notes"));   // (carried below: only what could not be is told)
    left.removeAll(tr("pictures and charts"));   // (the window's drawing layer says which of them could not come: `drawn`)
    left.removeAll(tr("names that belong to the sheet alone (a print area, say)"));
    auto add = [&left](const QString &what) {
        if (!left.contains(what)) left << what;
    };
    // (a copy inside the workbook is made whole: what stays behind only when the sheet goes to another workbook is not told for it)
    auto addForAnotherBook = [&](const QString &what) {
        if (!extrasOnly) add(what);
    };
    for (const QString &d : drawn) add(d);
    // sparklines that read only this sheet (and those it goes with) are carried; ignored-error marks and scenarios too, unless a scenario names a number format of this workbook
    left.removeAll(tr("sparklines"));
    {
        bool stays = s.sparklinesLossy || (s.sparklineGroups.isEmpty() && calc->sheet(sheet).notKept.contains(QLatin1String("sparklines"))), far = false;
        auto reads = [&](const QString &ref) {
            if (!ref.contains(QLatin1Char('!'))) return false;
            SheetLinkFacts facts;
            linkSheetsInFormula(ref, out.sheetName, out.sheetName, 1, &facts, jp::calc::ParseLimits(), &mates);
            return facts.readsOthers || facts.threeD || facts.readsLinks || facts.unreadable;
        };
        for (const SparklineGroup &g : s.sparklineGroups) {
            bool outside = reads(g.dateRange);
            for (const Sparkline &sp : g.sparklines) outside = outside || reads(sp.source);
            if (outside) {
                far = true;
                continue;
            }
            SparklineGroup shown = g;
            for (ColorSpec *c : {&shown.series, &shown.negativeColor, &shown.axisColor, &shown.markerColor, &shown.firstColor, &shown.lastColor, &shown.highColor, &shown.lowColor}) resolveColor(styles, *c);
            out.sparks.push_back(g);
            out.sparksResolved.push_back(std::move(shown));
        }
        if (stays) add(tr("sparklines"));
        else if (far) addForAnotherBook(tr("sparklines that read other sheets"));
    }
    out.ignoredErrors = s.ignoredErrors;
    {
        bool custom = false;
        for (const Scenario &sc : s.scenarios.list)
            for (const ScenarioCell &cell : sc.cells) custom = custom || cell.numFmtId >= 164;
        if (custom) addForAnotherBook(tr("scenarios"));
        else out.scenarios = s.scenarios;
    }
    // the rules of conditional formatting that read nothing outside the sheet
    {
        qint64 stayed = 0;
        for (const CondRule &r : calc->sheet(sheet).conditionalFormats) {
            bool outside = readsOutside(r.formula1, out.sheetName, names, mates) || readsOutside(r.formula2, out.sheetName, names, mates);
            for (const CondValue &v : r.values) outside = outside || (v.type == CondValue::Type::Formula && readsOutside(v.value, out.sheetName, names, mates));
            if (outside) {
                ++stayed;
                continue;
            }
            CondRule c = r;
            c.uid = 0;
            c.origPriority = c.replaces = 0;
            c.extId.clear();
            const DifferentialFormat look = condLookOf(c);
            out.condLooks.push_back(look);
            out.condLooksResolved.push_back(resolvedDxf(styles, look));
            out.condRulesResolved.push_back(resolvedRule(styles, c));
            out.condRules.push_back(std::move(c));
        }
        if (stayed > 0) addForAnotherBook(tr("rules of conditional formatting that read other sheets, names, or tables"));
    }
    {
        bool stayed = false;
        for (const Validation &v : s.validations) {
            if (readsOutside(v.formula1, out.sheetName, names, mates) || readsOutside(v.formula2, out.sheetName, names, mates)) stayed = true;
            else out.validations.push_back(v);
        }
        if (stayed) addForAnotherBook(tr("rules for what can be typed that read other sheets, names, or tables"));
    }
    out.protection = s.protection;
    if (s.autoFilter.ref.valid) {
        // (a filter by color or icon names a look of the first workbook: it stays behind, and is told)
        bool plain = true;
        for (const FilterColumn &c : s.autoFilter.columns)
            if (c.kind == FilterColumn::Kind::Color || c.kind == FilterColumn::Kind::Icon || c.dxf >= 0 || c.iconBad) plain = false;
        if (plain) {
            out.filter = s.autoFilter;
            out.hasFilter = true;
        } else {
            addForAnotherBook(tr("filter"));
        }
    }
    {
        bool threads = false;
        for (const auto &[place, note] : m_anchors.notes(sheet)) {
            if (note.threaded) {
                threads = true;
                continue;
            }
            NoteInfo n = note;
            n.shape.clear();
            out.notes.emplace_back(place, std::move(n));
        }
        if (threads) add(tr("conversations of comments"));
        // (a sheet with more notes than JeffCrunch changes holds only the first of them here: the rest stay in the file)
        if (m_anchors.truncated(sheet)) add(tr("notes past the first %1 of the sheet").arg(jp::systemLocale().toString(qint64(jp::office::sheet::kMaxModelNotes))));
    }
    {
        bool stayed = false;
        // (a copy inside the workbook has the sheet's links already: the copy of the sheet is given them with it)
        if (!extrasOnly) {
            for (const LinkSpec &l : m_anchors.links(sheet)) {
                if (l.outside() || (l.location.contains(QLatin1Char('!')) && !readsOutside(l.location, out.sheetName, names, mates))) {
                    LinkSpec c = l;
                    c.relId.clear();
                    out.links.push_back(std::move(c));
                } else {
                    stayed = true;
                }
            }
        }
        if (stayed) addForAnotherBook(tr("links to places in the workbook that point outside the sheet"));
    }
    out.tabColor = s.tabColor;
    out.tabColorResolved = s.tabColor;
    resolveColor(styles, out.tabColorResolved);
    if (sheet >= 0 && sheet < m_pages.sheetCount()) {
        out.page = m_pages.sheet(sheet);
        out.page.background.part.clear();
        out.page.background.rel.clear();
    }
    {
        bool stayed = false;
        for (int id = 0; id < m_nameTable.slots(); ++id) {
            const NameEntry &e = m_nameTable.at(id);
            if (!e.alive || e.scope != sheet) continue;
            QString text;
            if (!calc->nameText(e.scope, e.name, &text) || readsOutside(text, out.sheetName, names, mates)) {
                stayed = true;
                continue;
            }
            out.ownNames.push_back({e.name, text, e.comment, e.hidden});
        }
        if (stayed) add(tr("names that belong to the sheet alone and read other sheets or names"));
    }
    if (followsStyle) addForAnotherBook(tr("names of the cell styles: the cells look the same"));
    out.notCopied = left;
    // the kinds of cell that come as values, from a fixed list in a fixed order
    if (kindNames) out.frozenKinds << tr("use names of the other workbook");
    if (kindTables) out.frozenKinds << tr("use tables or spilled ranges");
    if (kindLinks) out.frozenKinds << tr("read cells of a third workbook");
    if (kindArrays) out.frozenKinds << tr("are part of an array or a spill");
    if (kindHidden) out.frozenKinds << tr("have formulas that protection hides");
    if (kindUnreadable) out.frozenKinds << tr("have formulas JeffCrunch could not read");
    return out;
}

QStringList EditSession::transferRefusals(const SheetExport &data) const
{
    QStringList out;
    QString why;
    if ((!data.notes.empty() || !data.links.empty()) && !bookTakesNotes(&why)) out << tr("notes and links (%1)").arg(inParentheses(why));
    if (!data.condRules.isEmpty())
        if (const QString converted = condConvertedRefusal(); !converted.isEmpty()) out << tr("conditional formats (%1)").arg(inParentheses(converted));
    return out;
}

// The same refusals as lines of the list that says what will be lost: the kind, and what to do or why.
QStringList EditSession::transferRefusalLines(const SheetExport &data) const
{
    QStringList out;
    QString why;
    if ((!data.notes.empty() || !data.links.empty()) && !bookTakesNotes(&why)) out << tr("Notes and links: a workbook opened from this kind of file can't hold them.");
    if (!data.condRules.isEmpty() && !condConvertedRefusal().isEmpty()) out << tr("Conditional formats: save that workbook as an .xlsx workbook first to keep them.");
    return out;
}

EditSession::Outcome EditSession::checkImport(const SheetExport &data, bool move) const
{
    if (!data.ok) {
        Outcome out;
        out.ok = false;
        out.problem = data.problem;
        return out;
    }
    QString why;
    auto refuse = [&](const QString &text) {
        Outcome out;
        out.ok = false;
        out.problem = text;
        return out;
    };
    if (!m_book || !m_book->book || !m_book->calc) return refuse(tr("The workbook is still being opened. It can be changed when it is open."));
    if (!const_cast<EditSession *>(this)->canChangeSheetList(true, &why)) return refuse(why);
    const Workbook &book = *m_book->book;
    const bool noBase = book.styles().formats.isEmpty() && !book.stylesMissing();   // (a workbook with no styles part is given the plain formats when the first look is put in)
    const bool noRoom = !data.looks.empty() && !book.styles().formats.isEmpty() && !book.formatRoomFor(qint64(data.looks.size()));
    return judgeImport(data, move, book.info().dateSystem == DateSystem::Date1904, noBase, noRoom, transferRefusalLines(data));
}

// The same questions about a new workbook, which has none of these troubles (its dates, its formats, and its kind of file are this program's own): asked before a window is made.
EditSession::Outcome EditSession::checkImportNew(const SheetExport &data, bool move)
{
    if (!data.ok) {
        Outcome out;
        out.ok = false;
        out.problem = data.problem;
        return out;
    }
    return judgeImport(data, move, false, false, false, QStringList());
}

EditSession::Outcome EditSession::judgeImport(const SheetExport &data, bool move, bool date1904, bool noBase, bool noRoom, const QStringList &refusals)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    if (date1904 != data.date1904) return refuse(tr("The two workbooks count dates from different years (1900 and 1904), so a sheet can't be copied between them yet."));
    if (data.readsOtherSheets && (data.bookPath.isEmpty() || !linkable(data.bookPath))) {
        // (a workbook with changes that are not saved is not refused: its links name its file, and the copy shows what the workbook has now)
        const QString what = data.bookName.isEmpty() ? tr("the workbook it comes from") : data.bookName;
        return refuse(tr("Formulas on this sheet read other sheets of %1, so the copy has to keep a link to its file. Save %1 as a file of the .xlsx kind first, and then copy the sheet.").arg(what));
    }
    // room for the looks is asked for before any is added (the worst case: each look is new)
    if (noRoom)
        return refuse(tr("The formats of this sheet (fonts, colors, borders, and so on, %1 in all) do not fit in this workbook, which is close to the most it can hold. Nothing was copied.")
                          .arg(jp::systemLocale().toString(qint64(data.looks.size()))));
    // (a move never loses the look of the cells: where there is nothing to build the formats on, it is refused, and a copy is told)
    if (noBase && move && !data.looks.empty()) return refuse(tr("This workbook has no formats to build on, so the fonts, colors, and borders of the sheet can't come with it. Copy the sheet instead."));
    QStringList said;
    // what can't come, said before anything is done: a copy does not have it, a move loses it
    QStringList left;
    for (const QString &what : data.notCopied) left << QStringLiteral("\u2022 ") + what.left(1).toUpper() + what.mid(1) + QLatin1Char('.');
    for (const QString &line : refusals) left << QStringLiteral("\u2022 ") + line;
    if (!left.isEmpty()) said << (move ? tr("These will be lost:") : tr("These will not be copied:")) + QLatin1Char('\n') + left.join(QLatin1Char('\n'));
    if (data.readsOtherSheets) {
        said << tr("The formulas that read other sheets of %1 become links to its file. The copy shows the values %1 has now.").arg(data.bookName);
        if (data.bookChanged) said << tr("The links read the saved file once they are updated, so save %1 to keep these values.").arg(data.bookName);
    }
    if (noBase && !data.looks.empty()) said << tr("This workbook has no formats to build on, so the copy does not have the fonts, colors, and borders of the sheet.");
    if (data.frozen > 0) {
        const QString kinds = joinedList(data.frozenKinds);
        const int n = int(std::min<qint64>(data.frozen, std::numeric_limits<int>::max()));
        said << (kinds.isEmpty() ? tr("%n cell comes as the value it shows, not as a formula.", nullptr, n)
                                 : tr("%n cell comes as the value it shows, not as a formula: one of those that %1.", nullptr, n).arg(kinds));
    }
    out.problem = said.join(QLatin1Char('\n'));
    return out;
}

EditSession::Outcome EditSession::importSheet(const SheetExport &data, int before, const QString &name, int *made)
{
    QVector<int> places;
    const Outcome out = importSheets({&data}, before, QStringList{name}, &places, false);
    if (made && !places.isEmpty()) *made = places.first();
    return out;
}

EditSession::Outcome EditSession::importSheets(const std::vector<const SheetExport *> &batch, int before, const QStringList &given, QVector<int> *made, bool strict, const QVector<int> &thenDelete, const CarryObjects &carry)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    if (batch.empty()) return out;
    const size_t count = batch.size();
    QString why;
    QStringList notes;   // (what each sheet's check says: told with the result)
    for (const SheetExport *data : batch) {
        const Outcome checked = checkImport(*data, strict);
        if (!checked.ok) return refuse(checked.problem);
        notes << checked.problem;
        if (data->merges.size() > jp::office::sheet::kMaxMerges) return refuse(tr("This sheet has more merged cells than JeffCrunch copies to another workbook at once."));
        // (a sheet that reads those it travels with needs them all in the batch)
        for (const QString &mate : data->together) {
            bool found = false;
            for (const SheetExport *other : batch) found = found || other->sheetName.compare(mate, Qt::CaseInsensitive) == 0;
            if (!found) return refuse(tr("A sheet that reads the sheets it goes with can't be put in without them."));
        }
    }
    // the names the sheets get here: their own, made fit, and no two the same
    QStringList names;
    {
        QSet<QString> chosen;
        for (size_t i = 0; i < count; ++i) {
            QString nm = i < size_t(given.size()) ? given[int(i)] : QString();
            if (nm.isEmpty()) {
                nm = batch[i]->sheetName;
                for (int n = 2; (!validSheetName(nm, -1) || chosen.contains(nm.toCaseFolded())) && n < 10000; ++n) {
                    const QString tail = QStringLiteral(" (%1)").arg(n);
                    nm = batch[i]->sheetName.left(31 - tail.size()) + tail;
                }
            }
            if (!validSheetName(nm, -1, &why)) return refuse(why);
            if (chosen.contains(nm.toCaseFolded())) return refuse(tr("A workbook can't have two sheets with the same name."));
            chosen.insert(nm.toCaseFolded());
            names << nm;
        }
    }
    // (everything that can be refused is asked before anything is changed; the formats a refused or undone copy leaves are bounded by the same room: a format is never made twice)
    const int start = m_undo.index();
    m_undo.beginMacro(strict ? (count > 1 ? tr("Move Sheets to Another Workbook") : tr("Move Sheet to Another Workbook")) : (count > 1 ? tr("Copy Sheets to Another Workbook") : tr("Copy Sheet to Another Workbook")));
    std::shared_ptr<const Workbook::FormatMark> formatsBefore;   // (set once the formats are about to be added)
    bool holding = false;
    auto giveUp = [&](const QString &problem) {
        m_undo.endMacro();
        undoAndDiscard(start);
        // (the formats the sheets asked for are taken back too: a refused copy leaves the workbook saving as it did)
        if (formatsBefore) {
            std::unique_ptr<WorkbookLoader::Hold> hold;
            if (!holding) hold = m_loader->hold();
            if (holding || hold) m_book->book->restoreFormats(*formatsBefore);
        }
        return refuse(problem);
    };
    // the sheets first, so that the formulas of each can name the others
    QVector<int> sheets;
    for (size_t i = 0; i < count; ++i) {
        int sheet = -1;
        const Outcome inserted = insertSheetOfKind(before, names[int(i)], &sheet, false, &batch[i]->view, &batch[i]->format);
        if (!inserted.ok) return giveUp(inserted.problem);
        sheets << sheet;
    }
    // the formats: each of the first workbook's, as this workbook's
    std::vector<std::vector<quint32>> styleOf(count);
    {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) return giveUp(tr("The workbook is busy. Try again in a moment."));
        Workbook &book = *m_book->book;
        formatsBefore = book.markFormats();
        holding = true;
        book.clearFormatLimit();
        for (size_t i = 0; i < count; ++i) {
            const SheetExport &data = *batch[i];
            const bool sameTheme = data.themeKey == themeKeyOf(book.styles());
            styleOf[i].assign(data.looks.size(), 0);
            for (size_t k = 0; k < data.looks.size(); ++k) styleOf[i][k] = book.formatWith(0, sameTheme ? data.looks[k] : data.resolvedLooks[k]);
        }
        if (book.formatLimitHit()) {
            book.clearFormatLimit();
            return giveUp(tr("This workbook can't take more formats. Nothing was copied."));
        }
        holding = false;
    }
    // the link to the first workbook's file (one for all the sheets that come from it)
    std::vector<int> linkOf(count, 0);
    for (size_t i = 0; i < count; ++i) {
        const SheetExport &data = *batch[i];
        if (!data.readsOtherSheets) continue;
        ExternalBooks *links = m_book->externals.get();
        if (!links) return giveUp(tr("The workbook is still being opened. It can be changed when it is open."));
        const QString clean = QDir::cleanPath(QFileInfo(data.bookPath).absoluteFilePath());
        int link = 0;
        for (int k = 1; k <= links->count() && link == 0; ++k)
            if (!links->isNetwork(k) && QDir::cleanPath(links->localPath(k)) == clean) link = k;
        if (link == 0) {
            link = links->addLink(QUrl::fromLocalFile(QFileInfo(data.bookPath).absoluteFilePath()).toString(QUrl::FullyEncoded));
            m_newLinks.insert(link);
        }
        links->addSheetNames(link, data.linkedSheets);
        links->setLive(link, true);
        linkOf[i] = link;
    }
    QStringList late;
    std::unordered_map<int, std::vector<jp::office::sheet::SaveChanges::ExternalCachedCell>> openValues;
    std::set<int> valuesRead;
    for (size_t i = 0; i < count; ++i) {
        const SheetExport &data = *batch[i];
        const int sheet = sheets[int(i)];
        const QString &nm = names[int(i)];
        const int link = linkOf[i];
        // (the sheets this one travels with: what reads one of them reads its copy here)
        QHash<QString, QString> mates;
        for (const QString &mate : data.together)
            for (size_t k = 0; k < count; ++k)
                if (k != i && batch[k]->sheetName.compare(mate, Qt::CaseInsensitive) == 0) mates.insert(mate.toCaseFolded(), names[int(k)]);
        // the tables of the sheet: copies with names no table or name here has (a name that is free is kept), and what names a table of the sheet names its copy
        std::vector<TableEdit> tableSteps;
        std::vector<std::pair<QString, QString>> tableNames;
        {
            std::vector<const Table *> from;
            for (const Table &t : data.tables) from.push_back(&t);
            QString tablesWhy;
            if (!tableCopiesOf(from, sheet, false, &tableSteps, &tableNames, &tablesWhy)) return giveUp(tablesWhy);
        }
        auto own = [&](const QString &formula) {
            if (formula.isEmpty()) return formula;
            QString text = linkSheetsInFormula(formula, data.sheetName, nm, link, nullptr, jp::calc::ParseLimits(), &mates);
            for (const auto &rename : tableNames) text = renameTableInFormula(text, rename.first, rename.second);
            return text;
        };
        // (the tables first: the formulas that name them are put in after)
        if (!tableSteps.empty()) {
            Step tables;
            tables.tables = std::move(tableSteps);
            pushNoGrowth(std::move(tables), tr("Copy Sheet to Another Workbook"));
        }
        // the cells that hold something, and the merged cells, as one step (the sheet is new and empty)
        Step step;
        {
            const std::shared_ptr<void> held = holdForReads();
            const Calculation *calc = m_book->calc.get();
            const bool hasShared = !m_book->book->sharedStringsPart().isEmpty();
            for (const TransferCell &src : data.cells) {
                CellChange ch;
                ch.sheet = sheet;
                ch.row = src.row;
                ch.col = quint16(src.col);
                ch.before = calc->content(sheet, src.row, src.col);
                Calculation::CellContent &after = ch.after;
                after = src.content;
                after.style = src.look >= 0 ? styleOf[i][size_t(src.look)] : 0;
                if (after.isFormula) {
                    after.formula = own(src.content.formula);
                    if (src.link) {
                        // (a formula that reads the other workbook shows what that workbook shows now: its stored result is that, until the links are updated)
                        after.hasStored = true;
                        after.stored = src.shown;
                    } else {
                        after.hasStored = src.content.hasStored;
                        after.stored = src.content.stored;
                    }
                } else if (after.value.isText()) {
                    ch.textToShare = hasShared;
                }
                after.exists = after.isFormula || !after.value.isEmpty() || after.style != 0;
                if (!after.exists) continue;
                step.cells.push_back(std::move(ch));
            }
            if (!data.merges.isEmpty()) {
                MergeEdit m;
                m.sheet = sheet;
                m.before = calc->mergesOf(sheet);
                m.countBefore = calc->mergeCountOf(sheet);
                m.after = m.before;
                for (const CellRange &r : data.merges) m.after.append(r);
                m.countAfter = m.after.size();
                step.merges.push_back(std::move(m));
            }
        }
        if (!step.cells.empty() || !step.merges.empty())
            if (!pushStep(std::move(step), tr("Copy Sheet to Another Workbook"))) return giveUp(m_growthRefusal);
        // the sizes of the columns and rows
        Step sizes;
        if (!data.columns.empty()) {
            SizeEdit e;
            e.sheet = sheet;
            e.columns = true;
            e.first = data.columns.front().first;
            e.last = data.columns.back().last;
            for (size_t k = 0; k < data.columns.size(); ++k) {
                ColumnSpan c = data.columns[k];
                c.style = data.columnLook[k] >= 0 ? styleOf[i][size_t(data.columnLook[k])] : 0;
                e.columnsAfter.push_back(c);
            }
            sizes.sizes.push_back(std::move(e));
        }
        if (!data.rows.empty()) {
            SizeEdit e;
            e.sheet = sheet;
            e.columns = false;
            e.first = data.rows.front().row;
            e.last = data.rows.back().row;
            for (size_t k = 0; k < data.rows.size(); ++k) {
                RowSpec r = data.rows[k];
                r.style = data.rowLook[k] >= 0 ? styleOf[i][size_t(data.rowLook[k])] : 0;
                r.customFormat = data.rowLook[k] >= 0;
                if (r.filtered && data.hasFilter) r.hidden = r.hand;   // (the filter is put on again below, and hides the rows it hides)
                r.filtered = false;
                e.rowsAfter.push_back(r);
            }
            sizes.sizes.push_back(std::move(e));
        }
        if (!sizes.sizes.empty()) pushNoGrowth(std::move(sizes), tr("Copy Sheet to Another Workbook"));
        // what the sheet holds besides cells: each part that the other workbook refuses is told, with the rest carried
        QStringList notPut;
        {
            const bool sameTheme = data.themeKey == themeKeyOf(m_book->book->styles());
            {
                // (the formatting inside the text of cells: one step for the sheet)
                SheetEdit runs;
                runs.kind = SheetEdit::Kind::RichText;
                runs.sheet = sheet;
                for (const TransferCell &src : data.cells) {
                    if (!src.rich) continue;
                    SheetEdit::RichChange change;
                    change.key = markOf(sheet, src.row, src.col);
                    if (change.key == kNoKey) continue;
                    change.after = !sameTheme && src.richResolved ? *src.richResolved : *src.rich;
                    runs.richChanges.push_back(std::move(change));
                }
                if (!runs.richChanges.empty()) {
                    const Outcome done = pushSheetEdit(std::move(runs), tr("Copy Sheet to Another Workbook"));
                    if (!done.ok) notPut << tr("formatting inside the text of cells (%1)").arg(inParentheses(done.problem));
                }
            }
            putSparks(sameTheme ? data.sparks : data.sparksResolved, sheet, own, tr("Copy Sheet to Another Workbook"), &notPut);
            if (!data.ignoredErrors.isEmpty()) {
                const Outcome done = setIgnoredErrors(sheet, data.ignoredErrors, tr("Copy Sheet to Another Workbook"));
                if (!done.ok) notPut << tr("cells left out of Error Checking (%1)").arg(inParentheses(done.problem));
            }
            if (!data.scenarios.isEmpty()) {
                const Outcome done = setScenarios(sheet, data.scenarios, tr("Copy Sheet to Another Workbook"));
                if (!done.ok) notPut << tr("scenarios (%1)").arg(inParentheses(done.problem));
            }
            if (!data.condRules.isEmpty()) {
                QVector<CondManaged> list;
                for (int k = 0; k < data.condRules.size(); ++k) {
                    CondManaged m;
                    m.rule = sameTheme ? data.condRules[k] : data.condRulesResolved[k];
                    m.rule.formula1 = own(m.rule.formula1);
                    m.rule.formula2 = own(m.rule.formula2);
                    for (CondValue &v : m.rule.values)
                        if (v.type == CondValue::Type::Formula) v.value = own(v.value);
                    m.changed = m.newLook = true;
                    m.look = sameTheme ? data.condLooks[size_t(k)] : data.condLooksResolved[size_t(k)];
                    list.push_back(std::move(m));
                }
                const Outcome done = setManagedCondRules(sheet, list);
                if (!done.ok) notPut << tr("conditional formats (%1)").arg(inParentheses(done.problem));
            }
            if (!data.validations.isEmpty()) {
                QVector<Validation> rules = data.validations;
                for (Validation &v : rules) {
                    v.formula1 = own(v.formula1);
                    v.formula2 = own(v.formula2);
                }
                const Outcome done = setValidations(sheet, rules, tr("Copy Sheet to Another Workbook"));
                if (!done.ok) notPut << tr("rules for what can be typed (%1)").arg(inParentheses(done.problem));
            }
            putNotesAndLinks(data, sheet, own, tr("Copy Sheet to Another Workbook"), &notPut);
            if (data.hasFilter) {
                const Outcome done = setFilter(sheet, data.filter, tr("Copy Sheet to Another Workbook"));
                if (!done.ok) notPut << tr("filter (%1)").arg(inParentheses(done.problem));
            }
            if (data.page != PageSetup() && sheet < m_pages.sheetCount()) {
                const Outcome done = setPageSetup(sheet, data.page, tr("Copy Sheet to Another Workbook"));
                if (!done.ok) notPut << tr("page setup and print settings (%1)").arg(inParentheses(done.problem));
            }
            if (data.tabColor.isSet()) {
                const Outcome done = setTabColor(sheet, sameTheme ? data.tabColor : data.tabColorResolved);
                if (!done.ok) notPut << tr("color of the tab (%1)").arg(inParentheses(done.problem));
            }
            putOwnNames(data, sheet, own, &notPut);
            if (carry) {
                const QString left = carry(i, sheet, nm, mates);
                if (!left.isEmpty()) notPut << left;
            }
            // (last: a protected sheet takes no more of the steps above)
            if (data.protection != SheetProtection()) {
                const Outcome done = setSheetProtection(sheet, data.protection, tr("Copy Sheet to Another Workbook"));
                if (!done.ok) notPut << tr("protection (%1)").arg(inParentheses(done.problem));
            }
        }
        // (what was said before, in the check, is not said again; a part refused that was not said before is a surprise: a move does not go on with it)
        const QStringList said = transferRefusals(data);
        QStringList surprise;
        for (const QString &p : notPut)
            if (!said.contains(p)) surprise << p;
        if (!surprise.isEmpty()) {
            if (strict) return giveUp(tr("The sheet was not moved, because this workbook can't take all of it: %1. Nothing was changed.").arg(surprise.join(QStringLiteral("; "))));
            late << (count > 1 ? data.sheetName + QStringLiteral(": ") : QString()) + tr("These could not be copied: %1.").arg(surprise.join(QStringLiteral("; ")));
        }
        // the values the link holds are those the cells show, so that a program that opens the saved copy without reading the first file shows the same numbers: the saved file's when the open workbook
        // has no changes that are not saved
        if (link > 0 && !data.bookChanged && !valuesRead.count(link)) {
            valuesRead.insert(link);
            updateExternalValues(link, data.bookPath);
        }
        if (link > 0 && data.bookChanged) {
            // (one rule: the copy shows what the open workbook shows now, in its cells and in the link's cache; the places the formulas read are found by working the copy's formulas out once from the saved file,
            // and the cells go back to the values they were given)
            updateExternalValues(link, data.bookPath, nullptr, sheet);
            Step back;
            {
                const std::shared_ptr<void> held = holdForReads();
                const Calculation *calc = m_book->calc.get();
                for (const TransferCell &src : data.cells) {
                    if (!src.link) continue;
                    CellChange ch;
                    ch.sheet = sheet;
                    ch.row = src.row;
                    ch.col = quint16(src.col);
                    ch.before = calc->content(sheet, src.row, src.col);
                    ch.after = ch.before;
                    ch.after.hasStored = true;
                    ch.after.stored = src.shown;
                    if (ch.before.hasStored && ch.before.stored == src.shown) continue;
                    back.cells.push_back(std::move(ch));
                }
            }
            if (!back.cells.empty()) pushNoGrowth(std::move(back), tr("Copy Sheet to Another Workbook"));
            const std::vector<std::pair<QString, CellRange>> ranges = m_book->externals->readRanges(link);
            auto &cache = openValues[link];
            for (const auto &e : data.linkedValues)
                for (const auto &[name, range] : ranges)
                    if (name.compare(e.sheet, Qt::CaseInsensitive) == 0 && range.contains(e.row, e.col)) {
                        bool have = false;
                        for (const auto &c : cache) have = have || (c.row == e.row && c.col == e.col && c.sheet.compare(e.sheet, Qt::CaseInsensitive) == 0);
                        if (!have) cache.push_back(e);
                        break;
                    }
        }
    }
    for (auto &[link, cache] : openValues) m_linkOpenValues[link] = std::move(cache);
    // the sheets a new workbook began with are taken out once the others are in
    for (const int blank : thenDelete) {
        const Outcome o = deleteSheet(blank);
        if (!o.ok) late << o.problem;
    }
    m_undo.endMacro();
    if (made) *made = sheets;
    out = Outcome();
    QStringList told;
    for (size_t i = 0; i < count; ++i)
        if (!notes[int(i)].isEmpty()) told << (count > 1 ? batch[i]->sheetName + QStringLiteral(": ") : QString()) + notes[int(i)];
    told << late;
    out.problem = told.join(count > 1 ? QStringLiteral("\n") : QStringLiteral(" "));
    return out;
}

} // namespace jp::crunch
