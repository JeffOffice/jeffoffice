// Get Data in an open workbook: the rows read from a file are put on the sheet as a table that remembers where they came from, and read again by Refresh. Each is one step of Undo, and nothing
// is changed when it is not ok.
#include "sheetedit/editsession.h"

#include "sheet/datasource.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSet>

namespace jp::crunch {

using namespace jp::office;
using namespace jp::office::sheet;
using jp::calc::Value;

namespace {

constexpr int kMaxDataTablesInWorkbook = 20000;

QStringList uniqueNames(const QStringList &header)
{
    QStringList out;
    QSet<QString> used;
    for (int i = 0; i < header.size(); ++i) {
        QString name = header[i].trimmed().left(255);
        if (name.isEmpty()) name = QStringLiteral("Column%1").arg(i + 1);
        QString candidate = name;
        for (int n = 2; used.contains(candidate.toLower()); ++n) candidate = name.left(250) + QString::number(n);
        used.insert(candidate.toLower());
        out << candidate;
    }
    return out;
}

// Whether a formula's text has a reference (A1, $A$1:B2, B:B, with or without a sheet in front) to a cell of `sheet` that is in one of `ranges`. Text in quotes is not read; a word that only looks like a cell
// (LOG10( ) is not one. A reference with no sheet is to `own` (-1: to none).
bool refersToRanges(const QString &formula, int own, const QStringList &sheetNames, int sheet, const QVector<CellRange> &ranges)
{
    static const QRegularExpression ref(QStringLiteral("(?<![A-Za-z0-9_.!'$])(?:(?:'((?:[^']|'')+)'|([A-Za-z_][A-Za-z0-9_.]*))!)?(\\$?[A-Za-z]{1,3}\\$?[0-9]{1,7}|\\$?[A-Za-z]{1,3})(?::(\\$?[A-Za-z]{1,3}\\$?[0-9]{1,7}|\\$?[A-Za-z]{1,3}))?(?![A-Za-z0-9_(])"));
    QString text;
    bool quoted = false;
    for (const QChar c : formula) {
        if (c == QLatin1Char('"')) quoted = !quoted;
        else if (!quoted) text += c;
    }
    auto colOf = [](QString letters, quint32 *col) {
        letters.remove(QLatin1Char('$'));
        int i = 0;
        quint32 v = 0;
        for (; i < letters.size() && letters[i].isLetter(); ++i) v = v * 26 + quint32(letters[i].toUpper().unicode() - 'A' + 1);
        if (i == 0 || i > 3) return false;
        *col = v - 1;
        return true;
    };
    auto parse = [&](const QString &part, quint32 *row, quint32 *col) {
        QString p = part;
        p.remove(QLatin1Char('$'));
        int digits = 0;
        while (digits < p.size() && p[p.size() - 1 - digits].isDigit()) ++digits;
        if (digits == 0) {
            *row = 0;
            return colOf(p, col);
        }
        *row = p.right(digits).toUInt() - 1;
        return colOf(p.left(p.size() - digits), col);
    };
    QRegularExpressionMatchIterator it = ref.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString prefix = m.captured(1).isEmpty() ? m.captured(2) : QString(m.captured(1)).replace(QStringLiteral("''"), QStringLiteral("'"));
        int where = own;
        if (!prefix.isEmpty()) {
            where = -2;
            for (int i = 0; i < sheetNames.size(); ++i)
                if (sheetNames[i].compare(prefix, Qt::CaseInsensitive) == 0) where = i;
        }
        if (where != sheet) continue;
        const QString a = m.captured(3), b = m.captured(4);
        const bool wholeColumns = !a.isEmpty() && !a.contains(QRegularExpression(QStringLiteral("[0-9]")));
        if (wholeColumns && b.isEmpty()) continue;   // (a bare word is a name, not a reference)
        quint32 r1 = 0, c1 = 0, r2 = 0, c2 = 0;
        if (!parse(a, &r1, &c1)) continue;
        if (b.isEmpty()) {
            r2 = r1;
            c2 = c1;
        } else if (!parse(b, &r2, &c2)) continue;
        if (r2 < r1) std::swap(r1, r2);
        if (c2 < c1) std::swap(c1, c2);
        if (wholeColumns) {
            r1 = 0;
            r2 = 1048575;
        }
        for (const CellRange &r : ranges)
            if (!(r2 < r.row1 || r1 > r.row2 || c2 < r.col1 || c1 > r.col2)) return true;
    }
    return false;
}

}   // namespace

