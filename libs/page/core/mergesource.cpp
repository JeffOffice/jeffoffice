#include "core/mergesource.h"

#include "calc/numfmt.h"
#include "io/zip.h"
#include "sheet/cellref.h"
#include "sheet/recalc.h"
#include "sheet/sheetreader.h"
#include "core/syslocale.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QXmlStreamReader>

namespace jp {

QVector<QStringList> parseDelimited(const QString &text, QChar sep, bool *truncated)
{
    QVector<QStringList> rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    qint64 cells = 0;
    bool cut = false;
    auto put = [&](QString &&c) {
        if (row.size() < kMostMergeColumns) row << c;
        else cut = true;
    };
    auto endRow = [&] {
        cells += row.size();
        rows << row;
        row.clear();
        if (cells > kMostMergeCells) {
            cut = true;
            return false;
        }
        return true;
    };
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text[i];
        if (quoted) {
            if (ch == '"') {
                if (i + 1 < text.size() && text[i + 1] == '"') { cell += '"'; ++i; }
                else quoted = false;
            } else cell += ch;
            continue;
        }
        if (ch == '"') quoted = true;
        else if (ch == sep) { put(std::move(cell)); cell.clear(); }
        else if (ch == '\n' || ch == '\r') {
            if (ch == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
            put(std::move(cell));
            cell.clear();
            if (!(row.size() == 1 && row[0].isEmpty())) { if (!endRow()) break; }
            else row.clear();
        } else cell += ch;
    }
    if (!cut && (!cell.isEmpty() || !row.isEmpty())) {
        put(std::move(cell));
        endRow();
    }
    if (truncated) *truncated = cut;
    return rows;
}

// A spreadsheet the workbook reader can't take (a package with no workbook part, say) is read for its first sheet's cells alone.
// A sheet part that is cut short or not well formed gives no rows, so a damaged file is never read as a shorter list.
static QVector<QStringList> readXlsx(const QByteArray &data, bool *truncated)
{
    QMap<QString, QByteArray> files;
    jp::readZip(data, files);
    QStringList shared;
    {
        const QByteArray part = files.value(QStringLiteral("xl/sharedStrings.xml"));
        QXmlStreamReader r(part);
        QString cur;
        bool inSi = false;
        while (!r.atEnd()) {
            r.readNext();
            if (r.isStartElement() && r.name() == u"si") { inSi = true; cur.clear(); }
            else if (r.isStartElement() && r.name() == u"t" && inSi) cur += r.readElementText();
            else if (r.isEndElement() && r.name() == u"si") { shared << cur; inSi = false; }
        }
        if (!part.isEmpty() && r.hasError()) return {};
    }
    QVector<QStringList> rows;
    qint64 cells = 0;
    QXmlStreamReader r(files.value(QStringLiteral("xl/worksheets/sheet1.xml")));
    QStringList row;
    int rowIndex = -1;
    QString cellRef, cellType;
    // A column from its letters ("C" is 2), or -1 past the 16,384 columns a
    // spreadsheet has (the row is padded up to the column).
    auto colOf = [](const QString &ref) {
        int c = 0;
        for (QChar ch : ref) {
            const QChar u = ch.toUpper();
            if (u < QLatin1Char('A') || u > QLatin1Char('Z')) break;
            c = c * 26 + (u.unicode() - 'A' + 1);
            if (c > 16384) return -1;
        }
        return c - 1;
    };
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement() && r.name() == u"row") { row.clear(); ++rowIndex; }
        else if (r.isStartElement() && r.name() == u"c") { cellRef = r.attributes().value("r").toString(); cellType = r.attributes().value("t").toString(); }
        else if (r.isStartElement() && (r.name() == u"v" || r.name() == u"t")) {
            QString v = r.readElementText();
            if (cellType == "s") v = shared.value(v.toInt());
            const int col = colOf(cellRef);
            if (col >= kMostMergeColumns) continue;
            while (row.size() < col) row << QString();
            if (col >= 0 && col == row.size()) row << v; else if (col >= 0 && col < row.size()) row[col] = v;
        } else if (r.isEndElement() && r.name() == u"row") {
            cells += row.size();
            if (cells > kMostMergeCells) {
                if (truncated) *truncated = true;
                return rows;
            }
            rows << row;
        }
    }
    if (r.hasError()) return {};
    return rows;
}

