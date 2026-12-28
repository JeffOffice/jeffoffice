// The sheets of a workbook as a person changes them: added, copied, renamed, deleted, moved, hidden and shown, and given a tab color. One step each, with the order of the tabs, the
// names, and what the formulas said kept for Undo. The calculation and the workbook do the work (Calculation::addSheet, rewriteSheetReferences; Workbook::setSheetName, ...), with the
// worker held back; this says what is allowed and what the step is.
#include "sheetedit/editsession.h"
#include "sheet/structref.h"
#include "sheet/namerefs.h"
#include "sheet/refshift.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <tuple>

namespace jp::crunch {

using namespace jp::office::sheet;

namespace {

bool live(const SheetEntry &e) { return !e.deleted; }

int shownCount(const WorkbookInfo &info)
{
    int n = 0;
    for (const SheetEntry &e : info.sheets)
        if (live(e) && e.state == SheetState::Visible && e.kind == SheetKind::Worksheet) ++n;
    return n;
}

} // namespace

QVector<int> EditSession::sheetOrder() const { return m_book && m_book->book ? m_book->book->info().order : QVector<int>(); }

bool EditSession::validSheetName(const QString &name, int except, QString *why) const
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (name.trimmed().isEmpty()) return refuse(tr("A sheet's name can't be empty."));
    if (name.size() > 31) return refuse(tr("A sheet's name can have up to 31 characters."));
    static const QString bad = QStringLiteral(":\\/?*[]");
    for (const QChar c : name)
        if (bad.contains(c)) return refuse(tr("A sheet's name can't have any of these characters: %1").arg(QStringLiteral(": \\ / ? * [ ]")));
    if (name.startsWith(QLatin1Char('\'')) || name.endsWith(QLatin1Char('\''))) return refuse(tr("A sheet's name can't begin or end with an apostrophe."));
    if (name.compare(QLatin1String("History"), Qt::CaseInsensitive) == 0) return refuse(tr("\"History\" is a name the program keeps for itself."));
    if (!m_book || !m_book->book) return true;
    const auto &sheets = m_book->book->info().sheets;
    for (int i = 0; i < sheets.size(); ++i)
        if (i != except && live(sheets[i]) && sheets[i].name.compare(name, Qt::CaseInsensitive) == 0) return refuse(tr("There is a sheet named \"%1\" already. Give this one another name.").arg(sheets[i].name));
    return true;
}

QString EditSession::newSheetName() const
{
    int live_ = 0;
    const auto &sheets = m_book->book->info().sheets;
    for (const SheetEntry &e : sheets)
        if (live(e)) ++live_;
    for (int n = live_ + 1;; ++n) {
        const QString name = QStringLiteral("Sheet%1").arg(n);
        if (validSheetName(name, -1)) return name;
    }
}

QString EditSession::copyName(int sheet) const
{
    const auto &sheets = m_book->book->info().sheets;
    QString base = sheet >= 0 && sheet < sheets.size() ? sheets[sheet].name : QStringLiteral("Sheet");
    // ("Data (2)" copied is "Data (3)", not "Data (2) (2)")
    static const QRegularExpression suffix(QStringLiteral("^(.*) \\((\\d+)\\)$"));
    int n = 2;
    const auto m = suffix.match(base);
    if (m.hasMatch()) {
        base = m.captured(1);
        n = m.captured(2).toInt() + 1;
    }
    for (;; ++n) {
        const QString tail = QStringLiteral(" (%1)").arg(n);
        const QString name = base.left(31 - tail.size()) + tail;
        if (validSheetName(name, -1)) return name;
    }
}

bool EditSession::sheetHasCells(int sheet) const
{
    return m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount() && m_book->calc->sheet(sheet).cells.cellCount() > 0;
}

// Whether a step that names, adds, or moves sheets is refused for what the workbook has: a formula over a block of sheets (Sheet1:Sheet3!A1) means what the order of the sheets makes it mean.
bool EditSession::sheetStepsRefused(QString *why)
{
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    if (!hold) {
        if (why) *why = tr("The workbook is busy. Try again in a moment.");
        return true;
    }
    if (hold->calculation()->hasThreeDReferences()) {
        if (why) *why = tr("This workbook has a formula that adds up a block of sheets (such as Sheet1:Sheet3). JeffCrunch does not yet add, move, rename, or delete sheets in a workbook that has one.");
        return true;
    }
    return false;
}

EditSession::Outcome EditSession::pushSheetEdit(SheetEdit edit, const QString &text, std::vector<TableEdit> tables, std::vector<CellChange> cells)
{
    Outcome out;
    Step step;
    step.sheets.push_back(std::move(edit));
    step.tables = std::move(tables);
    step.cells = std::move(cells);
    if (!pushStep(std::move(step), text)) {
        out.ok = false;
        out.problem = m_growthRefusal;
    }
    return out;
}

namespace {

QVector<int> orderWith(QVector<int> order, int sheet, int before)
{
    order.removeAll(sheet);
    const int at = before >= 0 ? order.indexOf(before) : -1;
    if (at >= 0) order.insert(at, sheet);
    else order.append(sheet);
    return order;
}

} // namespace

namespace {

// The most sheets the program reads in a workbook (kMaxSheets): it does not write a file it would not read.
bool sheetCapReached(const jp::office::sheet::Workbook &book, QString *why)
{
    int live = 0;
    for (const SheetEntry &e : book.info().sheets)
        if (!e.deleted) ++live;
    if (live < jp::office::sheet::kMaxSheets) return false;
    *why = EditSession::tr("A workbook can have up to %1 sheets, and this one has that many. Delete a sheet, and try again.").arg(jp::office::sheet::kMaxSheets);
    return true;
}

} // namespace

const EditSession::CopyPoint *EditSession::copyPointOf(int sheet) const
{
    for (const CopyPoint &c : m_copies)
        if (c.sheet == sheet) return &c;
    return nullptr;
}