EditSession::ChangedColumns EditSession::usesOfChangedColumns(int table, const DataRows &data, const QVector<char> &kinds, int most)
{
    ChangedColumns out;
    Workbook &book = *m_book->book;
    if (table < 0 || table >= book.tables().size()) return out;
    const Table was = book.tables()[table];
    out.sheet = was.sheet;
    const QStringList names = uniqueNames(data.header);
    // (a column is changed when it is gone or another one is in its place; the same name is the same column, and a new name over the same values is a rename)
    const int oldRows = int(was.row2 - was.row1);
    for (int c = 0; c < was.columns.size(); ++c) {
        bool same = c < names.size() && names[c].compare(was.columns[c], Qt::CaseInsensitive) == 0;
        if (!same && c < names.size() && !data.rows.isEmpty() && oldRows > 0) {
            same = true;
            for (int i = 0; i < std::min<int>({20, int(data.rows.size()), oldRows}) && same; ++i) {
                const CellChange now = dataCell(was.sheet, quint32(was.row1 + 1 + i), quint32(was.col1 + c), data.rows[i].value(c), kinds.value(c, 't'));
                const QString nowText = now.after.value.isNumber() ? now.after.value.debug() : QStringLiteral("s:") + data.rows[i].value(c).text;
                const QString oldText = valueAt(was.sheet, quint32(was.row1 + 1 + i), quint32(was.col1 + c)).debug();
                if (nowText != oldText && !(data.rows[i].value(c).text.isEmpty() && oldText.isEmpty())) same = false;
            }
        }
        if (same) continue;
        CellRange r;
        r.valid = true;
        r.row1 = was.row1;
        r.row2 = was.row2;
        r.col1 = r.col2 = quint32(was.col1 + c);
        out.ranges.push_back(r);
    }
    if (out.ranges.isEmpty()) return out;
    QStringList sheetNames;
    for (const jp::office::sheet::SheetEntry &se : book.info().sheets) sheetNames << (se.deleted ? QString() : se.name);
    const QString here = was.sheet >= 0 && was.sheet < sheetNames.size() ? sheetNames[was.sheet] : QString();
    // defined names
    for (int id = 0; id < m_nameTable.slots() && out.uses.size() < most; ++id) {
        const NameEntry &e = m_nameTable.at(id);
        QString text;
        if (!e.alive || !m_book->calc->nameText(e.scope, e.name, &text)) continue;
        if (refersToRanges(text, e.scope, sheetNames, was.sheet, out.ranges)) out.uses << tr("the name \"%1\"").arg(e.name);
    }
    // conditional formats
    for (int i = 0; i < m_book->calc->sheetCount() && out.uses.size() < most; ++i)
        for (const CondRule &rule : condRules(i)) {
            bool uses = refersToRanges(rule.formula1, i, sheetNames, was.sheet, out.ranges) || refersToRanges(rule.formula2, i, sheetNames, was.sheet, out.ranges);
            if (i == was.sheet)
                for (const CellRange &rr : rule.ranges)
                    for (const CellRange &r : out.ranges)
                        if (!(rr.row2 < r.row1 || rr.row1 > r.row2 || rr.col2 < r.col1 || rr.col1 > r.col2)) uses = true;
            if (uses) {
                out.uses << tr("a conditional format on the sheet \"%1\"").arg(i < sheetNames.size() ? sheetNames[i] : QString());
                break;
            }
        }
    // formulas in cells (the table's own cells are the file's)
    if (out.uses.size() < most) {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (hold) {
            hold->calculation()->forEachFormulaText([&](int sheet, quint32 row, quint32 col, const QString &text) {
                if (out.uses.size() >= most) return;
                if (sheet == was.sheet && row >= was.row1 && row <= was.row2 && col >= was.col1 && col <= was.col2) return;
                if (refersToRanges(text, sheet, sheetNames, was.sheet, out.ranges))
                    out.uses << tr("the formula in %1!%2").arg(sheet < sheetNames.size() ? sheetNames[sheet] : QString(), jp::office::sheet::cellName(row, col));
            });
            hold->calculation()->forEachArrayFormulaText([&](int sheet, quint32 row, quint32 col, const QString &text) {
                if (out.uses.size() >= most) return;
                if (sheet == was.sheet && row >= was.row1 && row <= was.row2 && col >= was.col1 && col <= was.col2) return;
                if (refersToRanges(text, sheet, sheetNames, was.sheet, out.ranges))
                    out.uses << tr("the formula in %1!%2").arg(sheet < sheetNames.size() ? sheetNames[sheet] : QString(), jp::office::sheet::cellName(row, col));
            });
        }
    }
    auto sheetName = [&](int i) { return i < sheetNames.size() ? sheetNames[i] : QString(); };
    auto overlaps = [&](const CellRange &a) {
        for (const CellRange &r : out.ranges)
            if (!(a.row2 < r.row1 || a.row1 > r.row2 || a.col2 < r.col1 || a.col1 > r.col2)) return true;
        return false;
    };
    // the names the file keeps for the ranges of an advanced filter and of consolidation (the print area and titles say where to print, and read no data)
    for (const jp::office::sheet::DefinedName &n : book.info().definedNames) {
        if (out.uses.size() >= most) break;
        const bool advanced = n.name.compare(QLatin1String("_xlnm.Criteria"), Qt::CaseInsensitive) == 0 || n.name.compare(QLatin1String("_xlnm.Extract"), Qt::CaseInsensitive) == 0;
        const bool consolidation = n.name.compare(QLatin1String("_xlnm.Consolidate_Area"), Qt::CaseInsensitive) == 0;
        if ((advanced || consolidation) && refersToRanges(n.ref, n.localSheet, sheetNames, was.sheet, out.ranges))
            out.uses << (advanced ? tr("an advanced filter on the sheet \"%1\"") : tr("the consolidation range on the sheet \"%1\"")).arg(sheetName(n.localSheet));
    }
    // rules of validation (for the cells of the column, or reading it), sparklines, scenarios, and links to a place
    for (int i = 0; i < m_book->calc->sheetCount() && out.uses.size() < most; ++i) {
        for (const jp::office::sheet::Validation &v : validationsOf(i)) {
            if (v.type == jp::office::sheet::Validation::Type::Any) continue;
            bool uses = refersToRanges(v.formula1, i, sheetNames, was.sheet, out.ranges) || refersToRanges(v.formula2, i, sheetNames, was.sheet, out.ranges);
            if (i == was.sheet)
                for (const CellRange &rr : v.ranges) uses = uses || overlaps(rr);
            if (uses) {
                out.uses << tr("a validation rule on the sheet \"%1\"").arg(sheetName(i));
                break;
            }
        }
        bool sparks = false;
        for (const jp::office::sheet::SparklineGroup &g : sparklinesOf(i)) {
            sparks = sparks || refersToRanges(g.dateRange, i, sheetNames, was.sheet, out.ranges);
            for (const jp::office::sheet::Sparkline &sp : g.sparklines) sparks = sparks || refersToRanges(sp.source, i, sheetNames, was.sheet, out.ranges);
        }
        if (sparks) out.uses << tr("a sparkline on the sheet \"%1\"").arg(sheetName(i));
        bool scenario = false;
        for (const jp::office::sheet::Scenario &sc : scenariosOf(i).list)
            for (const jp::office::sheet::ScenarioCell &cell : sc.cells) scenario = scenario || (!cell.deleted && refersToRanges(cell.ref, i, sheetNames, was.sheet, out.ranges));
        if (scenario) out.uses << tr("a scenario on the sheet \"%1\"").arg(sheetName(i));
        bool linked = false;
        for (const jp::office::sheet::LinkSpec &l : m_anchors.links(i)) linked = linked || (!l.location.isEmpty() && refersToRanges(l.location, i, sheetNames, was.sheet, out.ranges));
        if (linked) out.uses << tr("a link on the sheet \"%1\"").arg(sheetName(i));
    }
    // pivot tables made from cells of the column
    {
        const jp::office::sheet::PivotBook &pb = book.pivots();
        for (int c = 0; c < pb.cacheCount() && out.uses.size() < most; ++c) {
            const jp::office::sheet::PivotCacheEntry &entry = pb.cache(c);
            if (entry.external || entry.sourceSheet != was.sheet || !entry.source.valid || !overlaps(entry.source)) continue;
            const std::vector<int> tablesOfIt = pb.tablesOfCache(c);
            QString name;
            if (!tablesOfIt.empty()) {
                const std::shared_ptr<const jp::office::sheet::PivotTable> t = pb.table(tablesOfIt[0]).table;
                if (t) name = t->name;
            }
            out.uses << tr("the pivot table \"%1\"").arg(name);
        }
    }
    return out;
}