// ---- what of a workbook is read

static QString quotedPart(const QString &text)
{
    QString t = text;
    t.replace(QLatin1Char('`'), QLatin1String("``"));
    return QLatin1Char('`') + t + QLatin1Char('`');
}

QString SheetPick::queryText() const
{
    // (a name that belongs to one sheet keeps the sheet before it, the way a range does: `Sheet2$Total`; a name of the whole workbook or a table is just its name)
    if (!name.isEmpty()) return sheet.isEmpty() ? quotedPart(name) : quotedPart(sheet + QLatin1Char('$') + name);
    if (sheet.isEmpty() && range.isEmpty()) return QString();
    return quotedPart(sheet + QLatin1Char('$') + range);
}

// A defined name: a letter, an underscore, or a backslash first, then letters, digits, points, and underscores.
static bool nameLooksRight(const QString &t)
{
    if (t.isEmpty() || t.size() > 255) return false;
    for (int i = 0; i < t.size(); ++i)
        if (!(t[i].isLetter() || t[i] == QLatin1Char('_') || t[i] == QLatin1Char('\\') || (i > 0 && (t[i].isDigit() || t[i] == QLatin1Char('.'))))) return false;
    return true;
}

bool SheetPick::fromQueryText(const QString &text, SheetPick *out)
{
    QString t = text.trimmed();
    if (t.startsWith(QLatin1String("SELECT * FROM "), Qt::CaseInsensitive)) t = t.mid(14).trimmed();
    if (t.size() < 3 || t.size() > 2200) return false;
    QString inner;
    if (t.startsWith(QLatin1Char('`')) && t.endsWith(QLatin1Char('`'))) {
        t = t.mid(1, t.size() - 2);
        // (a backtick inside is doubled; one alone ends the name early, which is not a name)
        for (int i = 0; i < t.size(); ++i) {
            if (t[i] == QLatin1Char('`')) {
                if (i + 1 >= t.size() || t[i + 1] != QLatin1Char('`')) return false;
                ++i;
            }
            inner += t[i];
        }
    } else if (t.startsWith(QLatin1Char('[')) && t.endsWith(QLatin1Char(']'))) {
        // (the way another program writes it: [Sheet1$] or [Sheet1$A1:F200])
        inner = t.mid(1, t.size() - 2);
        if (inner.contains(QLatin1Char('[')) || inner.contains(QLatin1Char(']')) || inner.contains(QLatin1Char('`'))) return false;
        if (!inner.contains(QLatin1Char('$')) && !nameLooksRight(inner)) return false;
    } else {
        // (or bare: Sheet1$ or Sheet1$A1:F200, which has a dollar and neither a space nor a slash, so that a path is not one)
        for (const QChar c : t)
            if (c.isSpace() || c == QLatin1Char('\\') || c == QLatin1Char('/') || c == QLatin1Char('`') || c == QLatin1Char('[') || c == QLatin1Char(']') || c == QLatin1Char('"') || c == QLatin1Char('\'')) return false;
        if (!t.contains(QLatin1Char('$'))) return false;
        inner = t;
    }
    SheetPick p;
    const qsizetype dollar = inner.lastIndexOf(QLatin1Char('$'));
    if (dollar < 0) p.name = inner;
    else {
        p.sheet = inner.left(dollar);
        const QString cells = inner.mid(dollar + 1);
        if (!cells.isEmpty()) {
            p.range = normalizedRangeText(cells);
            if (p.range.isEmpty()) {
                // (not a block of cells: a name that belongs to the sheet, if it can be one)
                if (!nameLooksRight(cells)) return false;
                p.name = cells;
            }
        }
    }
    if (p.name.size() > 1000 || p.sheet.size() > 1000) return false;
    p.firstRowHeaders = out->firstRowHeaders;
    *out = p;
    return true;
}

