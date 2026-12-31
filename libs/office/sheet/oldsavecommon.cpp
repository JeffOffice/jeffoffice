#include "sheet/oldsavecommon.h"
#include "core/syslocale.h"
#include "sheet/trackedchanges.h"
#include "sheet/odsprint.h"
#include "sheet/odspivot.h"

#include "sheet/drawing.h"
#include "sheet/notes.h"
#include "sheet/tables.h"

#include "calc/functions.h"
#include "sheet/entry.h"
#include "sheet/odsformula.h"
#include "sheet/oldsave.h"
#include "sheet/headerfooter.h"
#include "sheet/xlscompile.h"

#include <QCoreApplication>

#include <algorithm>

namespace jp::office::sheet::oldsave {

namespace {

QString validName(QString name, int maxChars)
{
    for (QChar &c : name)
        if (c == QLatin1Char('[') || c == QLatin1Char(']') || c == QLatin1Char(':') || c == QLatin1Char('*') || c == QLatin1Char('?') || c == QLatin1Char('/') || c == QLatin1Char('\\')) c = QLatin1Char('_');
    while (name.startsWith(QLatin1Char('\'')) || name.endsWith(QLatin1Char('\''))) name = name.startsWith(QLatin1Char('\'')) ? name.mid(1) : name.chopped(1);
    if (name.size() > maxChars) name = name.left(maxChars);
    if (name.trimmed().isEmpty()) name = QStringLiteral("Sheet");
    return name;
}

} // namespace

std::vector<Written> sheetsToWrite(const Workbook &book, int limit, int maxName, CopyReport *report, bool chartSheets)
{
    std::vector<Written> out;
    QSet<QString> used;
    const WorkbookInfo &info = book.info();
    qint64 skippedKinds = 0, chartsLeft = 0, chartsKept = 0, cut = 0, renamed = 0;
    for (int place : info.order) {
        if (place < 0 || place >= info.sheets.size()) continue;
        const SheetEntry &e = info.sheets[place];
        if (e.deleted) continue;
        const bool chart = e.kind == SheetKind::Chartsheet && chartSheets;
        if (e.kind != SheetKind::Worksheet && !chart) {
            if (e.kind == SheetKind::Chartsheet) ++chartsLeft;
            else ++skippedKinds;
            continue;
        }
        if (int(out.size()) >= limit) {
            ++cut;
            continue;
        }
        Written w;
        w.place = place;
        w.chart = chart;
        if (chart) ++chartsKept;
        w.formulaName = e.name;
        w.name = validName(e.name, maxName);
        if (w.name != e.name) ++renamed;
        QString key = w.name.toLower();
        int n = 1;
        while (used.contains(key)) {
            const QString suffix = QStringLiteral(" (%1)").arg(++n);
            w.name = validName(e.name, maxName - int(suffix.size())) + suffix;
            key = w.name.toLower();
        }
        used.insert(key);
        out.push_back(w);
    }
    if (out.empty()) {
        Written w;
        w.place = -1;
        w.name = QStringLiteral("Sheet1");
        out.push_back(w);
    }
    if (report) {
        if (chartsLeft > 0) report->notKept << QCoreApplication::translate("Sheet", "chart sheets (%1): this format has no sheet that is a chart, so the chart on each is left out; move it onto a worksheet to keep it").arg(chartsLeft);
        if (chartsKept > 0) report->notKept << QCoreApplication::translate("Sheet", "the charts on chart sheets (%1): each chart sheet is kept as a tab with its name, but with no chart on it").arg(chartsKept);
        if (skippedKinds > 0) report->notKept << QCoreApplication::translate("Sheet", "sheets that are dialogs or macros (%1)").arg(skippedKinds);
        if (cut > 0) report->trimmed << QCoreApplication::translate("Sheet", "%1 sheets past the first %2 that the format holds").arg(cut).arg(limit);
        if (renamed > 0) report->trimmed << QCoreApplication::translate("Sheet", "%1 sheet names changed to names the format allows").arg(renamed);
    }
    return out;
}

std::vector<PlacedCell> sortedCells(const Sheet &sheet, qint64 maxCells, qint64 *notCopied)
{
    std::vector<PlacedCell> cells;
    const qint64 total = sheet.cells.cellCount();
    const qint64 keep = std::max<qint64>(0, std::min(total, maxCells));
    cells.reserve(size_t(std::min<qint64>(keep, 50000000)));
    qint64 seen = 0;
    sheet.cells.forEach([&](quint32 row, quint32 col, const Cell &c) {
        if (seen++ < keep) cells.push_back(PlacedCell{row, col, c});
    });
    if (notCopied) *notCopied = std::max<qint64>(0, seen - qint64(cells.size()));
    const bool sorted = std::is_sorted(cells.begin(), cells.end(), [](const PlacedCell &a, const PlacedCell &b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
    if (!sorted) std::sort(cells.begin(), cells.end(), [](const PlacedCell &a, const PlacedCell &b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
    return cells;
}

QString cutText(const QString &text, bool *cut)
{
    if (text.size() <= kMaxCopyTextChars) return text;
    if (cut) *cut = true;
    int n = kMaxCopyTextChars;
    if (text[n - 1].isHighSurrogate()) --n;
    return text.left(n);
}

QString textOf(const Sheet &sheet, const SharedStrings &shared, const Cell &cell)
{
    return sheet.text(cell, shared);
}

QStringList topReasons(const QMap<QString, qint64> &reasons, int most)
{
    QVector<QPair<qint64, QString>> sorted;
    for (auto it = reasons.cbegin(); it != reasons.cend(); ++it) sorted.append({it.value(), it.key()});
    std::sort(sorted.begin(), sorted.end(), [](const QPair<qint64, QString> &a, const QPair<qint64, QString> &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    QStringList out;
    for (int i = 0; i < sorted.size() && i < most; ++i) out << QStringLiteral("%1 x %2").arg(sorted[i].first).arg(sorted[i].second);
    return out;
}

QString sheetNote(const QString &sheet, const QString &what)
{
    return QCoreApplication::translate("Sheet", "%1: %2").arg(sheet, what);
}

// Whether a header or footer text gives any of its words a look: bold, italic, underline, strikethrough, raised or lowered letters, a font, a size, or a color.
static bool hasWordLook(const QString &code)
{
    const HfText t = parseHeaderFooter(code);
    for (const HfPart *part : {&t.left, &t.center, &t.right})
        for (const HfLine &line : part->lines)
            for (const HfRun &r : line)
                if (r.bold || r.italic || r.strike || r.superscript || r.subscript || r.underline != HfUnderline::None || r.hasColor || r.size > 0 || !r.font.isEmpty()) return true;
    return false;
}

Features::Features(const Workbook &book, CopyKind kind) : m_book(book), m_kind(kind)
{
    // (an OpenDocument spreadsheet has the rounds of going round a circular formula, but no way to say that the formulas are worked out by hand)
    if (kind == CopyKind::Ods && book.info().calcMode != CalcMode::Auto) m_found.insert(QCoreApplication::translate("Sheet", "calculation set by hand or without data tables"));
}

void Features::noteDatesLost()
{
    if (m_kind == CopyKind::Xls) m_found.insert(QCoreApplication::translate("Sheet", "the dates of notes"));
}

constexpr int kWhereSheets = 3;   // the most sheets a line names (a workbook rarely has a thing on more than a few; the rest are counted)

QString withWhere(const QString &text, qint64 count, const QStringList &sheets, qint64 moreSheets)
{
    QString on;
    if (!sheets.isEmpty()) {
        on = sheets.join(QStringLiteral(", "));
        if (moreSheets > 0) on = QCoreApplication::translate("Sheet", "%1, and others").arg(on);
    }
    const QString number = jp::systemLocale().toString(count);
    if (count > 0 && !on.isEmpty()) return QCoreApplication::translate("Sheet", "%1; %2 in all, on %3").arg(text, number, on);
    if (count > 0) return QCoreApplication::translate("Sheet", "%1; %2 in all").arg(text, number);
    if (!on.isEmpty()) return QCoreApplication::translate("Sheet", "%1; on %2").arg(text, on);
    return text;
}

void Features::countOn(const QString &text, const QString &sheetName, qint64 count)
{
    Where &w = m_where[text];
    w.count += count;
    if (sheetName.isEmpty() || w.sheets.contains(sheetName)) return;
    if (w.sheets.size() < kWhereSheets) w.sheets << sheetName;
    else ++w.moreSheets;
}

void Features::foundOn(const QString &text, const QString &sheetName, qint64 count)
{
    m_found.insert(text);
    countOn(text, sheetName, count);
}

void Features::note(const Sheet &sheet, const QString &sheetName)
{
    // (an .ods check says where: the sheet's name; the .xls check names things only)
    auto add = [&](const char *what, qint64 count = 0) {
        const QString text = QCoreApplication::translate("Sheet", what);
        m_found.insert(text);
        if (!sheetName.isEmpty()) countOn(text, sheetName, count);
    };
    if (!sheet.validations.isEmpty() && m_kind != CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "data validation"));
    if (!sheet.scenarios.isEmpty()) add(QT_TRANSLATE_NOOP("Sheet", "scenarios"));
    // (an OpenDocument copy writes conditional formats; what it cannot is named by the writer)
    if (!sheet.conditionalFormats.isEmpty() && m_kind != CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "conditional formatting"));
    for (const CondRule &rule : sheet.conditionalFormats)
        if (m_kind != CopyKind::Ods && (rule.type == CondRule::Type::DataBar || rule.type == CondRule::Type::ColorScale || rule.type == CondRule::Type::IconSet)) {
            add(QT_TRANSLATE_NOOP("Sheet", "data bars, color scales, and icon sets"));
            break;
        }
    if (sheet.autoFilter.valid()) {
        // (an OpenDocument copy writes the filter's buttons, its conditions, and a sort by values; what it has no word for is named)
        bool unheld = false;
        if (m_kind == CopyKind::Ods) odsDatabaseRangeXml(sheet.autoFilter, QStringLiteral("S"), QStringLiteral("n"), &unheld);
        if (m_kind != CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "filters"));
        else if (unheld) add(QT_TRANSLATE_NOOP("Sheet", "filters by color, icon, or kind of date, and sorts by color or icon (the buttons and the other conditions are kept)"));
    }
    if (sheet.isProtected) add(QT_TRANSLATE_NOOP("Sheet", "sheet protection"));
    // (an OpenDocument spreadsheet has no place for where an outline puts its summary lines)
    if (m_kind == CopyKind::Ods && (!sheet.format.summaryBelow || !sheet.format.summaryRight)) add(QT_TRANSLATE_NOOP("Sheet", "the places of an outline's summary lines (they are put below the rows and right of the columns)"));
    // (the look the level styles gave an outline's summary lines stays on the cells, without the names of the styles; the setting that gives them to a new outline is not kept)
    if (sheet.format.applyStyles && m_kind == CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "automatic styles for an outline's summary rows and columns"));
    if (sheet.tabColor.isSet() && m_kind == CopyKind::Xls) add(QT_TRANSLATE_NOOP("Sheet", "tab colors"));
    // (the old form writes the page setup; OpenDocument's page styles are written as far as margins, orientation, scale, and the texts of headers and footers)
    if (!sheet.page.headerFooter.pictures.isEmpty()) add(QT_TRANSLATE_NOOP("Sheet", "pictures in headers and footers"));
    // (an OpenDocument copy writes the words of a header or footer and its fields, in the plain look of the page)
    if (m_kind == CopyKind::Ods) {
        const HeaderFooter &h = sheet.page.headerFooter;
        const bool looks = hasWordLook(h.oddHeader) || hasWordLook(h.oddFooter) || (h.differentFirst && (hasWordLook(h.firstHeader) || hasWordLook(h.firstFooter)))
                           || (h.differentOddEven && (hasWordLook(h.evenHeader) || hasWordLook(h.evenFooter)));
        if (looks) add(QT_TRANSLATE_NOOP("Sheet", "the look of words in headers and footers (bold, italic, underline, font, size, and color)"));
    }
    // (the old form writes no links; an OpenDocument copy writes them and the page setup, and this program reads them back)
    if (!sheet.links.isEmpty() && m_kind == CopyKind::Xls) add(QT_TRANSLATE_NOOP("Sheet", "links in cells (the text stays, and the link is gone)"));
    if (m_kind == CopyKind::Ods && (sheet.page.blackAndWhite || sheet.page.draft || sheet.page.errors != PrintErrors::Displayed || sheet.page.comments == PrintComments::AtEnd))
        add(QT_TRANSLATE_NOOP("Sheet", "print settings an .ods file has no place for (black and white, draft quality, how errors print, and comments at the end)"));
    if (!sheet.importedCharts.isEmpty()) add(QT_TRANSLATE_NOOP("Sheet", "charts"));   // (read from the older form, and written only to an .xlsx)
    if (!sheet.importedControls.isEmpty() && m_kind != CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "form controls"), sheet.importedControls.size());   // (read from an .ods, and written to an .xlsx or an .ods)
    for (const QString &s : sheet.notKept) {
        m_found.insert(s);
        if (!sheetName.isEmpty()) countOn(s, sheetName, 0);
    }
    for (const ImportedNote &n : sheet.importedNotes)
        if (!n.date.isEmpty()) {
            noteDatesLost();
            break;
        }
    if (!sheet.richTexts.isEmpty()) add(QT_TRANSLATE_NOOP("Sheet", "formatting inside a text"), sheet.richTexts.size());
    // formulas that spill into the cells beside them, and LET (the older forms have neither: the copy keeps the values, and the formula as an array formula where it has the functions)
    qint64 spills = 0;
    sheet.cells.forEach([&](quint32, quint32, const Cell &c) {
        if ((c.flags & SpillFormula) && c.hasFormula()) ++spills;
    });
    if (spills > 0) add(QT_TRANSLATE_NOOP("Sheet", "formulas that fill the cells beside them (each is saved with the values it gave)"), spills);
    for (const QString &text : sheet.formulaTexts)
        if (calledFunctionNames(text).contains(QLatin1String("LET"))) {
            m_found.insert(letLossText());
            break;
        }
}

QStringList Features::result() const
{
    QSet<QString> found = m_found;
    QMap<QString, Where> where = m_where;
    // (an .ods check says how many and where: the sheets the tables are on, and the parts the package holds of the rest)
    const bool says = m_kind == CopyKind::Ods;
    auto add = [&](const char *what, qint64 count = 0, const QStringList &sheets = QStringList()) {
        const QString text = QCoreApplication::translate("Sheet", what);
        found.insert(text);
        if (!says) return;
        Where &w = where[text];
        w.count += count;
        for (const QString &sheet : sheets)
            if (!w.sheets.contains(sheet)) {
                if (w.sheets.size() < kWhereSheets) w.sheets << sheet;
                else ++w.moreSheets;
            }
    };
    const Package &p = m_book.package();
    if (!m_book.isConverted()) {
        bool charts = false, drawings = false, pivots = false, threads = false, richNotes = false, macros = false, links = false, slicers = false, controls = false, media = false, embedded = false;
        qint64 slicerParts = 0, controlParts = 0, linkParts = 0;   // (the parts of each, for the .ods check to count)
        for (const QString &part : p.partNames()) {
            const QString l = part.toLower();
            if (l.contains(QLatin1String("/charts/chart")) || l.contains(QLatin1String("/chartsheets/"))) charts = true;
            else if (l.contains(QLatin1String("/drawings/drawing")) && !l.contains(QLatin1String("vmldrawing"))) drawings = true;
            else if (l.contains(QLatin1String("/embeddings/"))) embedded = true;
            else if (l.contains(QLatin1String("/media/"))) media = true;
            else if (l.contains(QLatin1String("pivottable")) || l.contains(QLatin1String("pivotcache"))) pivots = true;
            else if (l.contains(QLatin1String("threadedcomment"))) threads = true;
            else if (l.contains(QLatin1String("/comments")) && !l.endsWith(QLatin1String(".rels")) && p.partSize(part) <= kMaxNotesPartBytes && p.part(part).contains("rPr")) richNotes = true;
            else if (l.contains(QLatin1String("vbaproject"))) macros = true;
            else if (l.contains(QLatin1String("externallink"))) {
                links = true;
                if (!l.endsWith(QLatin1String(".rels"))) ++linkParts;
            } else if (l.contains(QLatin1String("slicer")) || l.contains(QLatin1String("timeline"))) {
                slicers = true;
                if ((l.contains(QLatin1String("/slicers/slicer")) || l.contains(QLatin1String("/timelines/timeline"))) && !l.endsWith(QLatin1String(".rels"))) ++slicerParts;
            } else if (l.contains(QLatin1String("ctrlprop"))) {
                controls = true;
                if (!l.endsWith(QLatin1String(".rels"))) ++controlParts;
            }
        }
        // (an .ods copy has each equation as a formula object: they are not what the copy lacks, and the rest of the drawings are)
        int equations = 0, objects = 0;
        if (m_kind == CopyKind::Ods && drawings)
            for (const QString &part : p.partNames()) {
                const QString l = part.toLower();
                if (!l.contains(QLatin1String("/drawings/drawing")) || l.contains(QLatin1String("vmldrawing")) || l.endsWith(QLatin1String(".rels"))) continue;
                int n = 0;
                equations += int(readEquations(p, part, &n).size());
                objects += n;
            }
        if (equations > 0 && equations >= objects) drawings = media = false;
        if (charts && m_kind == CopyKind::Xls) add(QT_TRANSLATE_NOOP("Sheet", "charts"));   // (an .ods copy writes them: odschart.h)
        if ((drawings || media) && m_kind == CopyKind::Xls) add(QT_TRANSLATE_NOOP("Sheet", "pictures, shapes, text boxes, and other drawing objects"));   // (an .ods copy writes them: odsdraw.h)
        // (an .xls copy has no place for another program's document in a sheet; an .ods copy holds them: odsdraw_write.cpp says what it cannot)
        if (embedded && m_kind == CopyKind::Xls) add(QT_TRANSLATE_NOOP("Sheet", "embedded objects"));
        if (pivots && m_kind != CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "pivot tables"));   // (an .ods copy writes what it can, and says what it cannot: below)
        // (the notes themselves are written by both copies, with their authors, boxes, and shown states; what they cannot hold is said)
        // (an .ods copy keeps each conversation: the comments, their replies, and which are resolved)
        if (threads && m_kind != CopyKind::Ods) add(QT_TRANSLATE_NOOP("Sheet", "conversations of comments (each is kept as a plain note)"));
        if (richNotes) add(QT_TRANSLATE_NOOP("Sheet", "formatting inside the words of a note"));
        if (macros) add(QT_TRANSLATE_NOOP("Sheet", "macros"));
        // (an .xlsx keeps its tracked changes as parts, in every save; neither kind of copy has them yet)
        if (m_book.info().trackedChanges.any()) found.insert(trackedChangesNotKeptText());
        if (links && m_kind == CopyKind::Xls) add(QT_TRANSLATE_NOOP("Sheet", "links to other workbooks (the formulas and the addresses stay, but the copy does not keep the values they last read from the linked files)"));
        else if (links) add(QT_TRANSLATE_NOOP("Sheet", "links to other workbooks (their formulas keep the values they had)"), linkParts);
        if (slicers) add(QT_TRANSLATE_NOOP("Sheet", "slicers and timelines"), slicerParts);
        if (controls) add(QT_TRANSLATE_NOOP("Sheet", "form controls"), controlParts);
        if (!m_book.tables().isEmpty()) {
            QStringList sheets;
            for (const Table &t : m_book.tables())
                if (t.sheet >= 0 && t.sheet < m_book.info().sheets.size() && !sheets.contains(m_book.info().sheets[t.sheet].name)) sheets << m_book.info().sheets[t.sheet].name;
            add(QT_TRANSLATE_NOOP("Sheet", "tables"), m_book.tables().size(), sheets);
        }
    } else {
        for (const QString &s : m_book.skippedFeatures()) found.insert(s);
    }
    // (a pivot table made in this session has no part in the package yet: the model says)
    if (m_kind == CopyKind::Ods) {
        std::vector<std::pair<int, QString>> places;
        for (int place : m_book.info().order)
            if (place >= 0 && place < m_book.info().sheets.size() && !m_book.info().sheets[place].deleted && m_book.info().sheets[place].kind == SheetKind::Worksheet) places.push_back({place, m_book.info().sheets[place].name});
        for (const QString &line : odsPivotCopyNotes(odsPivotsOf(m_book, places, false))) found.insert(line);
    } else if (m_book.pivots().tableCount() > 0) {
        add(QT_TRANSLATE_NOOP("Sheet", "pivot tables"));
    }
    for (const FillSpec &f : m_book.styles().fills)
        if (f.gradient && f.stops.size() >= 2) {
            add(QT_TRANSLATE_NOOP("Sheet", "gradient fills (they are shown as one color)"));
            break;
        }
    if (!m_book.sharedStrings().rich.isEmpty()) add(QT_TRANSLATE_NOOP("Sheet", "formatting inside a text"));
    if (m_book.info().protection.lockStructure) add(QT_TRANSLATE_NOOP("Sheet", "workbook protection"));
    if (!m_book.info().customViews.isEmpty()) add(QT_TRANSLATE_NOOP("Sheet", "custom views"));
    // (an .ods copy keeps the languages and the "do not check spelling" marks; the old binary form has no place for them)
    if (m_kind == CopyKind::Xls) {
        bool proofing = !m_book.info().proofingLanguage.isEmpty();
        for (const CellFormat &f : m_book.styles().formats) proofing = proofing || !f.language.isEmpty() || f.noProof;
        if (proofing) add(QT_TRANSLATE_NOOP("Sheet", "the language the text is checked in, and the \"do not check spelling\" marks"));
    }
    for (const Table &t : m_book.tables())
        if (!t.dataSource.isEmpty()) {
            add(QT_TRANSLATE_NOOP("Sheet", "the links from tables to the files their rows were loaded from (Refresh needs them)"));
            break;
        }
    QStringList out;
    for (const QString &text : std::as_const(found)) {
        const auto it = where.constFind(text);
        out << (it == where.cend() ? text : withWhere(text, it->count, it->sheets, it->moreSheets));
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace jp::office::sheet::oldsave

namespace jp::office::sheet {

QStringList featuresNotInCopy(const Workbook &book, CopyKind kind)
{
    oldsave::Features features(book, kind);
    const WorkbookInfo &info = book.info();
    for (int place : info.order) {
        if (place < 0 || place >= info.sheets.size() || info.sheets[place].deleted || info.sheets[place].kind != SheetKind::Worksheet) continue;
        Sheet sheet;
        book.readSheet(place, &sheet);
        features.note(sheet);
    }
    return features.result();
}

} // namespace jp::office::sheet

namespace jp::office::sheet {

QSet<QString> calledFunctionNames(const QString &formula)
{
    QSet<QString> out;
    const int size = formula.size();
    int depth = 0;   // inside a table's brackets: Sales[[#This Row],[Q1]] (a ' puts the next character in as it is)
    for (int i = 0; i < size;) {
        const QChar c = formula[i];
        if (depth > 0) {
            if (c == QLatin1Char('\'')) i += 2;
            else {
                if (c == QLatin1Char('[')) ++depth;
                else if (c == QLatin1Char(']')) --depth;
                ++i;
            }
        } else if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            // (a text, or a sheet's name: the same mark inside is doubled)
            ++i;
            while (i < size) {
                if (formula[i] == c) {
                    if (i + 1 < size && formula[i + 1] == c) i += 2;
                    else break;
                } else {
                    ++i;
                }
            }
            ++i;
        } else if (c == QLatin1Char('[')) {
            depth = 1;
            ++i;
        } else if (c.isLetter() || c == QLatin1Char('_') || c == QLatin1Char('\\')) {
            int end = i + 1;
            while (end < size && (formula[end].isLetterOrNumber() || formula[end] == QLatin1Char('_') || formula[end] == QLatin1Char('.'))) ++end;
            if (end < size && formula[end] == QLatin1Char('(')) {
                QString name = formula.mid(i, end - i).toUpper();
                while (name.startsWith(QLatin1String("_XLFN.")) || name.startsWith(QLatin1String("_XLWS."))) name.remove(0, 6);
                if (!name.isEmpty()) out.insert(name);
            }
            i = end;
        } else if (c.isDigit()) {
            // (a number such as 1E5 or 2.5: its letters are not a name)
            while (i < size && (formula[i].isLetterOrNumber() || formula[i] == QLatin1Char('.'))) ++i;
        } else {
            ++i;
        }
    }
    return out;
}

bool copyCannotSayFunction(CopyKind kind, const QString &name)
{
    // (SINGLE is the form a file writes for the mark @, which a copy drops: the formula works as it is)
    if (name == QLatin1String("SINGLE")) return false;
    if (!calc::findFunction(name) && !prefixedFunctionNames().contains(name)) return false;   // (a name of someone's own)
    if (kind == CopyKind::Xls) return xlsFunctionNumber(name) < 0 && !xlsIsAddInFunction(name);
    // (CEILING and FLOOR have the form of the .xlsx format with a suffix, and are as old as any function)
    const QString odf = odfFunctionName(name);
    return odf.startsWith(QLatin1String("COM.MICROSOFT.")) && !odf.endsWith(QLatin1String(".XCL"));
}

QString letLossText()
{
    return QCoreApplication::translate("Sheet", "the LET function (the formula keeps the value it gave)");
}

} // namespace jp::office::sheet