bool EditSession::readsChangedColumns(const QString &text, int ownSheet, const ChangedColumns &changed) const
{
    QStringList sheetNames;
    for (const jp::office::sheet::SheetEntry &se : m_book->book->info().sheets) sheetNames << (se.deleted ? QString() : se.name);
    return !changed.ranges.isEmpty() && refersToRanges(text, ownSheet, sheetNames, changed.sheet, changed.ranges);
}

QStringList EditSession::dataTableNames(const QStringList &header) const { return uniqueNames(header); }

bool EditSession::cellsHoldData(int sheet, const CellRange &range) const { return !cellsEmpty(sheet, range); }

// One cell of loaded data: text stays text (a value that begins with = is never a formula), a number, true or false, or a date is put in as that.
CellChange EditSession::dataCell(int sheet, quint32 row, quint32 col, const DataCell &cell, char kind)
{
    if (cell.kind == 0 && cell.text.isEmpty()) {
        const Calculation::CellContent before = m_book->calc->content(sheet, row, col, false);
        return before.exists ? clearedCell(sheet, row, col) : textCell(sheet, row, col, QString());
    }
    if (kind == 'n') {
        bool ok = false;
        const double d = cell.text.toDouble(&ok);
        if (ok) {
            CellChange ch = textCell(sheet, row, col, QString());
            ch.after.value = Value::number(d);
            ch.textToShare = false;
            return ch;
        }
    } else if (kind == 'b') {
        CellChange ch = textCell(sheet, row, col, QString());
        ch.after.value = Value::boolean(cell.text.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0);
        ch.textToShare = false;
        return ch;
    } else if (kind == 'd') {
        CellChange typed;
        bool none = false;
        Outcome problem;
        if (typedChange(sheet, row, col, cell.text, &typed, &none, &problem) && !none && !typed.after.isFormula && typed.after.value.isNumber()) return typed;
    }
    return textCell(sheet, row, col, cell.text);
}