QString SheetPick::label() const
{
    if (!name.isEmpty()) return sheet.isEmpty() ? name : name + QStringLiteral(" (") + sheet + QLatin1Char(')');
    if (range.isEmpty()) return sheet;
    return sheet.isEmpty() ? range : sheet + QStringLiteral(", ") + range;
}

QString normalizedRangeText(const QString &typed)
{
    namespace sh = jp::office::sheet;
    sh::CellRange r;
    const QString t = typed.trimmed();
    if (t.isEmpty() || t.size() > 40 || !sh::parseRangeRef(t, &r) || !r.valid) return QString();
    return sh::rangeName(r);
}

QString rangeProblem(const QString &typed)
{
    // (a whole column, A:A, or a whole row, 1:1, says so; anything else that is not a block of cells says what to type)
    static const QRegularExpression column(QStringLiteral("^\\$?[A-Za-z]{1,3}:\\$?[A-Za-z]{1,3}$"));
    static const QRegularExpression row(QStringLiteral("^\\$?[0-9]{1,7}:\\$?[0-9]{1,7}$"));
    const QString t = typed.trimmed();
    if (t.size() <= 40 && column.match(t).hasMatch()) return QCoreApplication::translate("Import", "Whole columns can't be used. Type a range like A1:F200.");
    if (t.size() <= 40 && row.match(t).hasMatch()) return QCoreApplication::translate("Import", "Whole rows can't be used. Type a range like A1:F200.");
    return QCoreApplication::translate("Import", "Type a range like A1:F200.");
}

bool isWorkbookFile(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QLatin1String("xlsx") || suffix == QLatin1String("xlsm") || suffix == QLatin1String("xls") || suffix == QLatin1String("ods") || suffix == QLatin1String("fods");
}

namespace {

// What the names a workbook has that a person may pick: not the ones the program itself keeps (print areas and the like).
bool usableName(const jp::office::sheet::DefinedName &n) { return !n.name.isEmpty() && !n.name.startsWith(QLatin1String("_xlnm.")) && !n.name.startsWith(QLatin1String("_xlfn.")); }

// "Sheet1!$A$1:$C$9" or "'My Sheet'!B2": the sheet's name and the cells. False for anything else (another workbook, several blocks, a formula, a whole column).
bool splitSheetRef(const QString &ref, QString *sheet, jp::office::sheet::CellRange *cells)
{
    QString t = ref.trimmed();
    if (t.size() > 2200) return false;
    int at = 0;
    QString name;
    if (t.startsWith(QLatin1Char('\''))) {
        for (at = 1; at < t.size(); ++at) {
            if (t[at] == QLatin1Char('\'')) {
                if (at + 1 < t.size() && t[at + 1] == QLatin1Char('\'')) { name += QLatin1Char('\''); ++at; continue; }
                break;
            }
            name += t[at];
        }
        if (at >= t.size()) return false;
        ++at;
        if (at >= t.size() || t[at] != QLatin1Char('!')) return false;
    } else {
        at = int(t.indexOf(QLatin1Char('!')));
        if (at < 0) return false;
        name = t.left(at);
    }
    *sheet = name;
    return jp::office::sheet::parseRangeRef(QStringView(t).mid(at + 1), cells) && cells->valid;
}


} // namespace