int EditSession::copiedFrom(int sheet) const
{
    const CopyPoint *c = copyPointOf(sheet);
    return c ? c->source : -1;
}

// What a copy of the sheet does not have, in a sentence for the person (empty if the copy has all of it): the pictures, charts, notes, and the like that the sheet's part is related to, the
// extensions of its file that the program keeps no model of, and the names that belong to the sheet alone.
QString EditSession::spokenList(const QStringList &items)
{
    return QLocale().createSeparatedList(items);
}

QString EditSession::notCopiedNote(int sheet, const QStringList *drawn) const
{
    QStringList left = notCopiedKinds(sheet);
    if (drawn) {
        // (the window carries these too, and says what could not come in `drawn`)
        for (const QString &c : {tr("pictures and charts"), tr("notes"), tr("sparklines"), tr("names that belong to the sheet alone (a print area, say)")}) left.removeAll(c);
        for (const QString &d : *drawn)
            if (!left.contains(d)) left << d;
    }
    if (left.isEmpty()) return QString();
    return tr("The copy does not have the %1: those are not copied yet.").arg(spokenList(left));
}

QStringList EditSession::notCopiedKinds(int sheet) const
{
    const Workbook &book = *m_book->book;
    QStringList left;
    auto add = [&left](const QString &what) {
        if (!left.contains(what)) left << what;
    };
    const QString part = book.info().sheets[sheet].part;
    if (!part.isEmpty()) {
        struct Kind {
            const char *type;
            QString what;
        };
        const Kind kinds[] = {{"/drawing", tr("pictures and charts")}, {"/image", tr("pictures and charts")}, {"/comments", tr("notes")}, {"/vmlDrawing", tr("notes")},
                              {"/legacyDrawing", tr("notes")}, {"/threadedComment", tr("notes")}, {"/pivotTable", tr("pivot tables")}, {"/queryTable", tr("connections to outside data")},
                              {"/ctrlProp", tr("form controls")}, {"/control", tr("form controls")}, {"/slicer", tr("slicers")}, {"/timeline", tr("slicers")}};
        // (the embedded objects are copied with the sheet, and so are their pictures: an image the sheet is related to for an object is no picture left behind)
        QSet<QString> objectPictures;
        std::vector<jp::office::sheet::OleChild> children;
        if (jp::office::sheet::readSheetOleChildren(book.package(), part, &children))
            for (const jp::office::sheet::OleChild &c : children) objectPictures.insert(c.pictureRel);
        for (const Kind &k : kinds) {
            const QVector<jp::office::Relationship> rels = book.package().relationshipsOfType(part, QString::fromLatin1(k.type));
            // (the drawing that holds the pictures of the headers and footers is no note's drawing, though it is of the same kind)
            const QString hfRel = sheet >= 0 && sheet < m_pages.sheetCount() ? m_pages.sheet(sheet).headerFooter.drawingRel : QString();
            for (const jp::office::Relationship &r : rels) {
                if (QLatin1String(k.type) == QLatin1String("/vmlDrawing") && !hfRel.isEmpty() && r.id == hfRel) {
                    add(tr("pictures in headers and footers"));
                    continue;
                }
                if (!(QLatin1String(k.type) == QLatin1String("/image") && objectPictures.contains(r.id))) {
                    add(k.what);
                    break;
                }
            }
        }
    }
    if (!m_book->book->pivots().tablesOn(sheet).empty()) add(tr("pivot tables"));   // (a table made in this session has no part in the package yet)
    for (const QString &id : m_book->calc->sheet(sheet).notKept) {
        if (id == QLatin1String("sparklines")) add(tr("sparklines"));
        else if (id == QLatin1String("validationLists")) add(tr("drop-down lists that read other sheets"));
        else if (id == QLatin1String("extendedRules")) add(tr("rules of conditional formatting that read other sheets or use icons of their own"));
        else add(tr("some extra features"));
    }
    for (const DefinedName &n : book.info().definedNames)
        if (n.localSheet == sheet) {
            add(tr("names that belong to the sheet alone (a print area, say)"));
            break;
        }
    return left;
}

bool EditSession::canChangeSheetList(bool adding, QString *why)
{
    return canEdit(why) && structureOpen(why) && !sheetStepsRefused(why) && !(adding && sheetCapReached(*m_book->book, why));
}

EditSession::Outcome EditSession::insertSheet(int before, const QString &name, int *made)
{
    return insertSheetOfKind(before, name, made, false);
}

EditSession::Outcome EditSession::insertChartSheet(int before, const QString &name, int *made)
{
    return insertSheetOfKind(before, name, made, true);
}