EditSession::Outcome EditSession::placeDataTable(int sheet, quint32 row, quint32 col, const DataRows &data, const QVector<char> &kinds, const QString &source, bool replace, int *made)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) return refuse(why);
    Workbook &book = *m_book->book;
    if (data.header.isEmpty() || data.rows.isEmpty()) return refuse(tr("There are no rows to load."));
    if (source.size() > jp::office::sheet::kMaxDataSourceChars) return refuse(tr("The steps of this query are too long to be saved with the table."));
    if (m_book->calc->sheet(sheet).isProtected) return refuse(tr("This sheet is protected, so a table can't be put on it."));
    if (book.tables().size() >= kMaxDataTablesInWorkbook) return refuse(tr("The workbook has as many tables as JeffCrunch works with."));
    const qint64 columns = data.header.size(), rows = qint64(data.rows.size()) + 1;
    if (qint64(col) + columns > 16384 || qint64(row) + rows > 1048576) return refuse(tr("There is no room for the table there: it needs %1 rows and %2 columns from the chosen cell.").arg(rows).arg(columns));
    CellRange r;
    r.valid = true;
    r.row1 = row;
    r.col1 = col;
    r.row2 = quint32(row + rows - 1);
    r.col2 = quint32(col + columns - 1);
    if (!tableFree(sheet, r, -1, &why)) return refuse(why);
    for (const CellRange &m : m_book->calc->mergesOf(sheet))
        if (!(m.row2 < r.row1 || m.row1 > r.row2 || m.col2 < r.col1 || m.col1 > r.col2)) return refuse(tr("Merged cells can't be in a table. Unmerge them first."));
    bool arrayInside = false;
    m_book->calc->sheet(sheet).cells.forEachInRange(r.row1, r.col1, r.row2, r.col2, [&](quint32, quint32, const Cell &c) {
        if (c.flags & (ArrayMember | ArrayFormula | DataTable)) {
            arrayInside = true;
            return false;
        }
        return true;
    });
    if (arrayInside) return refuse(tr("An array formula or a data table is in those cells, so they can't be a table."));
    if (!replace && !cellsEmpty(sheet, r)) return refuse(tr("Those cells are not empty."));
    const QStringList names = uniqueNames(data.header);
    Step step;
    for (qint64 c = 0; c < columns; ++c) step.cells.push_back(textCell(sheet, row, quint32(col + c), names[int(c)]));
    for (int i = 0; i < data.rows.size(); ++i)
        for (qint64 c = 0; c < columns; ++c) step.cells.push_back(dataCell(sheet, quint32(row + 1 + i), quint32(col + c), data.rows[i].value(int(c)), kinds.value(int(c), 't')));
    Table t;
    t.sheet = sheet;
    t.row1 = r.row1;
    t.col1 = r.col1;
    t.row2 = r.row2;
    t.col2 = r.col2;
    t.headerRows = 1;
    t.columns = names;
    t.info.resize(names.size());
    for (int i = 0; i < t.info.size(); ++i) t.info[i].id = i + 1;
    QStringList taken = tableNames(kMaxDataTablesInWorkbook);
    for (int id = 0; id < m_nameTable.slots(); ++id)
        if (m_nameTable.at(id).alive) taken << m_nameTable.at(id).name;
    t.name = freshTableName(taken);
    t.part = book.freshTablePart();
    t.id = book.freshTableId();
    t.styleName = QStringLiteral("TableStyleMedium2");
    t.showRowStripes = true;
    t.filterButtons = true;
    t.dataSource = source;
    TableEdit e;
    e.kind = TableEdit::Kind::Insert;
    e.index = int(book.tables().size());
    e.after = t;
    step.tables.push_back(std::move(e));
    out = pushTableStep(std::move(step), tr("Getting data"));
    if (out.ok && made) *made = int(book.tables().size()) - 1;
    return out;
}