bool listWorkbookParts(const QString &path, WorkbookParts *out, QString *error)
{
    namespace sh = jp::office::sheet;
    sh::Workbook book;
    QString why;
    if (!book.openFile(path, &why)) {
        if (error) *error = why;
        return false;
    }
    const sh::WorkbookInfo &info = book.info();
    // (by their place in the file, so that the first is the sheet a list is read from when none is named)
    for (const sh::SheetEntry &e : info.sheets)
        if (!e.deleted && e.kind == sh::SheetKind::Worksheet) out->sheets << e.name;
    // (as many names as a person could scroll through)
    constexpr int kMostListed = 5000;
    // (a name that belongs to one sheet is listed with the sheet, "Total (Sheet2)": the same name may be on several sheets, and each is its own list)
    for (const sh::DefinedName &n : info.definedNames) {
        QString sheet;
        sh::CellRange cells;
        if (out->names.size() >= kMostListed || !usableName(n) || !splitSheetRef(n.ref, &sheet, &cells) || !out->sheets.contains(sheet, Qt::CaseInsensitive)) continue;
        QString scope;
        if (n.localSheet >= 0) {
            if (n.localSheet >= info.sheets.size()) continue;
            scope = info.sheets[n.localSheet].name;
        }
        const QString label = scope.isEmpty() ? n.name : n.name + QStringLiteral(" (") + scope + QLatin1Char(')');
        if (out->names.contains(label, Qt::CaseInsensitive)) continue;
        out->names << label;
        out->nameBare << n.name;
        out->nameSheets << scope;
    }
    for (const sh::Table &t : book.tables())
        if (out->tables.size() < kMostListed && !t.name.isEmpty() && !out->tables.contains(t.name, Qt::CaseInsensitive)) out->tables << t.name;
    return true;
}

// Where in the workbook a pick points: the sheet (counted from 0) and the cells. Whole: the cells are not given (the used cells of the sheet).
static bool resolvePick(jp::office::sheet::Workbook &book, const jp::office::sheet::WorkbookSource &src, const SheetPick &pick, int *sheet, jp::office::sheet::CellRange *cells, bool *whole, QString *error)
{
    namespace sh = jp::office::sheet;
    *whole = false;
    cells->valid = false;
    auto say = [&](const QString &m) { if (error) *error = m; return false; };
    if (!pick.name.isEmpty()) {
        const QString key = pick.name.toCaseFolded();
        for (const sh::Table &t : book.tables()) {
            if (!pick.sheet.isEmpty() || t.name.toCaseFolded() != key) continue;
            if (t.sheet < 0 || t.sheet >= src.sheetCount()) break;
            *sheet = t.sheet;
            cells->row1 = t.row1; cells->col1 = t.col1; cells->col2 = t.col2;
            cells->row2 = quint32(std::max<qint64>(t.dataLast(), qint64(t.row1)));
            cells->valid = true;
            return true;
        }
        const sh::DefinedName *found = nullptr;
        const QString scope = pick.sheet.toCaseFolded();
        const QVector<sh::SheetEntry> &places = book.info().sheets;
        for (const sh::DefinedName &n : book.info().definedNames) {
            if (!usableName(n) || n.name.toCaseFolded() != key) continue;
            if (!scope.isEmpty()) {
                // (a name of one sheet: the one of that sheet)
                if (n.localSheet >= 0 && n.localSheet < places.size() && places[n.localSheet].name.toCaseFolded() == scope) { found = &n; break; }
                continue;
            }
            // (no sheet kept with it: the name of the whole workbook, else the first)
            if (!found || (found->localSheet >= 0 && n.localSheet < 0)) found = &n;
        }
        if (!found) return say(QCoreApplication::translate("Import", "The name %1 is not in this workbook.").arg(pick.name));
        QString sheetName;
        if (!splitSheetRef(found->ref, &sheetName, cells)) return say(QCoreApplication::translate("Import", "The name %1 does not stand for one block of cells on a sheet of this workbook. Choose another name or type a range.").arg(pick.name));
        *sheet = src.sheetIndex(sheetName);
        if (*sheet < 0) return say(QCoreApplication::translate("Import", "The name %1 does not stand for one block of cells on a sheet of this workbook. Choose another name or type a range.").arg(pick.name));
        return true;
    }
    *sheet = 0;
    if (!pick.sheet.isEmpty()) {
        *sheet = src.sheetIndex(pick.sheet);
        if (*sheet < 0) return say(QCoreApplication::translate("Import", "The sheet %1 is not in this workbook.").arg(pick.sheet));
    }
    if (pick.range.isEmpty()) {
        *whole = true;
        return true;
    }
    if (pick.range.trimmed().size() > 40 || !sh::parseRangeRef(pick.range.trimmed(), cells) || !cells->valid) return say(rangeProblem(pick.range));
    return true;
}