EditSession::Outcome EditSession::insertSheetOfKind(int before, const QString &name, int *made, bool chartSheet, const jp::office::sheet::SheetView *view, const jp::office::sheet::SheetFormat *format)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !structureOpen(&why) || sheetStepsRefused(&why) || sheetCapReached(*m_book->book, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const QString nm = name.isEmpty() ? newSheetName() : name;
    if (!validSheetName(nm, -1, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::Insert;
    e.chartSheet = chartSheet;
    if (view) e.viewAfter = *view;
    if (format) e.formatAfter = *format;
    else if (!chartSheet) {
        // (the rows of a new sheet are as high as those of the sheets the workbook has, whose height follows the workbook's usual font; a height a person gave a sheet is that sheet's own)
        const auto &sheets = m_book->book->info().sheets;
        for (const int other : sheetOrder()) {
            const jp::office::sheet::SheetFormat f = m_book->calc->sheetFormatOf(other);
            if (f.customHeight || (other < int(sheets.size()) && sheets[other].kind == jp::office::sheet::SheetKind::Chartsheet)) continue;
            jp::office::sheet::SheetFormat same;
            if (std::abs(f.defaultRowHeight - same.defaultRowHeight) > 0.01) {
                same.defaultRowHeight = f.defaultRowHeight;
                e.formatAfter = same;
            }
            break;
        }
    }
    e.sheet = m_book->calc->sheetCount();
    e.nameAfter = nm;
    e.orderBefore = sheetOrder();
    e.orderAfter = orderWith(e.orderBefore, e.sheet, before);
    if (made) *made = e.sheet;
    return pushSheetEdit(e, chartSheet ? tr("Insert Chart Sheet") : tr("Insert Sheet"));
}

// The copies of tables for the sheet `toSheet`: each with a name no table or defined name has, an id, and a part of its own, in the places after the tables there are; `renames` gets each old name and
// the new one, and the formulas the copies hold for their columns follow. A copy in the same workbook is always named anew (Sales2) and is made from the part of the table it copies; a table
// from another workbook keeps its name when that is free, and is written from the model.
bool EditSession::tableCopiesOf(const std::vector<const jp::office::sheet::Table *> &from, int toSheet, bool sameWorkbook, std::vector<TableEdit> *out, std::vector<std::pair<QString, QString>> *renames, QString *why) const
{
    if (from.empty()) return true;
    const Workbook &book = *m_book->book;
    QSet<QString> taken;   // (the names of tables and of defined names, in lower case)
    for (const Table &t : book.tables()) taken.insert(t.name.toLower());
    for (int id = 0; id < m_nameTable.slots(); ++id)
        if (m_nameTable.at(id).alive) taken.insert(m_nameTable.at(id).name.toLower());
    QSet<QString> usedParts;
    for (const QString &n : book.package().partNames()) usedParts.insert(n.toLower());
    for (const Table &t : book.tables()) usedParts.insert(t.part.toLower());
    int nextId = book.freshTableId(), nextPart = 1;
    const int existing = int(book.tables().size());
    std::vector<TableEdit> copies;
    for (const Table *t : from) {
        if (qint64(book.tables().size()) + qint64(copies.size()) >= 20000) {
            if (why) *why = tr("The workbook has as many tables as JeffCrunch works with.");
            return false;
        }
        Table c = *t;
        c.sheet = toSheet;
        if (sameWorkbook || taken.contains(t->name.toLower())) {
            int n = 2;
            while (taken.contains((t->name + QString::number(n)).toLower())) ++n;
            c.name = t->name + QString::number(n);
        }
        taken.insert(c.name.toLower());
        QString part;
        do part = QStringLiteral("/xl/tables/table%1.xml").arg(nextPart++);
        while (usedParts.contains(part.toLower()));
        usedParts.insert(part.toLower());
        c.part = part;
        c.id = nextId++;
        c.copyOfPart = sameWorkbook ? (t->copyOfPart.isEmpty() ? t->part : t->copyOfPart) : QString();
        c.fileSignature.clear();
        if (renames && c.name != t->name) renames->emplace_back(t->name, c.name);
        TableEdit te;
        te.kind = TableEdit::Kind::Insert;
        te.index = existing + int(copies.size());
        te.after = c;
        copies.push_back(std::move(te));
    }
    if (renames)
        for (TableEdit &te : copies)
            for (TableColumnInfo &ci : te.after.info)
                for (const auto &r : *renames) {
                    ci.calcFormula = jp::office::sheet::renameTableInFormula(ci.calcFormula, r.first, r.second);
                    ci.totalsFormula = jp::office::sheet::renameTableInFormula(ci.totalsFormula, r.first, r.second);
                }
    for (TableEdit &te : copies) out->push_back(std::move(te));
    return true;
}

EditSession::Outcome EditSession::copySheet(int sheet, int before, const QString &name, int *made, const QStringList *drawn, const QStringList *namesLeft)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !structureOpen(&why) || !canEditSheet(sheet, &why) || sheetStepsRefused(&why) || sheetCapReached(*m_book->book, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const Workbook &book = *m_book->book;
    if (book.info().sheets[sheet].deleted) {
        out.ok = false;
        out.problem = tr("There is no such sheet.");
        return out;
    }
    const QString nm = name.isEmpty() ? copyName(sheet) : name;
    if (!validSheetName(nm, -1, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    // what a copy leaves behind: said, with the copy made
    out.problem = notCopiedNote(sheet, drawn);
    SheetEdit e;
    e.kind = SheetEdit::Kind::Copy;
    e.sheet = m_book->calc->sheetCount();
    e.copyOf = sheet;
    e.nameAfter = nm;
    if (namesLeft && !namesLeft->isEmpty()) {
        e.namesLeft = *namesLeft;
        e.copyOfName = book.info().sheets[sheet].name;
    }
    e.orderBefore = sheetOrder();
    e.orderAfter = orderWith(e.orderBefore, e.sheet, before);
    // the tables on the sheet are copied with it: each has a name, an id, and a part of its own, and the copy's formulas name the copies
    std::vector<TableEdit> copies;
    {
        std::vector<const jp::office::sheet::Table *> mine;
        for (const Table &t : book.tables())
            if (t.sheet == sheet) mine.push_back(&t);
        QString tablesWhy;
        if (!tableCopiesOf(mine, e.sheet, true, &copies, &e.tableRenames, &tablesWhy)) {
            out.ok = false;
            out.problem = tablesWhy;
            return out;
        }
    }
    if (made) *made = e.sheet;
    const QString note = out.problem;
    out = pushSheetEdit(e, tr("Copy Sheet"), std::move(copies));
    out.problem = note;
    return out;
}

EditSession::Outcome EditSession::deleteSheet(int sheet)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !structureOpen(&why) || sheetStepsRefused(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const WorkbookInfo &info = m_book->book->info();
    if (sheet < 0 || sheet >= info.sheets.size() || info.sheets[sheet].deleted) {
        out.ok = false;
        out.problem = tr("There is no such sheet.");
        return out;
    }
    if (info.sheets[sheet].state == SheetState::Visible && info.sheets[sheet].kind == SheetKind::Worksheet && shownCount(info) <= 1) {
        out.ok = false;
        out.problem = tr("A workbook must have at least one sheet that is shown. Show another sheet, or add one, and then delete this one.");
        return out;
    }
    // the tables on the sheet go with it (the last first, so the places of the others hold): what names them, on other sheets and in names, is #REF!
    std::vector<TableEdit> gone;
    std::vector<CellChange> rewritten;
    {
        const QVector<Table> &all = m_book->book->tables();
        std::vector<int> mine;
        for (int i = 0; i < all.size(); ++i)
            if (all[i].sheet == sheet) mine.push_back(i);
        for (auto it = mine.rbegin(); it != mine.rend(); ++it) {
            TableEdit te;
            te.kind = TableEdit::Kind::Erase;
            te.rewrite = TableEdit::Rewrite::Remove;
            te.index = *it;
            te.before = all[*it];
            gone.push_back(std::move(te));
        }
        if (!mine.empty()) {
            QSet<QString> names;
            for (const int i : mine) names.insert(all[i].name.toLower());
            bool tooMany = false;
            {
                std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
                if (!hold) {
                    out.ok = false;
                    out.problem = tr("The workbook is busy. Try again in a moment.");
                    return out;
                }
                const Calculation *calc = hold->calculation();
                calc->forEachFormulaText([&](int s, quint32 r, quint32 c, const QString &text) {
                    if (tooMany || s == sheet || !text.contains(QLatin1Char('['))) return;
                    QString now = text;
                    for (const int i : mine) now = jp::office::sheet::structuredRefsToError(now, all[i].name);
                    if (now == text) return;
                    if (qint64(rewritten.size()) >= kMaxCellsPerEdit) {
                        tooMany = true;
                        return;
                    }
                    CellChange f;
                    f.sheet = s;
                    f.row = r;
                    f.col = quint16(c);
                    f.before = calc->content(s, r, c);
                    f.after = f.before;
                    f.after.formula = now;
                    f.after.hasStored = false;
                    rewritten.push_back(std::move(f));
                });
            }
            if (tooMany) {
                out.ok = false;
                out.problem = tr("More formulas than JeffCrunch changes at once (%1) use this sheet's tables.").arg(QLocale().toString(kMaxCellsPerEdit));
                return out;
            }
            // other tables' formulas for their columns that name these
            for (int i = 0; i < all.size(); ++i) {
                if (all[i].sheet == sheet) continue;
                Table other = all[i];
                bool changed = false;
                for (TableColumnInfo &ci : other.info)
                    for (const int k : mine) {
                        const QString a = jp::office::sheet::structuredRefsToError(ci.calcFormula, all[k].name), b = jp::office::sheet::structuredRefsToError(ci.totalsFormula, all[k].name);
                        changed = changed || a != ci.calcFormula || b != ci.totalsFormula;
                        ci.calcFormula = a;
                        ci.totalsFormula = b;
                    }
                if (!changed) continue;
                int index = i;
                for (const int k : mine)
                    if (k < i) --index;   // (the tables before it that go: its place after they have)
                TableEdit te;
                te.kind = TableEdit::Kind::Replace;
                te.index = index;
                te.before = all[i];
                te.after = other;
                gone.push_back(std::move(te));
            }
        }
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::Delete;
    e.sheet = sheet;
    e.nameBefore = info.sheets[sheet].name;
    e.orderBefore = info.order;
    e.orderAfter = info.order;
    e.orderAfter.removeAll(sheet);
    return pushSheetEdit(e, tr("Delete Sheet"), std::move(gone), std::move(rewritten));
}

EditSession::Outcome EditSession::renameSheet(int sheet, const QString &name)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !structureOpen(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const WorkbookInfo &info = m_book->book->info();
    if (sheet < 0 || sheet >= info.sheets.size() || info.sheets[sheet].deleted) {
        out.ok = false;
        out.problem = tr("There is no such sheet.");
        return out;
    }
    if (name == info.sheets[sheet].name) return out;   // (nothing to change)
    if (!validSheetName(name, sheet, &why) || sheetStepsRefused(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::Rename;
    e.sheet = sheet;
    e.nameBefore = info.sheets[sheet].name;
    e.nameAfter = name;
    return pushSheetEdit(e, tr("Rename Sheet"));
}

EditSession::Outcome EditSession::moveSheet(int sheet, int before)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !structureOpen(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const WorkbookInfo &info = m_book->book->info();
    if (sheet < 0 || sheet >= info.sheets.size() || info.sheets[sheet].deleted) {
        out.ok = false;
        out.problem = tr("There is no such sheet.");
        return out;
    }
    const QVector<int> after = orderWith(info.order, sheet, before == sheet ? -2 : before);
    if (before == sheet || after == info.order) return out;   // (nothing to change)
    if (sheetStepsRefused(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::Move;
    e.sheet = sheet;
    e.orderBefore = info.order;
    e.orderAfter = after;
    return pushSheetEdit(e, tr("Move Sheet"));
}

EditSession::Outcome EditSession::setSheetHidden(int sheet, bool hidden)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !structureOpen(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const WorkbookInfo &info = m_book->book->info();
    if (sheet < 0 || sheet >= info.sheets.size() || info.sheets[sheet].deleted) {
        out.ok = false;
        out.problem = tr("There is no such sheet.");
        return out;
    }
    const SheetState now = info.sheets[sheet].state, want = hidden ? SheetState::Hidden : SheetState::Visible;
    if ((now == SheetState::Visible) == !hidden) return out;   // (nothing to change)
    if (hidden && info.sheets[sheet].kind == SheetKind::Worksheet && shownCount(info) <= 1) {
        out.ok = false;
        out.problem = tr("A workbook must have at least one sheet that is shown.");
        return out;
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::State;
    e.sheet = sheet;
    e.stateBefore = now;
    e.stateAfter = want;
    return pushSheetEdit(e, hidden ? tr("Hide Sheet") : tr("Unhide Sheet"));
}

EditSession::Outcome EditSession::setTabColor(int sheet, const ColorSpec &color)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const ColorSpec now = m_book->calc->sheet(sheet).tabColor;
    if (now == color) return out;   // (nothing to change)
    SheetEdit e;
    e.kind = SheetEdit::Kind::TabColor;
    e.sheet = sheet;
    e.colorBefore = now;
    e.colorAfter = color;
    return pushSheetEdit(e, tr("Tab Color"));
}

const QVector<jp::office::sheet::SparklineGroup> &EditSession::sparklinesOf(int sheet) const
{
    static const QVector<jp::office::sheet::SparklineGroup> none;
    return m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount() ? m_book->calc->sheet(sheet).sparklineGroups : none;
}

EditSession::Outcome EditSession::setSparklines(int sheet, QVector<jp::office::sheet::SparklineGroup> groups, const QString &text)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    if (m_book->calc->sheet(sheet).sparklinesLossy) {
        out.ok = false;
        out.problem = tr("This sheet's sparklines have parts that JeffCrunch can't keep when it changes them (for example a range of cells for one sparkline), so it leaves them as they are.");
        return out;
    }
    int count = 0;
    for (int i = groups.size() - 1; i >= 0; --i) {
        if (groups[i].sparklines.isEmpty()) {
            groups.removeAt(i);
            continue;
        }
        count += int(groups[i].sparklines.size());
    }
    if (groups.size() > jp::office::sheet::kMaxSparklineGroups || count > jp::office::sheet::kMaxSparklines) {
        out.ok = false;
        out.problem = tr("A sheet can have up to %1 sparklines.").arg(jp::office::sheet::kMaxSparklines);
        return out;
    }
    const QVector<jp::office::sheet::SparklineGroup> &now = m_book->calc->sheet(sheet).sparklineGroups;
    if (now == groups) return out;   // (nothing to change)
    SheetEdit e;
    e.kind = SheetEdit::Kind::Sparklines;
    e.sheet = sheet;
    e.sparksBefore = now;
    e.sparksAfter = groups;
    return pushSheetEdit(e, text);
}

const QVector<jp::office::sheet::Validation> &EditSession::validationsOf(int sheet) const
{
    static const QVector<jp::office::sheet::Validation> none;
    return m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount() ? m_book->calc->sheet(sheet).validations : none;
}

EditSession::Outcome EditSession::rulesMayChangeOn(int sheet, const QVector<jp::office::sheet::CellRange> &where) const
{
    Outcome out;
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount() || !m_book->calc->sheet(sheet).isProtected) return out;
    constexpr quint64 kMostCellsLooked = 2000000;   // (a rule over a whole column is a million cells; past this the cells are not looked at one by one, and are taken as locked)
    quint64 looked = 0;
    for (const jp::office::sheet::CellRange &r : where) {
        if (!r.valid) continue;
        for (quint32 row = r.row1; row <= r.row2; ++row)
            for (quint32 col = r.col1; col <= r.col2; ++col) {
                const Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
                if (++looked > kMostCellsLooked || isLocked(sheet, c.exists ? c.style : implicitStyle(sheet, row, col), row, col)) {
                    out.ok = false;
                    out.problem = lockedMessage();
                    return out;
                }
            }
    }
    return out;
}

EditSession::Outcome EditSession::setValidations(int sheet, QVector<jp::office::sheet::Validation> rules, const QString &text)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    if (m_book->calc->sheet(sheet).prefixedNamespace) {
        // (a sheet whose elements have a prefix keeps its rules as the file has them, so a change to rules that are in or need the 2010 extension would not be saved)
        bool extension = m_book->calc->sheet(sheet).validationsInExtension;
        for (const jp::office::sheet::Validation &v : rules) extension = extension || jp::office::sheet::validationNeedsExtension(v);
        if (extension) {
            out.ok = false;
            out.problem = tr("Some of this sheet's rules for what may be entered are stored in a part that JeffCrunch can't change (a list that reads cells of another sheet, for example), so it leaves the rules as they are.");
            return out;
        }
    }
    if (rules.size() > jp::office::sheet::kMaxValidations || m_book->calc->sheet(sheet).notKept.contains(QLatin1String("validationRulesPastLimit"))) {   // (a sheet whose file had more rules than it keeps cannot be written from the rules it has)   // (the most a file's sheet is read with, so a sheet that opened whole can be changed)
        out.ok = false;
        out.problem = tr("A sheet can have up to %1 rules for what may be entered.").arg(jp::office::sheet::kMaxValidations);
        return out;
    }
    const QVector<jp::office::sheet::Validation> &now = m_book->calc->sheet(sheet).validations;
    if (now.size() == rules.size()) {
        bool same = true;
        for (int i = 0; i < now.size() && same; ++i) {
            const auto &a = now[i], &b = rules[i];
            same = a.type == b.type && a.style == b.style && a.compare == b.compare && a.allowBlank == b.allowBlank && a.dropDown == b.dropDown && a.showError == b.showError && a.showInput == b.showInput
                   && a.errorTitle == b.errorTitle && a.error == b.error && a.promptTitle == b.promptTitle && a.prompt == b.prompt && a.formula1 == b.formula1 && a.formula2 == b.formula2 && a.ranges == b.ranges;
        }
        if (same) return out;   // (nothing to change)
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::Validations;
    e.sheet = sheet;
    e.rulesBefore = now;
    e.rulesAfter = rules;
    return pushSheetEdit(e, text);
}

const QVector<jp::office::sheet::IgnoredError> &EditSession::ignoredErrorsOf(int sheet) const
{
    static const QVector<jp::office::sheet::IgnoredError> none;
    return m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount() ? m_book->calc->sheet(sheet).ignoredErrors : none;
}

EditSession::Outcome EditSession::setIgnoredErrors(int sheet, QVector<jp::office::sheet::IgnoredError> list, const QString &text)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    if (list.size() > 10000) {
        out.ok = false;
        out.problem = tr("Too many cells are set to be left out of Error Checking.");
        return out;
    }
    const QVector<jp::office::sheet::IgnoredError> &now = m_book->calc->sheet(sheet).ignoredErrors;
    if (now == list) return out;   // (nothing to change)
    SheetEdit e;
    e.kind = SheetEdit::Kind::IgnoredErrors;
    e.sheet = sheet;
    e.ignoredBefore = now;
    e.ignoredAfter = list;
    return pushSheetEdit(e, text);
}

const jp::office::sheet::ScenarioList &EditSession::scenariosOf(int sheet) const
{
    static const jp::office::sheet::ScenarioList none;
    return m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount() ? m_book->calc->sheet(sheet).scenarios : none;
}

EditSession::Outcome EditSession::setScenarios(int sheet, jp::office::sheet::ScenarioList list, const QString &text)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    if (list.list.size() > jp::office::sheet::ScenarioList::kMaxScenarios) {
        out.ok = false;
        out.problem = tr("A sheet holds at most %1 scenarios.").arg(jp::office::sheet::ScenarioList::kMaxScenarios);
        return out;
    }
    const jp::office::sheet::ScenarioList &now = m_book->calc->sheet(sheet).scenarios;
    if (now == list) return out;   // (nothing to change)
    // on a protected sheet whose scenarios are protected, a scenario that was set to prevent changes is neither changed nor deleted
    const jp::office::sheet::SheetProtection &lock = m_book->calc->sheet(sheet).protection;
    if (lock.enabled && lock.scenarios) {
        for (const jp::office::sheet::Scenario &s : now.list) {
            if (!s.locked || list.list.contains(s)) continue;
            out.ok = false;
            out.problem = tr("The scenario \"%1\" is set to prevent changes, and the sheet is protected. Unprotect the sheet to change or delete it.").arg(s.name);
            return out;
        }
    }
    SheetEdit e;
    e.kind = SheetEdit::Kind::Scenarios;
    e.sheet = sheet;
    e.scenariosBefore = now;
    e.scenariosAfter = list;
    return pushSheetEdit(e, text);
}

std::optional<jp::office::sheet::RichText> EditSession::richOf(int sheet, quint32 row, quint32 col) const
{
    using namespace jp::office::sheet;
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount()) return std::nullopt;
    const Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
    if (!c.exists || c.isFormula || !c.value.isText()) return std::nullopt;
    const quint64 key = markOf(sheet, row, col);
    if (key != kNoKey) {
        const auto made = m_rich.find(key);
        if (made != m_rich.end()) return made->second.text == c.value.text() ? std::optional<RichText>(made->second) : std::nullopt;
        if (m_touched.count(key)) return std::nullopt;   // (typed over: plain)
    }
    // as the file has it: a shared string with runs, or an inline string with runs
    const std::optional<Cell> cell = m_book->calc->sheet(sheet).cells.find(row, col);
    RichText out;
    out.text = c.value.text();
    if (c.sharedString >= 0) {
        const SharedStrings &shared = m_book->book->sharedStrings();
        const auto runs = shared.rich.constFind(c.sharedString);
        if (runs == shared.rich.cend()) return std::nullopt;
        out.runs = runs.value();
        out.fonts = shared.richFonts;
        return out;
    }
    if (cell && cell->type == CellType::InlineString) {
        const Sheet &model = m_book->calc->sheet(sheet);
        const auto runs = model.richTexts.constFind(cell->textIndex());
        if (runs == model.richTexts.cend()) return std::nullopt;
        out.runs = runs.value();
        out.fonts = model.richFonts;
        return out;
    }
    return std::nullopt;
}

EditSession::Outcome EditSession::setRichText(int sheet, quint32 row, quint32 col, const jp::office::sheet::RichText &rich, const QString &text)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    QString why;
    if (!canEdit(&why) || !canEditCell(sheet, row, col, &why)) return refuse(why);
    const jp::office::sheet::Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
    const bool want = !rich.isEmpty();
    if (want && (!c.exists || c.isFormula || !c.value.isText() || c.value.text() != rich.text)) return refuse(tr("Formatting inside a text needs a cell that holds text, not a number or a formula."));
    if (rich.runs.size() > 10000 || rich.fonts.size() > 10000) return refuse(tr("The text has more formatting inside it than JeffCrunch keeps."));
    const quint64 key = markOf(sheet, row, col);
    if (key == kNoKey) return refuse(tr("That cell is outside the sheet."));
    const std::optional<jp::office::sheet::RichText> now = richOf(sheet, row, col);
    if (!now && !want) return out;
    if (now && want && now->text == rich.text && now->runs == rich.runs && now->fonts == rich.fonts) return out;
    SheetEdit e;
    e.kind = SheetEdit::Kind::RichText;
    e.sheet = sheet;
    SheetEdit::RichChange change;
    change.key = key;
    change.before = now;
    if (want) change.after = rich;
    e.richChanges.push_back(change);
    return pushSheetEdit(e, text);
}

// A sheet that was added is taken away: the values, results, and marks kept by cell for it are let go of, so that a sheet added later at its place starts with none.
void EditSession::forgetSheet(int sheet)
{
    m_sheetRemoved = true;
    if (m_values) m_values->dropSheet(sheet);
    auto of = [sheet](quint64 key) { return int(key >> 40) == sheet; };
    for (const quint64 key : m_touched.keys())
        if (of(key)) m_touched.erase(key);
    for (auto *map : {&m_results, &m_engineAtStart, &m_fileResults, &m_formatKept})
        for (auto it = map->begin(); it != map->end();) it = of(it->first) ? map->erase(it) : std::next(it);
}

void EditSession::dropRemovedSheets(std::vector<jp::grid::ValueStore::Item> *items) const
{
    if (!m_sheetRemoved || !m_book || !m_book->calc) return;
    const int count = m_book->calc->sheetCount();
    items->erase(std::remove_if(items->begin(), items->end(), [count](const jp::grid::ValueStore::Item &it) { return it.sheet < 0 || it.sheet >= count; }), items->end());
}

// Makes a step's changes of the sheets, or takes them back (with the worker held back).
bool EditSession::applySheetEdits(Step *step, bool forward, Calculation *calc, Workbook &book)
{
    // (the sparklines that read a sheet that is renamed or deleted are written again, as the model has them, unless the file's are held only as they are)
    auto sparklinesRead = [&](const Calculation::SheetRewrite &r) {
        for (const auto &entry : r.sparklines)
            if (entry.first >= 0 && entry.first < calc->sheetCount() && !calc->sheet(entry.first).sparklinesLossy) m_sparklinesChanged.insert(entry.first);
    };
    for (SheetEdit &e : step->sheets) {
        switch (e.kind) {
        case SheetEdit::Kind::Insert:
        case SheetEdit::Kind::Copy:
            if (forward) {
                const int made = calc->addSheet(e.nameAfter, e.kind == SheetEdit::Kind::Copy ? e.copyOf : -1);
                const int entry = book.addSheetEntry(e.nameAfter, jp::office::sheet::SheetState::Visible, e.chartSheet ? jp::office::sheet::SheetKind::Chartsheet : jp::office::sheet::SheetKind::Worksheet);
                if (made != e.sheet || entry != e.sheet) return false;
                if (e.kind == SheetEdit::Kind::Copy) m_copies.push_back({made, e.copyOf, m_edits.size()});
                if (!e.tableRenames.empty()) {
                    // (the copy's formulas name the tables that were copied with it)
                    std::vector<std::tuple<quint32, quint32, QString>> changes;
                    calc->forEachFormulaText([&](int s, quint32 r, quint32 c, const QString &text) {
                        if (s != made || !text.contains(QLatin1Char('['))) return;
                        QString now = text;
                        for (const auto &rename : e.tableRenames) now = jp::office::sheet::renameTableInFormula(now, rename.first, rename.second);
                        if (now != text) changes.emplace_back(r, c, now);
                    });
                    for (const auto &[r, c, text] : changes) calc->setFormula(made, r, c, text);
                }
                if (!e.namesLeft.isEmpty()) {
                    // (a name of the first sheet alone that stayed behind is read from the first sheet: written with its name in front, it is the same name there as here, whatever the copy has of that text.
                    // A formula is looked at for a name only if it holds the name's letters: a sheet of many formulas and a list of many names is a cheap look for each pair, and a full read for few.)
                    const QString prefix = jp::office::sheet::sheetNamePrefix(e.copyOfName);
                    auto qualified = [&](const QString &text) {
                        QString now = text;
                        for (const QString &n : e.namesLeft)
                            if (now.contains(n, Qt::CaseInsensitive)) now = jp::office::sheet::renameNameInFormula(now, n, prefix + n, [](const QString &written) { return written.isEmpty(); });
                        return now;
                    };
                    std::vector<std::tuple<quint32, quint32, QString>> changes, arrays;
                    calc->forEachFormulaText([&](int s, quint32 r, quint32 c, const QString &text) {
                        if (s != made) return;
                        const QString now = qualified(text);
                        if (now != text) changes.emplace_back(r, c, now);
                    });
                    calc->forEachArrayFormulaText([&](int s, quint32 r, quint32 c, const QString &text) {
                        if (s != made) return;
                        const QString now = qualified(text);
                        if (now != text) arrays.emplace_back(r, c, now);
                    });
                    for (const auto &[r, c, text] : changes) calc->setFormula(made, r, c, text);
                    for (const auto &[r, c, text] : arrays) {
                        jp::office::sheet::Calculation::CellContent content = calc->content(made, r, c, false);
                        content.formula = text;
                        calc->dissolveArrayAt(made, r, c);
                        calc->putArray(made, r, c, content);
                    }
                    calc->qualifyNamesInRules(made, e.namesLeft, prefix);
                }
                // (a new sheet prints as the defaults say, a copy as the sheet it is a copy of does now, and the file is told of it)
                m_pages.addSheet(e.kind == SheetEdit::Kind::Copy ? m_pages.sheet(e.copyOf) : jp::office::sheet::PageSetup(), e.kind == SheetEdit::Kind::Copy);
                m_anchors.addSheet(e.kind == SheetEdit::Kind::Copy ? e.copyOf : -1);
                if (e.viewAfter) {
                    // (a sheet from another workbook is shown as it was there: the model and the window's own panes)
                    calc->setSheetView(made, *e.viewAfter);
                    m_pages.setPane(made, *e.viewAfter);
                    m_pages.setView(made, 0, e.viewAfter->zoom);
                } else if (e.kind == SheetEdit::Kind::Copy) {
                    // (a copy in the workbook is shown as the sheet it copies is now: the whole of its view kept in the window's panes, that is its gridlines, headings, zeros, the
                    //  way it reads, its frozen rows and columns or split bars, the view it was left in and its zoom, and where it is scrolled to; the model is given the same, as for
                    //  a sheet from another workbook, or the copy would be saved frozen but shown as the sheet was when the file was opened)
                    const jp::office::sheet::SheetView now = m_pages.pane(e.copyOf);
                    calc->setSheetView(made, now);
                    m_pages.setPane(made, now);
                }
                if (e.formatAfter) calc->setSheetFormat(made, *e.formatAfter);
                if (m_book->geometry.size() < size_t(made) + 1) m_book->geometry.resize(size_t(made) + 1);
                book.setSheetOrder(e.orderAfter);
            } else {
                if (calc->sheetCount() != e.sheet + 1) return false;   // (the sheet added is the last: what was done after it was undone first)
                calc->removeLastSheet();
                book.removeLastSheetEntry();
                m_pages.removeLastSheet();
                m_anchors.removeLastSheet();
                if (!m_copies.empty() && m_copies.back().sheet == e.sheet) m_copies.pop_back();
                forgetSheet(e.sheet);
                if (m_book->geometry.size() > size_t(e.sheet)) m_book->geometry.resize(size_t(e.sheet));
                book.setSheetOrder(e.orderBefore);
            }
            break;
        case SheetEdit::Kind::Delete:
            if (forward) {
                calc->setSheetNames(e.sheet, e.nameBefore, QString());
                e.rewrite = Calculation::SheetRewrite();
                if (!calc->rewriteSheetReferences(e.nameBefore, QString(), &e.rewrite)) {
                    calc->setSheetNames(e.sheet, QString(), e.nameBefore);
                    return false;
                }
                sparklinesRead(e.rewrite);
                book.setSheetName(e.sheet, QString());
                e.viewsBefore = book.info().customViews;
                if (!e.viewsBefore.isEmpty()) {
                    QVector<jp::office::sheet::CustomView> kept = e.viewsBefore;
                    jp::office::sheet::dropCustomViewSheet(&kept, e.nameBefore);
                    book.setCustomViews(kept);
                }
                book.setSheetDeleted(e.sheet, true);
                book.setSheetOrder(e.orderAfter);
                for (const Calculation::EditRecord::Place &p : e.rewrite.rewritten)
                    if (!p.dataTable) markTouched(p.sheet, p.row, p.col);
                SheetOp op;
                op.kind = SheetOp::Kind::Delete;
                op.name = e.nameBefore;
                m_sheetOps.push_back(op);
            } else {
                book.setSheetName(e.sheet, e.nameBefore);
                if (!e.viewsBefore.isEmpty()) book.setCustomViews(e.viewsBefore);
                book.setSheetDeleted(e.sheet, false);
                calc->setSheetNames(e.sheet, QString(), e.nameBefore);
                sparklinesRead(e.rewrite);
                calc->undoSheetRewrite(e.rewrite);
                book.setSheetOrder(e.orderBefore);
                if (!m_sheetOps.empty() && m_sheetOps.back().kind == SheetOp::Kind::Delete && m_sheetOps.back().name == e.nameBefore) m_sheetOps.pop_back();
            }
            break;
        case SheetEdit::Kind::Rename:
            if (forward) {
                calc->setSheetNames(e.sheet, e.nameBefore, e.nameAfter);
                e.rewrite = Calculation::SheetRewrite();
                if (!calc->rewriteSheetReferences(e.nameBefore, e.nameAfter, &e.rewrite)) {
                    calc->setSheetNames(e.sheet, e.nameAfter, e.nameBefore);
                    return false;
                }
                book.setSheetName(e.sheet, e.nameAfter);
                if (!book.info().customViews.isEmpty()) {
                    QVector<jp::office::sheet::CustomView> renamed = book.info().customViews;
                    jp::office::sheet::renameCustomViewSheet(&renamed, e.nameBefore, e.nameAfter);
                    book.setCustomViews(renamed);
                }
                sparklinesRead(e.rewrite);
                for (const Calculation::EditRecord::Place &p : e.rewrite.rewritten)
                    if (!p.dataTable) markTouched(p.sheet, p.row, p.col);
                SheetOp op;
                op.kind = SheetOp::Kind::Rename;
                op.name = e.nameBefore;
                op.newName = e.nameAfter;
                m_sheetOps.push_back(op);
            } else {
                calc->setSheetNames(e.sheet, e.nameAfter, e.nameBefore);
                book.setSheetName(e.sheet, e.nameBefore);
                if (!book.info().customViews.isEmpty()) {
                    QVector<jp::office::sheet::CustomView> renamed = book.info().customViews;
                    jp::office::sheet::renameCustomViewSheet(&renamed, e.nameAfter, e.nameBefore);
                    book.setCustomViews(renamed);
                }
                sparklinesRead(e.rewrite);
                calc->undoSheetRewrite(e.rewrite);
                if (!m_sheetOps.empty() && m_sheetOps.back().kind == SheetOp::Kind::Rename && m_sheetOps.back().name == e.nameBefore && m_sheetOps.back().newName == e.nameAfter) m_sheetOps.pop_back();
            }
            break;
        case SheetEdit::Kind::Move: book.setSheetOrder(forward ? e.orderAfter : e.orderBefore); break;
        case SheetEdit::Kind::State:
            book.setSheetState(e.sheet, forward ? e.stateAfter : e.stateBefore);
            m_statesChanged.insert(e.sheet);
            break;
        case SheetEdit::Kind::TabColor:
            calc->setTabColor(e.sheet, forward ? e.colorAfter : e.colorBefore);
            m_tabColorsChanged.insert(e.sheet);
            break;
        case SheetEdit::Kind::IgnoredErrors:
            calc->setIgnoredErrors(e.sheet, forward ? e.ignoredAfter : e.ignoredBefore);
            m_ignoredChanged.insert(e.sheet);
            break;
        case SheetEdit::Kind::Scenarios:
            calc->setScenarios(e.sheet, forward ? e.scenariosAfter : e.scenariosBefore);
            m_scenariosChanged.insert(e.sheet);
            break;
        case SheetEdit::Kind::RichText:
            for (const SheetEdit::RichChange &r : e.richChanges) {
                const std::optional<jp::office::sheet::RichText> &v = forward ? r.after : r.before;
                if (v) m_rich[r.key] = *v;
                else m_rich.erase(r.key);
                m_touched.insert(r.key);
            }
            Q_EMIT richTextChanged(e.sheet);
            break;
        case SheetEdit::Kind::Validations:
            calc->setValidations(e.sheet, forward ? e.rulesAfter : e.rulesBefore);
            m_validationsChanged.insert(e.sheet);
            if (jp::office::sheet::validationExtensionsDiffer(e.rulesBefore, e.rulesAfter)) m_validationExtensionChanged.insert(e.sheet);
            break;
        case SheetEdit::Kind::Sparklines:
            calc->setSparklines(e.sheet, forward ? e.sparksAfter : e.sparksBefore);
            m_sparklinesChanged.insert(e.sheet);
            break;
        }
        m_sheetsListed = true;
    }
    return true;
}

} // namespace jp::crunch