EditSession::Outcome EditSession::refreshDataTable(int table, const DataRows &data, const QVector<char> &kinds, const QStringList &fileColumns, bool onlyCheck, const QString &newSource)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    QString why;
    if (!canEdit(&why)) return refuse(why);
    Workbook &book = *m_book->book;
    if (table < 0 || table >= book.tables().size()) return refuse(tr("That table is not there."));
    const Table was = book.tables()[table];
    if (!canEditSheet(was.sheet, &why)) return refuse(why);
    if (m_book->calc->sheet(was.sheet).isProtected) return refuse(tr("This sheet is protected, so the table can't be changed."));
    if (was.dataSource.isEmpty()) return refuse(tr("This table was not made by Get Data, so it has no file to read again."));
    if (newSource.size() > jp::office::sheet::kMaxDataSourceChars) return refuse(tr("The steps of this query are too long to be saved with the table."));
    if (was.headerRows != 1 || was.totalsRows != 0) return refuse(tr("The table has a row of totals or no row of names. Take the row of totals off first, and refresh again."));
    const QStringList names = uniqueNames(data.header);
    // Which column of the table each column of the file goes to. The columns the person added beside the file's are left as they are: only a change in the file's own columns refuses.
    QVector<int> colOf(names.size(), -1);
    auto tableColumn = [&](const QString &name) {
        for (int c = 0; c < was.columns.size(); ++c)
            if (was.columns[c].compare(name, Qt::CaseInsensitive) == 0) return c;
        return -1;
    };
    if (!fileColumns.isEmpty()) {
        QStringList missing, added;
        auto has = [](const QStringList &list, const QString &name) {
            for (const QString &n : list)
                if (n.compare(name, Qt::CaseInsensitive) == 0) return true;
            return false;
        };
        for (const QString &n : fileColumns)
            if (!has(names, n)) missing << n;
        for (const QString &n : names)
            if (!has(fileColumns, n)) added << n;
        if (!missing.isEmpty() || !added.isEmpty()) {
            QString say = tr("The columns in the file have changed, so nothing was changed.");
            if (!missing.isEmpty()) say += QLatin1Char(' ') + tr("The file no longer has: %1.").arg(missing.join(QStringLiteral(", ")));
            if (!added.isEmpty()) say += QLatin1Char(' ') + tr("The file now also has: %1.").arg(added.join(QStringLiteral(", ")));
            return refuse(say + QLatin1Char(' ') + tr("Make the table again with Get Data, or put the columns back in the file."));
        }
        for (int i = 0; i < names.size(); ++i) {
            colOf[i] = tableColumn(names[i]);
            if (colOf[i] < 0) return refuse(tr("The table no longer has the column \"%1\" that came from the file, so nothing was changed.").arg(names[i]));
        }
    } else {
        // (a link made before the file's columns were kept: the file's columns must be the table's first ones, in order)
        if (names.size() > was.columns.size()) return refuse(tr("The columns in the file are not the table's (the file has %1 and the table has %2), so nothing was changed.").arg(names.size()).arg(was.columns.size()));
        for (int i = 0; i < names.size(); ++i) {
            if (names[i].compare(was.columns[i], Qt::CaseInsensitive) != 0) return refuse(tr("The columns in the file are not the table's, so nothing was changed. The first one that differs is \"%1\".").arg(names[i]));
            colOf[i] = i;
        }
    }
    if (data.rows.isEmpty()) return refuse(tr("The file now has no rows, so nothing was changed."));
    const qint64 newLast = qint64(was.row1) + data.rows.size();
    if (newLast >= 1048576) return refuse(tr("The rows would go past the end of the sheet, so nothing was changed."));
    Table now = was;
    if (!newSource.isEmpty()) now.dataSource = newSource;
    now.row2 = quint32(newLast);
    now.fileRow2 = now.row2;
    CellRange grown;
    grown.valid = true;
    grown.row1 = was.row2 + 1;
    grown.row2 = now.row2;
    grown.col1 = was.col1;
    grown.col2 = was.col2;
    if (now.row2 > was.row2) {
        if (!cellsEmpty(was.sheet, grown) || !tableFree(was.sheet, [&] { CellRange all = grown; all.row1 = was.row1; return all; }(), table, nullptr)) return refuse(tr("There is no room under the table for the new rows, so nothing was changed."));
        for (const CellRange &m : m_book->calc->mergesOf(was.sheet))
            if (!(m.row2 < grown.row1 || m.row1 > grown.row2 || m.col2 < grown.col1 || m.col1 > grown.col2)) return refuse(tr("Merged cells are under the table, so nothing was changed."));
    }
    if (onlyCheck) return out;
    Step step;
    for (int i = 0; i < data.rows.size(); ++i)
        for (int c = 0; c < names.size(); ++c) step.cells.push_back(dataCell(was.sheet, quint32(was.row1 + 1 + i), quint32(was.col1 + colOf[c]), data.rows[i].value(c), kinds.value(c, 't')));
    // (rows the table had and the file has no more of)
    for (quint32 rr = now.row2 + 1; rr <= was.row2; ++rr)
        for (quint32 cc = was.col1; cc <= was.col2; ++cc) {
            const Calculation::CellContent before = m_book->calc->content(was.sheet, rr, cc, false);
            if (before.exists) step.cells.push_back(clearedCell(was.sheet, rr, cc));
        }
    // (the rows the table gained take the formulas of the columns the person added, as a table that grows does)
    if (now.row2 > was.row2) {
        QVector<bool> fromFile(was.columns.size(), false);
        for (int c : colOf) fromFile[c] = true;
        for (int c = 0; c < was.columns.size() && c < was.info.size(); ++c) {
            if (fromFile[c] || was.info[c].calcFormula.isEmpty()) continue;
            FillEdit f;
            f.sheet = was.sheet;
            f.col = was.col1 + quint32(c);
            f.row1 = was.row2 + 1;
            f.row2 = now.row2;
            f.formula = was.info[c].calcFormula;
            f.base = now.dataFirst();
            step.fills.push_back(std::move(f));
        }
    }
    TableEdit e;
    e.kind = TableEdit::Kind::Replace;
    e.index = table;
    e.before = was;
    e.after = now;
    step.tables.push_back(std::move(e));
    out = pushTableStep(std::move(step), tr("Refreshing data"));
    return out;
}