bool readSpreadsheetRows(const QString &path, QVector<QStringList> *rows, QString *error, bool *truncated, const SheetPick *pick, qint64 *mergeSteps)
{
    namespace sh = jp::office::sheet;
    sh::Workbook book;
    QString why;
    const bool picked = pick && !(pick->name.isEmpty() && pick->sheet.isEmpty() && pick->range.isEmpty());
    if (!book.openFile(path, &why)) {
        if (!picked && (path.endsWith(QLatin1String(".xlsx"), Qt::CaseInsensitive) || path.endsWith(QLatin1String(".xlsm"), Qt::CaseInsensitive))) {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly) && f.size() <= kMostMergeFileBytes) *rows = readXlsx(f.readAll(), truncated);
            if (!rows->isEmpty()) return true;
        }
        if (error) *error = why;
        return false;
    }
    sh::WorkbookSource src(book);
    if (!src.loadAll() || !src.notWhole().isEmpty()) {
        if (error) *error = QCoreApplication::translate("Import", "The spreadsheet is too big to read whole, or is damaged.");
        return false;
    }
    if (src.sheetCount() < 1) {
        if (error) *error = QCoreApplication::translate("Import", "The file has no sheets.");
        return false;
    }
    int sheet = 0;
    sh::CellRange area;
    bool whole = true;
    if (picked && !resolvePick(book, src, *pick, &sheet, &area, &whole, error)) return false;
    quint32 nrows = 0, ncols = 0;
    src.usedExtent(sheet, &nrows, &ncols);
    if (whole) {
        area.row1 = area.col1 = 0;
        area.row2 = nrows ? nrows - 1 : 0;
        area.col2 = ncols ? ncols - 1 : 0;
        area.valid = true;
    }
    // (a block is cut to the cells the sheet holds: a block as big as the grid costs no more than the cells in it)
    const bool outside = nrows == 0 || ncols == 0 || area.row1 >= nrows || area.col1 >= ncols;
    const QString named = picked ? pick->label() : QString();
    if (outside) {
        if (picked && !whole && error) *error = QCoreApplication::translate("Import", "There are no cells in %1.").arg(named);
        return !(picked && !whole);
    }
    area.row2 = std::min(area.row2, nrows - 1);
    area.col2 = std::min(area.col2, ncols - 1);
    if (qint64(area.col2) - area.col1 + 1 > kMostMergeColumns) {
        area.col2 = area.col1 + kMostMergeColumns - 1;
        if (truncated && picked) *truncated = true;   // (the first sheet whole is cut there without a word, as it always was)
    }
    const jp::SystemLocale person = jp::systemLocale();
    const jp::calc::NumberSymbols symbols = jp::calc::NumberSymbols::of(person.decimalPoint, person.groupSeparator);
    QHash<quint32, jp::calc::NumberFormat> formats;
    // Only the cells the sheet holds are walked (a sheet with one cell far away has one), by rows; a row with no cell is not a row of the list.
    QMap<quint32, QMap<quint32, QString>> held;
    qint64 cells = 0;
    src.visit(sheet, area.row1, area.col1, area.row2, area.col2, [&](quint32 r, quint32 c, const jp::calc::Value &v) {
        if (++cells > kMostMergeCells) {
            if (truncated) *truncated = true;
            return false;
        }
        QString text;
        switch (v.kind()) {
        case jp::calc::Value::Kind::Text: text = v.text(); break;
        case jp::calc::Value::Kind::Bool: text = v.boolean() ? QStringLiteral("TRUE") : QStringLiteral("FALSE"); break;
        case jp::calc::Value::Kind::Error: text = jp::calc::errorKindText(v.errorKind()); break;
        case jp::calc::Value::Kind::Number: {
            const std::optional<sh::Cell> cell = src.sheet(sheet).cells.find(r, c);
            const quint32 style = cell ? cell->style : 0;
            auto it = formats.find(style);
            if (it == formats.end()) it = formats.insert(style, jp::calc::NumberFormat(book.styles().formatCode(style)));
            const jp::calc::Formatted f = it->format(v.number(), book.info().dateSystem, 0, &symbols);
            text = f.failed ? jp::calc::numberToText(v.number()) : f.text;
            break;
        }
        default: break;
        }
        held[r].insert(c, text);
        return true;
    });
    // A merged block gives its value to its first cell only (the others are left empty, whatever the file keeps in them): for what a person picked. The first sheet whole is read as it always was.
    // The work is counted (rows and cells looked at, over all the merges) and stops at kMostMergeBlankSteps: a sheet of many merges side by side over many rows costs no more than that.
    qint64 steps = 0;
    if (picked) {
        for (const sh::CellRange &m : src.sheet(sheet).merges) {
            if (!m.valid || m.row2 < area.row1 || m.row1 > area.row2) continue;
            if (steps > kMostMergeBlankSteps) break;
            for (auto row = held.lowerBound(m.row1); row != held.end() && row.key() <= m.row2; ++row) {
                if (++steps > kMostMergeBlankSteps) break;
                for (auto cell = row.value().lowerBound(m.col1); cell != row.value().end() && cell.key() <= m.col2; ++cell) {
                    ++steps;
                    if (row.key() != m.row1 || cell.key() != m.col1) cell.value().clear();
                }
            }
        }
        if (steps > kMostMergeBlankSteps && truncated) *truncated = true;
    }
    if (mergeSteps) *mergeSteps = steps;
    for (auto row = held.constBegin(); row != held.constEnd(); ++row) {
        QStringList out;
        for (auto cell = row.value().constBegin(); cell != row.value().constEnd(); ++cell) {
            while (quint32(out.size()) < cell.key() - area.col1) out << QString();
            out << cell.value();
        }
        while (!out.isEmpty() && out.last().isEmpty()) out.removeLast();
        rows->push_back(out);
    }
    // (a pick leaves off the rows with nothing in them at the end; the first sheet whole keeps every row it holds, as it always did)
    if (picked) {
        while (!rows->isEmpty() && rows->last().isEmpty()) rows->removeLast();
    }
    if (rows->isEmpty() && picked && !whole) {
        if (error) *error = QCoreApplication::translate("Import", "There are no cells in %1.").arg(named);
        return false;
    }
    return true;
}

static QVector<QStringList> readVcf(const QString &text, QStringList *fields)
{
    *fields = {"First Name", "Last Name", "Company", "Address Line 1", "City", "State", "ZIP Code", "Country", "Email", "Phone"};
    QVector<QStringList> rows;
    QStringList cur;   // the card being read; empty outside one
    for (QString line : text.split('\n')) {
        line = line.trimmed();
        if (line.startsWith("BEGIN:VCARD", Qt::CaseInsensitive)) cur = QStringList(fields->size());
        else if (cur.isEmpty()) continue;   // anything outside BEGIN/END belongs to no card
        else if (line.startsWith("END:VCARD", Qt::CaseInsensitive)) { rows << cur; cur.clear(); }
        else if (line.startsWith("N:") || line.startsWith("N;")) {
            const QStringList p = line.section(':', 1).split(';');
            cur[1] = p.value(0); cur[0] = p.value(1);
        } else if (line.startsWith("ORG")) cur[2] = line.section(':', 1).section(';', 0, 0);
        else if (line.startsWith("ADR")) {
            const QStringList p = line.section(':', 1).split(';');
            cur[3] = p.value(2); cur[4] = p.value(3); cur[5] = p.value(4); cur[6] = p.value(5); cur[7] = p.value(6);
        } else if (line.startsWith("EMAIL")) cur[8] = line.section(':', 1);
        else if (line.startsWith("TEL") && cur[9].isEmpty()) cur[9] = line.section(':', 1);
    }
    return rows;
}