// A query whose steps were edited: the table takes the new columns and rows, in the order the steps made them, in one step of Undo. The table must hold only the file's own columns (`fileColumns`, as
// the table was made or last refreshed): a column the person added is not carried over, so the change is refused. A formula that names one of the table's columns is not rewritten, so the change is refused
// when a column that formula could name would go or change its name.
EditSession::Outcome EditSession::reshapeDataTable(int table, const DataRows &data, const QVector<char> &kinds, const QStringList &fileColumns, const QString &newSource)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    QString why;
    if (!canEdit(&why)) return refuse(why);
    Workbook &book = *m_book->book;
    if (table < 0 || table >= book.tables().size()) return refuse(tr("That table is not there."));
    const Table was = book.tables()[table];
    if (!canEditSheet(was.sheet, &why)) return refuse(why);
    if (m_book->calc->sheet(was.sheet).isProtected) return refuse(tr("This sheet is protected, so the table can't be changed."));
    if (was.dataSource.isEmpty()) return refuse(tr("This table was not made by Get Data, so it has no file to read again."));
    if (newSource.size() > jp::office::sheet::kMaxDataSourceChars) return refuse(tr("The steps of this query are too long to be saved with the table."));
    if (was.headerRows != 1 || was.totalsRows != 0) return refuse(tr("The table has a row of totals or no row of names. Take the row of totals off first, and try again."));
    if (fileColumns.isEmpty()) return refuse(tr("This table was made before its columns were kept, so its steps can't be changed here. Make the table again with Get Data."));
    if (was.filter.active()) return refuse(tr("The table's filter is on. Clear the filter first, and try again."));
    if (data.header.isEmpty() || data.rows.isEmpty()) return refuse(tr("There are no rows to load."));
    auto has = [](const QStringList &list, const QString &name) {
        for (const QString &n : list)
            if (n.compare(name, Qt::CaseInsensitive) == 0) return true;
        return false;
    };
    for (const QString &c : was.columns)
        if (!has(fileColumns, c)) return refuse(tr("The table has a column that was added beside the file's, \"%1\", and it would be lost. Take that column out of the table first, and try again.").arg(c));
    const QStringList names = uniqueNames(data.header);
    const qint64 columns = names.size(), rows = qint64(data.rows.size()) + 1;
    if (qint64(was.col1) + columns > 16384 || qint64(was.row1) + rows > 1048576) return refuse(tr("There is no room for the table there: it needs %1 rows and %2 columns from its first cell.").arg(rows).arg(columns));
    bool sameNames = names.size() == was.columns.size();
    for (const QString &n : names)
        if (!has(was.columns, n)) sameNames = false;
    if (!sameNames) {
        // (formulas that name a column of this table by its name)
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) return refuse(tr("The workbook is busy. Try again in a moment."));
        bool named = false;
        const QString lookFor = was.name + QLatin1Char('[');
        hold->calculation()->forEachFormulaText([&](int, quint32, quint32, const QString &text) {
            if (!named && text.contains(lookFor, Qt::CaseInsensitive)) named = true;
        });
        if (named) return refuse(tr("A formula uses this table's columns by name, and the columns are changing. Change that formula first, and try again."));
    }
    {
        const ChangedColumns used = usesOfChangedColumns(table, data, kinds);
        if (!used.uses.isEmpty()) return refuse(tr("These read columns of this table by their place, and would read other data after the change: %1. Change them first, and try again.").arg(used.uses.join(QStringLiteral(", "))));
    }
    CellRange r;
    r.valid = true;
    r.row1 = was.row1;
    r.col1 = was.col1;
    r.row2 = quint32(was.row1 + rows - 1);
    r.col2 = quint32(was.col1 + columns - 1);
    if (!tableFree(was.sheet, r, table, &why)) return refuse(why);
    for (const CellRange &m : m_book->calc->mergesOf(was.sheet))
        if (!(m.row2 < r.row1 || m.row1 > r.row2 || m.col2 < r.col1 || m.col1 > r.col2)) return refuse(tr("Merged cells are in the way, so nothing was changed."));
    // (the cells the table gains must be empty: the ones it already had are the file's)
    for (int part = 0; part < 2; ++part) {
        CellRange extra = r;
        if (part == 0) extra.row1 = std::max<quint32>(r.row1, was.row2 + 1);
        else {
            extra.col1 = std::max<quint32>(r.col1, was.col2 + 1);
            extra.row2 = std::min<quint32>(r.row2, was.row2);
        }
        if (extra.row1 > extra.row2 || extra.col1 > extra.col2) continue;
        if (!cellsEmpty(was.sheet, extra)) return refuse(tr("There is no room for the table's new cells: something is next to it or under it. Nothing was changed."));
    }
    Step step;
    for (qint64 c = 0; c < columns; ++c) step.cells.push_back(textCell(was.sheet, was.row1, quint32(was.col1 + c), names[int(c)]));
    for (int i = 0; i < data.rows.size(); ++i)
        for (qint64 c = 0; c < columns; ++c) step.cells.push_back(dataCell(was.sheet, quint32(was.row1 + 1 + i), quint32(was.col1 + c), data.rows[i].value(int(c)), kinds.value(int(c), 't')));
    // (what the table had and has no more)
    for (quint32 rr = was.row1; rr <= was.row2; ++rr)
        for (quint32 cc = was.col1; cc <= was.col2; ++cc) {
            if (rr <= r.row2 && cc <= r.col2) continue;
            if (m_book->calc->content(was.sheet, rr, cc, false).exists) step.cells.push_back(clearedCell(was.sheet, rr, cc));
        }
    Table now = was;
    now.dataSource = newSource.isEmpty() ? was.dataSource : newSource;
    now.row2 = r.row2;
    now.col2 = r.col2;
    now.fileRow2 = now.row2;
    now.fileCol2 = now.col2;
    now.columns = names;
    now.info.clear();
    now.info.resize(names.size());
    for (int i = 0; i < now.info.size(); ++i) now.info[i].id = i + 1;
    if (now.filter.valid()) now.filter.ref = r;
    TableEdit e;
    e.kind = TableEdit::Kind::Replace;
    e.index = table;
    e.before = was;
    e.after = now;
    step.tables.push_back(std::move(e));
    return pushTableStep(std::move(step), tr("Editing a query"));
}

// Takes the link to a file off every table that has one (Inspect): the tables and their cells stay. One step of Undo.
EditSession::Outcome EditSession::removeDataLinks(int *removed)
{
    Outcome out;
    QString why;
    if (!canEdit(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    Step step;
    const QVector<Table> &all = m_book->book->tables();
    for (int i = 0; i < all.size(); ++i) {
        if (all[i].dataSource.isEmpty()) continue;
        TableEdit e;
        e.kind = TableEdit::Kind::Replace;
        e.index = i;
        e.before = all[i];
        e.after = all[i];
        e.after.dataSource.clear();
        step.tables.push_back(std::move(e));
    }
    if (removed) *removed = int(step.tables.size());
    return pushTableStep(std::move(step), tr("Removing links to files"));
}

int EditSession::dataLinkCount() const
{
    int n = 0;
    for (const Table &t : m_book->book->tables())
        if (!t.dataSource.isEmpty()) ++n;
    return n;
}

}   // namespace jp::crunch