bool loadMergeSource(const QString &path, MergeSource *out, QString *error, qint64 most, const SheetPick *pick)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    // (read one byte past the most, so a file that grew since its size was looked at is refused too)
    const QByteArray data = f.size() > most ? QByteArray() : f.read(most + 1);
    if (f.size() > most || data.size() > most) {
        if (error) *error = QCoreApplication::translate("Import", "The file is too large to read as a list of recipients.");
        return false;
    }
    const QString suffix = QFileInfo(path).suffix().toLower();
    QVector<QStringList> rows;
    MergeSource m;
    m.path = path;
    if (suffix == "xlsx" || suffix == "xlsm" || suffix == "xls" || suffix == "ods" || suffix == "fods") {
        if (!readSpreadsheetRows(path, &rows, error, &m.truncated, pick)) return false;
        if (pick) {
            m.pick = *pick;
            if (!m.pick.range.isEmpty()) m.pick.range = normalizedRangeText(m.pick.range);
        }
        if (!m.pick.firstRowHeaders) {
            // (no names in the file: the columns are called by their place)
            int width = 0;
            for (const QStringList &r : std::as_const(rows)) width = std::max(width, int(r.size()));
            width = std::min(width, kMostMergeColumns);
            for (int i = 1; i <= width; ++i) m.fields << QStringLiteral("Column%1").arg(i);   // (as the suite's other lists with no names call their columns)
            if (width == 0) {
                if (error) *error = QCoreApplication::translate("Import", "The file has no rows.");
                return false;
            }
        }
    }
    else if (suffix == "vcf" || suffix == "vcard") rows = readVcf(QString::fromUtf8(data), &m.fields);
    else {
        QString text = QString::fromUtf8(data);
        if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);
        const QString first = text.section('\n', 0, 0);
        const QChar sep = suffix == "tsv" || first.count('\t') > first.count(',') ? QChar('\t') : first.count(';') > first.count(',') ? QChar(';') : QChar(',');
        bool cut = false;
        rows = parseDelimited(text, sep, &cut);
        m.truncated = cut;
    }
    if (m.fields.isEmpty()) {
        if (rows.isEmpty()) {
            if (error) *error = QCoreApplication::translate("Import", "The file has no rows.");
            return false;
        }
        m.fields = rows.takeFirst();
        for (QString &fl : m.fields) fl = fl.trimmed();
    }
    if (m.fields.size() > kMostMergeColumns) {
        m.fields = m.fields.mid(0, kMostMergeColumns);
        m.truncated = true;
    }
    for (QStringList &r : rows) {
        if (r.size() > kMostMergeColumns) {
            r = r.mid(0, kMostMergeColumns);
            m.truncated = true;
        }
        if (qint64(m.rows.size() + 1) * std::max<qint64>(1, m.fields.size()) > kMostMergeCells) {
            m.truncated = true;
            break;
        }
        while (r.size() < m.fields.size()) r << QString();
        m.rows << r;
        m.include << true;
    }
    *out = m;
    return true;
}

bool saveMergeCsv(const MergeSource &m, const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    auto esc = [](QString s) {
        if (s.contains(',') || s.contains('"') || s.contains('\n')) s = '"' + s.replace("\"", "\"\"") + '"';
        return s;
    };
    QStringList lines;
    QStringList head;
    for (const auto &h : m.fields) head << esc(h);
    lines << head.join(',');
    for (const auto &r : m.rows) {
        QStringList cells;
        for (const auto &c : r) cells << esc(c);
        lines << cells.join(',');
    }
    f.write(lines.join("\r\n").toUtf8());
    return true;
}

} // namespace jp
