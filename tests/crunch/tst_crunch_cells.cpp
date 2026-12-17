// Tests of rows, columns, and cells inserted and deleted in an open workbook: the cells and what refers to them move, the values the window holds move with them, one step undoes it, and the
// keys and menus ask for it. Every workbook is built here, in a temporary folder.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "savedok.h"
#include "app/settings.h"
#include "app/theme.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "../sheet/drawinghelpers.h"
#include "../sheet/richbook.h"
#include "../sheet/sheethelpers.h"
#include "io/zipindex.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"

#include <QAction>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QElapsedTimer>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QApplication>
#include <QMenu>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QMessageBox>
#include <QStatusBar>
#include <QToolButton>
#include <QLabel>
#include <QUndoStack>

using namespace jp;
using namespace crunchtest;
using namespace drawtest;

namespace {

bool sameValue(const calc::Value &a, const calc::Value &b)
{
    if (a.isNumber() && b.isNumber()) return calc::sameTo15Digits(a.number(), b.number());
    if ((a.isEmpty() && b.isNumber() && b.number() == 0) || (b.isEmpty() && a.isNumber() && a.number() == 0)) return true;
    return a == b;
}

// What two calculations of the same workbook differ in: the cells (what they hold, their formats, and their values), the merged ranges, and the names. Empty if they agree.
QString differences(const office::sheet::Calculation *a, const office::sheet::Calculation *b, const QStringList &names)
{
    using office::sheet::Calculation;
    QStringList out;
    if (a->sheetCount() != b->sheetCount()) return QStringLiteral("the number of sheets");
    auto empty = [](const Calculation::CellContent &c) { return !c.exists || (!c.isFormula && c.value.isEmpty() && c.style == 0); };
    // (formulas in a circle have no value to agree on, and what reads them neither: the values are left out then)
    bool circular = false;
    for (int s = 0; s < a->sheetCount(); ++s)
        a->sheet(s).cells.forEach([&](quint32 row, quint32 col, const office::sheet::Cell &c) { circular = circular || a->isCircular(s, row, col); });
    for (int s = 0; s < a->sheetCount() && out.size() < 12; ++s) {
        auto compareAt = [&](quint32 row, quint32 col) {
            const Calculation::CellContent x = a->content(s, row, col, false), y = b->content(s, row, col, false);
            const QString where = QStringLiteral("%1!%2").arg(s).arg(cellName(row, col));
            if (empty(x) && empty(y)) return;
            // (a cell of an array holds the result the file had, which is no part of what it means: what it shows is compared below)
            const bool member = !x.editable && !x.isFormula;
            if (empty(x) != empty(y) || x.isFormula != y.isFormula || x.formula != y.formula || (!member && !sameValue(x.value, y.value)) || x.style != y.style) {
                out << QStringLiteral("%1 holds %2 / %3 (%4) against %5 / %6 (%7)").arg(where, x.isFormula ? x.formula : x.value.debug(), QString::number(x.style), empty(x) ? "none" : "cell",
                                                                                         y.isFormula ? y.formula : y.value.debug(), QString::number(y.style), empty(y) ? "none" : "cell");
                return;
            }
            if (!circular && !sameValue(a->cell(s, row, col), b->cell(s, row, col))) out << QStringLiteral("%1 shows %2 against %3").arg(where, a->cell(s, row, col).debug(), b->cell(s, row, col).debug());
        };
        a->sheet(s).cells.forEach([&](quint32 cellRow, quint32 cellCol, const office::sheet::Cell &c) { compareAt(cellRow, cellCol); });
        b->sheet(s).cells.forEach([&](quint32 cellRow, quint32 cellCol, const office::sheet::Cell &c) { compareAt(cellRow, cellCol); });
        QVector<office::sheet::CellRange> ma = a->sheet(s).merges, mb = b->sheet(s).merges;
        auto less = [](const office::sheet::CellRange &p, const office::sheet::CellRange &q) { return p.row1 != q.row1 ? p.row1 < q.row1 : p.col1 < q.col1; };
        std::sort(ma.begin(), ma.end(), less);
        std::sort(mb.begin(), mb.end(), less);
        if (!(ma == mb)) {
            QStringList x, y;
            for (const auto &r : ma) x << rangeName(r);
            for (const auto &r : mb) y << rangeName(r);
            out << QStringLiteral("merges %1 against %2").arg(x.join(' '), y.join(' '));
        }
        // the widths of columns and the heights of rows
        for (quint32 i = 0; i < 24; ++i) {
            const auto x = a->columnRuns(s, i, i), y = b->columnRuns(s, i, i);
            const double wx = x.empty() ? -1 : x.front().width, wy = y.empty() ? -1 : y.front().width;
            const bool hx = !x.empty() && x.front().hidden, hy = !y.empty() && y.front().hidden;
            if (std::abs(wx - wy) > 0.01 || hx != hy) out << QStringLiteral("column %1 of sheet %2 is %3%4 against %5%6").arg(i).arg(s).arg(wx).arg(hx ? " hidden" : "").arg(wy).arg(hy ? " hidden" : "");
        }
        for (quint32 i = 0; i < 40; ++i) {
            const auto x = a->rowSpecsIn(s, i, i), y = b->rowSpecsIn(s, i, i);
            // (a row with the sheet's own height is no different from one with none: the file does not keep it)
            const double normal = a->sheet(s).format.defaultRowHeight;
            double hx = x.empty() ? -1 : x.front().height, hy = y.empty() ? -1 : y.front().height;
            if (std::abs(hx - normal) < 0.001) hx = -1;
            if (std::abs(hy - normal) < 0.001) hy = -1;
            const bool vx = !x.empty() && x.front().hidden, vy = !y.empty() && y.front().hidden;
            if (std::abs(hx - hy) > 0.01 || vx != vy) out << QStringLiteral("row %1 of sheet %2 is %3%4 against %5%6").arg(i).arg(s).arg(hx).arg(vx ? " hidden" : "").arg(hy).arg(vy ? " hidden" : "");
        }
        for (const QString &name : names)
            if (a->definedName(s, name) != b->definedName(s, name)) out << QStringLiteral("name %1: %2 against %3").arg(name, a->definedName(s, name), b->definedName(s, name));
    }
    return out.join(QStringLiteral("; "));
}

// What the window holds for the formulas (its store) against what the calculation has: the grid shows the first. Empty if they agree.
QString storeDiffers(EditWindow &e)
{
    // (the edits were made through the session, not the window's keys: the worker is waited for here)
    if (!e.settle()) return QStringLiteral("the worker did not finish");
    const office::sheet::Calculation *calc = e.win.w.calculation();
    for (int s = 0; s < calc->sheetCount(); ++s) {
        bool circular = false;
        calc->sheet(s).cells.forEach([&](quint32 row, quint32 col, const office::sheet::Cell &c) { circular = circular || calc->isCircular(s, row, col); });
        if (circular) continue;
        QString problem;
        calc->sheet(s).cells.forEach([&](quint32 row, quint32 col, const office::sheet::Cell &c) {
            if (!problem.isEmpty() || !(c.hasFormula() || (c.flags & office::sheet::ArrayMember))) return;
            calc::Value held;
            if (e.win.w.values().find(s, c.rowId, c.colId, &held) && !sameValue(held, calc->cell(s, row, col)))
                problem = QStringLiteral("%1!%2 shows %3 and is %4").arg(s).arg(cellName(row, col), held.debug(), calc->cell(s, row, col).debug());
        });
        if (!problem.isEmpty()) return problem;
    }
    return QString();
}

// The sheet text without the results of formulas (a result is the engine's, whenever it worked the cell out; the fixture's are not).
QString withoutResults(QString xml)
{
    static const QRegularExpression result(QStringLiteral("(</f>)<v>[^<]*</v>"));
    return xml.replace(result, QStringLiteral("\\1"));
}

// What differs between two sheet texts, as the elements that only one of them has ("was" is the first text's, "now" the second's); empty when they are the same.
QString sheetDifference(const QString &was, const QString &now)
{
    QStringList a = was.split(QStringLiteral("><")), b = now.split(QStringLiteral("><"));
    QStringList onlyWas, onlyNow;
    for (const QString &t : a)
        if (!b.removeOne(t)) onlyWas << t;
    onlyNow = b;
    return onlyWas.isEmpty() && onlyNow.isEmpty() ? QString() : QStringLiteral("only in the first: ") + onlyWas.join(QLatin1Char(' ')) + QStringLiteral(" || only in the second: ") + onlyNow.join(QLatin1Char(' '));
}

QString savedSheetText(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    QMap<QString, QByteArray> parts;
    jp::readZip(f.readAll(), parts);
    return QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
}


// Every part of a saved file, by name (a file that is open in a window is read through a copy).
QMap<QString, QByteArray> savedParts(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    QMap<QString, QByteArray> parts;
    jp::readZip(f.readAll(), parts);
    return parts;
}

// The XML with the attributes of each element in order of name (the writer may give them in another order: the same file).
QString withAttributesInOrder(const QString &xml)
{
    QXmlStreamReader in(xml);
    in.setNamespaceProcessing(false);
    QString out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(false);
    while (!in.atEnd()) {
        const QXmlStreamReader::TokenType t = in.readNext();
        if (t == QXmlStreamReader::StartElement) {
            w.writeStartElement(in.qualifiedName().toString());
            QList<QXmlStreamAttribute> attrs = in.attributes().toList();
            std::sort(attrs.begin(), attrs.end(), [](const QXmlStreamAttribute &a, const QXmlStreamAttribute &b) { return a.qualifiedName() < b.qualifiedName(); });
            for (const QXmlStreamAttribute &a : attrs) w.writeAttribute(a.qualifiedName().toString(), a.value().toString());
        } else if (t == QXmlStreamReader::EndElement) {
            w.writeEndElement();
        } else if (t == QXmlStreamReader::Characters) {
            w.writeCharacters(in.text().toString());
        }
    }
    return in.hasError() ? xml : out;
}

// What differs between the parts of two saved files, except the results of formulas and the properties of the package; empty when they are the same.
QString packageDifference(const QMap<QString, QByteArray> &was, const QMap<QString, QByteArray> &now)
{
    QStringList out;
    for (auto it = was.constBegin(); it != was.constEnd(); ++it) {
        if (it.key().startsWith(QLatin1String("docProps/")) || it.key() == QLatin1String("xl/calcChain.xml")) continue;
        if (!now.contains(it.key())) {
            out << QStringLiteral("%1 is gone").arg(it.key());
            continue;
        }
        if (it.value() == now.value(it.key())) continue;
        const QString a = withAttributesInOrder(withoutResults(QString::fromUtf8(it.value()))), b = withAttributesInOrder(withoutResults(QString::fromUtf8(now.value(it.key()))));
        const QString d = sheetDifference(a, b);
        if (!d.isEmpty()) out << it.key() + QStringLiteral(": ") + d;
    }
    for (auto it = now.constBegin(); it != now.constEnd(); ++it)
        if (!it.key().startsWith(QLatin1String("docProps/")) && it.key() != QLatin1String("xl/calcChain.xml") && !was.contains(it.key())) out << QStringLiteral("%1 is new").arg(it.key());
    return out.join(QLatin1String(" ## "));
}

// What a book means for the kinds that are proven by meaning (not by the bytes of the file, which the writer may write in its own form): every field of every note, the filter of each sheet
// (its range and every column's criteria), the sort the filter keeps, and every table (where it is, its columns, its style and marks, its totals, its own filter). Taken from the model; a
// copy, so that a test can change one field of it.
struct Meaning {
    std::vector<std::map<quint64, office::sheet::NoteInfo>> notes;   // by sheet
    std::vector<office::sheet::AutoFilter> filters;                  // by sheet
    std::vector<office::sheet::Table> tables;
    QMap<QString, QString> commentRuns;                              // the formatted text of each note as the saved file has it (by comments part and cell); empty for a book not read from a file
    QMap<QString, QString> noteShapes;                               // each note's shape in the saved file's drawing, whole (fill, line, picture, size, alignment), with its own number left out (by drawing part and cell)
};

Meaning meaningOf(crunch::EditSession *s)
{
    Meaning m;
    const office::sheet::Calculation *calc = s->calculation();
    for (int sheet = 0; sheet < calc->sheetCount(); ++sheet) {
        m.notes.push_back(s->anchors().notes(sheet));
        m.filters.push_back(calc->autoFilterOf(sheet));
    }
    if (s->workbook())
        for (const office::sheet::Table &t : s->workbook()->tables()) m.tables.push_back(t);
    return m;
}

// The text of each comment of the saved file with its formatting (the runs, their fonts and sizes), by the part and the cell, and the author's name.
QMap<QString, QString> commentRunsOf(const QMap<QString, QByteArray> &parts)
{
    QMap<QString, QString> out;
    for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
        if (!it.key().startsWith(QLatin1String("xl/comments")) || !it.key().endsWith(QLatin1String(".xml"))) continue;
        QXmlStreamReader in(it.value());
        QStringList authors;
        QString ref, author, text;
        int inText = 0;
        bool inAuthor = false;
        QXmlStreamWriter w(&text);
        while (!in.atEnd()) {
            const QXmlStreamReader::TokenType t = in.readNext();
            if (t == QXmlStreamReader::StartElement) {
                const QString name = in.name().toString();
                if (inText) {
                    ++inText;
                    w.writeStartElement(name);
                    QList<QXmlStreamAttribute> attrs = in.attributes().toList();
                    std::sort(attrs.begin(), attrs.end(), [](const QXmlStreamAttribute &a, const QXmlStreamAttribute &b) { return a.name() < b.name(); });
                    for (const QXmlStreamAttribute &a : attrs)
                        if (a.name() != QLatin1String("space")) w.writeAttribute(a.name().toString(), a.value().toString());   // (xml:space only keeps the spaces: no part of the meaning)
                } else if (name == QLatin1String("author")) {
                    inAuthor = true;
                    authors << QString();
                } else if (name == QLatin1String("comment")) {
                    ref = in.attributes().value(QLatin1String("ref")).toString();
                    const int id = in.attributes().value(QLatin1String("authorId")).toInt();
                    author = id >= 0 && id < authors.size() ? authors[id] : QString();
                } else if (name == QLatin1String("text")) {
                    inText = 1;
                    text.clear();
                }
            } else if (t == QXmlStreamReader::Characters) {
                if (inAuthor) authors.last() += in.text().toString();
                else if (inText) w.writeCharacters(in.text().toString());
            } else if (t == QXmlStreamReader::EndElement) {
                if (inText && --inText == 0) out.insert(it.key() + QLatin1Char('!') + ref, author + QLatin1Char('|') + text);
                else if (inText) w.writeEndElement();
                else if (in.name() == QLatin1String("author")) inAuthor = false;
            }
        }
    }
    return out;
}

// The shape of each note in the saved file's drawings, by the part and the cell, with the shape's number taken out (a shape put back is given a number of its own).
QMap<QString, QString> noteShapesOf(const QMap<QString, QByteArray> &parts)
{
    using namespace office::sheet;
    QMap<QString, QString> out;
    static const QRegularExpression number(QStringLiteral(" id=\"[^\"]*\""));
    for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
        if (!it.key().startsWith(QLatin1String("xl/drawings/vmlDrawing"))) continue;
        for (const DrawingShape &sh : drawingShapes(it.value())) {
            quint32 row = 0, col = 0;
            bool shown = false;
            if (!shapeNote(it.value(), sh, &row, &col, &shown)) continue;
            QString shape = QString::fromUtf8(it.value().mid(sh.start, sh.end - sh.start));
            shape.replace(number, QString());
            out.insert(it.key() + QLatin1Char('!') + cellName(row, col), shape);
        }
    }
    return out;
}

// What differs in meaning between two books for one kind ("notes", "filter", "sort", or "tables"); empty when they agree. Every field is looked at one by one, so a change to any one is told.
QString meaningDifference(const QString &kind, const Meaning &a, const Meaning &b)
{
    QStringList out;
    auto add = [&](const QString &what) { if (out.size() < 12) out << what; };
    if (kind == QLatin1String("notes")) {
        if (a.notes.size() != b.notes.size()) return QStringLiteral("the number of sheets");
        for (size_t sh = 0; sh < a.notes.size(); ++sh) {
            for (const auto &[key, x] : a.notes[sh]) {
                const QString at = QStringLiteral("note %1!%2").arg(sh).arg(cellName(quint32(key >> 32), quint32(key & 0xFFFFFFFFu)));
                const auto found = b.notes[sh].find(key);
                if (found == b.notes[sh].end()) {
                    add(at + QStringLiteral(" is gone"));
                    continue;
                }
                const office::sheet::NoteInfo &y = found->second;
                if (x.author != y.author) add(at + QStringLiteral(" author"));
                if (x.text != y.text) add(at + QStringLiteral(" text"));
                if (x.date != y.date) add(at + QStringLiteral(" date"));
                if (x.shown != y.shown) add(at + QStringLiteral(" shown"));
                if (x.threaded != y.threaded) add(at + QStringLiteral(" threaded"));
                if (x.threadCut != y.threadCut) add(at + QStringLiteral(" threadCut"));
                if (!office::sheet::sameThread(x.thread, y.thread)) add(at + QStringLiteral(" thread"));
                if (x.box.set != y.box.set) add(at + QStringLiteral(" box set"));
                else if (x.box.set) {
                    if (x.box.row1 != y.box.row1 || x.box.col1 != y.box.col1 || x.box.y1 != y.box.y1 || x.box.x1 != y.box.x1) add(at + QStringLiteral(" box position"));
                    if (x.box.row2 != y.box.row2 || x.box.col2 != y.box.col2 || x.box.y2 != y.box.y2 || x.box.x2 != y.box.x2) add(at + QStringLiteral(" box size"));
                }
            }
            for (const auto &[key, y] : b.notes[sh])
                if (a.notes[sh].find(key) == a.notes[sh].end()) add(QStringLiteral("note %1!%2 is new").arg(sh).arg(cellName(quint32(key >> 32), quint32(key & 0xFFFFFFFFu))));
        }
        if (a.commentRuns != b.commentRuns) {
            for (auto it = a.commentRuns.constBegin(); it != a.commentRuns.constEnd(); ++it)
                if (b.commentRuns.value(it.key()) != it.value()) add(QStringLiteral("formatted text of %1: %2 against %3").arg(it.key(), it.value(), b.commentRuns.value(it.key(), QStringLiteral("none"))));
            for (auto it = b.commentRuns.constBegin(); it != b.commentRuns.constEnd(); ++it)
                if (!a.commentRuns.contains(it.key())) add(QStringLiteral("formatted text of %1 is new").arg(it.key()));
        }
        if (a.noteShapes != b.noteShapes) {
            for (auto it = a.noteShapes.constBegin(); it != a.noteShapes.constEnd(); ++it)
                if (b.noteShapes.value(it.key()) != it.value()) add(QStringLiteral("the box of %1 in the drawing: %2 against %3").arg(it.key(), it.value(), b.noteShapes.value(it.key(), QStringLiteral("none"))));
            for (auto it = b.noteShapes.constBegin(); it != b.noteShapes.constEnd(); ++it)
                if (!a.noteShapes.contains(it.key())) add(QStringLiteral("the box of %1 in the drawing is new").arg(it.key()));
        }
    } else if (kind == QLatin1String("filter") || kind == QLatin1String("sort")) {
        if (a.filters.size() != b.filters.size()) return QStringLiteral("the number of sheets");
        for (size_t sh = 0; sh < a.filters.size(); ++sh) {
            const office::sheet::AutoFilter &x = a.filters[sh], &y = b.filters[sh];
            const QString at = QStringLiteral("filter of sheet %1: ").arg(sh);
            if (kind == QLatin1String("sort")) {
                if (x.sortState != y.sortState) add(at + QStringLiteral("sort %1 against %2").arg(x.sortState, y.sortState));
                continue;
            }
            if (x.valid() != y.valid()) {
                add(at + QStringLiteral("one has a filter and the other none"));
                continue;
            }
            if (!x.valid()) continue;
            if (x.ref.row1 != y.ref.row1 || x.ref.col1 != y.ref.col1 || x.ref.row2 != y.ref.row2 || x.ref.col2 != y.ref.col2) add(at + QStringLiteral("range %1 against %2").arg(rangeName(x.ref), rangeName(y.ref)));
            if (x.columns.size() != y.columns.size()) add(at + QStringLiteral("%1 columns against %2").arg(x.columns.size()).arg(y.columns.size()));
            for (int i = 0; i < std::min(x.columns.size(), y.columns.size()); ++i)
                if (!(x.columns[i] == y.columns[i])) add(at + QStringLiteral("criteria of column %1").arg(x.columns[i].column));
        }
    } else if (kind == QLatin1String("tables")) {
        if (a.tables.size() != b.tables.size()) return QStringLiteral("%1 tables against %2").arg(a.tables.size()).arg(b.tables.size());
        for (size_t i = 0; i < a.tables.size(); ++i) {
            const office::sheet::Table &x = a.tables[i], &y = b.tables[i];
            const QString at = QStringLiteral("table %1: ").arg(x.name);
            if (x.sheet != y.sheet) add(at + QStringLiteral("sheet"));
            if (x.id != y.id) add(at + QStringLiteral("id"));
            if (x.name != y.name) add(at + QStringLiteral("name %1 against %2").arg(x.name, y.name));
            if (x.row1 != y.row1 || x.col1 != y.col1 || x.row2 != y.row2 || x.col2 != y.col2) add(at + QStringLiteral("cells"));
            if (x.headerRows != y.headerRows) add(at + QStringLiteral("header row"));
            if (x.totalsRows != y.totalsRows) add(at + QStringLiteral("totals row"));
            if (x.columns != y.columns) add(at + QStringLiteral("column names %1 against %2").arg(x.columns.join('|'), y.columns.join('|')));
            if (!(x.info == y.info)) add(at + QStringLiteral("column details"));
            if (x.styleName != y.styleName) add(at + QStringLiteral("style"));
            if (x.showFirstColumn != y.showFirstColumn || x.showLastColumn != y.showLastColumn || x.showRowStripes != y.showRowStripes || x.showColumnStripes != y.showColumnStripes) add(at + QStringLiteral("marks"));
            if (x.filterButtons != y.filterButtons) add(at + QStringLiteral("filter buttons"));
            if (!(x.filter == y.filter)) add(at + QStringLiteral("its filter (range %1 against %2)").arg(rangeName(x.filter.ref), rangeName(y.filter.ref)));
            if (x.dataSource != y.dataSource) add(at + QStringLiteral("data source"));
        }
    }
    return out.join(QStringLiteral("; "));
}

// The bit of a kind of crunch::kCutKinds by its name.
unsigned cutBitOf(const QString &kind)
{
    for (const crunch::CutKindInfo &k : crunch::kCutKinds)
        if (kind == QLatin1String(k.name)) return k.bit;
    return 0;
}

// A book with one kind of thing in it that a delete of rows, columns, or cells can cut or shift (the names are those of crunch::kCutKinds). Sheet1 is a grid of numbers under a row of headings
// (A1:E6, rows 2 and 3 and columns B and C are what the deletes take), with formulas that read it (column F, row 7, and Sheet2); the kind's own things are in, under, and across the deleted lines.
QByteArray kindBook(const QString &kind, const QByteArray &commentsPart = QByteArray())
{
    QHash<int, QString> rowAttrs;
    QString head = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews>");
    QString after, names;
    QVector<ExtraPart> parts;
    QStringList tables;
    QString cols;
    const QString sparks = QStringLiteral("<extLst><ext uri=\"{05C60535-1F16-4fd2-B633-F4F36F0B64E0}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\">"
                                          "<x14:sparklineGroups xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\"><x14:sparklineGroup><x14:colorSeries rgb=\"FF376092\"/><x14:sparklines>"
                                          "<x14:sparkline><xm:f>Sheet1!B2:D2</xm:f><xm:sqref>G2</xm:sqref></x14:sparkline><x14:sparkline><xm:f>Sheet1!A5:E5</xm:f><xm:sqref>G5</xm:sqref></x14:sparkline>"
                                          "</x14:sparklines></x14:sparklineGroup></x14:sparklineGroups></ext></extLst>");
    const QString vmlType = QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing");
    auto vmlNote = [](int row, int col, int id) {
        // (a box with a look of its own: fill, line, picture fill, size, and alignment)
        return QStringLiteral("<v:shape id=\"s%1\" type=\"#_x0000_t202\" style=\"position:absolute;width:%7pt;height:44pt;z-index:%1;visibility:hidden\" fillcolor=\"#ccffcc\" strokecolor=\"#336699\"><v:fill color2=\"#ccffcc\" o:relid=\"rId9\" type=\"frame\"/>"
                              "<v:textbox><div style=\"text-align:left\"></div></v:textbox><x:ClientData ObjectType=\"Note\"><x:Anchor>%2, 15, %3, 2, %4, 15, %5, 16</x:Anchor><x:TextHAlign>Center</x:TextHAlign><x:Row>%3</x:Row><x:Column>%6</x:Column></x:ClientData></v:shape>")
            .arg(id).arg(col + 1).arg(row).arg(col + 3).arg(row + 2).arg(col).arg(90 + id);
    };
    if (kind == QLatin1String("sizes")) {
        head += QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\" outlineLevelRow=\"1\" outlineLevelCol=\"1\"/>");
        cols = QStringLiteral("<cols><col min=\"2\" max=\"2\" width=\"22\" customWidth=\"1\"/><col min=\"3\" max=\"3\" width=\"9\" hidden=\"1\" customWidth=\"1\"/><col min=\"4\" max=\"4\" width=\"9\" outlineLevel=\"1\" customWidth=\"1\"/></cols>");
        rowAttrs[2] = QStringLiteral(" ht=\"30\" customHeight=\"1\"");
        rowAttrs[3] = QStringLiteral(" hidden=\"1\"");
        rowAttrs[4] = QStringLiteral(" outlineLevel=\"1\"");
        rowAttrs[5] = QStringLiteral(" ht=\"21\" customHeight=\"1\" outlineLevel=\"1\"");
    } else if (kind == QLatin1String("arrays")) {
        after = QString();
    } else if (kind == QLatin1String("merges")) {
        after = QStringLiteral("<mergeCells count=\"3\"><mergeCell ref=\"B2:C3\"/><mergeCell ref=\"D2:E2\"/><mergeCell ref=\"A5:B6\"/></mergeCells>");
    } else if (kind == QLatin1String("condformats")) {
        after = QStringLiteral("<conditionalFormatting sqref=\"B2:C3 A5:A6\"><cfRule type=\"cellIs\" operator=\"greaterThan\" priority=\"1\"><formula>25</formula></cfRule></conditionalFormatting>"
                               "<conditionalFormatting sqref=\"A1:E6\"><cfRule type=\"expression\" priority=\"2\"><formula>MOD(A1,2)=0</formula></cfRule></conditionalFormatting>");
    } else if (kind == QLatin1String("validation")) {
        after = QStringLiteral("<dataValidations count=\"2\"><dataValidation type=\"whole\" sqref=\"B2:C3 A5:A6\"><formula1>0</formula1><formula2>100</formula2></dataValidation>"
                               "<dataValidation type=\"list\" sqref=\"D2\"><formula1>$A$1:$A$6</formula1></dataValidation></dataValidations>");
    } else if (kind == QLatin1String("links")) {
        after = QStringLiteral("<hyperlinks><hyperlink ref=\"B2\" location=\"Sheet1!A1\" display=\"x\"/><hyperlink ref=\"C3\" location=\"Sheet1!E5\" tooltip=\"t\"/><hyperlink ref=\"A5\" location=\"Sheet1!A1\"/></hyperlinks>");
    } else if (kind == QLatin1String("notes")) {
        const QByteArray comments = !commentsPart.isEmpty() ? commentsPart : "<?xml version=\"1.0\"?><comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>a</author><author>b</author></authors><commentList>"
                                    "<comment ref=\"B2\" authorId=\"0\"><text><t>one</t></text></comment><comment ref=\"C3\" authorId=\"0\"><text><r><rPr><b/><sz val=\"9\"/><color rgb=\"FFFF0000\"/><rFont val=\"Tahoma\"/></rPr><t>tw</t></r><r><rPr><i/><sz val=\"11\"/><rFont val=\"Arial\"/></rPr><t>o</t></r></text></comment><comment ref=\"A5\" authorId=\"1\"><text><t>three</t></text></comment></commentList></comments>";
        const QByteArray vml = ("<xml xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:x=\"urn:schemas-microsoft-com:office:excel\">" + vmlNote(1, 1, 1) + vmlNote(2, 2, 2) + vmlNote(4, 0, 3) + "</xml>").toUtf8();
        after = QStringLiteral("<legacyDrawing r:id=\"rIdV\"/>");
        parts.append({QStringLiteral("xl/comments1.xml"), comments, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"), 0, QStringLiteral("rIdC"), QStringLiteral("comments"), QStringLiteral("../comments1.xml")});
        parts.append({QStringLiteral("xl/drawings/vmlDrawing1.vml"), vml, vmlType, 0, QStringLiteral("rIdV"), QStringLiteral("vmlDrawing"), QStringLiteral("../drawings/vmlDrawing1.vml")});
    } else if (kind == QLatin1String("names")) {
        names = QStringLiteral("<definedName name=\"Total\">Sheet1!$B$2:$C$3</definedName><definedName name=\"Col\">Sheet1!$A$1:$A$6</definedName><definedName name=\"Local\" localSheetId=\"0\">Sheet1!$D$5</definedName>");
    } else if (kind == QLatin1String("printsetup")) {
        names = QStringLiteral("<definedName name=\"_xlnm.Print_Area\" localSheetId=\"0\">Sheet1!$A$1:$E$6</definedName><definedName name=\"_xlnm.Print_Titles\" localSheetId=\"0\">Sheet1!$B:$C,Sheet1!$2:$3</definedName>");
    } else if (kind == QLatin1String("pagebreaks")) {
        after = QStringLiteral("<rowBreaks count=\"2\" manualBreakCount=\"2\"><brk id=\"2\" max=\"16383\" man=\"1\"/><brk id=\"4\" max=\"16383\" man=\"1\"/></rowBreaks>"
                               "<colBreaks count=\"1\" manualBreakCount=\"1\"><brk id=\"2\" max=\"1048575\" man=\"1\"/></colBreaks>");
    } else if (kind == QLatin1String("tables")) {
        tables << QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"T1\" displayName=\"T1\" ref=\"A1:C6\">"
                                 "<autoFilter ref=\"A1:C6\"/><tableColumns count=\"3\"><tableColumn id=\"1\" name=\"H1\"/><tableColumn id=\"2\" name=\"H2\"/><tableColumn id=\"3\" name=\"H3\"/></tableColumns></table>");
        tables << QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"2\" name=\"T2\" displayName=\"T2\" ref=\"D1:E6\">"
                                 "<autoFilter ref=\"D1:E6\"><filterColumn colId=\"1\"><filters><filter val=\"14\"/></filters></filterColumn></autoFilter><tableColumns count=\"2\"><tableColumn id=\"1\" name=\"H4\"/><tableColumn id=\"2\" name=\"H5\"/></tableColumns>"
                                 "<tableStyleInfo name=\"TableStyleMedium2\" showFirstColumn=\"1\" showLastColumn=\"0\" showRowStripes=\"0\" showColumnStripes=\"1\"/></table>");
    } else if (kind == QLatin1String("filter")) {
        after = QStringLiteral("<autoFilter ref=\"A1:E6\"><filterColumn colId=\"0\"><filters><filter val=\"10\"/><filter val=\"20\"/></filters></filterColumn><filterColumn colId=\"2\"><customFilters and=\"1\"><customFilter operator=\"greaterThan\" val=\"5\"/><customFilter operator=\"lessThan\" val=\"99\"/></customFilters></filterColumn><filterColumn colId=\"4\"><top10 top=\"0\" val=\"3\"/></filterColumn></autoFilter>");
    } else if (kind == QLatin1String("sort")) {
        after = QStringLiteral("<autoFilter ref=\"A1:E6\"><sortState ref=\"A2:E6\"><sortCondition ref=\"B2:B6\"/><sortCondition descending=\"1\" ref=\"D2:D6\"/></sortState></autoFilter>");
    } else if (kind == QLatin1String("sortx")) {
        after = QStringLiteral("<autoFilter ref=\"A1:E6\"><filterColumn colId=\"0\"><filters><filter val=\"10\"/><filter val=\"20\"/></filters></filterColumn><sortState ref=\"A2:E6\"><sortCondition ref=\"B2:B6\"/></sortState></autoFilter>");
    } else if (kind == QLatin1String("sparklines")) {
        after = sparks;
    } else if (kind == QLatin1String("controls")) {
        const QByteArray vml = QByteArray("<xml xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:x=\"urn:schemas-microsoft-com:office:excel\"><v:shape id=\"_x0000_s1025\" type=\"#_x0000_t201\">"
                                "<x:ClientData ObjectType=\"Checkbox\"><x:Anchor>3, 2, 2, 2, 5, 0, 3, 0</x:Anchor><x:FmlaLink>$B$1</x:FmlaLink><x:Row>2</x:Row><x:Column>3</x:Column></x:ClientData></v:shape></xml>");
        after = QStringLiteral("<legacyDrawing r:id=\"rIdV\"/>");
        parts.append({QStringLiteral("xl/drawings/vmlDrawing1.vml"), vml, vmlType, 0, QStringLiteral("rIdV"), QStringLiteral("vmlDrawing"), QStringLiteral("../drawings/vmlDrawing1.vml")});
        parts.append({QStringLiteral("xl/ctrlProps/ctrlProp1.xml"), "<formControlPr xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" objectType=\"CheckBox\" fmlaLink=\"$B$1\"/>",
                      QStringLiteral("application/vnd.ms-excel.controlproperties+xml"), 0, QStringLiteral("rIdCtl"), QStringLiteral("ctrlProp"), QStringLiteral("../ctrlProps/ctrlProp1.xml")});
    } else if (kind == QLatin1String("slicers")) {
        parts.append({QStringLiteral("xl/slicers/slicer1.xml"), "<slicers xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"/>", QStringLiteral("application/vnd.ms-excel.slicer+xml"), 0, QStringLiteral("rIdS"),
                      QStringLiteral("slicer"), QStringLiteral("../slicers/slicer1.xml")});
    } else if (kind == QLatin1String("pivots")) {
        parts.append({QStringLiteral("xl/pivotTables/pivotTable1.xml"), "<pivotTableDefinition name=\"p\"><location ref=\"H10:I12\" firstHeaderRow=\"1\" firstDataRow=\"2\" firstDataCol=\"1\"/></pivotTableDefinition>",
                      QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml"), 0, QStringLiteral("rIdP"), QStringLiteral("pivotTable"), QStringLiteral("../pivotTables/pivotTable1.xml")});
    } else if (kind == QLatin1String("datalinks")) {
        parts.append({QStringLiteral("xl/queryTables/queryTable1.xml"), "<queryTable xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" name=\"q\" connectionId=\"1\"/>",
                      QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.queryTable+xml"), 0, QStringLiteral("rIdQ"), QStringLiteral("queryTable"), QStringLiteral("../queryTables/queryTable1.xml")});
    } else if (kind == QLatin1String("protectedranges")) {
        after = QStringLiteral("<protectedRanges><protectedRange sqref=\"B2:C3\" name=\"r\"/></protectedRanges>");
    } else if (kind == QLatin1String("threads")) {
        parts.append({QStringLiteral("xl/threadedComments/threadedComment1.xml"), "<ThreadedComments xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments\"/>",
                      QStringLiteral("application/vnd.ms-excel.threadedcomments+xml"), 0, QStringLiteral("rIdT"), QStringLiteral("threadedComment"), QStringLiteral("../threadedComments/threadedComment1.xml")});
    } else if (kind == QLatin1String("scenarios")) {
        after = QStringLiteral("<scenarios><scenario name=\"s\" locked=\"0\" count=\"1\" user=\"u\"><inputCells r=\"B2\" val=\"5\"/></scenario></scenarios>");
    } else if (kind == QLatin1String("ignorederrors")) {
        after = QStringLiteral("<ignoredErrors><ignoredError sqref=\"B2:C3\" numberStoredAsText=\"1\"/></ignoredErrors>");
    } else if (kind == QLatin1String("other")) {
        after = QStringLiteral("<cellWatches><cellWatch r=\"B2\"/></cellWatches>");
    }
    QString rows;
    for (int r = 1; r <= 7; ++r) {
        rows += QStringLiteral("<row r=\"%1\"%2>").arg(r).arg(rowAttrs.value(r));
        for (int c = 0; c < 5; ++c) {
            const QString ref = QStringLiteral("%1%2").arg(QChar('A' + c)).arg(r);
            if (r == 1) rows += QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t>H%2</t></is></c>").arg(ref).arg(c + 1);
            else if (r == 7) rows += QStringLiteral("<c r=\"%1\"><f>SUM(%2%3:%2%4)</f><v>0</v></c>").arg(ref).arg(QChar('A' + c)).arg(2).arg(6);
            else if (kind == QLatin1String("arrays") && c == 2 && r == 2) rows += QStringLiteral("<c r=\"C2\"><f t=\"array\" ref=\"C2:C3\">A2:A3*2</f><v>40</v></c>");
            else if (kind == QLatin1String("arrays") && c == 2 && r == 3) rows += QStringLiteral("<c r=\"C3\"><v>60</v></c>");
            else rows += QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(ref).arg(r * 10 + c);
        }
        if (r >= 2 && r <= 6) rows += QStringLiteral("<c r=\"F%1\"><f>SUM(A%1:E%1)</f><v>0</v></c>").arg(r);
        rows += QStringLiteral("</row>");
    }
    head += cols;
    const QByteArray second = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>Sheet1!B2+Sheet1!C3</f><v>0</v></c></row><row r=\"2\"><c r=\"A2\"><f>SUM(Sheet1!A1:A6)</f><v>0</v></c></row>"));
    QByteArray book;
    if (kind == QLatin1String("objects")) {
        SeriesSpec series;
        series.catRef = QStringLiteral("Sheet1!$A$2:$A$6");
        series.valRef = QStringLiteral("Sheet1!$B$2:$B$6");
        const QByteArray drawing = drawingPart(twoCell(1, 1, 3, 4, chartFrame(2, QStringLiteral("rIdC1"))) + twoCell(3, 4, 5, 6, pictureElement(3, QStringLiteral("rIdI1"))) + twoCell(0, 5, 2, 7, shapeElement(4, QStringLiteral("Sh"))));
        book = bookWithDrawing({worksheet(rows, after, head), second}, drawing, {chartTarget(QStringLiteral("rIdC1"), 1, chartPart(QStringLiteral("barChart"), {series})), imageTarget(QStringLiteral("rIdI1"), 1, pngBytes(4, 4, Qt::red))},
                               QStringList(), names);
    } else {
        book = buildXlsx({worksheet(rows, after, head), second}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), names);
    }
    if (!tables.isEmpty()) book = withTables(book, tables);
    if (!parts.isEmpty()) book = withParts(book, parts);
    return book;
}

// A small generator whose numbers are the same on every Qt (QRandomGenerator's are not promised to be).
struct Lcg {
    quint64 state;
    explicit Lcg(quint64 seed) : state(seed * 2862933555777941757ull + 3037000493ull) {}
    quint32 next()
    {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return quint32(state >> 33);
    }
    int bounded(int n) { return int(next() % quint32(n)); }
};

// A workbook of eight rows (A a number, B three times it, C and D formulas that read them), edited in this order: a few rows (or columns) inserted, a cell typed, the edit `kind` (0 a column inserted,
// 1 cells shifted down, 2 cells moved, 3 a row inserted), then one more insert of rows (or of columns, for kind 3) that, with `limited`, finds the order of ids full and puts it back to one run
// (renumbering every id there is). Saved, then Undo of those two and saved, then Redo of them and saved: the three saved sheets are returned, and what the window shows is checked at each.
QStringList rebaseScript(bool limited, int kind, bool *rebased, QString *problem)
{
    using office::sheet::CellRange;
    *rebased = false;
    QStringList specs;
    for (int r = 1; r <= 8; ++r)
        specs << QStringLiteral("A%1=%2").arg(r).arg(r) << QStringLiteral("B%1=%2").arg(r).arg(r * 3) << QStringLiteral("C%1==B%1+1").arg(r) << QStringLiteral("D%1==A%1+C%1").arg(r);
    EditWindow e;
    if (!e.open(sheetOf(specs)) || !e.settle()) {
        *problem = QStringLiteral("the workbook did not open");
        return {};
    }
    crunch::EditSession *s = e.win.w.session();
    const bool rowsAxis = kind != 3;   // (the edit that is kept is of the other axis from the one that is put back to one run)
    if (limited) {
        jp::calc::LineLimits tight = rowsAxis ? jp::calc::LineLimits::rows() : jp::calc::LineLimits::cols();
        tight.idLimit = tight.firstNew + 10;
        s->setLineLimitsForTest(0, rowsAxis ? tight : jp::calc::LineLimits::rows(), rowsAxis ? jp::calc::LineLimits::cols() : tight);
    }
    auto line = [&](quint32 at, quint32 count) { return rowsAxis ? s->insertRows(0, at, count) : s->insertColumns(0, at, count); };
    auto nextId = [&] { return rowsAxis ? s->calculation()->sheet(0).rows().nextId().value() : s->calculation()->sheet(0).cols().nextId().value(); };
    const quint32 usedBefore = nextId();
    bool ok = line(3, 3).ok && line(7, 2).ok && line(1, 2).ok;
    ok = ok && s->type(0, 1, 6, QStringLiteral("77")).ok;
    CellRange block;
    block.valid = true;
    block.row1 = 1;
    block.row2 = 2;
    block.col1 = 1;
    block.col2 = 1;
    if (kind == 2) block.row1 = block.row2 = 0;   // (B1, a number that C1 reads: a block of cells with something in them; the rows that the inserts made are empty)
    switch (kind) {
    case 0: ok = ok && s->insertColumns(0, 1, 1).ok; break;
    case 1: ok = ok && s->insertCells(0, block, true).ok; break;
    case 2: ok = ok && s->moveCells(0, block, 0, 20, 8).ok; break;
    default: ok = ok && s->insertRows(0, 2, 1).ok; break;
    }
    const quint32 usedAfterKept = nextId();
    ok = ok && line(5, 2).ok;
    *rebased = nextId() < usedAfterKept && usedAfterKept > usedBefore;
    if (!ok || (limited && !*rebased)) {
        *problem = QStringLiteral("the edits were refused, or the order was not put back to one run");
        return {};
    }
    QStringList saved;
    auto save = [&] {
        if (!e.settle()) return false;
        const QString stale = storeDiffers(e);
        if (!stale.isEmpty()) {
            *problem = stale;
            return false;
        }
        // (the cells the file will have written whole, with their formulas and values: a mark on a cell it should not be on shows here)
        crunch::EditSession::Snapshot snap;
        QString why;
        if (!s->takeSnapshot(&snap, &why)) {
            *problem = why;
            return false;
        }
        QString digest;
        for (const office::sheet::SavedCell &c : snap.changes.sheets[0].cells)
            digest += QStringLiteral("%1:%2=%3|").arg(cellName(c.row, c.col), c.isFormula ? c.formula : QString(), QString::number(c.value.number));
        QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
        if (!e.win.w.save() || !savedOk(spy, 20000)) return false;
        saved << digest + savedSheetText(e.path);
        return true;
    };
    // (what the Move did, in absolute terms: B1's 3 is at I23 -- row 21 moved down by the two rows the last insert made -- B1 is empty, and C1, which read B1, reads I23)
    auto content = [&](quint32 row, quint32 col) { return s->calculation()->content(0, row, col, false); };
    if (kind == 2 && (content(22, 8).value.number() != 3 || content(0, 1).exists || content(0, 2).formula != QStringLiteral("I23+1"))) {
        *problem = QStringLiteral("the cells were not moved: I23 holds %1, C1 holds %2").arg(content(22, 8).value.debug(), content(0, 2).formula);
        return {};
    }
    if (!save()) return {};
    e.win.w.undoStack()->undo();   // (the insert that put the order back to one run: the edit before it is kept, and is undone after it)
    e.win.w.undoStack()->undo();
    if (kind == 2 && (content(0, 1).value.number() != 3 || content(22, 8).exists || content(0, 2).formula != QStringLiteral("B1+1"))) {
        *problem = QStringLiteral("the Move was not undone: B1 holds %1, C1 holds %2").arg(content(0, 1).value.debug(), content(0, 2).formula);
        return {};
    }
    if (!save()) return {};
    e.win.w.undoStack()->redo();
    e.win.w.undoStack()->redo();
    if (kind == 2 && (content(22, 8).value.number() != 3 || content(0, 1).exists || content(0, 2).formula != QStringLiteral("I23+1"))) {
        *problem = QStringLiteral("the Move was not done again: I23 holds %1, C1 holds %2").arg(content(22, 8).value.debug(), content(0, 2).formula);
        return {};
    }
    if (!save()) return {};
    return saved;
}

QString formulaOf(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.win.w.session()->editText(0, r, c);
}

} // namespace

class CrunchCellsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    // A row inserted at the selected row: the cells below move down, the formulas that read them follow, a range with the row inside grows, the values the window holds move with their cells
    // (before anything is worked out again), and one step of Undo puts everything back.
    void insertingARowMovesTheCellsAndUndoPutsThemBack()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "B1==SUM(A1:A3)", "B2==A3*2", "C3==B1+B2"})));
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:6"));
        QAction *insert = e.win.w.act(QStringLiteral("cells.insert"));
        QVERIFY(insert && insert->isEnabled());
        e.view()->selectRows(1, 1);                                              // row 2
        insert->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Inserting a row"));
        QVERIFY(e.win.w.isModified());
        QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("-"));
        QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:2"));
        QCOMPARE(e.valueAt(QStringLiteral("A4")), QStringLiteral("n:3"));
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=SUM(A1:A4)"));
        QCOMPARE(formulaOf(e, QStringLiteral("B3")), QStringLiteral("=A4*2"));
        QCOMPARE(formulaOf(e, QStringLiteral("C4")), QStringLiteral("=B1+B3"));
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:6"));
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:6"));
        QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:12"));
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("-"));
        // a value typed under the new row changes what reads it
        e.select(QStringLiteral("A2"));
        e.enter(QStringLiteral("10"));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:16"));
        QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:22"));
        pressUndo(&e.win.w);
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), 0);
        QVERIFY(!e.win.w.isModified());
        QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("n:2"));
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=SUM(A1:A3)"));
        QCOMPARE(formulaOf(e, QStringLiteral("B2")), QStringLiteral("=A3*2"));
        QCOMPARE(e.valueAt(QStringLiteral("C3")), QStringLiteral("n:12"));
        pressRedo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:2"));
        QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:12"));
    }

    // Rows and columns deleted: what read them has #REF!, and Undo gives the cells and the formulas back.
    void deletingRowsAndColumnsMakesRefAndUndoGivesThemBack()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "B1==A2*10", "C1==SUM(A1:A3)", "C2==B1+1", "D3==A3"})));
        QCOMPARE(e.valueAt(QStringLiteral("C1")), QStringLiteral("n:6"));
        e.view()->selectRows(1, 1);
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Deleting a row"));
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=#REF!*10"));
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("e:#REF!"));
        QCOMPARE(formulaOf(e, QStringLiteral("C1")), QStringLiteral("=SUM(A1:A2)"));
        QCOMPARE(e.valueAt(QStringLiteral("C1")), QStringLiteral("n:4"));
        QCOMPARE(e.valueAt(QStringLiteral("C2")), QStringLiteral("-"));         // (C2 was in the deleted row)
        QCOMPARE(formulaOf(e, QStringLiteral("D2")), QStringLiteral("=A2"));     // (D3 moved up to D2)
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=A2*10"));
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:20"));
        QCOMPARE(formulaOf(e, QStringLiteral("C2")), QStringLiteral("=B1+1"));
        QCOMPARE(e.valueAt(QStringLiteral("C2")), QStringLiteral("n:21"));
        QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("n:2"));
        // a column
        e.view()->selectColumns(1, 1);                                           // column B
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Deleting a column"));
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=SUM(A1:A3)"));   // (C1 moved left)
        QCOMPARE(formulaOf(e, QStringLiteral("B2")), QStringLiteral("=#REF!+1"));
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("C2")), QStringLiteral("=B1+1"));
        QVERIFY(!e.win.w.isModified());
    }

    // Cells inserted and deleted, shifted down, right, left, or up: asked of the person, who can also choose whole rows or columns.
    void cellsAreShiftedTheWayThePersonChooses()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "B1=10", "B2=20", "C1==SUM(A1:A3)", "C2==B2"})));
        using Way = CrunchWindow::ShiftRequest::Way;
        Way answer = Way::Down;
        bool inserting = true;
        e.win.w.setShiftAsker([&](CrunchWindow::ShiftRequest *r) {
            inserting = r->inserting;
            r->way = answer;
            return true;
        });
        e.view()->selectRange(1, 0, 1, 0);                                       // A2
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(inserting);
        QCOMPARE(shown(e, QStringLiteral("A1:A4")), QStringLiteral("1||2|3"));
        QCOMPARE(shown(e, QStringLiteral("B1:B2")), QStringLiteral("10|20"));    // (the other columns stay)
        QCOMPARE(formulaOf(e, QStringLiteral("C1")), QStringLiteral("=SUM(A1:A4)"));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Inserting cells"));
        pressUndo(&e.win.w);
        QCOMPARE(shown(e, QStringLiteral("A1:A3")), QStringLiteral("1|2|3"));
        // right
        answer = Way::Right;
        e.view()->selectRange(0, 1, 0, 1);                                       // B1
        e.win.w.act(QStringLiteral("cells.insert.cells"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(shown(e, QStringLiteral("A1:D1")), QStringLiteral("1||10|6"));
        QCOMPARE(formulaOf(e, QStringLiteral("D1")), QStringLiteral("=SUM(A1:A3)"));
        pressUndo(&e.win.w);
        // delete: up and left
        answer = Way::Up;
        e.view()->selectRange(0, 0, 0, 0);                                       // A1
        e.win.w.act(QStringLiteral("cells.delete.cells"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(!inserting);
        QCOMPARE(shown(e, QStringLiteral("A1:A3")), QStringLiteral("2|3|"));
        QCOMPARE(formulaOf(e, QStringLiteral("C1")), QStringLiteral("=SUM(A1:A2)"));
        pressUndo(&e.win.w);
        QCOMPARE(shown(e, QStringLiteral("A1:A3")), QStringLiteral("1|2|3"));
        answer = Way::Left;
        e.view()->selectRange(0, 0, 1, 0);                                       // A1:A2
        e.win.w.act(QStringLiteral("cells.delete.cells"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(shown(e, QStringLiteral("A1:B2")), QStringLiteral("10|33|20|20"));
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=SUM(A1:A3)"));   // (a range across other rows stays as it is)
        QCOMPARE(formulaOf(e, QStringLiteral("B2")), QStringLiteral("=A2"));
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("C1")), QStringLiteral("=SUM(A1:A3)"));
        // a whole row chosen in the question
        answer = Way::Rows;
        e.view()->selectRange(1, 0, 1, 0);
        e.win.w.act(QStringLiteral("cells.delete.cells"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Deleting a row"));
        QCOMPARE(shown(e, QStringLiteral("A1:A2")), QStringLiteral("1|3"));
        // giving it up changes nothing
        const int steps = e.win.w.undoStack()->count();
        e.win.w.setShiftAsker([](CrunchWindow::ShiftRequest *) { return false; });
        e.win.w.act(QStringLiteral("cells.insert.cells"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps);
    }

    // Ctrl++ and Ctrl+- (the keys the action has) insert and delete the selected rows or columns; the right-click menu of a header has them.
    void theKeysAndTheMenusAskForIt()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "B1==A2"})));
        QAction *insert = e.win.w.act(QStringLiteral("cells.insert")), *del = e.win.w.act(QStringLiteral("cells.delete"));
        QCOMPARE(insert->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::CTRL | Qt::Key_Plus).toString(QKeySequence::NativeText));
        QCOMPARE(del->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::CTRL | Qt::Key_Minus).toString(QKeySequence::NativeText));
        e.view()->selectRows(0, 1);                                              // rows 1 and 2
        const QKeyCombination plus = insert->shortcut()[0];
        QTest::keyClick(e.view(), plus.key(), plus.keyboardModifiers());
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Inserting rows"));
        QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:1"));
        QCOMPARE(formulaOf(e, QStringLiteral("B3")), QStringLiteral("=A4"));
        const QKeyCombination minus = del->shortcut()[0];
        QTest::keyClick(e.view(), minus.key(), minus.keyboardModifiers());
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Deleting rows"));
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
        // a column
        e.view()->selectColumns(0, 0);
        QTest::keyClick(e.view(), plus.key(), plus.keyboardModifiers());
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Inserting a column"));
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:1"));
        QCOMPARE(formulaOf(e, QStringLiteral("C1")), QStringLiteral("=B2"));
        // the menu of a header: a right click on the number of a row
        const QRect cell = e.view()->cellRect(2, 1);
        const QPoint header(e.view()->viewport()->x() + 10, cell.center().y());
        QTest::mouseClick(e.view()->viewport(), Qt::RightButton, Qt::NoModifier, QPoint(10, cell.center().y()));
        QMenu *menu = e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"));
        QVERIFY(menu);
        QStringList texts;
        for (QAction *a : menu->actions()) texts << a->text();
        QVERIFY2(texts.contains(QStringLiteral("Insert Sheet Rows")) && texts.contains(QStringLiteral("Delete Sheet Rows")), qPrintable(texts.join('|')));
        QVERIFY(e.view()->selection().whole == grid::Selection::Whole::Rows);
        QCOMPARE(e.view()->selection().range.row1, qint64(2));
        menu->close();
        Q_UNUSED(header);
    }

    // What cannot be done is not: cutting through an array formula, a protected sheet; the person is told, and nothing changes.
    void whatCannotBeDoneIsRefused()
    {
        EditWindow e;
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"C1\"><f t=\"array\" ref=\"C1:C3\">A1:A3*2</f><v>2</v></c></row>"
                                            "<row r=\"2\"><c r=\"A2\"><v>2</v></c><c r=\"C2\"><v>4</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c><c r=\"C3\"><v>6</v></c></row>");
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        e.view()->selectRows(1, 1);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QStringLiteral("array")), qPrintable(e.win.told.join('|')));
        // above the array it moves whole
        e.view()->selectRows(0, 0);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QCOMPARE(e.valueAt(QStringLiteral("C2")), QStringLiteral("n:2"));
        QCOMPARE(e.valueAt(QStringLiteral("C3")), QStringLiteral("n:4"));
        QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:6"));
        // and it still works out from what it reads
        e.select(QStringLiteral("A2"));
        e.enter(QStringLiteral("10"));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("C2")), QStringLiteral("n:20"));
    }

    // The file that is saved after inserting and deleting means what the window shows: opened again, every cell, formula, value, merge, and name is what it was (the sheets' parts, the
    // names, and the charts, drawings, and notes follow; what the edits did not touch is as it was).
    void theSavedFileMeansWhatTheWindowShows()
    {
        EditWindow e;
        QVERIFY(e.open(richBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(0, 2, 1).ok);
        QVERIFY(s->deleteColumns(0, 3, 1).ok);                                   // column D (the sum is among its cells)
        QVERIFY(s->insertColumns(0, 0, 2).ok);
        QVERIFY(s->deleteRows(0, 5, 2).ok);
        QVERIFY(e.settle());
        // (the check sees a difference: the window is not what the file was)
        {
            Window original;
            QVERIFY(original.open(e.folder.write(QStringLiteral("original.xlsx"), richBook())));
            QVERIFY(!differences(e.win.w.calculation(), original.w.calculation(), {"Total"}).isEmpty());
        }
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const QString diff = differences(e.win.w.calculation(), second.w.calculation(), {"Total", "_xlnm.Print_Area"});
        QVERIFY2(diff.isEmpty(), qPrintable(diff));
        QCOMPARE(second.w.calculation()->definedName(0, QStringLiteral("Total")), e.win.w.calculation()->definedName(0, QStringLiteral("Total")));
        // The book has charts and drawings, which a delete takes the places and data ranges of and the program does not give back into a saved file (CutObjects): the save forgets the steps up
        // to the last delete (the fourth), and Undo stops there, as before this was undone against the saved file. (Books with nothing of that kind are undone: see the tests below.)
        QVERIFY(!e.win.w.isModified());
        QVERIFY(!e.win.w.session()->canUndo());
        QCOMPARE(e.win.w.session()->stepsForgottenBySave(), 4);
    }

    // A formula that is its own row and column (ROW() and COLUMN()) shows the new place when an edit moves its cell, as it does for a cell that was moved by Undo, a cut, or a sort.
    void aFormulaThatIsItsOwnPlaceIsWorkedOutAgainWhenAnEditMovesIt()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "C1==SUM(A1:A2)"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 2, 1, QStringLiteral("=ROW()*100+COLUMN()")).ok);   // B3
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:302"));
        QVERIFY(s->insertRows(0, 0, 2).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B5")), QStringLiteral("n:502"));
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("-"));
        QVERIFY(s->insertColumns(0, 0, 1).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("C5")), QStringLiteral("n:503"));
        QVERIFY(s->deleteRows(0, 1, 1).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:403"));
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("C5")), QStringLiteral("n:503"));
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:302"));
        // the value the window holds is the calculation's, and a file saved now says the same
        QVERIFY(storeDiffers(e).isEmpty());
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B5")), QStringLiteral("n:502"));
    }

    // A shared formula that an edit wrote again, whose cells a later edit deleted, is what it was after both are undone: each cell reads the cells beside it, not those of the family's first cell.
    void aSharedFormulaWrittenAgainAndThenDeletedIsRightAfterBothAreUndone()
    {
        EditWindow e;
        QVERIFY(e.open(richBook()));   // (B1:B5 is one shared formula, =A1*2 down the column)
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->deleteColumns(0, 0, 1).ok);   // the family reads the column that is gone: all five are written again alike (#REF!*2), and are in column A now
        QVERIFY(s->deleteColumns(0, 0, 1).ok);   // and these are deleted
        QVERIFY(e.settle());
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("A4")), QStringLiteral("=#REF!*2"));
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        for (int row = 1; row <= 5; ++row) QCOMPARE(formulaOf(e, QStringLiteral("B%1").arg(row)), QStringLiteral("=A%1*2").arg(row));
        QCOMPARE(e.valueAt(QStringLiteral("B4")), QStringLiteral("n:8"));
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // Many edits at random (rows, columns, and cells inserted and deleted on both sheets, with values and formulas typed between, some undone and done again), then saved and opened again:
    // the file always means what the window showed.
    void randomEditsSaveWhatTheWindowShows()
    {
        int moves = 0, refused = 0, pastes = 0, cuts = 0;
        // (CRUNCH_SEED=n runs only that seed, and says what it does)
        const quint32 only = qEnvironmentVariableIntValue("CRUNCH_SEED");
        const quint32 seeds = qEnvironmentVariableIsSet("CRUNCH_SEEDS") ? qEnvironmentVariableIntValue("CRUNCH_SEEDS") : 40;
        for (quint32 seed = only ? only : 1; seed <= (only ? only : seeds); ++seed) {
            QRandomGenerator rng(seed);
            EditWindow e;
            QVERIFY(e.open(richBook()));
            crunch::EditSession *s = e.win.w.session();
            for (int step = 0; step < 10; ++step) {
                const int sheet = rng.bounded(3) == 0 ? 1 : 0;
                const quint32 at = quint32(rng.bounded(9)), count = 1 + quint32(rng.bounded(2));
                office::sheet::CellRange block;
                block.valid = true;
                block.row1 = at;
                block.row2 = at + count - 1;
                block.col1 = quint32(rng.bounded(5));
                block.col2 = block.col1 + quint32(rng.bounded(2));
                const int which = rng.bounded(18);
                if (only) qInfo() << "step" << step << "which" << which << "sheet" << sheet << "at" << at << "count" << count << "block" << rangeName(block);
                switch (which) {
                case 0: (void((s->insertRows(sheet, at, count)).ok ? ++moves : ++refused)); break;
                case 1: (void((s->deleteRows(sheet, at, count)).ok ? ++moves : ++refused)); break;
                case 2: (void((s->insertColumns(sheet, at % 6, count)).ok ? ++moves : ++refused)); break;
                case 3: (void((s->deleteColumns(sheet, at % 6, count)).ok ? ++moves : ++refused)); break;
                case 4: (void((s->insertCells(sheet, block, true)).ok ? ++moves : ++refused)); break;
                case 5: (void((s->deleteCells(sheet, block, true)).ok ? ++moves : ++refused)); break;
                case 6: (void((s->insertCells(sheet, block, false)).ok ? ++moves : ++refused)); break;
                case 7: (void((s->deleteCells(sheet, block, false)).ok ? ++moves : ++refused)); break;
                case 8: s->type(sheet, quint32(rng.bounded(10)), quint32(rng.bounded(6)), QString::number(rng.bounded(100))); break;
                case 11: {
                    crunch::EditSession::SizeChange by;
                    by.setSize = true;
                    by.size = 4 + rng.bounded(30);
                    s->resizeColumns(sheet, at % 8, at % 8 + rng.bounded(3), by, QStringLiteral("w"));
                    break;
                }
                case 12: {
                    crunch::EditSession::SizeChange by;
                    if (rng.bounded(2)) {
                        by.setSize = true;
                        by.size = 10 + rng.bounded(40);
                    } else {
                        by.setHidden = true;
                        by.hidden = rng.bounded(2);
                    }
                    s->resizeRows(sheet, at, at + rng.bounded(3), by, QStringLiteral("h"));
                    break;
                }
                case 14: {
                    crunch::EditSession::PasteOptions o;
                    o.what = crunch::EditSession::PasteOptions::What(rng.bounded(4));
                    o.transpose = rng.bounded(4) == 0;
                    o.skipBlanks = rng.bounded(4) == 0;
                    if (rng.bounded(5) == 0) o.operation = crunch::EditSession::PasteOptions::Operation(1 + rng.bounded(4));
                    office::sheet::CellRange at1;
                    at1.valid = true;
                    at1.row1 = at1.row2 = quint32(rng.bounded(10));
                    at1.col1 = at1.col2 = quint32(rng.bounded(6));
                    (void((s->paste(sheet, at1, s->copyCells(sheet, block, false), o)).ok ? ++pastes : ++refused));
                    break;
                }
                case 15: {
                    const int toSheet = rng.bounded(3) == 0 ? 1 - sheet : sheet;
                    const quint32 toRow = quint32(rng.bounded(10)), toCol = quint32(rng.bounded(6));
                    const auto outcome = s->moveCells(sheet, block, toSheet, toRow, toCol);
                    if (only) qInfo() << "  move to" << toSheet << cellName(toRow, toCol) << outcome.ok << outcome.problem;
                    (void(outcome.ok ? ++cuts : ++refused));
                    break;
                }
                case 16: {
                    office::sheet::CellRange at1;
                    at1.valid = true;
                    at1.row1 = at1.row2 = quint32(rng.bounded(10));
                    at1.col1 = at1.col2 = quint32(rng.bounded(6));
                    QVector<QStringList> table{{QStringLiteral("7"), QStringLiteral("x"), QStringLiteral("=A1+1")}, {QStringLiteral("2024-03-04"), QString(), QStringLiteral("3.5")}};
                    (void((s->pasteText(sheet, at1, table, crunch::EditSession::PasteOptions())).ok ? ++pastes : ++refused));
                    break;
                }
                case 17:   // a save in the middle: what comes after (an Undo of a step made before it too) is made against the saved file
                    if (e.win.w.isModified()) {
                        QSignalSpy midway(&e.win.w, &CrunchWindow::saved);
                        QVERIFY(e.win.w.save());
                        QVERIFY2(savedOk(midway, 20000), "the save failed");
                    }
                    break;
                case 13: s->type(sheet, quint32(rng.bounded(10)), 0, QStringLiteral("123456789012345")); break;
                case 9: s->type(sheet, quint32(rng.bounded(10)), quint32(rng.bounded(6)), QStringLiteral("=Sheet1!A%1+Sheet2!A1").arg(1 + rng.bounded(6))); break;
                default:
                    if (s->canUndo()) pressUndo(&e.win.w);
                    break;
                }
                QVERIFY(e.settle());
                const QString stale = storeDiffers(e);
                QVERIFY2(stale.isEmpty(), qPrintable(QStringLiteral("seed %1 step %2: %3").arg(seed).arg(step).arg(stale)));
            }
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            const bool modified = e.win.w.isModified();
            QVERIFY(e.win.w.save() || !modified);
            if (modified) QVERIFY2(savedOk(saved), "the save failed");
            Window second;
            QVERIFY(second.open(e.copyOfFile()));
            const QString diff = differences(e.win.w.calculation(), second.w.calculation(), {"Total", "_xlnm.Print_Area"});
            if (only) {
                QMap<QString, QByteArray> parts;
                QFile f(e.path);
                if (f.open(QIODevice::ReadOnly)) jp::readZip(f.readAll(), parts);
                qInfo().noquote() << QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
            }
            QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("seed %1: %2").arg(seed).arg(diff)));
        }
        QVERIFY2(only || (moves > 25 && refused < moves + pastes + cuts && (seeds < 20 || (pastes > seeds / 2 && cuts > seeds / 4))), qPrintable(QStringLiteral("%1 inserts and deletes, %2 pastes, %3 cuts, %4 refused").arg(moves).arg(pastes).arg(cuts).arg(refused)));
    }

    // A one-cell array formula whose row is deleted, with the delete undone and the file saved: the file has the array again, as the window has it.
    void aOneCellArrayDeletedAndUndoneIsSavedAsAnArray()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row><row r=\"2\"><c r=\"A2\"><v>2</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c></row>"
                                            "<row r=\"5\"><c r=\"D5\"><f t=\"array\" ref=\"D5\">SUM(A1:A3*2)</f><v>12</v></c></row><row r=\"6\"><c r=\"D6\"><v>9</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->deleteRows(0, 4, 1).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("D5")), QStringLiteral("n:9"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("D5")), QStringLiteral("n:12"));
        QVERIFY(!s->canEditCell(0, 4, 3));   // (a cell of an array is not edited alone: it is an array again)
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("5"));        // (something to save)
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QString sheet = savedSheetText(e.path);
        QVERIFY2(sheet.contains(QStringLiteral("<f t=\"array\" ref=\"D5\">SUM(A1:A3*2)</f>")), qPrintable(sheet));
        QVERIFY2(sheet.contains(QStringLiteral("<c r=\"D6\"><v>9</v></c>")), qPrintable(sheet));
    }

    // Undo goes back past a save for everything the saved file can take: typing, rows inserted, and cells cut and pasted, done before the save, are undone after it, and the file saved
    // again has them undone (the edit that undoes a step is made against the saved file).
    void undoGoesBackPastASaveForWhatTheFileCanTake()
    {
        auto save = [](EditWindow &e) {
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(saved), "the save failed");
        };
        auto agreeWithFile = [](EditWindow &e) {
            Window second;
            QVERIFY(second.open(e.copyOfFile()));
            const QString diff = differences(e.win.w.calculation(), second.w.calculation(), {"Total"});
            QVERIFY2(diff.isEmpty(), qPrintable(diff));
        };
        {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "B1==A1+A2", "B3==SUM(A1:A3)"})));
            e.select(QStringLiteral("D1"));
            e.enter(QStringLiteral("5"));                                  // step 1
            QVERIFY(e.settle());
            QVERIFY(e.win.w.session()->insertRows(0, 1, 2).ok);            // step 2: two rows above row 2
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("A4")), QStringLiteral("n:2"));
            save(e);
            QCOMPARE(e.win.w.session()->stepsForgottenBySave(), 0);
            QVERIFY(e.win.w.session()->canUndo());
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();           // the rows inserted
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
            QCOMPARE(e.valueAt(QStringLiteral("A4")), QStringLiteral("-"));
            QCOMPARE(formulaOf(e, QStringLiteral("B3")), QStringLiteral("=SUM(A1:A3)"));
            QVERIFY(e.win.w.isModified());
            save(e);
            agreeWithFile(e);
            QCOMPARE(savedFormula(e.path, QStringLiteral("B3")), QStringLiteral("SUM(A1:A3)"));
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();           // the typing before the first save
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("D1")), QStringLiteral("-"));
            save(e);
            agreeWithFile(e);
            QCOMPARE(savedCell(e.path, QStringLiteral("D1")), QStringLiteral("none"));
            e.win.w.act(QStringLiteral("edit.redo"))->trigger();
            e.win.w.act(QStringLiteral("edit.redo"))->trigger();           // both again
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("D1")), QStringLiteral("n:5"));
            QCOMPARE(e.valueAt(QStringLiteral("A4")), QStringLiteral("n:2"));
            save(e);
            agreeWithFile(e);
        }
        {
            // cells cut and pasted, the file saved, then Undo
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "B1==A1+A2", "E4=old"})));
            copyRange(e, QStringLiteral("A1:A2"), "edit.cut");
            paste(e, QStringLiteral("E4"));
            QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=E4+E5"));
            save(e);
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=A1+A2"));
            QCOMPARE(e.valueAt(QStringLiteral("E4")), QStringLiteral("s:old"));
            save(e);
            agreeWithFile(e);
            QCOMPARE(savedFormula(e.path, QStringLiteral("B1")), QStringLiteral("A1+A2"));
            QCOMPARE(savedCell(e.path, QStringLiteral("E4")), QStringLiteral("i:old"));
        }
    }

    // A step that deleted rows, columns, or cells is undone after a save as any other is (what was on them is written to the file again by the next save), and the save does not say it can't be.
    void aDeleteBeforeASaveIsUndoneAfterIt()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3"})));
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->deleteRows(0, 1, 1).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(e.win.w.session()->stepsForgottenBySave(), 0);
        QVERIFY2(!e.win.w.statusText().contains(QStringLiteral("can't be undone")), qPrintable(e.win.w.statusText()));
        QVERIFY(e.win.w.session()->canUndo());
        // typing after the save is undone as ever
        e.select(QStringLiteral("D2"));
        e.enter(QStringLiteral("7"));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->canUndo());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("D2")), QStringLiteral("-"));
        // and so is the delete
        QVERIFY(e.win.w.session()->canUndo());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("n:2"));
        QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
    }

    // A step that cannot be undone (the workbook cannot be held) does not leave Undo as if it had been: the person is told, Undo and Redo are given up, and the workbook is still modified.
    void aStepThatCannotBeUndoneGivesUpUndoAndSaysSo()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2"})));
        e.select(QStringLiteral("C1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        e.select(QStringLiteral("C2"));
        e.enter(QStringLiteral("6"));
        QVERIFY(e.settle());
        e.win.w.workbookLoader().cancel();   // (the worker is gone: nothing can be held any more)
        e.win.told.clear();
        e.win.w.undoStack()->undo();
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QStringLiteral("could not be undone")), qPrintable(e.win.told.join('|')));
        QVERIFY(!e.win.w.session()->canUndo());
        QVERIFY(e.win.w.isModified());
        e.win.told.clear();
        e.win.w.undoStack()->undo();   // (nothing more is tried)
        QVERIFY(e.win.told.isEmpty());
        // and one that cannot be done again (Redo) is told the same way, and is not taken for done
        EditWindow f;
        QVERIFY(f.open(sheetOf({"A1=1", "A2=2"})));
        f.select(QStringLiteral("C1"));
        f.enter(QStringLiteral("5"));
        QVERIFY(f.settle());
        f.select(QStringLiteral("C2"));
        f.enter(QStringLiteral("6"));
        QVERIFY(f.settle());
        f.win.w.undoStack()->undo();   // (the worker is there)
        QVERIFY(f.settle());
        QCOMPARE(f.valueAt(QStringLiteral("C2")), QStringLiteral("-"));
        f.win.w.workbookLoader().cancel();
        f.win.told.clear();
        f.win.w.undoStack()->redo();
        QVERIFY2(!f.win.told.isEmpty() && f.win.told.last().contains(QStringLiteral("could not be done again")), qPrintable(f.win.told.join('|')));
        QVERIFY(!f.win.w.session()->canUndo());
        QVERIFY(f.win.w.isModified());
        f.win.told.clear();
        f.win.w.undoStack()->undo();   // (nothing more is tried, either way)
        f.win.w.undoStack()->redo();
        QVERIFY(f.win.told.isEmpty());
    }

    // A book with most of what a delete can cut: shared formulas, a hidden row and column, merges, a filter with criteria, rules, links, notes, a chart and a picture's anchor, names, a table
    static QByteArray deleteBook()
    {
        using namespace sheettest;
        const QString rows1 = QStringLiteral(
            "<row r=\"1\" spans=\"1:6\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f t=\"shared\" ref=\"B1:B5\" si=\"0\">A1*2</f><v>2</v></c><c r=\"C1\" t=\"inlineStr\"><is><t>text</t></is></c><c r=\"D1\"><v>7</v></c><c r=\"H1\" t=\"inlineStr\"><is><t>H</t></is></c><c r=\"I1\" t=\"inlineStr\"><is><t>I</t></is></c></row>"
            "<row r=\"2\" ht=\"33\" customHeight=\"1\"><c r=\"A2\" s=\"1\"><v>2</v></c><c r=\"B2\"><f t=\"shared\" si=\"0\"/><v>4</v></c><c r=\"H2\"><v>1</v></c><c r=\"I2\"><v>2</v></c></row>"
            "<row r=\"3\" hidden=\"1\"><c r=\"A3\"><v>3</v></c><c r=\"B3\"><f t=\"shared\" si=\"0\"/><v>6</v></c><c r=\"C3\"><f>A3*2+D1</f><v>6</v></c></row>"
            "<row r=\"4\"><c r=\"A4\"><v>4</v></c><c r=\"B4\"><f t=\"shared\" si=\"0\"/><v>8</v></c><c r=\"C4\"><v>8</v></c></row>"
            "<row r=\"5\"><c r=\"A5\"><v>5</v></c><c r=\"B5\"><f t=\"shared\" si=\"0\"/><v>10</v></c><c r=\"D5\"><f>SUM(A1:A5)</f><v>15</v></c><c r=\"E5\"><f>Sheet2!A1+1</f><v>3</v></c></row>"
            "<row r=\"6\"><c r=\"C6\" t=\"inlineStr\"><is><t>x</t></is></c><c r=\"H6\"><v>3</v></c><c r=\"I6\"><v>4</v></c></row>"
            "<row r=\"8\"><c r=\"A8\" t=\"inlineStr\"><is><t>link</t></is></c></row>");
        const QString after1 = QStringLiteral(
            "<autoFilter ref=\"A1:D5\"><filterColumn colId=\"2\"><customFilters><customFilter operator=\"equal\" val=\"x\"/></customFilters></filterColumn></autoFilter>"
            "<mergeCells count=\"2\"><mergeCell ref=\"A7:B7\"/><mergeCell ref=\"E1:F2\"/></mergeCells>"
            "<conditionalFormatting sqref=\"A1:A5\"><cfRule type=\"expression\" priority=\"1\"><formula>A1&gt;$D$1</formula></cfRule></conditionalFormatting>"
            "<dataValidations count=\"1\"><dataValidation type=\"list\" sqref=\"C6\"><formula1>$A$1:$A$5</formula1></dataValidation></dataValidations>"
            "<hyperlinks><hyperlink ref=\"A8\" location=\"Sheet2!A1\" display=\"x\"/><hyperlink ref=\"A2\" location=\"Sheet2!A1\" display=\"y\"/></hyperlinks>"
            "<rowBreaks count=\"1\" manualBreakCount=\"1\"><brk id=\"4\" max=\"16383\" man=\"1\"/></rowBreaks>"
            "<drawing r:id=\"rIdD\"/><legacyDrawing r:id=\"rIdV\"/>");
        const QString head1 = QStringLiteral("<dimension ref=\"A1:F8\"/><cols><col min=\"1\" max=\"1\" width=\"12\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"15\" customWidth=\"1\"/><col min=\"3\" max=\"3\" width=\"20\" customWidth=\"1\" hidden=\"1\"/><col min=\"4\" max=\"4\" width=\"25\" customWidth=\"1\"/></cols>");
        const QByteArray sheet1 = worksheet(rows1, after1, head1);
        const QByteArray sheet2 = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>Sheet1!A2</f><v>2</v></c><c r=\"C1\"><f>Sheet1!B2+Sheet1!C1</f><v>2</v></c></row><row r=\"2\"><c r=\"A2\"><f>SUM(Sheet1!A1:A5)</f><v>15</v></c></row>"),
                                            QStringLiteral("<sheetProtection sheet=\"1\"/><dataValidations count=\"1\"><dataValidation type=\"list\" sqref=\"B1\"><formula1>Sheet1!$A$1:$A$5</formula1></dataValidation></dataValidations>"));
        const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"9\" applyNumberFormat=\"1\" fillId=\"2\" applyFill=\"1\"/>"),
                                            QStringLiteral("<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill><fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFF0000\"/></patternFill></fill></fills>"));
        QByteArray book = buildXlsx({sheet1, sheet2}, QByteArray(), QString(), QString(), styles, QStringList(),
                                    QStringLiteral("<definedName name=\"Total\">Sheet1!$A$1:$A$5</definedName><definedName name=\"Rows23\">Sheet1!$A$2:$A$3</definedName><definedName name=\"_xlnm.Print_Area\" localSheetId=\"0\">Sheet1!$A$1:$D$8</definedName><definedName name=\"_xlnm.Print_Titles\" localSheetId=\"0\">Sheet1!$2:$3</definedName>"));
        const QString table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"T1\" displayName=\"T1\" ref=\"H1:I6\">"
                                             "<autoFilter ref=\"H1:I6\"/><tableColumns count=\"2\"><tableColumn id=\"1\" name=\"H\"/><tableColumn id=\"2\" name=\"I\"/></tableColumns></table>");
        book = withTables(book, {table});
        const QByteArray chart = "<?xml version=\"1.0\"?><c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart><c:plotArea><c:barChart><c:ser><c:val><c:numRef><c:f>Sheet1!$A$1:$A$5</c:f></c:numRef></c:val></c:ser></c:barChart></c:plotArea></c:chart></c:chartSpace>";
        const QByteArray drawing = "<?xml version=\"1.0\"?><xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\"><xdr:twoCellAnchor><xdr:from><xdr:col>1</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>2</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>"
                                   "<xdr:to><xdr:col>4</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>6</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to></xdr:twoCellAnchor></xdr:wsDr>";
        const QByteArray comments = "<?xml version=\"1.0\"?><comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>a</author></authors><commentList><comment ref=\"A3\" authorId=\"0\"><text><t>note</t></text></comment><comment ref=\"A4\" authorId=\"0\"><text><t>other</t></text></comment><comment ref=\"C1\" authorId=\"0\"><text><t>c1</t></text></comment></commentList></comments>";
        const QByteArray vml = "<xml><v:shape id=\"s1\"><x:ClientData ObjectType=\"Note\"><x:Anchor>1, 15, 2, 2, 3, 15, 4, 16</x:Anchor><x:Row>2</x:Row><x:Column>0</x:Column></x:ClientData></v:shape>"
                               "<v:shape id=\"s2\"><x:ClientData ObjectType=\"Note\"><x:Anchor>1, 15, 3, 2, 3, 15, 5, 16</x:Anchor><x:Row>3</x:Row><x:Column>0</x:Column></x:ClientData></v:shape>"
                               "<v:shape id=\"s3\"><x:ClientData ObjectType=\"Note\"><x:Anchor>1, 15, 0, 2, 3, 15, 2, 16</x:Anchor><x:Row>0</x:Row><x:Column>2</x:Column></x:ClientData></v:shape></xml>";
        QVector<ExtraPart> parts;
        parts.append({QStringLiteral("xl/charts/chart1.xml"), chart, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"), -1, QString(), QString(), QString()});
        parts.append({QStringLiteral("xl/drawings/drawing1.xml"), drawing, QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), 0, QStringLiteral("rIdD"), QStringLiteral("drawing"), QStringLiteral("../drawings/drawing1.xml")});
        parts.append({QStringLiteral("xl/comments1.xml"), comments, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"), 0, QStringLiteral("rIdC"), QStringLiteral("comments"), QStringLiteral("../comments1.xml")});
        parts.append({QStringLiteral("xl/drawings/vmlDrawing1.vml"), vml, QString(), 0, QStringLiteral("rIdV"), QStringLiteral("vmlDrawing"), QStringLiteral("../drawings/vmlDrawing1.vml")});
        return withParts(book, parts);
    }

    // Every way of deleting (rows, columns, cells shifted up, cells shifted left) followed by Undo and Redo leaves the sheet as it was, cell for cell, whatever is typed beside, right of, and below
    // the range: the cells in the other rows and columns are never part of the step. (Cells shifted left in the rich book are not tried: its table makes the window refuse them. A delete that is refused does nothing: an Undo after it undoes the step
    // before it, which is what an Undo is. The review's "P16 is lost" was that: its probe did not look at the refusal, and the Undo took back the typing of P16.)
    void everyDeleteUndoneAndRedoneLeavesTheOtherCellsAsTheyWere_data()
    {
        QTest::addColumn<int>("way");
        QTest::addColumn<QString>("range");
        QTest::addColumn<bool>("rich");
        for (const bool rich : {false, true}) {
            const QByteArray tag = rich ? " (rich book)" : "";
            QTest::newRow(("rows" + tag).constData()) << 0 << QStringLiteral("A2:A3") << rich;
            QTest::newRow(("columns" + tag).constData()) << 1 << QStringLiteral("B1:C1") << rich;
            QTest::newRow(("up" + tag).constData()) << 2 << QStringLiteral("A2:A3") << rich;
            if (!rich) QTest::newRow(("left" + tag).constData()) << 3 << QStringLiteral("A2:B2") << rich;
            if (!rich) QTest::newRow(("left, one cell" + tag).constData()) << 3 << QStringLiteral("C5:C5") << rich;
            QTest::newRow(("up, wide" + tag).constData()) << 2 << QStringLiteral("B2:D3") << rich;
            if (!rich) QTest::newRow(("left, tall" + tag).constData()) << 3 << QStringLiteral("B2:C4") << rich;
        }
    }
    void everyDeleteUndoneAndRedoneLeavesTheOtherCellsAsTheyWere()
    {
        QFETCH(int, way);
        QFETCH(QString, range);
        QFETCH(bool, rich);
        EditWindow e;
        QVERIFY(e.open(rich ? deleteBook() : sheetOf({"A1=1", "A2=2", "A3=3", "B2=4", "B1==SUM(A1:A3)", "C3==B1+B2", "D5=7"})));
        crunch::EditSession *s = e.win.w.session();
        for (const char *where : {"P16", "A20", "T2", "H8", "C12", "A9", "G1", "M30", "B9", "F10", "T10", "D14", "K10"}) {
            const auto at = rangeOf(QString::fromLatin1(where));
            QVERIFY(s->type(0, at.row1, at.col1, QStringLiteral("9")).ok);
        }
        QVERIFY(e.settle());
        auto sheetNow = [&] {
            QStringList all;
            for (int r = 1; r <= 40; ++r)
                for (int c = 0; c < 26; ++c) all << e.valueAt(QString(QChar('A' + c)) + QString::number(r)) + QLatin1Char('|') + formulaOf(e, QString(QChar('A' + c)) + QString::number(r));
            return all;
        };
        const QStringList before = sheetNow();
        using Way = CrunchWindow::ShiftRequest::Way;
        const Way ways[] = {Way::Rows, Way::Columns, Way::Up, Way::Left};
        e.win.w.setShiftAsker([&](CrunchWindow::ShiftRequest *r) { r->way = ways[way]; return true; });
        const int steps = e.win.w.undoStack()->count();
        auto remove = [&] {
            const auto block = rangeOf(range);
            if (way == 0) e.view()->selectRows(block.row1, block.row2);
            else if (way == 1) e.view()->selectColumns(block.col1, block.col2);
            else e.view()->selectRange(block.row1, block.col1, block.row2, block.col2);
            e.win.w.act(QString::fromLatin1(way < 2 ? "cells.delete" : "cells.delete.cells"))->trigger();
            return e.settle() && e.win.w.undoStack()->count() == steps + 1;
        };
        QVERIFY(remove());
        QVERIFY(e.settle());
        const QStringList after = sheetNow();
        QVERIFY(after != before);
        for (int round = 0; round < 2; ++round) {
            e.win.w.undoStack()->undo();
            QVERIFY(e.settle());
            QCOMPARE(sheetNow(), before);
            e.win.w.undoStack()->redo();
            QVERIFY(e.settle());
            QCOMPARE(sheetNow(), after);
        }
    }

    // A step that moves cells and is bigger than Undo holds (more than the undo limit of bytes would be kept to undo it) is asked about before it is done, as in the programs people know:
    // "this can't be undone"; if the person goes on it is done, and it and the steps before it are not undone. A step that fits is not asked about. While it is done the window says it is working.
    void aStepBiggerThanTheUndoLimitIsAskedAboutAndTheWindowShowsItIsWorking()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setUndoByteLimit(4000);
        for (int i = 0; i < 40; ++i) QVERIFY(s->type(0, quint32(20 + i), 0, QString::number(i)).ok);   // forty cells in A21:A60 (typing is not asked about)
        QVERIFY(e.settle());
        QVERIFY(s->insertRows(0, 100, 1).ok);   // fits: nothing is lost by it
        QVERIFY(e.settle());
        const int steps = e.win.w.undoStack()->count();
        // too big: not done, and the person is asked (cells shifted up: a delete of whole rows is not asked about in the id frame, where Undo of it holds no cell)
        crunch::EditSession::Outcome o = s->deleteCells(0, rangeOf(QStringLiteral("A20:A60")), true);
        QVERIFY(!o.ok && o.confirm);
        QVERIFY2(o.problem.contains(QStringLiteral("can't be undone")), qPrintable(o.problem));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QCOMPARE(e.valueAt(QStringLiteral("A21")), QStringLiteral("n:0"));
        // through the window: asked, and said no to
        QStringList asked;
        bool answer = false;
        e.win.w.setBigStepAsker([&](const QString &text) {
            asked << text;
            return answer;
        });
        bool cursorBusy = false;
        QString statusDuring;
        s->setHoldHook([&](jp::office::sheet::Calculation *, bool after) {
            if (after) return;
            cursorBusy = cursorBusy || QGuiApplication::overrideCursor() != nullptr;
            statusDuring = e.win.w.statusText();
        });
        e.win.w.setShiftAsker([](CrunchWindow::ShiftRequest *) { return true; });   // (the way is Up, which the request has to begin with)
        e.view()->selectRange(19, 0, 59, 0);
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        QCOMPARE(asked.size(), 1);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!cursorBusy);   // (nothing was done)
        // and yes
        answer = true;
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        QCOMPARE(asked.size(), 2);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A21")), QStringLiteral("-"));
        QVERIFY(cursorBusy);
        QVERIFY2(statusDuring.contains(QStringLiteral("Working")), qPrintable(statusDuring));
        QVERIFY(QGuiApplication::overrideCursor() == nullptr);   // (and the cursor is back)
        QVERIFY(!s->canUndo());                                  // it and what came before are not undone
        // a step that fits is not asked about
        s->setHoldHook(nullptr);
        s->setUndoByteLimit(crunch::kUndoBytes);
        QVERIFY(s->insertRows(0, 2, 1).ok);
        QCOMPARE(asked.size(), 2);
        QVERIFY(s->canUndo());
    }

    // ---- round 6 (docs/jeffcrunch-rowids.md, 4.7): what Undo holds of an edit of rows or columns is the change to their order and the before-images of what the edit changed, kilobytes whatever the
    // size of the sheet; no question "this can't be undone" for them.
private:
    // 100,000 rows that each have their own height, a number in A and a formula in B, three merged ranges, and a width for the first two columns.
    static QByteArray tallBook(int rows)
    {
        QString xml;
        xml.reserve(rows * 110);
        for (int r = 1; r <= rows; ++r)
            xml += QStringLiteral("<row r=\"%1\" ht=\"%2\" customHeight=\"1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2</f><v>0</v></c></row>").arg(r).arg(15 + r % 7);
        const QString merges = QStringLiteral("<mergeCells count=\"3\"><mergeCell ref=\"D5:E6\"/><mergeCell ref=\"D500:F501\"/><mergeCell ref=\"D60000:E60002\"/></mergeCells>");
        return buildXlsx({worksheet(xml, merges, QStringLiteral("<cols><col min=\"1\" max=\"2\" width=\"14\" customWidth=\"1\"/></cols>"))});
    }

private Q_SLOTS:
    // Twelve edits of rows and columns in a sheet of 100,000 rows with a height for each: the steps hold under 64 KB between them (counted), and Undo and Redo of all twelve put it right.
    void twelveEditsOfRowsAndColumnsAt100000RowsHoldUnder64KbOfUndo()
    {
        EditWindow e;
        QVERIFY(e.open(tallBook(100000)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const qint64 base = s->undoBytes();
        auto rowHeight = [&](quint32 row) {
            const auto specs = s->calculation()->rowSpecsIn(0, row, row);
            return specs.empty() ? -1.0 : specs.front().height;
        };
        const double h50000 = rowHeight(49999);   // (the row of A50000)
        QVERIFY(h50000 > 0);
        QVERIFY(s->insertRows(0, 10, 2).ok);
        QVERIFY(s->deleteRows(0, 50000, 1).ok);
        QVERIFY(s->insertColumns(0, 3, 1).ok);
        QVERIFY(s->deleteColumns(0, 3, 1).ok);
        QVERIFY(s->insertRows(0, 99000, 1).ok);
        QVERIFY(s->deleteRows(0, 20, 3).ok);
        QVERIFY(s->insertRows(0, 5, 1).ok);
        QVERIFY(s->insertColumns(0, 0, 1).ok);
        QVERIFY(s->deleteColumns(0, 0, 1).ok);
        QVERIFY(s->deleteRows(0, 70000, 5).ok);
        QVERIFY(s->insertRows(0, 60000, 1).ok);
        QVERIFY(s->insertRows(0, 3, 1).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), 12);
        QVERIFY2(s->undoBytes() - base < 64 * 1024, qPrintable(QString::number(s->undoBytes() - base)));
        // (A99999 is the one that was at A100000: two rows and one row and a row put in above it, three taken out, a row put in and five taken out, ...)
        const QString before = e.valueAt(QStringLiteral("B100"));
        for (int i = 0; i < 12; ++i) e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A50000")), QStringLiteral("n:50000"));
        QCOMPARE(e.valueAt(QStringLiteral("B100000")), QStringLiteral("n:200000"));
        QCOMPARE(rowHeight(49999), h50000);
        QCOMPARE(s->calculation()->sheet(0).merges.size(), 3);
        QCOMPARE(s->calculation()->sheet(0).merges[2].row1, quint32(59999));
        for (int i = 0; i < 12; ++i) e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B100")), before);
        QVERIFY2(s->undoBytes() - base < 64 * 1024, qPrintable(QString::number(s->undoBytes() - base)));
    }

    // A delete of 500,000 rows is not asked about (nothing it holds is big) and is undone at once: the values are the window's before the worker has worked anything out again.
    void aDeleteOfHalfAMillionRowsIsNotAskedAboutAndIsUndoneAtOnce()
    {
        const int n = 550000;
        QString xml;
        xml.reserve(n * 60);
        for (int r = 1; r <= n; ++r) xml += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2</f><v>0</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(xml)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const qint64 base = s->undoBytes();
        const crunch::EditSession::Outcome o = s->deleteRows(0, 20000, 500000);
        QVERIFY2(o.ok && !o.confirm, qPrintable(o.problem));
        // (the record is the change to the order and the dead cells it left in the store, 1,000,000 of them at 48 bytes counted: 48 MB, not the 320 MB their copies took)
        QVERIFY2(s->undoBytes() - base < 1000000 * 48 + 64 * 1024, qPrintable(QString::number(s->undoBytes() - base)));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A20001")), QStringLiteral("n:520001"));
        QCOMPARE(e.valueAt(QStringLiteral("B20001")), QStringLiteral("n:1040002"));
        e.win.w.undoStack()->undo();
        QCoreApplication::processEvents();   // (the grid takes what the undo told it; the worker is not waited for)
        QCOMPARE(e.valueAt(QStringLiteral("B400000")), QStringLiteral("n:800000"));
        QCOMPARE(e.valueAt(QStringLiteral("A20001")), QStringLiteral("n:20001"));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B300000")), QStringLiteral("n:600000"));
        QVERIFY(storeDiffers(e).isEmpty());
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A20001")), QStringLiteral("n:520001"));
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B549999")), QStringLiteral("n:1099998"));
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // Redo after Undo after Redo: each time the sheet is as it was after the edit (cells, formulas, heights), and the steps hold what they held.
    void redoAfterUndoAfterRedoGivesTheSameSheetEachTime()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4=4", "A5=5", "B1==SUM(A1:A5)", "B3==A3*2", "C2==B3+A5", "D4=text"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const qint64 base = s->undoBytes();
        auto state = [&] {
            QStringList out;
            for (const char *ref : {"A1", "A2", "A3", "A4", "A5", "A6", "A7", "B1", "B2", "B3", "B4", "B5", "C2", "C3", "C4", "D4", "D5", "E4"})
                out << QString::fromLatin1(ref) + QLatin1Char('=') + e.valueAt(QString::fromLatin1(ref)) + QLatin1Char(' ') + formulaOf(e, QString::fromLatin1(ref));
            return out.join(QLatin1Char('|'));
        };
        const QString start = state();
        QVERIFY(s->insertRows(0, 2, 2).ok);
        QVERIFY(s->deleteRows(0, 5, 1).ok);
        QVERIFY(s->insertColumns(0, 1, 1).ok);
        QVERIFY(s->deleteColumns(0, 0, 1).ok);
        QVERIFY(e.settle());
        const QString done = state();
        const qint64 held = s->undoBytes();
        QVERIFY(done != start);
        for (int round = 0; round < 3; ++round) {
            for (int i = 0; i < 4; ++i) e.win.w.undoStack()->undo();
            QVERIFY(e.settle());
            QCOMPARE(state(), start);
            QCOMPARE(s->undoBytes(), held);   // (the steps hold the same after: they are the same steps)
            for (int i = 0; i < 4; ++i) e.win.w.undoStack()->redo();
            QVERIFY(e.settle());
            QCOMPARE(state(), done);
            QCOMPARE(s->undoBytes(), held);
        }
        QVERIFY(storeDiffers(e).isEmpty());
        // an Undo that stops half way, then a new edit: the steps that were undone are let go of, and the rows they took are given back
        for (int i = 0; i < 2; ++i) e.win.w.undoStack()->undo();
        QVERIFY(s->insertRows(0, 0, 1).ok);
        QVERIFY(!e.win.w.undoStack()->canRedo());
        e.win.w.undoStack()->undo();
        for (int i = 0; i < 2; ++i) e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(state(), start);
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // Round 6: the formulas in rows that were deleted are as they were when the rows come back, whatever was done in between and undone before: rows put in, a sheet renamed, a name made, a cell typed.
    // (They stay in the workbook while the step can be undone, and nothing that is done is written for them: a sheet name, a name, a table, and the places formulas see are not theirs to change.)
    void formulasInDeletedRowsComeBackAsTheyWereAfterOtherEditsAreUndone()
    {
        auto cell = [](const char *ref, const QString &formula, int value = 0) {
            return QStringLiteral("<c r=\"%1\"><f>%2</f><v>%3</v></c>").arg(QString::fromLatin1(ref), formula.toHtmlEscaped()).arg(value);
        };
        const QString sheet1 = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>")
            + QStringLiteral("<row r=\"2\"><c r=\"A2\"><v>6</v></c></row>")
            + QStringLiteral("<row r=\"3\"><c r=\"A3\"><v>7</v></c>") + cell("B3", QStringLiteral("A3*2")) + cell("C3", QStringLiteral("Sheet2!A1+1")) + cell("D3", QStringLiteral("INDIRECT(\"A1\")")) + cell("E3", QStringLiteral("Rate*A3")) + QStringLiteral("</row>")
            + QStringLiteral("<row r=\"4\"><c r=\"A4\"><v>8</v></c>") + cell("B4", QStringLiteral("SUM(A1:A4)")) + cell("C4", QStringLiteral("ROW()")) + cell("D4", QStringLiteral("Sheet2!A1+Sheet2!A2")) + QStringLiteral("</row>")
            + QStringLiteral("<row r=\"5\"><c r=\"A5\"><v>9</v></c>") + cell("B5", QStringLiteral("SUM(A3:A4)")) + QStringLiteral("</row>");
        const QString sheet2 = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>100</v></c></row><row r=\"2\"><c r=\"A2\"><v>200</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(sheet1), worksheet(sheet2)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"Rate\">Sheet1!$A$1</definedName>"))));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        auto state = [&] {
            QStringList out;
            for (const char *ref : {"A1", "A2", "A3", "A4", "A5", "A6", "B1", "B2", "B3", "B4", "B5", "C3", "C4", "D3", "D4", "E3"})
                out << QString::fromLatin1(ref) + QLatin1Char('=') + e.valueAt(QString::fromLatin1(ref)) + QLatin1Char(' ') + formulaOf(e, QString::fromLatin1(ref));
            return out.join(QLatin1Char('|'));
        };
        const QString start = state();
        QVERIFY(start.contains(QStringLiteral("C3=n:101")));
        QUndoStack *u = e.win.w.undoStack();
        QVERIFY(s->deleteRows(0, 2, 2).ok);   // rows 3 and 4: their formulas are dead
        QVERIFY(e.settle());
        QVERIFY(s->insertRows(0, 0, 1).ok);   // (a row put in above)
        QVERIFY(s->renameSheet(1, QStringLiteral("Facts")).ok);
        QVERIFY(s->type(1, 0, 0, QStringLiteral("500")).ok);
        crunch::EditSession::NameDraft draft;
        draft.name = QStringLiteral("Other");
        draft.text = QStringLiteral("=Facts!$A$2");
        QVERIFY(s->defineName(draft).ok);
        QVERIFY(e.settle());
        QCOMPARE(u->count(), 5);
        for (int i = 0; i < 4; ++i) u->undo();
        QVERIFY(e.settle());
        QCOMPARE(s->workbook()->info().sheets[1].name, QStringLiteral("Sheet2"));
        u->undo();   // the rows come back
        QVERIFY(e.settle());
        QCOMPARE(state(), start);
        QVERIFY(storeDiffers(e).isEmpty());
        // and the whole of it again, and back
        for (int i = 0; i < 5; ++i) u->redo();
        QVERIFY(e.settle());
        for (int i = 0; i < 5; ++i) u->undo();
        QVERIFY(e.settle());
        QCOMPARE(state(), start);
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // Round 6: what a forgotten delete of rows left (the dead cells, and the nodes of the formulas in them) is let go of a slice at a time: the step that is let go of does none of it, each slice does about as
    // many cells as it is given (counted), and when the last is done the cells, the nodes, and the values the window held for them are gone.
    void theDeadCellsOfAForgottenDeleteAreLetGoOfInSlices()
    {
        const int n = 20000;
        QString xml;
        for (int r = 1; r <= n; ++r) xml += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2</f><v>0</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(xml)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const office::sheet::Calculation *calc = s->calculation();
        const qint64 formulas = calc->formulaCount(), values = e.win.w.values().count();
        QCOMPARE(values, qint64(n));
        QVERIFY(s->deleteRows(0, 1000, 15000).ok);
        QVERIFY(e.settle());
        QCOMPARE(calc->sheet(0).cells.deadCount(), qint64(30000));
        QCOMPARE(calc->formulaCount(), formulas);   // (the nodes are kept while the step can be undone)
        QCOMPARE(e.win.w.values().count(), values);
        e.win.w.undoStack()->clear();   // the step is let go of
        QVERIFY(s->type(0, 0, 5, QStringLiteral("1")).ok);   // (the next step takes the records of the steps that went)
        QVERIFY(s->purgeWaiting() > 0);
        QCOMPARE(calc->sheet(0).cells.deadCount(), qint64(30000));   // (nothing is let go of yet)
        QCOMPARE(calc->formulaCount(), formulas);
        int slices = 0;
        qint64 last = s->purgeWaiting();
        while (s->purgeSome(2000)) {
            ++slices;
            const qint64 now = s->purgeWaiting();
            QVERIFY2(last - now <= 2000 + 64 * 2, qPrintable(QString::number(last - now)));   // (a block is not cut: it is a slice and at most a block more)
            last = now;
        }
        QVERIFY2(slices >= 10, qPrintable(QString::number(slices)));
        QCOMPARE(s->purgeWaiting(), qint64(0));
        QCOMPARE(calc->sheet(0).cells.deadCount(), qint64(0));
        QCOMPARE(calc->formulaCount(), formulas - 15000);
        QCOMPARE(e.win.w.values().count(), values - 15000);
        // the ids may be used again, and the sheet is as the edits left it
        QVERIFY(s->insertRows(0, 5, 2).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B1003")), QStringLiteral("n:32002"));   // (the row of A16001 before, two rows lower: 16001 * 2)
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // Round 6, the budget: the cells a delete of rows leaves dead are counted in its step's bytes, so that the undo limit bounds them (older steps are forgotten past it), and a session that never runs
    // its loop (headless) lets go of what forgotten steps held at its next edit of rows, a slice at a time: a loop of deleting and putting back stays bounded.
    void deadCellsAreCountedInTheUndoLimitAndLetGoOfWithoutTheLoop()
    {
        QString xml;
        for (int r = 1; r <= 40000; ++r) xml += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2</f><v>0</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(xml)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const qint64 base = s->undoBytes();
        s->setUndoByteLimit(base + 600 * 1000);   // (a step of 1,000 rows leaves 2,000 cells: 96,000 bytes counted)
        QVERIFY(s->deleteRows(0, 0, 1000).ok);
        QVERIFY2(s->undoBytes() - base >= 90 * 1000, qPrintable(QString::number(s->undoBytes() - base)));
        const office::sheet::Calculation *calc = s->calculation();
        for (int i = 0; i < 30; ++i) {
            QVERIFY(s->deleteRows(0, 0, 1000).ok);   // (no loop runs: nothing here waits for the window)
            QVERIFY2(s->undoBytes() - base <= 600 * 1000, qPrintable(QString::number(s->undoBytes() - base)));
        }
        // (30 steps of 2,000 cells were made; the limit holds six of them, and what the forgotten ones left was let go of by the edits that followed them, at most a few slices behind)
        QVERIFY2(calc->sheet(0).cells.deadCount() < 40000, qPrintable(QString::number(calc->sheet(0).cells.deadCount())));
        QVERIFY(e.settle());
    }

    // Round 6: the specs of rows are renumbered when the order of rows is put back to one run (a hidden row, a height, an outline level), and what is saved after has them at their rows.
    void theSpecsOfRowsSurviveAnOrderPutBackToOneRunAndTheirSave()
    {
        QStringList cells;
        for (int r = 1; r <= 12; ++r) cells << QStringLiteral("A%1=%1").arg(r);
        EditWindow e;
        QVERIFY(e.open(sheetOf(cells)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        crunch::EditSession::SizeChange hide, tall;
        hide.setHidden = hide.hidden = true;
        tall.setSize = true;
        tall.size = 40;
        // (the order may hold few ids: edits of rows until it is near that, and the steps are forgotten and the order is put back to one run)
        s->setLineLimitsForTest(0, [] {
            jp::calc::LineLimits tight = jp::calc::LineLimits::rows();
            tight.idLimit = tight.firstNew + 12;
            return tight;
        }(), jp::calc::LineLimits::cols());
        QVERIFY(s->resizeRows(0, 7, 7, hide, QStringLiteral("Hide")).ok);   // row 8
        QVERIFY(s->resizeRows(0, 9, 9, tall, QStringLiteral("Taller")).ok);  // row 10
        QVERIFY(s->insertRows(0, 0, 3).ok);
        QVERIFY(s->deleteRows(0, 0, 2).ok);
        for (int i = 0; i < 10; ++i) QVERIFY(s->insertRows(0, 20, 1).ok);
        QVERIFY(e.settle());
        // (the ids of the rows were put back to their places: the specs, which are held by id, are at the ids that are the places of their rows)
        QCOMPARE(s->calculation()->sheet(0).rowSpecs.size(), 2);
        QCOMPARE(s->calculation()->sheet(0).rowSpecs[0].row, quint32(8));
        QCOMPARE(s->calculation()->sheet(0).rowSpecs[1].row, quint32(10));
        auto at = [&](quint32 row) { return s->calculation()->rowSpecsIn(0, row, row); };
        QVERIFY(at(8).size() == 1 && at(8).front().hidden);    // (A8 is at place 8 now: one row put in net)
        QCOMPARE(at(10).size(), size_t(1));
        QCOMPARE(at(10).front().height, 40.0);
        QCOMPARE(s->calculation()->rowSpecsIn(0, 0, 100).size(), size_t(2));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Package p;
        QString why;
        QVERIFY(p.readLazyFile(e.path, &why));
        Workbook b;
        QVERIFY(b.open(p, &why));
        office::sheet::Sheet sheet;
        QVERIFY(b.readSheet(0, &sheet));
        QCOMPARE(sheet.rowSpecs.size(), 2);
        QCOMPARE(sheet.rowSpecs[0].row, quint32(8));
        QVERIFY(sheet.rowSpecs[0].hidden);
        QCOMPARE(sheet.rowSpecs[1].row, quint32(10));
        QCOMPARE(sheet.rowSpecs[1].height, 40.0);
    }

    // Round 6: what a delete of rows is asked about by is what its step will hold: its dead cells at 48 bytes each (the same figure the estimate and `StructChange::bytes` use). A delete of 500,000 rows of 5
    // columns leaves 2,500,000 cells, 120,000,000 bytes, which is under the 134,217,728 of the undo limit: it is not asked about, and it holds 120 MB of the 128, so the steps older than it are forgotten as
    // far as they must be. Here the same in small: 5 columns, a limit of 800,000 bytes, a delete of 3,000 rows (15,000 cells: 720,000) and then one of 700 rows (3,500 cells: 168,000).
    void aDeleteOfRowsIsAskedAboutByWhatItsStepWillHoldAndTheBudgetForgetsTheOlderStep()
    {
        QString xml;
        for (int r = 1; r <= 5000; ++r) xml += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><v>2</v></c><c r=\"C%1\"><v>3</v></c><c r=\"D%1\"><v>4</v></c><c r=\"E%1\"><f>SUM(A%1:D%1)</f><v>0</v></c></row>").arg(r);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(xml)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const qint64 base = s->undoBytes();
        s->setUndoByteLimit(base + 700 * 1000);
        crunch::EditSession::Outcome o = s->deleteRows(0, 0, 3000);
        QVERIFY2(!o.ok && o.confirm, "720,000 bytes against 700,000: it is asked about");
        s->setUndoByteLimit(base + 800 * 1000);
        o = s->deleteRows(0, 0, 3000);
        QVERIFY2(o.ok && !o.confirm, qPrintable(o.problem));
        QVERIFY2(s->undoBytes() - base >= 720 * 1000 && s->undoBytes() - base < 730 * 1000, qPrintable(QString::number(s->undoBytes() - base)));
        QVERIFY(s->canUndo());
        o = s->deleteRows(0, 0, 700);   // 168,000 more: past the limit, so the older step is forgotten (the newest never is)
        QVERIFY2(o.ok && !o.confirm, qPrintable(o.problem));
        QVERIFY2(s->undoBytes() - base <= 800 * 1000, qPrintable(QString::number(s->undoBytes() - base)));
        QVERIFY2(s->undoBytes() - base >= 168 * 1000, qPrintable(QString::number(s->undoBytes() - base)));
        QVERIFY(s->canUndo());
        e.win.w.undoStack()->undo();   // the second delete comes back
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:3001"));
        QVERIFY(!s->canUndo());       // and the first was forgotten
    }

    // Round 6: a row that has a spec (hidden) is deleted, the order is put back to one run: the spec is gone, and is not on another row, in the model and in the saved file; the spec of a row that is left is where
    // its row is.
    void theSpecOfADeletedRowIsGoneAfterAnOrderPutBackToOneRunAndDoesNotMoveToAnotherRow()
    {
        QStringList cells;
        for (int r = 1; r <= 12; ++r) cells << QStringLiteral("A%1=%1").arg(r);
        EditWindow e;
        QVERIFY(e.open(sheetOf(cells)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        crunch::EditSession::SizeChange hide, tall;
        hide.setHidden = hide.hidden = true;
        tall.setSize = true;
        tall.size = 40;
        s->setLineLimitsForTest(0, [] {
            jp::calc::LineLimits tight = jp::calc::LineLimits::rows();
            tight.idLimit = tight.firstNew + 12;
            return tight;
        }(), jp::calc::LineLimits::cols());
        QVERIFY(s->resizeRows(0, 7, 7, hide, QStringLiteral("Hide")).ok);    // row 8
        QVERIFY(s->resizeRows(0, 9, 9, tall, QStringLiteral("Taller")).ok);  // row 10
        QVERIFY(s->deleteRows(0, 7, 1).ok);                                  // the hidden row
        for (int i = 0; i < 10; ++i) QVERIFY(s->insertRows(0, 20, 1).ok);   // (until the order is compacted, with the steps forgotten)
        QVERIFY(e.settle());
        auto at = [&](quint32 row) { return s->calculation()->rowSpecsIn(0, row, row); };
        QVERIFY(at(7).empty());                                  // (A10 is at place 8 now, with its height; nothing is hidden on any row)
        QVERIFY(at(8).size() == 1 && at(8).front().height == 40.0 && !at(8).front().hidden);
        QCOMPARE(s->calculation()->rowSpecsIn(0, 0, 100).size(), size_t(1));
        QCOMPARE(s->calculation()->sheet(0).rowSpecs.size(), 1);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Package p;
        QString why;
        QVERIFY(p.readLazyFile(e.path, &why));
        Workbook b;
        QVERIFY(b.open(p, &why));
        office::sheet::Sheet sheet;
        QVERIFY(b.readSheet(0, &sheet));
        QCOMPARE(sheet.rowSpecs.size(), 1);
        QCOMPARE(sheet.rowSpecs[0].row, quint32(8));
        QCOMPARE(sheet.rowSpecs[0].height, 40.0);
        QVERIFY(!sheet.rowSpecs[0].hidden);
    }

    // Undo and a save: a step of rows put in before a save is undone after it (the saved file has the rows, so the edit that takes them out is made against the saved file), and a step of rows deleted
    // after a save is undone, and the file saved again is the one that was first; what was deleted before a save is the one thing Undo does not go back over (the m_saveGen rules are as they were).
    void undoAcrossASaveKeepsTheRulesOfTheSavedFile()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4=4", "B1==SUM(A1:A4)", "B3==A3*2"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        auto save = [&] {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            return e.win.w.save() && savedOk(spy, 20000);
        };
        QVERIFY(s->type(0, 0, 5, QStringLiteral("9")).ok);   // (a file that is not changed is not saved)
        QVERIFY(e.settle());
        QVERIFY(save());
        // (what the saved file holds of the cells, by place: its numbers, and the text of its formulas; the results the file stores for formulas are the saver's, and are not compared)
        auto view = [&] {
            QStringList out;
            for (int row = 1; row <= 8; ++row)
                for (const char col : {'A', 'B', 'F'}) {
                    const QString ref = QString(QLatin1Char(col)) + QString::number(row);
                    out << ref + QLatin1Char('=') + (col == 'B' ? savedFormula(e.path, ref) : savedCell(e.path, ref));
                }
            return out.join(QLatin1Char('|'));
        };
        const QString first = view();
        QVERIFY(s->insertRows(0, 1, 2).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        QVERIFY(view() != first);
        QVERIFY(s->canUndo());   // (an insert is undone after a save)
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
        QVERIFY(save());
        QCOMPARE(view(), first);
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A5")), QStringLiteral("n:3"));
        QVERIFY(save());
        QVERIFY(view() != first);
        // a delete after the save: undone, and the file saved after is as it was
        const QString inserted = view();
        QVERIFY(s->deleteRows(0, 0, 2).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("-"));
        QVERIFY(save());
        QVERIFY(view() != inserted);
        QCOMPARE(s->stepsForgottenBySave(), 0);   // (a delete before a save is undone after it too)
        QVERIFY(s->canUndo());
        QVERIFY(s->insertRows(0, 0, 1).ok);       // (what is done after the save is undone as ever)
        QVERIFY(e.settle());
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("-"));
        QVERIFY(s->deleteRows(0, 1, 1).ok);       // (a delete after this save)
        QVERIFY(e.settle());
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(s->type(0, 0, 6, QStringLiteral("3")).ok);   // (as it was saved, the sheet is not modified: a file that is not changed is not saved)
        QVERIFY(e.settle());
        QVERIFY(save());
        QVERIFY(storeDiffers(e).isEmpty());
        // the delete before the save is undone against the saved file, and the file saved after is the one that was before it
        e.win.w.undoStack()->undo();              // (the typing)
        QVERIFY(e.settle());
        e.win.w.undoStack()->undo();              // (the delete that was saved)
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
        QVERIFY(save());
        QCOMPARE(view(), inserted);
    }

    // Tables: rows inserted inside one make it longer, rows or columns before it move it, the header row and the columns can't be cut through; the saved part has its place.
    void tablesMoveWithTheirCellsAndRefuseToBeCut()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Region</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Q1</t></is></c><c r=\"C1\" t=\"inlineStr\"><is><t>Total</t></is></c><c r=\"E1\"><f>SUM(Sales[Q1])</f><v>6</v></c></row>"
                                            "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>East</t></is></c><c r=\"B2\"><v>1</v></c><c r=\"C2\"><f>Sales[[#This Row],[Q1]]*2</f><v>2</v></c></row>"
                                            "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>West</t></is></c><c r=\"B3\"><v>2</v></c><c r=\"C3\"><f>Sales[[#This Row],[Q1]]*2</f><v>4</v></c></row>"
                                            "<row r=\"4\"><c r=\"A4\" t=\"inlineStr\"><is><t>North</t></is></c><c r=\"B4\"><v>3</v></c><c r=\"C4\"><f>Sales[[#This Row],[Q1]]*2</f><v>6</v></c></row>");
        const QString table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Sales\" displayName=\"Sales\" ref=\"A1:C4\">"
                                             "<autoFilter ref=\"A1:C4\"/><tableColumns count=\"3\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Q1\"/>"
                                             "<tableColumn id=\"3\" name=\"Total\"><calculatedColumnFormula>Sales[[#This Row],[Q1]]*2</calculatedColumnFormula></tableColumn></tableColumns></table>");
        const QByteArray book = withTables(buildXlsx({worksheet(rows)}), {table});
        auto tableRef = [](const QString &path) {
            QFile f(path);
            f.open(QIODevice::ReadOnly);
            QMap<QString, QByteArray> parts;
            jp::readZip(f.readAll(), parts);
            const QString xml = QString::fromUtf8(parts.value(QStringLiteral("xl/tables/table1.xml")));
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<table\\b[^>]* ref=\"([^\"]*)\"")).match(xml);
            const QRegularExpressionMatch f2 = QRegularExpression(QStringLiteral("<autoFilter ref=\"([^\"]*)\"")).match(xml);
            return m.captured(1) + QLatin1Char('|') + f2.captured(1);
        };
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        auto saveNow = [&] {
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(saved), "the save failed");
        };
        // refused: the header row, all of the table's rows and columns, a block that takes part of it with it
        QVERIFY(!s->deleteRows(0, 0, 1).ok);
        QVERIFY(!s->deleteRows(0, 0, 4).ok);
        QVERIFY(!s->deleteColumns(0, 0, 3).ok);
        office::sheet::CellRange part;
        part.valid = true;
        part.row1 = 2;
        part.row2 = 2;
        part.col1 = 0;
        part.col2 = 1;
        QVERIFY(!s->insertCells(0, part, true).ok);
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        // longer: a row inserted in the middle, then a row deleted from the end
        QVERIFY(s->insertRows(0, 2, 1).ok);
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("E1")), QStringLiteral("=SUM(Sales[Q1])"));
        saveNow();
        QCOMPARE(tableRef(e.path), QStringLiteral("A1:C5|A1:C5"));
        // the table is where the rows are: a header typed over renames its column
        QVERIFY(s->insertRows(0, 0, 2).ok);                                       // before the table: it moves down
        QVERIFY(e.settle());
        QVERIFY(s->type(0, 2, 1, QStringLiteral("Quarter")).ok);                  // B3, the header of the second column
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("E3")), QStringLiteral("=SUM(Sales[Quarter])"));
        saveNow();
        QCOMPARE(tableRef(e.path), QStringLiteral("A3:C7|A3:C7"));
        // and the table is a table in the file written
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(second.w.session()->editText(0, 2, 1), QStringLiteral("Quarter"));
        QCOMPARE(differences(e.win.w.calculation(), second.w.calculation(), {}), QString());
        // Undo goes back over the renaming, and then over the rows inserted before the table, which are in the saved file: the edit that undoes them is made against it
        QVERIFY(s->canUndo());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();                    // (the other window has the keys now)
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("E3")), QStringLiteral("=SUM(Sales[Q1])"));
        QVERIFY(s->canUndo());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        saveNow();
        QCOMPARE(tableRef(e.path), QStringLiteral("A1:C5|A1:C5"));
        Window third;
        QVERIFY(third.open(e.copyOfFile()));
        QCOMPARE(third.w.session()->editText(0, 0, 1), QStringLiteral("Q1"));
        QCOMPARE(differences(e.win.w.calculation(), third.w.calculation(), {}), QString());
    }

    // A table column renamed in its header: the formulas of cells, the defined names, the rules of validation and of conditional formats, and charts that name it follow, in the
    // model and in the saved file; Undo (even after a save) puts the old name back everywhere.
    void aRenamedColumnFollowsInNamesRulesAndCharts()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Region</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Q1</t></is></c><c r=\"E1\"><f>SUM(Sales[Q1])</f><v>3</v></c><c r=\"F1\"><f>Q1Total*2</f><v>6</v></c></row>"
                                            "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>East</t></is></c><c r=\"B2\"><v>1</v></c></row>"
                                            "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>West</t></is></c><c r=\"B3\"><v>2</v></c></row>");
        const QString after = QStringLiteral("<conditionalFormatting sqref=\"B2:B3\"><cfRule type=\"expression\" priority=\"1\"><formula>Sales[Q1]&gt;1</formula></cfRule></conditionalFormatting>"
                                             "<dataValidations count=\"1\"><dataValidation type=\"custom\" sqref=\"B2:B3\"><formula1>Sales[Q1]&lt;10</formula1></dataValidation></dataValidations>");
        const QString table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Sales\" displayName=\"Sales\" ref=\"A1:B3\">"
                                             "<autoFilter ref=\"A1:B3\"/><tableColumns count=\"2\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Q1\"/></tableColumns></table>");
        const QByteArray chart = "<?xml version=\"1.0\"?><c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart><c:plotArea><c:barChart><c:ser><c:val><c:numRef><c:f>Sales[Q1]</c:f></c:numRef></c:val></c:ser></c:barChart></c:plotArea></c:chart></c:chartSpace>";
        QByteArray book = buildXlsx({worksheet(rows, after)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"Q1Total\">SUM(Sales[Q1])</definedName>"));
        book = withTables(book, {table});
        book = withParts(book, {{QStringLiteral("xl/charts/chart1.xml"), chart, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"), -1, QString(), QString(), QString()}});
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:6"));
        auto saveAndRead = [&](const QString &part) {
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            const bool modified = e.win.w.isModified();
            const bool started = e.win.w.save();
            if (started && modified && !savedOk(saved)) return QStringLiteral("the save failed");
            QFile f(e.path);
            f.open(QIODevice::ReadOnly);
            QMap<QString, QByteArray> parts;
            jp::readZip(f.readAll(), parts);
            f.close();   // (an open file can't be replaced on Windows: the next save would fail)
            return QString::fromUtf8(parts.value(part));
        };
        QVERIFY(s->type(0, 0, 1, QStringLiteral("Quarter")).ok);
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("E1")), QStringLiteral("=SUM(Sales[Quarter])"));
        QCOMPARE(e.win.w.calculation()->definedName(0, QStringLiteral("Q1Total")), QStringLiteral("SUM(Sales[Quarter])"));
        QCOMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:6"));
        QVERIFY2(saveAndRead(QStringLiteral("xl/workbook.xml")).contains(QStringLiteral(">SUM(Sales[Quarter])</definedName>")), "names");
        const QString sheet = savedSheetText(e.path);
        QVERIFY2(sheet.contains(QStringLiteral("<formula>Sales[Quarter]&gt;1</formula>")) && sheet.contains(QStringLiteral("<formula1>Sales[Quarter]&lt;10</formula1>")), qPrintable(sheet));
        QVERIFY(saveAndRead(QStringLiteral("xl/charts/chart1.xml")).contains(QStringLiteral("<c:f>Sales[Quarter]</c:f>")));
        // Undo after the save puts the old name back in the file the next save makes
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->definedName(0, QStringLiteral("Q1Total")), QStringLiteral("SUM(Sales[Q1])"));
        QVERIFY(saveAndRead(QStringLiteral("xl/workbook.xml")).contains(QStringLiteral(">SUM(Sales[Q1])</definedName>")));
        const QString again = savedSheetText(e.path);
        QVERIFY2(again.contains(QStringLiteral("<formula>Sales[Q1]&gt;1</formula>")) && again.contains(QStringLiteral("<formula1>Sales[Q1]&lt;10</formula1>")), qPrintable(again));
        QVERIFY(saveAndRead(QStringLiteral("xl/charts/chart1.xml")).contains(QStringLiteral("<c:f>Sales[Q1]</c:f>")));
        QCOMPARE(formulaOf(e, QStringLiteral("E1")), QStringLiteral("=SUM(Sales[Q1])"));
    }

    // A delete of rows, columns, or cells is undone after a save as any other step is: the cells come back as they were (formulas too), Redo deletes them again, and a save after the Undo
    // writes the sheet the file had before the delete. Through the window's own commands, for every kind of delete.
    void aDeleteIsUndoneAfterASaveAndTheNextSaveGivesTheFileBack()
    {
        using Way = CrunchWindow::ShiftRequest::Way;
        struct Kind {
            const char *name;
            const char *action;
            Way way;
            int row1, col1, row2, col2;   // the selection
        };
        const Kind kinds[] = {{"rows", "cells.delete", Way::Rows, 1, 0, 2, 0},       // (a whole row selected: no question)
                              {"columns", "cells.delete", Way::Columns, 0, 1, 0, 2},
                              {"cells up", "cells.delete.cells", Way::Up, 1, 0, 2, 1},
                              {"cells left", "cells.delete.cells", Way::Left, 1, 0, 2, 1}};
        for (const Kind &k : kinds) {
            QByteArray book = sheetOf({"A1=1", "A2=2", "A3=3", "A4=4", "B1=10", "B2=20", "B3=30", "B4=40", "C1==SUM(A1:A4)", "C4==B4+A4", "D2==A2*2", "E1==C4", "F3=text"});
            EditWindow e;
            QVERIFY2(e.open(book), k.name);
            crunch::EditSession *s = e.win.w.session();
            e.win.w.setShiftAsker([&](CrunchWindow::ShiftRequest *r) {
                r->way = k.way;
                return true;
            });
            QVERIFY(e.settle());
            auto save = [&] {
                QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
                return e.win.w.save() && savedOk(spy, 20000);
            };
            QVERIFY(s->type(0, 5, 5, QStringLiteral("9")).ok);   // (a file that is not changed is not saved)
            QVERIFY(e.settle());
            QVERIFY2(save(), k.name);
            const QString before = savedSheetText(e.path);
            Window original;
            QVERIFY(original.open(e.copyOfFile()));
            const QString what = QString::fromLatin1(k.name);
            // the delete, as the person does it: select, choose Delete
            if (k.way == Way::Rows) e.view()->selectRows(quint32(k.row1), quint32(k.row2));
            else if (k.way == Way::Columns) e.view()->selectColumns(quint32(k.col1), quint32(k.col2));
            else e.view()->selectRange(quint32(k.row1), quint32(k.col1), quint32(k.row2), quint32(k.col2));
            const int steps = s->undoStack()->count();
            e.win.w.act(QString::fromLatin1(k.action))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(s->undoStack()->count(), steps + 1);
            QVERIFY2(!differences(e.win.w.calculation(), original.w.calculation(), {}).isEmpty(), qPrintable(what));
            QVERIFY2(save(), k.name);
            QVERIFY2(savedSheetText(e.path) != before, qPrintable(what));
            Window second;
            QVERIFY(second.open(e.copyOfFile()));
            QCOMPARE(differences(e.win.w.calculation(), second.w.calculation(), {}), QString());
            const QString shownAfterDelete = shown(e, QStringLiteral("A1:F5"));
            // Undo after the save: the step is there to undo, and the cells are as they were
            QVERIFY2(s->canUndo(), qPrintable(what));
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(differences(e.win.w.calculation(), original.w.calculation(), {}), QString());
            QCOMPARE(formulaOf(e, QStringLiteral("C1")), QStringLiteral("=SUM(A1:A4)"));
            QCOMPARE(formulaOf(e, QStringLiteral("C4")), QStringLiteral("=B4+A4"));
            QVERIFY(e.win.w.isModified());
            // Redo deletes again
            e.win.w.act(QStringLiteral("edit.redo"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(shown(e, QStringLiteral("A1:F5")), shownAfterDelete);
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(differences(e.win.w.calculation(), original.w.calculation(), {}), QString());
            // the save after the Undo is the file from before the delete
            QVERIFY2(save(), k.name);
            QVERIFY2(sheetDifference(withoutResults(before), withoutResults(savedSheetText(e.path))).isEmpty(), qPrintable(what + QLatin1Char(' ') + sheetDifference(withoutResults(before), withoutResults(savedSheetText(e.path)))));
            Window third;
            QVERIFY(third.open(e.copyOfFile()));
            QCOMPARE(differences(third.w.calculation(), original.w.calculation(), {}), QString());
            QCOMPARE(third.w.session()->editText(0, 3, 0), QStringLiteral("4"));
        }
    }

    // What the deleted rows or columns carried (a height or a width, a merged range, a rule of looks, a rule of validation, a link) is back in the file the next save writes, as it was.
    void whatADeletedRowOrColumnCarriedIsBackInTheNextSave()
    {
        const QString rule = QStringLiteral("<conditionalFormatting sqref=\"%1\"><cfRule type=\"cellIs\" operator=\"greaterThan\" priority=\"1\"><formula>4</formula></cfRule></conditionalFormatting>"
                                            "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"%2\"><formula1>0</formula1><formula2>100</formula2></dataValidation></dataValidations>"
                                            "<hyperlinks><hyperlink ref=\"%3\" location=\"Sheet1!A1\" display=\"x\"/></hyperlinks>");
        auto cell = [](const char *ref, int v) { return QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(QLatin1String(ref)).arg(v); };
        struct Kind {
            const char *name;
            QByteArray book;
            const char *action;
            int first, last;
        };
        const QString rows = QStringLiteral("<row r=\"1\">%1%2</row><row r=\"2\" ht=\"30\" customHeight=\"1\">%3%4</row><row r=\"3\">%5%6</row><row r=\"4\">%7</row><row r=\"5\">%8</row>")
                                 .arg(cell("A1", 1), cell("B1", 2), cell("A2", 3), cell("B2", 4), cell("A3", 5), cell("B3", 6), cell("A4", 7), cell("A5", 8));
        const QString cols = QStringLiteral("<row r=\"1\">%1%2%3%4%5</row><row r=\"2\">%6%7</row>").arg(cell("A1", 1), cell("B1", 2), cell("C1", 3), cell("D1", 4), cell("E1", 5), cell("B2", 6), cell("D2", 7));
        const Kind kinds[] = {{"rows", buildXlsx({worksheet(rows, QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A2:B2\"/></mergeCells>") + rule.arg(QStringLiteral("A3:A5"), QStringLiteral("A3:A4"), QStringLiteral("A3")))}), "cells.delete", 1, 2},
                              {"columns", buildXlsx({worksheet(cols, QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"B1:C1\"/></mergeCells>") + rule.arg(QStringLiteral("B1:D1"), QStringLiteral("B1:C1"), QStringLiteral("B1")),
                                                               QStringLiteral("<cols><col min=\"2\" max=\"2\" width=\"22\" customWidth=\"1\"/></cols>"))}), "cells.delete", 1, 2}};
        for (const Kind &k : kinds) {
            const QString what = QString::fromLatin1(k.name);
            EditWindow e;
            QVERIFY2(e.open(k.book), qPrintable(what));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(e.settle());
            auto save = [&] {
                QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
                return e.win.w.save() && savedOk(spy, 20000);
            };
            QVERIFY(s->type(0, 9, 9, QStringLiteral("9")).ok);   // (a file that is not changed is not saved)
            QVERIFY(e.settle());
            QVERIFY2(save(), qPrintable(what));
            const QString before = savedSheetText(e.path);
            QVERIFY2(before.contains(QLatin1String("<mergeCell ")) && before.contains(QLatin1String("<dataValidation ")) && before.contains(QLatin1String("<hyperlink ")) && before.contains(QLatin1String("<cfRule ")), qPrintable(what + before));
            if (what == QLatin1String("rows")) e.view()->selectRows(quint32(k.first), quint32(k.last));
            else e.view()->selectColumns(quint32(k.first), quint32(k.last));
            e.win.w.act(QString::fromLatin1(k.action))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(save(), qPrintable(what));
            const QString afterDelete = savedSheetText(e.path);
            QVERIFY2(afterDelete != before, qPrintable(what));
            QVERIFY2(s->canUndo(), qPrintable(what));
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(save(), qPrintable(what));
            const QString again = savedSheetText(e.path);
            QVERIFY2(sheetDifference(withoutResults(before), withoutResults(again)).isEmpty(), qPrintable(what + QLatin1Char(' ') + sheetDifference(withoutResults(before), withoutResults(again))));
            // and the file as another program reads it again is the one that was first
            Window second;
            QVERIFY(second.open(e.copyOfFile()));
            QCOMPARE(differences(e.win.w.calculation(), second.w.calculation(), {}), QString());
        }
    }

    // After a save, Undo goes back over every step made before it, a delete of rows, columns, or cells and a row inserted after it included (the edit that undoes a step is made against the saved
    // file); Redo of what was undone works, and the file saved after is the one the steps made.
    void undoAfterASaveGoesBackOverTheDeletesSavedToo()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "B1==A3"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->deleteRows(0, 1, 1).ok);                                      // 1: a delete, saved below
        QVERIFY(s->insertRows(0, 20, 1).ok);                                     // 2: a row inserted after it, saved too
        QVERIFY(s->type(0, 0, 0, QStringLiteral("10")).ok);                      // 3: typing
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.settle());
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY(s->deleteRows(0, 0, 1).ok);                                      // 4: a delete after the save
        QVERIFY(s->type(0, 4, 0, QStringLiteral("7")).ok);                       // 5
        QVERIFY(e.settle());
        QVERIFY(s->canUndo());
        pressUndo(&e.win.w);                                                     // 5 undone
        pressUndo(&e.win.w);                                                     // 4 undone
        QVERIFY(e.settle());
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=A2"));
        QVERIFY(!e.win.w.isModified());
        QVERIFY(s->canUndo());
        pressUndo(&e.win.w);                                                     // 3 undone
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
        QVERIFY2(s->canUndo(), "the row inserted (2) is undone against the saved file, though the file has it");
        pressUndo(&e.win.w);                                                     // 2 undone
        QVERIFY(e.settle());
        QVERIFY(e.win.w.isModified());
        QVERIFY2(s->canUndo(), "the delete (1) is undone against the saved file, though the file has it");
        pressUndo(&e.win.w);                                                     // 1 undone: the rows are back, and B1 reads the row it did
        QVERIFY(e.settle());
        QVERIFY(!s->canUndo());
        QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("n:2"));
        QCOMPARE(formulaOf(e, QStringLiteral("B1")), QStringLiteral("=A3"));
        QCOMPARE(e.win.w.undoStack()->index(), 0);
        for (int i = 0; i < 5; ++i) pressRedo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), 5);
        QVERIFY(e.win.w.isModified());
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(differences(e.win.w.calculation(), second.w.calculation(), {}), QString());
        QCOMPARE(second.w.session()->editText(0, 0, 1), QString());             // (B1 was in the row that was deleted)
        QCOMPARE(second.w.session()->editText(0, 0, 0), QStringLiteral("3"));
        QCOMPARE(second.w.session()->editText(0, 4, 0), QStringLiteral("7"));
    }

    // The criteria of a filter's column that a delete cut come back with the column when the delete is undone after a save (the filter is written from the workbook): after Delete, Save, Undo,
    // Save, the file has the filter as it was.
    void aFilterKeepsItsCriteriaThroughADeleteUndoneAfterASave_data()
    {
        QTest::addColumn<int>("way");
        QTest::addColumn<int>("first");
        QTest::addColumn<int>("count");
        QTest::newRow("column with a criterion") << 1 << 2 << 1;
        QTest::newRow("column before it") << 1 << 0 << 1;
        QTest::newRow("two columns") << 1 << 1 << 2;
        QTest::newRow("cells left of it") << 3 << 0 << 1;
    }
    void aFilterKeepsItsCriteriaThroughADeleteUndoneAfterASave()
    {
        using namespace sheettest;
        QFETCH(int, way);
        QFETCH(int, first);
        QFETCH(int, count);
        QString rows;
        for (int r = 1; r <= 5; ++r) {
            rows += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 4; ++c) rows += QStringLiteral("<c r=\"%1%2\"><v>%3</v></c>").arg(QChar('A' + c)).arg(r).arg(r * 10 + c);
            rows += QStringLiteral("</row>");
        }
        const QString filter = QStringLiteral("<autoFilter ref=\"A1:D5\"><filterColumn colId=\"2\"><customFilters><customFilter operator=\"equal\" val=\"x\"/></customFilters></filterColumn></autoFilter>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows, filter)})));
        crunch::EditSession *s = e.win.w.session();
        s->setRestoredCuts(crunch::kRestoredCuts | crunch::CutFilter);   // (a filter is not on the list: its saved file is not the file from before; this is the code that gives the criteria back)
        QVERIFY(e.settle());
        const jp::office::sheet::AutoFilter first0 = e.win.w.calculation()->autoFilterOf(0);
        QCOMPARE(first0.columns.size(), 1);
        if (way == 1) QVERIFY(s->deleteColumns(0, quint32(first), quint32(count)).ok);
        else QVERIFY(s->deleteCells(0, rangeOf(QStringLiteral("A2:A3")), false).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(s->canUndo(), "a delete with nothing outside the cells is undone after a save");
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const jp::office::sheet::AutoFilter now = second.w.calculation()->autoFilterOf(0);
        QCOMPARE(now.ref.row1, first0.ref.row1);
        QCOMPARE(now.ref.col2, first0.ref.col2);
        QCOMPARE(now.ref.row2, first0.ref.row2);
        QCOMPARE(now.columns.size(), 1);
        QCOMPARE(now.columns.first().column, first0.columns.first().column);
        QCOMPARE(now.columns.first().conditions.size(), first0.columns.first().conditions.size());
        QCOMPARE(differences(e.win.w.calculation(), second.w.calculation(), {}), QString());
    }

    // A delete that took a kind of thing that is not on the list of those Undo gives back into a saved file (CutKind, kRestoredCuts) is forgotten at the save, as every delete was before: Undo
    // stops there, and the file and the screen agree. The same delete with the kind on the list stays undoable. (A kind that no code gives back is made up here: bit 31.)
    void aDeleteThatTookAKindNotRestoredIsForgottenAtTheSave_data()
    {
        QTest::addColumn<bool>("onTheList");
        QTest::newRow("not on the list") << false;
        QTest::newRow("on the list") << true;
    }
    void aDeleteThatTookAKindNotRestoredIsForgottenAtTheSave()
    {
        QFETCH(bool, onTheList);
        constexpr unsigned kMadeUp = 1u << 31;
        for (const int way : {0, 1, 2, 3}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "B1=4", "B2=5", "D9=7"})));
            crunch::EditSession *s = e.win.w.session();
            s->setCutHook([](const jp::office::sheet::StructEdit &) { return kMadeUp; });
            if (onTheList) s->setRestoredCuts(kMadeUp);
            QVERIFY(e.settle());
            const QStringList before = {e.valueAt(QStringLiteral("A2")), e.valueAt(QStringLiteral("B2")), e.valueAt(QStringLiteral("D9"))};
            const int steps = e.win.w.undoStack()->count();
            if (way == 0) QVERIFY(s->deleteRows(0, 1, 1).ok);
            else if (way == 1) QVERIFY(s->deleteColumns(0, 0, 1).ok);
            else QVERIFY(s->deleteCells(0, rangeOf(QStringLiteral("A2:B2")), way == 2).ok);
            QVERIFY(e.settle());
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(saved), "the save failed");
            QCOMPARE(s->canUndo(), onTheList);
            QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
            if (!onTheList) continue;
            pressUndo(&e.win.w);
            QVERIFY(e.settle());
            QCOMPARE(QStringList({e.valueAt(QStringLiteral("A2")), e.valueAt(QStringLiteral("B2")), e.valueAt(QStringLiteral("D9"))}), before);
        }
    }

    // The list of kinds (crunch::kCutKinds) is the one place that says which a delete may cut and still be undone after a save. For each kind marked proven: a book with it in, the
    // delete of rows, of columns, of cells shifted up, and of cells shifted left, each through the window; Save, Undo, Save, close, open: the file is equal to the one from before the delete,
    // every part of it, and the window shows the same. (A delete the book refuses is not one of the four for it; each kind has at least one.)
    void aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave_data()
    {
        QTest::addColumn<QString>("kind");
        for (const crunch::CutKindInfo &k : crunch::kCutKinds)
            if (k.proven && QLatin1String(k.test) == QLatin1String("aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave")) QTest::newRow(k.name) << QString::fromLatin1(k.name);
    }
    void aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave()
    {
        QFETCH(QString, kind);
        int done = 0;
        for (int way = 0; way < 4; ++way) {
            EditWindow e;
            QVERIFY2(e.open(kindBook(kind)), qPrintable(kind));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(e.settle());
            auto save = [&] {
                QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
                return e.win.w.save() && savedOk(spy, 20000);
            };
            QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);   // (a file that is not changed is not saved)
            QVERIFY(e.settle());
            QVERIFY2(save(), qPrintable(kind));
            const QMap<QString, QByteArray> first = savedParts(e.path);
            Window original;
            QVERIFY(original.open(e.copyOfFile()));
            bool ok = false;
            if (way == 0) ok = s->deleteRows(0, 1, 2).ok;
            else if (way == 1) ok = s->deleteColumns(0, 1, 2).ok;
            else ok = s->deleteCells(0, rangeOf(way == 2 ? QStringLiteral("A2:B3") : QStringLiteral("B2:C3")), way == 2).ok;
            if (!ok) continue;
            ++done;
            const QString what = kind + QLatin1Char('/') + QString::number(way);
            QVERIFY(e.settle());
            QVERIFY2(save(), qPrintable(what));
            Window deleted;
            QVERIFY(deleted.open(e.copyOfFile()));
            QCOMPARE(differences(e.win.w.calculation(), deleted.w.calculation(), {}), QString());
            QVERIFY2(s->canUndo(), qPrintable(what));
            e.win.w.act(QStringLiteral("edit.undo"))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(save(), qPrintable(what));
            const QString diff = packageDifference(first, savedParts(e.path));
            QVERIFY2(diff.isEmpty(), qPrintable(what + QLatin1Char(' ') + diff));
            Window again;
            QVERIFY(again.open(e.copyOfFile()));
            QCOMPARE(differences(again.w.calculation(), original.w.calculation(), {}), QString());
            QCOMPARE(differences(e.win.w.calculation(), original.w.calculation(), {}), QString());
        }
        QVERIFY2(done > 0, qPrintable(kind));
    }

    // The kinds proven by meaning (the table names this test for them): the writer writes their parts in its own form, so the bytes are not compared; what they mean is, from the model (notes: every
    // field of every note and the formatted text the file has; filter: its range and the criteria of every column; sort: the state the filter keeps; tables: every table). The delete is of whole
    // rows, whole columns, cells shifted up and left, one that cuts through the middle of the range, and one that takes all of it; Save, Undo, Save, close, open: the model of the window and
    // the model of the file read again mean what the book did before the delete.
    void aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<int>("way");
        const char *ways[] = {"rows through the middle", "columns through the middle", "cells up", "cells left", "all rows", "all columns", "all cells up", "all cells left", "the first row", "the first column"};
        for (const crunch::CutKindInfo &k : crunch::kCutKinds)
            if (k.proven && QLatin1String(k.test) == QLatin1String("aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave"))
                for (int way = 0; way < 10; ++way) QTest::addRow("%s: %s", k.name, ways[way]) << QString::fromLatin1(k.name) << way;
    }
    void aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave()
    {
        QFETCH(QString, kind);
        QFETCH(int, way);
        QString difference;
        bool refused = false;
        meaningCase(kind, way, &difference, &refused);
        if (QTest::currentTestFailed()) return;
        if (refused) QSKIP("the book refuses this delete: nothing was deleted");
        QVERIFY2(difference.isEmpty(), qPrintable(kind + QLatin1Char('/') + QString::number(way) + QLatin1Char(' ') + difference));
    }
    // One case of the delete, Save, Undo, Save: `difference` is what the window's model or the saved file means other than the book did before the delete (empty: the same); `refused` when the book
    // does not take the delete.
    void meaningCase(const QString &kind, int way, QString *difference, bool *refused, bool saveAfterDelete = true)
    {
        EditWindow e;
        QVERIFY2(e.open(kindBook(kind)), qPrintable(kind));
        crunch::EditSession *s = e.win.w.session();
        s->setRestoredCuts(crunch::kRestoredCuts | cutBitOf(kind));   // (a kind not proven is looked at too: the proof is of what comes back)
        QVERIFY(e.settle());
        auto save = [&] {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            return e.win.w.save() && savedOk(spy, 20000);
        };
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);   // (a file that is not changed is not saved)
        QVERIFY(e.settle());
        QVERIFY2(save(), qPrintable(kind));
        Window original;
        QVERIFY(original.open(e.copyOfFile()));
        Meaning was = meaningOf(original.w.session());
        was.commentRuns = commentRunsOf(savedParts(e.path));
        was.noteShapes = noteShapesOf(savedParts(e.path));
        {
            Meaning open = meaningOf(s);
            open.commentRuns = was.commentRuns;
            open.noteShapes = was.noteShapes;
            QVERIFY2(meaningDifference(kind, was, open).isEmpty(), qPrintable(meaningDifference(kind, was, open)));
        }
        bool ok = false;
        if (way == 0) ok = s->deleteRows(0, 1, 2).ok;
        else if (way == 1) ok = s->deleteColumns(0, 1, 2).ok;
        else if (way == 2) ok = s->deleteCells(0, rangeOf(QStringLiteral("A2:B3")), true).ok;
        else if (way == 3) ok = s->deleteCells(0, rangeOf(QStringLiteral("B2:C3")), false).ok;
        else if (way == 4) ok = s->deleteRows(0, 0, 7).ok;
        else if (way == 5) ok = s->deleteColumns(0, 0, 6).ok;
        else if (way == 6) ok = s->deleteCells(0, rangeOf(QStringLiteral("A1:E6")), true).ok;
        else if (way == 7) ok = s->deleteCells(0, rangeOf(QStringLiteral("A1:E6")), false).ok;
        else if (way == 8) ok = s->deleteRows(0, 0, 1).ok;
        else ok = s->deleteColumns(0, 0, 1).ok;
        if (!ok) {
            *refused = true;
            return;
        }
        QVERIFY(e.settle());
        if (saveAfterDelete) {
            QVERIFY2(save(), qPrintable(kind));
            Window deleted;
            QVERIFY(deleted.open(e.copyOfFile()));
            if (way == 4 || way == 5) QVERIFY2(!meaningDifference(kind, was, meaningOf(deleted.w.session())).isEmpty(), "the delete changed nothing of the kind: the case proves nothing");
        }
        QVERIFY2(s->canUndo(), qPrintable(kind));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        Meaning live = meaningOf(s);
        live.commentRuns = was.commentRuns;   // (the window holds no formatted text: the file's is compared below)
        live.noteShapes = was.noteShapes;
        if (!meaningDifference(kind, was, live).isEmpty()) {
            *difference = QStringLiteral("in the window: ") + meaningDifference(kind, was, live);
            return;
        }
        if (!saveAfterDelete) {
            QVERIFY(s->type(0, 16, 16, QStringLiteral("1")).ok);   // (the book is as it was saved: another change is what makes the next Save write)
            QVERIFY(e.settle());
        }
        QVERIFY2(save(), qPrintable(kind));
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        Meaning back = meaningOf(again.w.session());
        back.commentRuns = commentRunsOf(savedParts(e.path));
        back.noteShapes = noteShapesOf(savedParts(e.path));
        if (!meaningDifference(kind, was, back).isEmpty()) {
            *difference = QStringLiteral("in the saved file: ") + meaningDifference(kind, was, back);
            return;
        }
        if (saveAfterDelete) QCOMPARE(differences(again.w.calculation(), original.w.calculation(), {}), QString());
    }


    // The same delete undone with no Save between (Delete, Undo, a change somewhere else, Save: Undo takes the book back to the one saved, and that is not written again until something else changes): the file is the book it was. A note's formatted text, a table cut by a delete of columns, and the sort of cells shifted up are
    // what the first Save after the Undo wrote wrongly before; each case is of those.
    void aDeleteUndoneWithNoSaveBetweenGivesTheFileBack_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<int>("way");
        QTest::newRow("a note's formatted text, rows") << "notes" << 0;
        QTest::newRow("a note's formatted text, columns") << "notes" << 1;
        QTest::newRow("a table, columns") << "tables" << 1;
        QTest::newRow("a table, the first column") << "tables" << 9;
        QTest::newRow("sort, cells up") << "sort" << 2;
    }
    void aDeleteUndoneWithNoSaveBetweenGivesTheFileBack()
    {
        QFETCH(QString, kind);
        QFETCH(int, way);
        QString difference;
        bool refused = false;
        meaningCase(kind, way, &difference, &refused, false);
        if (QTest::currentTestFailed()) return;
        QVERIFY(!refused);
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
    }

    // A comments part from a hostile file: what is inside a note's text is given back only as the program builds it. Whatever the text holds (the part's own element names, an end tag with no start, a start with no
    // end, ten thousand nested elements), Delete, Save, Undo, Save writes comments parts that parse as XML.
    void aNoteTextFromAHostileFileIsNeverWrittenAsBrokenMarkup_data()
    {
        QTest::addColumn<QString>("inside");
        QTest::addColumn<bool>("wellFormed");
        QTest::newRow("an authors element in a run") << QStringLiteral("<r><authors/><rPr><b/><sz val=\"9\"/></rPr><t>tw</t></r>") << true;
        QTest::newRow("a comment and an author element in a run") << QStringLiteral("<r><comment ref=\"A1\"><text><t>zz</t></text></comment><author>x</author><t>tw</t></r>") << true;
        QTest::newRow("an end tag with no start") << QStringLiteral("<r></rPr><t>tw</t></r>") << false;
        QTest::newRow("a start with no end") << QStringLiteral("<r><rPr><b/><t>tw</t></r>") << false;
        QTest::newRow("ten thousand nested elements") << QStringLiteral("<r>") + QStringLiteral("<b>").repeated(10000) + QStringLiteral("<t>tw</t>") + QStringLiteral("</b>").repeated(10000) + QStringLiteral("</r>") << true;
    }
    void aNoteTextFromAHostileFileIsNeverWrittenAsBrokenMarkup()
    {
        QFETCH(QString, inside);
        QFETCH(bool, wellFormed);
        const QByteArray comments = "<?xml version=\"1.0\"?><comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>a</author></authors><commentList>"
                                    "<comment ref=\"B2\" authorId=\"0\"><text><t>one</t></text></comment><comment ref=\"C3\" authorId=\"0\"><text>" + inside.toUtf8() + "</text></comment></commentList></comments>";
        EditWindow e;
        QVERIFY(e.open(kindBook(QStringLiteral("notes"), comments)));
        crunch::EditSession *s = e.win.w.session();
        s->setRestoredCuts(crunch::kRestoredCuts | cutBitOf(QStringLiteral("notes")));
        QVERIFY(e.settle());
        auto save = [&] {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            return e.win.w.save() && savedOk(spy, 20000);
        };
        auto allParse = [&](const char *when) {
            const QMap<QString, QByteArray> parts = savedParts(e.path);
            int seen = 0;
            for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
                if (!it.key().startsWith(QLatin1String("xl/comments")) || !it.key().endsWith(QLatin1String(".xml"))) continue;
                ++seen;
                if (!wellFormed && QLatin1String(when) == QLatin1String("after the first save")) continue;   // (a part that was not XML to begin with is kept as it was until a note on it changes)
                QXmlStreamReader in(it.value());
                while (!in.atEnd()) in.readNext();
                QVERIFY2(!in.hasError(), qPrintable(QStringLiteral("%1: %2 %3").arg(QLatin1String(when), it.key(), in.errorString())));
            }
            QVERIFY2(seen > 0, when);
        };
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        allParse("after the first save");
        if (QTest::currentTestFailed()) return;
        if (!s->deleteRows(0, 1, 2).ok) QSKIP("the book refuses this delete");
        QVERIFY(e.settle());
        QVERIFY(save());
        allParse("after the delete");
        if (QTest::currentTestFailed()) return;
        if (!s->canUndo()) {
            QVERIFY2(!wellFormed, "Undo is off for a book whose notes are all readable");
            return;
        }
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(s->type(0, 16, 16, QStringLiteral("1")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        allParse("after the undo");
    }

    // A carriage return, a tab, and a line feed in a note's words and in a font name of its runs are written in the form the format needs, so that they are the same when the saved file is opened again.
    void aNotesCarriageReturnTabAndLineFeedSurviveASaveAndReopen()
    {
        const QByteArray comments = "<?xml version=\"1.0\"?><comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>a</author></authors><commentList>"
                                    "<comment ref=\"B2\" authorId=\"0\"><text><t>one</t></text></comment><comment ref=\"C3\" authorId=\"0\"><text><r><rPr><rFont val=\"Ta&#9;h&#10;o&#13;ma\"/></rPr><t xml:space=\"preserve\">a&#13;b&#9;c&#10;d</t></r></text></comment></commentList></comments>";
        EditWindow e;
        QVERIFY(e.open(kindBook(QStringLiteral("notes"), comments)));
        crunch::EditSession *s = e.win.w.session();
        s->setRestoredCuts(crunch::kRestoredCuts | cutBitOf(QStringLiteral("notes")));
        QVERIFY(e.settle());
        auto save = [&] {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            return e.win.w.save() && savedOk(spy, 20000);
        };
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        Window original;
        QVERIFY(original.open(e.copyOfFile()));
        const office::sheet::NoteInfo was = original.w.session()->anchors().notes(0).at(office::sheet::noteKey(2, 2));
        QVERIFY(was.text.contains(QLatin1Char('\r')) && was.text.contains(QLatin1Char('\t')) && was.text.contains(QLatin1Char('\n')));
        QVERIFY(!was.runs.isEmpty());
        QVERIFY(s->deleteRows(0, 1, 2).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        QVERIFY(s->canUndo());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(s->type(0, 16, 16, QStringLiteral("1")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        const std::map<quint64, office::sheet::NoteInfo> notes = again.w.session()->anchors().notes(0);
        QVERIFY(notes.count(office::sheet::noteKey(2, 2)));
        const office::sheet::NoteInfo &now = notes.at(office::sheet::noteKey(2, 2));
        QCOMPARE(now.text, was.text);
        QCOMPARE(now.runs, was.runs);
    }

    // Showing a note all the time (the same words) keeps the formatted text it has in the file.
    void aNoteShownAllTheTimeKeepsItsFormattedText()
    {
        EditWindow e;
        QVERIFY(e.open(kindBook(QStringLiteral("notes"))));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const quint64 key = office::sheet::noteKey(2, 2);
        const office::sheet::NoteInfo was = s->anchors().notes(0).at(key);
        QVERIFY(!was.shown && !was.runs.isEmpty());
        QVERIFY(s->setNote(0, 2, 2, was.text, was.author, true, QStringLiteral("Show")).ok);
        QVERIFY(e.settle());
        QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(spy, 20000));
        const QMap<QString, QString> runs = commentRunsOf(savedParts(e.path));
        QVERIFY2(runs.values().join(QString()).contains(QLatin1String("Tahoma")), "the formatted text is written");
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        QVERIFY(again.w.session()->anchors().notes(0).at(key).shown);
    }

    // The proven kinds through the other save forms: the book saved as .ods and as .xls, opened from that file, and then Delete, Save (a book read from either is saved under a new name, as .xlsx), Undo, Save, reopen; the model
    // of the window and of the file read again mean what the book did before the delete. (.xlsm is not a form the program saves a book as unless the book has macros: not reachable here.)
    void aProvenKindComesBackEqualInTheOtherSaveForms_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("ext");
        QTest::addColumn<int>("way");
        for (const char *kind : {"tables", "sort", "notes", "filter"})
            for (const char *ext : {"ods", "xls"})
                for (int way : {0, 1, 2}) QTest::addRow("%s %s way %d", kind, ext, way) << QString::fromLatin1(kind) << QString::fromLatin1(ext) << way;
    }
    void aProvenKindComesBackEqualInTheOtherSaveForms()
    {
        QFETCH(QString, kind);
        QFETCH(QString, ext);
        QFETCH(int, way);
        // (a question the program asks while it writes is answered with its Save choice, and what it said is kept)
        QStringList said;
        QTimer answer;
        answer.setInterval(20);
        connect(&answer, &QTimer::timeout, this, [&] {
            QWidget *w = QApplication::activeModalWidget();
            if (!w) return;
            auto *box = qobject_cast<QMessageBox *>(w);
            if (!box) {
                said << QString::fromLatin1(w->metaObject()->className());
                w->close();
                return;
            }
            said << box->text();
            for (QAbstractButton *b : box->buttons())
                if (box->buttonRole(b) == QMessageBox::AcceptRole) {
                    b->click();
                    return;
                }
            box->reject();
        });
        answer.start();
        // the book, saved in the other form by the program
        QByteArray converted;
        {
            EditWindow first;
            QVERIFY(first.open(kindBook(kind)));
            QVERIFY(first.settle());
            const QString target = first.folder.dir.filePath(QStringLiteral("converted.") + ext);
            if (!first.win.w.saveAs(target, true)) QSKIP(qPrintable(QStringLiteral("the program does not save this book as .%1: %2").arg(ext, said.join(QLatin1Char('|')))));
            QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(target).size() > 0 && !first.win.w.isSaving(), 20000);
            QFile f(target);
            QVERIFY(f.open(QIODevice::ReadOnly));
            converted = f.readAll();
        }
        EditWindow e;
        QVERIFY(e.open(converted, QStringLiteral("book.") + ext));
        crunch::EditSession *s = e.win.w.session();
        s->setRestoredCuts(crunch::kRestoredCuts | cutBitOf(kind));
        QVERIFY(e.settle());
        // (a book read from an .ods or an .xls is saved under a new name, as .xlsx: the first Save does that, with the name given, and the next ones write that file)
        QString written = e.path;
        auto save = [&] {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            if (ext != QLatin1String("xlsm") && written == e.path) {
                written = e.folder.dir.filePath(QStringLiteral("moved.xlsx"));
                return e.win.w.saveAs(written) && savedOk(spy, 20000);
            }
            return e.win.w.save() && savedOk(spy, 20000);
        };
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        Meaning was = meaningOf(s);
        bool ok = false;
        if (way == 0) ok = s->deleteRows(0, 1, 2).ok;
        else if (way == 1) ok = s->deleteColumns(0, 1, 2).ok;
        else ok = s->deleteCells(0, rangeOf(QStringLiteral("A2:B3")), true).ok;
        if (!ok) QSKIP("the book refuses this delete");
        QVERIFY(e.settle());
        QVERIFY(save());
        if (!s->canUndo()) QSKIP("Undo is off after the Save (some kind of the form is not proven there)");
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        const QString live = meaningDifference(kind, was, meaningOf(s));
        QVERIFY2(live.isEmpty(), qPrintable(QStringLiteral("window: ") + live));
        QVERIFY(s->type(0, 16, 16, QStringLiteral("1")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        Window again;
        QFile file(written);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(again.open(e.folder.write(QStringLiteral("copy.") + QFileInfo(written).suffix(), file.readAll())));
        const QString back = meaningDifference(kind, was, meaningOf(again.w.session()));
        QVERIFY2(back.isEmpty(), qPrintable(QStringLiteral("file: ") + back));
    }

    // What a save writes for a sheet's sort after Undo is what a save writes for the same filter after any filter change with no Undo (the sheet's flag for a filter with criteria, and the name the filter has
    // in the workbook): the file Undo writes is not one that only Undo makes.
    void aSortSavedAfterUndoIsWrittenAsAnyFilterSaveWritesIt_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::newRow("sort") << "sort";
        QTest::newRow("sortx") << "sortx";
    }
    void aSortSavedAfterUndoIsWrittenAsAnyFilterSaveWritesIt()
    {
        QFETCH(QString, kind);
        auto facts = [](const QMap<QString, QByteArray> &p) {
            const QString sheet = QString::fromUtf8(p.value(QStringLiteral("xl/worksheets/sheet1.xml")));
            const QString book = QString::fromUtf8(p.value(QStringLiteral("xl/workbook.xml")));
            QRegularExpression pr(QStringLiteral("<sheetPr[^>]*>")), af(QStringLiteral("<autoFilter.*?</autoFilter>|<autoFilter[^>]*/>"));
            return QStringLiteral("sheetPr=%1 autoFilter=%2 filterDatabase=%3").arg(pr.match(sheet).captured(), af.match(sheet).captured(), book.contains(QLatin1String("_FilterDatabase")) ? QStringLiteral("yes") : QStringLiteral("no"));
        };
        EditWindow e;
        QVERIFY(e.open(kindBook(kind)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        auto save = [&] {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            return e.win.w.save() && savedOk(spy, 20000);
        };
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        // the same filter put again with no Undo (a filter edit marks the sheet's filter for writing, as Undo does)
        const office::sheet::AutoFilter now = s->calculation()->autoFilterOf(0);
        office::sheet::AutoFilter other = now;
        other.ref.row2 += 1;
        QVERIFY(s->setFilter(0, other, QStringLiteral("a")).ok);
        QVERIFY(s->setFilter(0, now, QStringLiteral("b")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        const QString afterEdit = facts(savedParts(e.path));
        QVERIFY(s->deleteRows(0, 1, 2).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(s->type(0, 17, 17, QStringLiteral("3")).ok);
        QVERIFY(e.settle());
        QVERIFY(save());
        QCOMPARE(facts(savedParts(e.path)), afterEdit);
    }

    // A real thread of comments beside a note: the book refuses Undo after a Save (threads are not proven).
    void aThreadBesideANoteKeepsUndoOffAfterASave()
    {
        const QByteArray comments = "<?xml version=\"1.0\"?><comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>tc={AAAAAAAA-0000-0000-0000-000000000001}</author><author>a</author></authors><commentList>"
                                    "<comment ref=\"B2\" authorId=\"0\"><text><t>[Threaded comment] hello</t></text></comment><comment ref=\"C3\" authorId=\"1\"><text><r><rPr><b/></rPr><t>two</t></r></text></comment></commentList></comments>";
        QVector<ExtraPart> thread;
        thread.append({QStringLiteral("xl/threadedComments/threadedComment1.xml"),
                       "<ThreadedComments xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments\"><threadedComment ref=\"B2\" dT=\"2024-01-01T10:00:00.00\" personId=\"{BBBBBBBB-0000-0000-0000-000000000001}\" id=\"{AAAAAAAA-0000-0000-0000-000000000001}\"><text>hello</text></threadedComment></ThreadedComments>",
                       QStringLiteral("application/vnd.ms-excel.threadedcomments+xml"), 0, QStringLiteral("rIdT"), QStringLiteral("threadedComment"), QStringLiteral("../threadedComments/threadedComment1.xml")});
        EditWindow e;
        QVERIFY(e.open(withParts(kindBook(QStringLiteral("notes"), comments), thread)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        QVERIFY2(s->anchors().notes(0).at(office::sheet::noteKey(1, 1)).threaded, "the book has a real thread");
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);
        QVERIFY(e.settle());
        QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(spy, 20000));
        QVERIFY(s->deleteRows(0, 1, 2).ok);
        QVERIFY(e.settle());
        QVERIFY2(s->canUndo(), "Undo works before a Save");
        QSignalSpy spy2(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(spy2, 20000));
        QVERIFY2(!s->canUndo(), "Undo stays off after a Save when a thread was deleted");
    }

    // The compare of meaning is strict: after a delete is undone, each single field of what a kind holds is changed in a copy of the model, one at a time, and the compare tells it. (Nothing is
    // told for the copy that is not changed.)
    void theCompareOfMeaningSeesEverySingleFieldChange_data()
    {
        QTest::addColumn<QString>("kind");
        for (const char *k : {"notes", "filter", "sort", "tables"}) QTest::newRow(k) << QString::fromLatin1(k);
    }
    void theCompareOfMeaningSeesEverySingleFieldChange()
    {
        using namespace office::sheet;
        QFETCH(QString, kind);
        EditWindow e;
        QVERIFY(e.open(kindBook(kind)));
        crunch::EditSession *s = e.win.w.session();
        s->setRestoredCuts(crunch::kRestoredCuts | cutBitOf(kind));
        QVERIFY(e.settle());
        QVERIFY(s->type(0, 15, 15, QStringLiteral("9")).ok);
        QVERIFY(e.settle());
        {
            QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save() && savedOk(spy, 20000));
        }
        Meaning before = meaningOf(s);
        before.commentRuns = commentRunsOf(savedParts(e.path));
        before.noteShapes = noteShapesOf(savedParts(e.path));
        QVERIFY(s->deleteRows(0, 1, 2).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(saved, 20000));
        QVERIFY(s->canUndo());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(e.settle());
        Meaning now = meaningOf(s);
        now.commentRuns = before.commentRuns;
        now.noteShapes = before.noteShapes;
        QCOMPARE(meaningDifference(kind, before, now), QString());
        int tried = 0;
        auto sees = [&](const char *what, const std::function<void(Meaning &)> &change) {
            Meaning m = now;
            change(m);
            ++tried;
            QVERIFY2(!meaningDifference(kind, before, m).isEmpty(), what);
        };
        if (kind == QLatin1String("notes")) {
            QVERIFY(now.notes[0].size() == 3);
            const quint64 b2 = noteKey(1, 1), c3 = noteKey(2, 2);
            auto note = [&](Meaning &m) -> NoteInfo & { return m.notes[0][c3]; };
            sees("a note taken away", [&](Meaning &m) { m.notes[0].erase(b2); });
            sees("a note added", [&](Meaning &m) { m.notes[0][noteKey(8, 8)] = NoteInfo(); });
            sees("a note on another cell", [&](Meaning &m) { m.notes[0][noteKey(3, 3)] = m.notes[0][c3]; m.notes[0].erase(c3); });
            sees("author", [&](Meaning &m) { note(m).author += QLatin1Char('x'); });
            sees("text", [&](Meaning &m) { note(m).text += QLatin1Char('x'); });
            sees("date", [&](Meaning &m) { note(m).date = QStringLiteral("2020-01-01"); });
            sees("shown", [&](Meaning &m) { note(m).shown = !note(m).shown; });
            sees("threaded", [&](Meaning &m) { note(m).threaded = !note(m).threaded; });
            sees("threadCut", [&](Meaning &m) { note(m).threadCut = !note(m).threadCut; });
            sees("thread", [&](Meaning &m) { note(m).thread = std::make_shared<const ThreadList>(ThreadList(1)); });
            sees("box set", [&](Meaning &m) { note(m).box.set = !note(m).box.set; });
            using BoxField = int NoteBox::*;
            const std::pair<const char *, BoxField> fields[] = {{"row1", &NoteBox::row1}, {"col1", &NoteBox::col1}, {"y1", &NoteBox::y1}, {"x1", &NoteBox::x1},
                                                                {"row2", &NoteBox::row2}, {"col2", &NoteBox::col2}, {"y2", &NoteBox::y2}, {"x2", &NoteBox::x2}};
            QVERIFY(now.notes[0][c3].box.set);
            for (const auto &f : fields) sees(f.first, [&](Meaning &m) { note(m).box.*(f.second) += 1; });
            sees("a run's formatting", [&](Meaning &m) { for (auto it = m.commentRuns.begin(); it != m.commentRuns.end(); ++it) if (it.value().contains(QLatin1String("Tahoma"))) it.value().replace(QLatin1String("Tahoma"), QLatin1String("Arial")); });
            sees("a comment's formatted text taken away", [&](Meaning &m) { m.commentRuns.remove(m.commentRuns.keys().first()); });
            sees("a box's fill color", [&](Meaning &m) { for (auto it = m.noteShapes.begin(); it != m.noteShapes.end(); ++it) it.value().replace(QLatin1String("#ccffcc"), QLatin1String("#ffffe1")); });
            sees("a box's picture fill", [&](Meaning &m) { for (auto it = m.noteShapes.begin(); it != m.noteShapes.end(); ++it) it.value().remove(QLatin1String("o:relid=\"rId9\"")); });
            sees("a box's size", [&](Meaning &m) { for (auto it = m.noteShapes.begin(); it != m.noteShapes.end(); ++it) it.value().replace(QLatin1String("width:"), QLatin1String("width:1")); });
            sees("a box's alignment", [&](Meaning &m) { for (auto it = m.noteShapes.begin(); it != m.noteShapes.end(); ++it) it.value().remove(QLatin1String("<x:TextHAlign>Center</x:TextHAlign>")); });
            sees("a box taken away", [&](Meaning &m) { m.noteShapes.remove(m.noteShapes.keys().first()); });
            QVERIFY2(now.noteShapes.values().join(QString()).contains(QLatin1String("#ccffcc")), "the book has boxes with a look");
            QVERIFY2(now.commentRuns.values().join(QString()).contains(QLatin1String("Tahoma")), "the book has a formatted note");
        } else if (kind == QLatin1String("filter")) {
            QVERIFY(now.filters[0].valid() && now.filters[0].columns.size() == 3);
            sees("not valid", [&](Meaning &m) { m.filters[0].ref.valid = false; });
            sees("range row1", [&](Meaning &m) { m.filters[0].ref.row1 += 1; });
            sees("range col1", [&](Meaning &m) { m.filters[0].ref.col1 += 1; });
            sees("range row2", [&](Meaning &m) { m.filters[0].ref.row2 += 1; });
            sees("range col2", [&](Meaning &m) { m.filters[0].ref.col2 += 1; });
            sees("a column taken away", [&](Meaning &m) { m.filters[0].columns.removeLast(); });
            sees("a column added", [&](Meaning &m) { m.filters[0].columns.append(FilterColumn()); });
            const std::pair<const char *, std::function<void(FilterColumn &)>> fields[] = {
                {"kind", [](FilterColumn &c) { c.kind = c.kind == FilterColumn::Kind::Values ? FilterColumn::Kind::Custom : FilterColumn::Kind::Values; }},
                {"column", [](FilterColumn &c) { c.column += 1; }},
                {"hideButton", [](FilterColumn &c) { c.hideButton = !c.hideButton; }},
                {"values", [](FilterColumn &c) { c.values << QStringLiteral("zz"); }},
                {"blank", [](FilterColumn &c) { c.blank = !c.blank; }},
                {"dates", [](FilterColumn &c) { c.dates.append(FilterColumn::DateGroup()); }},
                {"conditions", [](FilterColumn &c) { c.conditions.append(FilterColumn::Condition()); }},
                {"condition's value", [](FilterColumn &c) { if (c.conditions.isEmpty()) c.conditions.append(FilterColumn::Condition()); else c.conditions[0].value += QLatin1Char('x'); }},
                {"condition's op", [](FilterColumn &c) { if (c.conditions.isEmpty()) c.conditions.append(FilterColumn::Condition()); else c.conditions[0].op = c.conditions[0].op == FilterColumn::Op::Less ? FilterColumn::Op::Greater : FilterColumn::Op::Less; }},
                {"both", [](FilterColumn &c) { c.both = !c.both; }},
                {"top", [](FilterColumn &c) { c.top = !c.top; }},
                {"percent", [](FilterColumn &c) { c.percent = !c.percent; }},
                {"count", [](FilterColumn &c) { c.count += 1; }},
                {"limit", [](FilterColumn &c) { c.limit += 1; }},
                {"hasLimit", [](FilterColumn &c) { c.hasLimit = !c.hasLimit; }},
                {"dynamic", [](FilterColumn &c) { c.dynamic += QLatin1Char('x'); }},
                {"dynVal", [](FilterColumn &c) { c.dynVal += 1; }},
                {"dynMax", [](FilterColumn &c) { c.dynMax += 1; }},
                {"hasDynVal", [](FilterColumn &c) { c.hasDynVal = !c.hasDynVal; }},
                {"color", [](FilterColumn &c) { c.color = ColorSpec::fromRgb(0x123456u + c.color.rgb); }},
                {"fontColor", [](FilterColumn &c) { c.fontColor = !c.fontColor; }},
                {"dxf", [](FilterColumn &c) { c.dxf += 1; }},
                {"iconSet", [](FilterColumn &c) { c.iconSet += QLatin1Char('x'); }},
                {"iconId", [](FilterColumn &c) { c.iconId += 1; }},
                {"iconBad", [](FilterColumn &c) { c.iconBad = !c.iconBad; }},
                {"badIconSet", [](FilterColumn &c) { c.badIconSet += QLatin1Char('x'); }},
                {"badIconId", [](FilterColumn &c) { c.badIconId += QLatin1Char('x'); }},
            };
            for (const auto &f : fields)
                for (int col = 0; col < 3; ++col) sees(f.first, [&](Meaning &m) { f.second(m.filters[0].columns[col]); });
        } else if (kind == QLatin1String("sort")) {
            QVERIFY(now.filters[0].sortState.contains(QLatin1String("sortCondition")));
            sees("sort state's text", [&](Meaning &m) { m.filters[0].sortState += QLatin1Char(' '); });
            sees("sort state taken away", [&](Meaning &m) { m.filters[0].sortState.clear(); });
            sees("a condition", [&](Meaning &m) { m.filters[0].sortState.replace(QLatin1String("descending=\"1\""), QLatin1String("")); });
        } else {
            QVERIFY(now.tables.size() == 2);
            const std::pair<const char *, std::function<void(Table &)>> fields[] = {
                {"sheet", [](Table &t) { t.sheet += 1; }},
                {"id", [](Table &t) { t.id += 1; }},
                {"name", [](Table &t) { t.name += QLatin1Char('x'); }},
                {"row1", [](Table &t) { t.row1 += 1; }},
                {"col1", [](Table &t) { t.col1 += 1; }},
                {"row2", [](Table &t) { t.row2 += 1; }},
                {"col2", [](Table &t) { t.col2 += 1; }},
                {"headerRows", [](Table &t) { t.headerRows = 1 - t.headerRows; }},
                {"totalsRows", [](Table &t) { t.totalsRows = 1 - t.totalsRows; }},
                {"columns", [](Table &t) { t.columns[0] += QLatin1Char('x'); }},
                {"column id", [](Table &t) { t.info[0].id += 1; }},
                {"column totalsFunction", [](Table &t) { t.info[0].totalsFunction += QLatin1Char('x'); }},
                {"column totalsLabel", [](Table &t) { t.info[0].totalsLabel += QLatin1Char('x'); }},
                {"column totalsFormula", [](Table &t) { t.info[0].totalsFormula += QLatin1Char('x'); }},
                {"column calcFormula", [](Table &t) { t.info[0].calcFormula += QLatin1Char('x'); }},
                {"column calcArray", [](Table &t) { t.info[0].calcArray = !t.info[0].calcArray; }},
                {"styleName", [](Table &t) { t.styleName += QLatin1Char('x'); }},
                {"showFirstColumn", [](Table &t) { t.showFirstColumn = !t.showFirstColumn; }},
                {"showLastColumn", [](Table &t) { t.showLastColumn = !t.showLastColumn; }},
                {"showRowStripes", [](Table &t) { t.showRowStripes = !t.showRowStripes; }},
                {"showColumnStripes", [](Table &t) { t.showColumnStripes = !t.showColumnStripes; }},
                {"filterButtons", [](Table &t) { t.filterButtons = !t.filterButtons; }},
                {"filter's range", [](Table &t) { t.filter.ref.row2 += 1; }},
                {"filter's criteria", [](Table &t) { t.filter.columns.append(FilterColumn()); }},
                {"dataSource", [](Table &t) { t.dataSource += QLatin1Char('x'); }},
            };
            for (const auto &f : fields)
                for (size_t i = 0; i < now.tables.size(); ++i) sees(f.first, [&](Meaning &m) { f.second(m.tables[i]); });
            sees("a table taken away", [&](Meaning &m) { m.tables.pop_back(); });
        }
        QVERIFY(tried > 2);
    }

    // After a Save that forgot a delete Undo is grey, and it says why: the Undo command's tooltip (the button of the quick toolbar and the ribbon, and the menu item) is the one sentence; the status bar's sentence
    // fits the room it has or is cut with "..." and is whole in its tooltip, in a window 1,100 pixels wide. Typing something new turns Undo on again, with its own tooltip.
    void theWindowSaysWhyUndoIsGreyAfterASaveThatForgotADelete()
    {
        const QString why = QStringLiteral("Undo can't go back past your last save here, because the deleted rows, columns, or cells held things it can't fully put back.");
        EditWindow e;
        QVERIFY(e.open(kindBook(QStringLiteral("objects"))));
        e.win.w.resize(1100, 700);
        e.win.w.show();
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QAction *undo = e.win.w.act(QStringLiteral("edit.undo"));
        QCOMPARE(undo->toolTip(), QStringLiteral("Undo"));   // (nothing to undo, and nothing forgotten)
        e.view()->selectRows(1, 2);
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(s->canUndo());
        QVERIFY(undo->toolTip().startsWith(QLatin1String("Undo ")));
        QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(spy, 20000));
        QVERIFY(!s->canUndo());
        QVERIFY(!undo->isEnabled());
        QCOMPARE(undo->toolTip(), why);
        QToolButton *button = nullptr;
        for (QToolButton *b : e.win.w.findChildren<QToolButton *>())
            if (b->defaultAction() == undo) button = b;
        QVERIFY2(button, "no button for Undo");
        QCOMPARE(button->defaultAction()->toolTip(), why);
        QLabel *status = e.win.w.statusLabel();
        QVERIFY(status->text().contains(QLatin1String("can't be undone now")));
        QTRY_VERIFY2(status->fontMetrics().horizontalAdvance(status->text()) <= status->contentsRect().width() || status->toolTip() == status->text(), qPrintable(status->toolTip()));
        QCOMPARE(e.win.w.statusText(), status->text());
        // new work turns Undo on, and the sentence goes
        QVERIFY(s->type(0, 9, 9, QStringLiteral("5")).ok);
        QVERIFY(e.settle());
        QVERIFY(undo->isEnabled());
        QVERIFY(undo->toolTip().startsWith(QLatin1String("Undo ")));
        QVERIFY(undo->toolTip() != why);
    }

    // What the window shows after a Save that forgot a delete (Undo is grey): pictures of the window and of the Edit menu, for the report (a shot folder test: it skips unless JC_SHOT_DIR is set).
    void pictureOfTheWindowAfterASaveThatForgotADelete()
    {
        const QString dir = qEnvironmentVariable("JC_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("a shot folder test");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(e.open(kindBook(QStringLiteral("objects"))));
        e.win.w.resize(1100, 700);
        e.win.w.show();
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        e.view()->selectRows(1, 2);
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(s->canUndo());
        e.win.w.grab().save(dir + QStringLiteral("/undo-before-save.png"));
        QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(spy, 20000));
        QVERIFY(!s->canUndo());
        QTest::qWait(500);
        e.win.w.grab().save(dir + QStringLiteral("/undo-after-save.png"));
        QMenu *edit = nullptr;
        for (QMenu *m : e.win.w.findChildren<QMenu *>())
            if (m->actions().contains(e.win.w.act(QStringLiteral("edit.undo")))) edit = m;
        if (edit) {
            edit->show();
            edit->grab().save(dir + QStringLiteral("/undo-edit-menu.png"));
            edit->hide();
        }
        qInfo() << "status:" << e.win.w.statusText() << "undo enabled:" << e.win.w.act(QStringLiteral("edit.undo"))->isEnabled() << "tooltip:" << e.win.w.act(QStringLiteral("edit.undo"))->toolTip() << "text:" << e.win.w.act(QStringLiteral("edit.undo"))->text() << "menu found:" << (edit != nullptr);
        qInfo() << "status label width:" << e.win.w.statusLabel()->contentsRect().width() << "text width:" << e.win.w.statusLabel()->fontMetrics().horizontalAdvance(e.win.w.statusLabel()->text()) << "label tooltip:" << e.win.w.statusLabel()->toolTip();
        e.win.w.statusBar()->grab().save(dir + QStringLiteral("/undo-status-bar.png"));
    }

    // A book that holds a kind that is not marked proven stops Undo at the save of a delete that is made in it: the delete, and the steps before it, are forgotten as they were before Undo went
    // back over a save, so the file and the screen agree. (The same kind in the list would be undone.) Each kind not proven has a book; the delete is of rows, columns, or cells, as the book allows.
    void aBookHoldingAKindNotProvenStopsUndoAtTheSave_data()
    {
        QTest::addColumn<QString>("kind");
        for (const crunch::CutKindInfo &k : crunch::kCutKinds)
            if (!k.proven) QTest::newRow(k.name) << QString::fromLatin1(k.name);
    }
    void aBookHoldingAKindNotProvenStopsUndoAtTheSave()
    {
        QFETCH(QString, kind);
        int done = 0;
        for (int way = 0; way < 4; ++way) {
            EditWindow e;
            QVERIFY2(e.open(kindBook(kind)), qPrintable(kind));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(e.settle());
            auto save = [&] {
                QSignalSpy spy(&e.win.w, &CrunchWindow::saved);
                return e.win.w.save() && savedOk(spy, 20000);
            };
            bool ok = false;
            if (way == 0) ok = s->deleteRows(0, 1, 2).ok;
            else if (way == 1) ok = s->deleteColumns(0, 1, 2).ok;
            else ok = s->deleteCells(0, rangeOf(way == 2 ? QStringLiteral("A2:B3") : QStringLiteral("B2:C3")), way == 2).ok;
            if (!ok) continue;
            ++done;
            const QString what = kind + QLatin1Char('/') + QString::number(way);
            QVERIFY(e.settle());
            QVERIFY2(s->canUndo(), qPrintable(what));
            QVERIFY2(save(), qPrintable(what));
            QVERIFY2(!s->canUndo(), qPrintable(what + QStringLiteral(": Undo goes back over the saved delete")));
            QVERIFY2(s->stepsForgottenBySave() >= 1, qPrintable(what));
            QVERIFY(!e.win.w.isModified());
            Window again;
            QVERIFY(again.open(e.copyOfFile()));
            QCOMPARE(differences(e.win.w.calculation(), again.w.calculation(), {}), QString());
        }
        QVERIFY2(done > 0, qPrintable(kind));
    }

    // A pivot table sits on the cells of its sheet, where the file says: an edit that would move it or cut through it is refused (in plain words), and the rest of the sheet is edited as
    // ever.
    void aPivotTableMovesWithItsSheetAndIsNotCutThrough()
    {
        QByteArray book = sheetOf({"A1=1", "A2=2"});
        book = withParts(book, {{QStringLiteral("xl/pivotTables/pivotTable1.xml"), QByteArray("<pivotTableDefinition name=\"p\"><location ref=\"B3:E8\" firstHeaderRow=\"1\" firstDataRow=\"2\" firstDataCol=\"1\"/></pivotTableDefinition>"),
                                 QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml"), 0, QStringLiteral("rIdP"), QStringLiteral("pivotTable"), QStringLiteral("../pivotTables/pivotTable1.xml")}});
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        using office::sheet::StructEdit;
        QString why;
        // (B3:E8 is rows 3 to 8, columns B to E)
        QVERIFY(s->canMove(StructEdit::insertRows(0, 10, 2), &why));     // below it
        QVERIFY(s->canMove(StructEdit::deleteRows(0, 20, 1), &why));
        QVERIFY(s->canMove(StructEdit::insertColumns(0, 6, 1), &why));   // right of it
        QVERIFY(s->canMove(StructEdit::deleteColumns(0, 8, 1), &why));
        QVERIFY(!s->canMove(StructEdit::insertRows(0, 5, 1), &why));     // inside it
        QVERIFY2(why.contains(QStringLiteral("pivot table")) && !why.contains(QStringLiteral("PivotTable")), qPrintable(why));
        QVERIFY(s->canMove(StructEdit::insertRows(0, 0, 1), &why));      // above it: it moves with the cells
        QVERIFY(s->canMove(StructEdit::deleteRows(0, 0, 1), &why));
        QVERIFY(s->canMove(StructEdit::insertColumns(0, 0, 1), &why));
        QVERIFY(!s->canMove(StructEdit::deleteColumns(0, 3, 1), &why));  // through it
        CellRange block;
        block.valid = true;
        block.row1 = block.row2 = 9;
        block.col1 = block.col2 = 6;   // G10
        QVERIFY(s->canMove(StructEdit::move(0, block, 0, 10, 7), &why));     // elsewhere to elsewhere
        QVERIFY(!s->canMove(StructEdit::move(0, block, 0, 4, 2), &why));     // onto it
        block.row1 = block.row2 = 4;
        block.col1 = block.col2 = 3;   // D5, in it
        QVERIFY(!s->canMove(StructEdit::move(0, block, 0, 9, 9), &why));     // out of it
        block.row1 = 0;
        block.row2 = 1;
        block.col1 = block.col2 = 6;   // G1:G2
        QVERIFY(s->canMove(StructEdit::insertCellsDown(0, block), &why));    // columns it does not have
        block.col1 = block.col2 = 3;   // D1:D2: the cells below in column D, which has the pivot table
        QVERIFY(!s->canMove(StructEdit::insertCellsDown(0, block), &why));
        // the window says it in words
        e.view()->selectRows(4, 4);
        e.win.told.clear();
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QStringLiteral("pivot table")), qPrintable(e.win.told.join('|')));
        e.view()->selectRows(11, 11);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        // typing is as ever
        e.select(QStringLiteral("C3"));
        e.enter(QStringLiteral("5"));
        QCOMPARE(e.win.w.undoStack()->count(), 2);
    }

    // Results worked out before rows and columns were edited name cells by the ids of their rows and columns, which those edits do not change: put where the cells are now (`placed`), they are on
    // the cells they were worked out for, and those of rows and columns that are deleted are left out.
    void resultsInFlightWhenRowsAndColumnsAreEditedLandOnTheirCells()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "B1==A1"})));
        crunch::EditSession *s = e.win.w.session();
        auto item = [](quint32 row, quint32 col, double v) {
            grid::ValueStore::Item it;
            it.sheet = 0;
            it.row = row;
            it.col = col;
            it.value = calc::Value::number(v);
            return it;
        };
        // (before any edit the ids are the places: the worker tells these as it works them out)
        std::vector<grid::ValueStore::Item> items{item(0, 1, 1), item(1, 1, 2), item(2, 1, 3), item(10, 1, 4), item(1, 5, 5), item(1, 6, 6)};
        const quint32 epochBefore = s->calculation()->structEpoch(0);
        QVERIFY(s->insertRows(0, 2, 3).ok);                                      // 3 rows at row 3
        QVERIFY(s->deleteColumns(0, 5, 1).ok);                                   // column F
        s->dropStale(&items);
        QCOMPARE(int(items.size()), 6);                                          // (nothing moved one by one: none is stale)
        const std::vector<grid::ValueStore::Item> where = s->placed(items);
        QCOMPARE(int(where.size()), 5);                                          // (the one in column F is of a column that is gone)
        QCOMPARE(where[0].row, quint32(0));
        QCOMPARE(where[2].row, quint32(5));                                      // (the third row's id is 2, and it is at row 6 now)
        QCOMPARE(where[3].row, quint32(13));
        QCOMPARE(where[4].col, quint32(5));                                      // (G moved to F)
        // and the store's value for a formula is the one the cell shows after the edits: the cell's ids say where
        QVERIFY(s->insertRows(0, 0, 2).ok);
        QVERIFY(e.settle());
        const std::optional<office::sheet::Cell> b = s->calculation()->sheet(0).cells.find(2, 1);
        QVERIFY(b && b->hasFormula());
        calc::Value held;
        QVERIFY(e.win.w.values().find(0, b->rowId, b->colId, &held));
        QCOMPARE(held.number(), 1.0);
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:1"));
        QCOMPARE(s->calculation()->structEpoch(0), epochBefore);   // (none of the three edits could change what any formula holds or sees: each is rigid, and a result worked out before them is good)
    }

    // A result worked out before a rigid edit (nothing a formula reads or sees changed) is good after it: the epoch stays, the worker is asked nothing, and the window keeps it. An edit that is not
    // rigid for some formula makes the epoch one more, asks the worker once, and the formula it names is stamped: a result of it worked out before is let go of. (Counts are read after the worker
    // has settled.)
    void aResultWorkedOutBeforeARigidEditIsKeptAndOneForAFormulaTheWorkerIsAskedAboutIsLetGoOf()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4=4", "A5=5", "B1==SUM(A1:A5)", "B2==COUNTBLANK(A1:A5)", "B3==A2*2"})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        const office::sheet::Calculation *calc = s->calculation();
        QVERIFY(!calc->resultsInFlight());
        calc->valuesTaken(-1);   // (a value told and not taken is on its way)
        QVERIFY(calc->resultsInFlight());
        const quint32 before = calc->structEpoch(0);
        const qint64 evaluated = calc->evaluations(), asked = calc->questionsAnswered();
        auto item = [](quint32 rowId, quint32 epoch) {
            grid::ValueStore::Item it;
            it.sheet = 0;
            it.row = rowId;
            it.col = 1;   // (column B, whose id is 1)
            it.epoch = epoch;
            it.value = calc::Value::number(5);
            return it;
        };
        // (the ids of the rows of B1, B2, and B3 are 0, 1, and 2 for as long as the sheet is open)
        QVERIFY(s->insertRows(0, 0, 1).ok);   // above everything: the blocks move down and take nothing in
        QVERIFY(e.settle());
        QCOMPARE(calc->structEpoch(0), before);
        QCOMPARE(calc->evaluations() - evaluated, qint64(0));
        QCOMPARE(calc->questionsAnswered(), asked);
        std::vector<grid::ValueStore::Item> items{item(0, before), item(1, before), item(2, before)};
        s->dropStale(&items);
        QCOMPARE(int(items.size()), 3);   // (all of them are good)
        QVERIFY(s->insertRows(0, 3, 1).ok);   // inside A2:A6, the blocks that were A1:A5: COUNTBLANK holds the gap and the sum does not mind
        const quint32 now = calc->structEpoch(0);
        QCOMPARE(now, before + 1);
        // (the worker answers on its own thread; no event is handled until it has, so the window has not yet been told it is done and the stamps are there: waited for by what it has answered)
        QElapsedTimer waited;
        waited.start();
        while (calc->questionsAnswered() == asked && waited.elapsed() < 30000) QThread::msleep(2);
        QCOMPARE(calc->questionsAnswered(), asked + 1);
        QVERIFY(calc->stampCount() > 0);
        items = {item(0, before), item(1, before), item(2, before), item(1, now)};
        s->dropStale(&items);
        QCOMPARE(int(items.size()), 3);   // (the one for B2 worked out before the edit is gone; the sum's, B3's, and B2's of the new epoch are kept)
        QCOMPARE(items[0].row, quint32(0));
        QCOMPARE(items[1].row, quint32(2));
        QCOMPARE(items[2].epoch, now);
        QVERIFY(e.settle());
        QCOMPARE(calc->evaluations() - evaluated, qint64(1));   // (COUNTBLANK, and no other)
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:15"));   // (the sum, which moved down a row)
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:1"));    // (COUNTBLANK counts the row put in)
        s->pruneStamps({now});
        QCOMPARE(calc->stampCount(), qint64(0));
    }

    // A formula that an edit of cells (moved one by one) put in another cell is stamped with the epoch of the edit, at the place it left and the place it came to: a result worked out under an older
    // epoch is let go of (it names the cell as it was), one worked out after it, and one for a cell the edit did not touch, are kept.
    void aResultOlderThanTheStampOfMovedCellsIsDiscarded()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "B1==A1", "B2==A1*2", "C1=7"})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        const quint32 before = s->calculation()->structEpoch(0);
        // (nothing is in flight now, so an edit stamps nothing; one value told and not taken is what a batch on its way is)
        QVERIFY(!s->calculation()->resultsInFlight());
        s->calculation()->valuesTaken(-1);
        QVERIFY(s->calculation()->resultsInFlight());
        const qint64 evaluated = s->calculation()->evaluations();
        office::sheet::CellRange block;
        block.valid = true;
        block.row1 = block.row2 = 0;
        block.col1 = block.col2 = 1;
        QVERIFY(s->insertCells(0, block, true).ok);                             // B1 and B2 move down one
        const quint32 now = s->calculation()->structEpoch(0);
        QVERIFY(now > before);
        QVERIFY(s->calculation()->stampCount() > 0);
        auto item = [](quint32 row, quint32 col, quint32 epoch) {
            grid::ValueStore::Item it;
            it.sheet = 0;
            it.row = row;
            it.col = col;
            it.epoch = epoch;
            it.value = calc::Value::number(5);
            return it;
        };
        // (the ids of B1 and B2 before the edit were (0,1) and (1,1); B2 is at (2,1) now, B1 at (1,1))
        std::vector<grid::ValueStore::Item> items{item(0, 1, before), item(1, 1, before), item(2, 1, before), item(0, 0, before), item(1, 1, now), item(2, 1, now)};
        s->dropStale(&items);
        QCOMPARE(int(items.size()), 3);
        QCOMPARE(items[0].row, quint32(0));
        QCOMPARE(items[0].col, quint32(0));                                      // (A1, which the edit did not touch)
        QCOMPARE(items[1].epoch, now);
        QCOMPARE(items[2].epoch, now);
        // the formulas whose values were let go of are worked out again (those two, and no other), and what the worker then says is kept; once nothing older can be on its way the stamps are let go of
        // (no count is read before the worker has caught up: it may already have worked the two out)
        s->calculation()->valuesTaken(1);
        QVERIFY(e.settle());
        QCOMPARE(s->calculation()->evaluations() - evaluated, qint64(2));
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:1"));
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:2"));
        s->pruneStamps({now});
        QCOMPARE(s->calculation()->stampCount(), qint64(0));
    }

    // An edit that is kept while the order of ids is put back to one run holds ids (the cells it rewrote) that the renumbering must reach: a column inserted (the formulas that read the columns after it
    // written again), then the rows put back to one run, then Undo and Redo of the column insert after a save (the marks go by those ids). What is saved is what a session whose ids were never
    // renumbered saves, cell for cell.
    void aRebaseRenumbersTheIdsKeptInTheRecordOfAColumnInsert()
    {
        bool rebased = false;
        QString problem;
        const QStringList plain = rebaseScript(false, 0, &rebased, &problem);
        QVERIFY2(plain.size() == 3, qPrintable(problem));
        const QStringList limited = rebaseScript(true, 0, &rebased, &problem);
        QVERIFY2(limited.size() == 3 && rebased, qPrintable(problem));
        for (int i = 0; i < 3; ++i) QVERIFY2(limited[i] == plain[i], qPrintable(QStringLiteral("the file saved at stage %1 differs").arg(i)));
        QVERIFY(plain[0] != plain[1] && plain[1] != plain[2]);   // (the three are three different files: the script does something)
    }

    // The same with each kind of edit that is kept: a row inserted while the columns are put back to one run, cells shifted down, and cells moved, while the rows are: values, marks, and the saved
    // file after Undo and Redo are those of a session that never renumbered.
    void aRebaseThenUndoAndRedoOfRowsCellsShiftedAndMovedAreRight()
    {
        for (const int kind : {1, 2, 3}) {
            bool rebased = false;
            QString problem;
            const QStringList plain = rebaseScript(false, kind, &rebased, &problem);
            QVERIFY2(plain.size() == 3, qPrintable(QStringLiteral("kind %1: %2").arg(kind).arg(problem)));
            const QStringList limited = rebaseScript(true, kind, &rebased, &problem);
            QVERIFY2(limited.size() == 3 && rebased, qPrintable(QStringLiteral("kind %1: %2").arg(kind).arg(problem)));
            for (int i = 0; i < 3; ++i) QVERIFY2(limited[i] == plain[i], qPrintable(QStringLiteral("kind %1: the file saved at stage %2 differs").arg(kind).arg(i)));
        }
    }

    // A mark on a cell whose row is deleted is no change to the file, and is no reason to ask for a full calculation when the file is opened: type in A5, delete row 5, and the session has no
    // changed cell and the snapshot has none.
    void aMarkOnADeletedRowIsNotAChangeAndAsksForNoCalculation()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "B1==NOSUCHFUNCTION(A1)"})));   // (a formula the engine keeps apart: with a mark that counts, the file would be asked to be worked out)
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->calculation()->keptCount() > 0);
        QVERIFY(s->type(0, 4, 0, QStringLiteral("5")).ok);
        QCOMPARE(s->changedCells(), qint64(1));
        QVERIFY(s->deleteRows(0, 4, 1).ok);
        QCOMPARE(s->changedCells(), qint64(0));
        QCOMPARE(s->changedResults(), qint64(0));
        crunch::EditSession::Snapshot snap;
        QString why;
        QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
        QVERIFY(!snap.changes.fullCalcOnLoad);
        QVERIFY(snap.changes.sheets[0].cells.empty());   // (the formula above the deleted row reads nothing that moved, so it is not written; the suites run with the formulas in ids and in places, and this holds in both)
        e.win.w.undoStack()->undo();   // (the row comes back with its mark)
        QCOMPARE(s->changedCells(), qint64(1));
    }

    // A formula the engine keeps apart, in a row that is deleted, is not in the file any more: it is no reason to ask for a calculation when the file is opened (the node stays registered, flagged dead, so
    // that Undo can bring the row back).
    void aKeptFormulaInADeletedRowAsksForNoCalculation()
    {
        {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "B2==NOSUCHFUNCTION(A1)", "C1==A1+1"})));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->calculation()->keptCount() > 0);
            QVERIFY(s->type(0, 0, 0, QStringLiteral("5")).ok);
            QVERIFY(s->deleteRows(0, 1, 1).ok);
            QVERIFY(e.settle());
            QCOMPARE(s->calculation()->keptCount(), qint64(0));
            crunch::EditSession::Snapshot snap;
            QString why;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            QVERIFY(!snap.changes.fullCalcOnLoad);
            e.win.w.undoStack()->undo();   // (the row comes back with its formula, which is kept apart again)
            QVERIFY(e.settle());
            QVERIFY(s->calculation()->keptCount() > 0);
        }
    }

    // A formula the engine keeps apart (a function it lacks) saves the result the file stored for it, through the window's session, after a format (the cell is written whole), a width, or a value in a
    // cell nothing reads: the file's result, 0, stays, never an error. This guards the kept-apart path of the saver's one rule (the next test has the rule's other cases, which fail without it); the
    // width and value edits write no cell, so they cannot fail from the saver and are here for the promise only.
    void anEditOutsideAKeptFormulasInputsSavesTheFilesOwnResult()
    {
        for (int kind = 0; kind < 3; ++kind) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "B1==NOSUCHFUNCTION(A1)", "C1==A1+1"})));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->calculation()->keptCount() > 0);
            if (kind == 0) {
                jp::office::sheet::FormatChange bold;
                bold.bold = true;
                QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B1:C1")), bold, QStringLiteral("Bold")).ok);
            } else if (kind == 1) {
                crunch::EditSession::SizeChange wide;
                wide.setSize = true;
                wide.size = 30;
                QVERIFY(s->resizeColumns(0, 1, 2, wide, QStringLiteral("Width")).ok);
            } else {
                QVERIFY(s->type(0, 0, 25, QStringLiteral("1")).ok);
            }
            QVERIFY(e.settle());
            crunch::EditSession::Snapshot snap;
            QString why;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            int formulas = 0;
            if (snap.changes.sheets.count(0))
                for (const auto &c : snap.changes.sheets[0].cells)
                    if (c.isFormula && c.col == 1) {
                        ++formulas;
                        QVERIFY2(c.value.kind == jp::office::sheet::SavedValue::Kind::Number && c.value.number == 0, qPrintable(QStringLiteral("kind %1: B1 is not the file's 0").arg(kind)));
                    }
            QCOMPARE(formulas, kind == 0 ? 1 : 0);
        }
    }

    // The result a formula is saved with, through the window (which has no budget: every formula is worked out): the engine's, whatever the person did before or after formatting the cell. A value typed
    // into an input BEFORE the formula is formatted must not save the file's old result (107 where 1007 is right), and neither must one typed after; a format of a formula that now reads a deleted column
    // saves its reference error, as the same edit without the format does.
    // fails when off: yes (the old rule, which kept the file's result of every formatted formula: the first case saves 107)
    void theWindowSavesTheEnginesResultOfAFormattedFormula()
    {
        const QByteArray styles = sheettest::stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"),
            QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts><fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills><borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"));
        const QStringList want = {QStringLiteral("C1=1007 D1=1008"), QStringLiteral("C1=1007 D1=1008"), QStringLiteral("B1!ERR=#REF! C1!ERR=#REF!"), QStringLiteral("C1=107 D1=108")};
        for (int kind = 0; kind < want.size(); ++kind) {
            const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"C1\"><f>A1*100+7</f><v>107</v></c><c r=\"D1\"><f>C1+1</f><v>108</v></c></row>");
            EditWindow e;
            QVERIFY(e.open(sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), QString(), styles)));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            jp::office::sheet::FormatChange bold;
            bold.bold = true;
            auto format = [&] { return s->formatCells(0, rangeOf(QStringLiteral("C1:D1")), bold, QStringLiteral("Bold")).ok; };
            if (kind == 0) QVERIFY(s->type(0, 0, 0, QStringLiteral("10")).ok && format());   // (the input, then the format)
            else if (kind == 1) QVERIFY(format() && s->type(0, 0, 0, QStringLiteral("10")).ok);
            else if (kind == 2) QVERIFY(format() && s->deleteColumns(0, 0, 1).ok);
            else QVERIFY(format());
            QVERIFY(e.settle());
            QVERIFY(e.win.w.save());
            QFile f(e.copyOfFile());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QByteArray sheet;
            const QByteArray zip = f.readAll();
            QVector<jp::ZipEntry> directory;
            QVERIFY(jp::readZipDirectory(zip, &directory));
            for (const jp::ZipEntry &entry : directory)
                if (entry.name == QLatin1String("xl/worksheets/sheet1.xml")) QVERIFY(jp::inflateZipEntry(zip, entry, &sheet));
            QStringList cells;
            QRegularExpression re(QStringLiteral("<c r=\"([A-Z]+[0-9]+)\"([^>]*)>(<f[^>]*>[^<]*</f>|<f[^>]*/>)?(?:<v>([^<]*)</v>)?"));
            auto it = re.globalMatch(QString::fromUtf8(sheet));
            while (it.hasNext()) {
                const auto m = it.next();
                if (m.captured(3).isEmpty()) continue;
                cells << m.captured(1) + (m.captured(2).contains(QLatin1String("t=\"e\"")) ? QStringLiteral("!ERR") : QString()) + QLatin1Char('=') + m.captured(4);
            }
            QCOMPARE(cells.join(QLatin1Char(' ')), want[kind]);
        }
    }

    // The saver gives the formulas that read what moved their new text; the file is asked to be worked out when a formula written whole has no result to give (not for a row put in below everything,
    // and for one above it, with a formula the engine keeps apart in the sheet): a row inserted below everything, and one above it.
    void theSaverAsksForNoMoreCalculationThanItNeeds()
    {
        QList<bool> asks;
        QList<qint64> cellsWritten;
        for (const bool at0 : {false, true}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "B1==NOSUCHFUNCTION(A1)", "C1==A2+1", "C2==SUM(A1:A2)"})));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->insertRows(0, at0 ? 0 : 30, 1).ok);
            QVERIFY(e.settle());
            crunch::EditSession::Snapshot snap;
            QString why;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            asks << snap.changes.fullCalcOnLoad;
            cellsWritten << qint64(snap.changes.sheets.count(0) ? snap.changes.sheets[0].cells.size() : 0);
        }
        // the formulas that read the rows that moved are written whole (none for a row put in below everything, the three that read them for one put in above) when the workbook has a function the
        // engine does not know: the text a formula is shown as is then looked at after every edit of rows, and a formula whose text changed is a change of the workbook's
        QCOMPARE(cellsWritten[0], qint64(0));
        QCOMPARE(cellsWritten[1], qint64(3));
        QVERIFY(!asks[0]);   // (the formulas that read what moved have the results the file gave them, or the window's)
        QVERIFY(asks[1]);
    }

    // Cells shifted down under ten thousand formulas, with no value on its way, work none of them out again and make no stamp (the formulas read cells that did not move).
    void cellsShiftedOverTenThousandFormulasWorkNoneOfThemOutAgain()
    {
        EditWindow e;
        QStringList specs;
        for (int r = 1; r <= 10000; ++r) specs << QStringLiteral("A%1=%1").arg(r) << QStringLiteral("B%1==A%1*2").arg(r);
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(!s->calculation()->resultsInFlight());
        const qint64 evaluated = s->calculation()->evaluations();
        office::sheet::CellRange block;
        block.valid = true;
        block.row1 = block.row2 = 0;
        block.col1 = block.col2 = 1;
        QVERIFY(s->insertCells(0, block, true).ok);   // column B moves down one: ten thousand formulas
        QCOMPARE(s->calculation()->stampCount(), qint64(0));   // (no value on its way: no stamp is made, for none can be needed)
        QVERIFY(e.settle());
        QCOMPARE(s->calculation()->evaluations() - evaluated, qint64(0));
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:2"));
        QCOMPARE(e.valueAt(QStringLiteral("B10001")), QStringLiteral("n:20000"));
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // After the ids of a sheet are renumbered, a value worked out before (and not yet taken) names cells by the old ids, whatever the cell (the cells of an array are never stamped): every one of an
    // older epoch is let go of, one of the epoch the renumbering made is kept.
    void valuesInFlightBeforeARebaseAreDroppedWhateverTheirCell()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "B1==A1", "C1==B1+1"})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        jp::calc::LineLimits rows = jp::calc::LineLimits::rows();
        rows.idLimit = rows.firstNew + 10;
        s->setLineLimitsForTest(0, rows, jp::calc::LineLimits::cols());
        const quint32 old = s->calculation()->structEpoch(0);
        QVERIFY(s->insertRows(0, 1, 3).ok);
        QVERIFY(s->insertRows(0, 3, 3).ok);
        const quint32 used = s->calculation()->sheet(0).rows().nextId().value();
        QVERIFY(s->insertRows(0, 0, 3).ok);   // (too few ids are left: the order is put back to one run first)
        QVERIFY2(s->calculation()->sheet(0).rows().nextId().value() < used, "the ids were not renumbered");
        auto item = [](quint32 row, quint32 col, quint32 epoch) {
            grid::ValueStore::Item it;
            it.sheet = 0;
            it.row = row;
            it.col = col;
            it.epoch = epoch;
            it.value = calc::Value::number(5);
            return it;
        };
        const quint32 now = s->calculation()->structEpoch(0);
        std::vector<grid::ValueStore::Item> items{item(0, 0, old), item(7, 2, old), item(40, 1, old), item(1, 1, now), item(2, 2, now)};
        s->dropStale(&items);
        QCOMPARE(int(items.size()), 2);
        QCOMPARE(items[0].epoch, now);
        QVERIFY(e.settle());
        QVERIFY(storeDiffers(e).isEmpty());   // (and the formulas were worked out again: nothing stale stays)
    }

    // The cells of an array formula are told with it and never stamped: after the ids of the sheet are renumbered, a value in flight for one of them (named by the old ids) is let go of by the epoch,
    // and one of the epoch the renumbering made is kept.
    void anArrayFormulasMemberCellsGetNoValueOfBeforeARebase()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f t=\"array\" ref=\"B1:B3\">A1:A3*2</f><v>2</v></c></row>"
                                            "<row r=\"2\"><c r=\"A2\"><v>2</v></c><c r=\"B2\"><v>4</v></c></row>"
                                            "<row r=\"3\"><c r=\"A3\"><v>3</v></c><c r=\"B3\"><v>6</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray())));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        std::optional<office::sheet::Cell> member = s->calculation()->sheet(0).cells.find(1, 1);   // B2, a cell of the array
        QVERIFY(member && (member->flags & office::sheet::ArrayMember));
        jp::calc::LineLimits rowLimits = jp::calc::LineLimits::rows();
        rowLimits.idLimit = rowLimits.firstNew + 10;
        s->setLineLimitsForTest(0, rowLimits, jp::calc::LineLimits::cols());
        const quint32 old = s->calculation()->structEpoch(0);
        QVERIFY(s->insertRows(0, 5, 3).ok);
        QVERIFY(s->insertRows(0, 8, 3).ok);
        const quint32 used = s->calculation()->sheet(0).rows().nextId().value();
        QVERIFY(s->insertRows(0, 20, 3).ok);   // (too few ids are left: the order is put back to one run first)
        QVERIFY2(s->calculation()->sheet(0).rows().nextId().value() < used, "the ids were not renumbered");
        member = s->calculation()->sheet(0).cells.find(1, 1);
        QVERIFY(member && (member->flags & office::sheet::ArrayMember));
        auto item = [&](quint32 epoch) {
            grid::ValueStore::Item it;
            it.sheet = 0;
            it.row = member->rowId;
            it.col = member->colId;
            it.epoch = epoch;
            it.value = calc::Value::number(99);
            return it;
        };
        std::vector<grid::ValueStore::Item> items{item(old), item(s->calculation()->structEpoch(0))};
        s->dropStale(&items);
        QCOMPARE(int(items.size()), 1);
        QCOMPARE(items[0].epoch, s->calculation()->structEpoch(0));
        QCOMPARE(s->calculation()->stampCount(), qint64(0));   // (no stamp was made for it: the epoch is what lets go of the value)
    }

    // Cells moved (a Move) over ten thousand formulas, with no value on its way, make no stamp. (The formulas it moves are made again where they land, as they always were, so they are worked out,
    // once each: a shift keeps the formulas and works none out, a Move does not. A formula that the window's hold of the model stopped in the middle, while it settles, is worked out again
    // and counted once: the count is of formulas worked out, not of tries.)
    void cellsMovedOverTenThousandFormulasMakeNoStamp()
    {
        EditWindow e;
        QStringList specs;
        for (int r = 1; r <= 10000; ++r) specs << QStringLiteral("A%1=%1").arg(r) << QStringLiteral("B%1==A%1*2").arg(r);
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(!s->calculation()->resultsInFlight());
        const qint64 evaluated = s->calculation()->evaluations();
        office::sheet::CellRange block;
        block.valid = true;
        block.row1 = 0;
        block.row2 = 9999;
        block.col1 = block.col2 = 1;
        QVERIFY(s->moveCells(0, block, 0, 0, 3).ok);   // column B to column D
        QCOMPARE(s->calculation()->stampCount(), qint64(0));
        QVERIFY(e.settle());
        QCOMPARE(s->calculation()->evaluations() - evaluated, qint64(10000));   // (the formulas it moved, once each, and no other)
        QCOMPARE(s->calculation()->stampCount(), qint64(0));
        QCOMPARE(e.valueAt(QStringLiteral("D10000")), QStringLiteral("n:20000"));
        QVERIFY(storeDiffers(e).isEmpty());
    }

    // A scalar result is told by the ids its node holds: no place is looked up for it. After edits of rows (a sheet whose order is no longer the identity), working out every formula again looks up
    // two places for each formula evaluated (what a formula that reads where it is needs), and none for what it tells.
    void aScalarResultIsToldWithoutLookingUpItsPlace()
    {
        EditWindow e;
        QStringList specs;
        for (int r = 1; r <= 300; ++r) specs << QStringLiteral("A%1=%1").arg(r) << QStringLiteral("B%1==A%1*2").arg(r);
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(0, 3, 2).ok);
        QVERIFY(s->insertRows(0, 100, 2).ok);
        QVERIFY(e.settle());
        const qint64 evaluated = s->calculation()->evaluations(), looked = s->calculation()->placeLookups();
        QVERIFY(e.win.w.workbookLoader().recalculate());
        QVERIFY(QTest::qWaitFor([&] { return s->calculation()->evaluations() - evaluated >= 300; }, 20000));
        QVERIFY(e.settle());
        const qint64 evals = s->calculation()->evaluations() - evaluated;
        QVERIFY(evals >= 300);
        QCOMPARE(s->calculation()->placeLookups() - looked, 2 * evals);
    }

    // Marks are looked at to let go of those on dead ids only when records of lines are let go of (and only the marks on ids of those lines are asked about): thirty edits of rows that let go of
    // nothing look at none, and the edit that drops the undone ones does, and loses no mark.
    void marksAreSweptOnlyWhenLinesAreLetGoOf()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        crunch::EditSession *s = e.win.w.session();
        for (quint32 r = 0; r < 30; ++r) QVERIFY(s->type(0, r, 3, QString::number(r)).ok);
        QCOMPARE(s->changedCells(), qint64(30));
        for (int i = 0; i < 30; ++i) QVERIFY((i % 2 ? s->deleteRows(0, 2, 1) : s->insertRows(0, 2, 1)).ok);
        QCOMPARE(s->marksSwept(), qint64(0));
        QVERIFY(s->insertRows(0, 40, 2).ok);
        e.win.w.undoStack()->undo();
        QCOMPARE(s->marksSwept(), qint64(0));          // (an Undo lets go of nothing either)
        QVERIFY(s->insertRows(0, 0, 1).ok);            // (the undone step is dropped, and its ids may be given again)
        QVERIFY(s->marksSwept() > 0);
        QCOMPARE(s->changedCells(), qint64(30));        // (no mark was lost: the rows deleted were the empty ones just inserted)
    }

    // An edit made while the worker is at work (a batch of values is on its way): after each of a row inserted over formulas, cells shifted, and the order of rows put back to one run, what the window
    // shows once the worker has caught up is what opening the saved file and working everything out from nothing shows, and nothing stale stays.
    void anEditMadeWhileTheWorkerIsAtWorkLeavesTheValuesOfAFullRecalculation()
    {
        QStringList specs;
        for (int r = 1; r <= 12000; ++r) specs << QStringLiteral("A%1=%1").arg(r) << QStringLiteral("B%1==A%1*2").arg(r) << QStringLiteral("C%1==B%1+1").arg(r);
        EditWindow e;
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s);
        jp::calc::LineLimits rows = jp::calc::LineLimits::rows();
        rows.idLimit = rows.firstNew + 12;
        s->setLineLimitsForTest(0, rows, jp::calc::LineLimits::cols());
        office::sheet::CellRange block;
        block.valid = true;
        block.row1 = block.row2 = 0;
        block.col1 = block.col2 = 1;
        // (a value told and not taken is a batch on its way: one is made so, by the count the window keeps, whatever the worker has got to, so that nothing here waits for a time or for the worker)
        const office::sheet::Calculation *calc = s->calculation();
        calc->valuesTaken(-1);
        QVERIFY(calc->resultsInFlight());
        QVERIFY(s->insertRows(0, 5, 3).ok);                    // formulas are written again
        QVERIFY(calc->resultsInFlight());
        QVERIFY(s->insertRows(0, 2, 5).ok);                    // (ids are used up: the order is put back to one run first)
        QVERIFY(s->insertRows(0, 9, 5).ok);
        QVERIFY(calc->resultsInFlight());
        QVERIFY(s->insertCells(0, block, true).ok);            // the last: a cell shift (column B down by one), with nothing written again after it to put right a stale value
        QVERIFY(calc->stampCount() > 0);                       // (values in flight: the moved cells are stamped)
        QVERIFY(e.settle());
        QVERIFY(storeDiffers(e).isEmpty());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Window fresh;
        QVERIFY(fresh.open(e.copyOfFile()));   // (opened and worked out from nothing)
        const office::sheet::Calculation *mine = s->calculation(), *theirs = fresh.w.calculation();
        QString problem;
        int checked = 0;
        mine->sheet(0).cells.forEach([&](quint32 row, quint32 col, const office::sheet::Cell &c) {
            if (!problem.isEmpty() || !c.hasFormula()) return;
            ++checked;
            calc::Value shown;
            const calc::Value expected = theirs->cell(0, row, col);
            if (!e.win.w.values().find(0, c.rowId, c.colId, &shown) || !sameValue(shown, expected))
                problem = QStringLiteral("%1 shows %2 and should show %3").arg(cellName(row, col), shown.debug(), expected.debug());
        });
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
        QVERIFY(checked > 20000);
    }

    // Cells the person typed in are marked by the ids of their rows and columns: 200 edits of rows and columns later they are where adjusting each place edit by edit says, those whose row or column was
    // deleted are not in the file, and what the file is made of is the same cells with the same values (and the file opened again is what the window shows).
    void touchedCellsSurvive200RandomEdits()
    {
        using office::sheet::StructEdit;
        int dead = 0;
        for (const quint32 seed : {7u, 8u, 9u}) {
            Lcg rng(seed);
            EditWindow e;
            QStringList specs;
            for (int r = 1; r <= 12; ++r) specs << QStringLiteral("A%1=%2").arg(r).arg(r) << QStringLiteral("B%1==A%1*2").arg(r);
            QVERIFY(e.open(sheetOf(specs)));
            crunch::EditSession *s = e.win.w.session();
            struct Typed {
                quint32 row, col;
                bool alive;
                double value;
            };
            std::vector<Typed> typed, formulas;   // (the cells typed in, and the formulas of column B the file has: where each is after every edit, by adjusting its place edit by edit)
            for (quint32 r = 0; r < 12; ++r) formulas.push_back({r, 1, true, 0});
            for (quint32 r = 0; r < 12; r += 2)
                for (quint32 c = 2; c < 8; c += 2) {
                    typed.push_back({r, c, true, double(100 * r + c)});
                    QVERIFY(s->type(0, r, c, QString::number(typed.back().value)).ok);
                }
            int made = 0;
            for (int step = 0; step < 200; ++step) {
                const quint32 at = quint32(rng.bounded(14)), count = 1 + quint32(rng.bounded(2));
                StructEdit edit;
                crunch::EditSession::Outcome o;
                switch (rng.bounded(10)) {
                case 0: case 1: case 2: case 8: case 9: edit = StructEdit::insertRows(0, at, count); o = s->insertRows(0, at, count); break;
                case 3: edit = StructEdit::deleteRows(0, at, 1); o = s->deleteRows(0, at, 1); break;
                case 4: case 5: case 6: edit = StructEdit::insertColumns(0, at % 7, count); o = s->insertColumns(0, at % 7, count); break;
                default: edit = StructEdit::deleteColumns(0, at % 7, 1); o = s->deleteColumns(0, at % 7, 1); break;
                }
                if (!o.ok) continue;
                ++made;
                for (std::vector<Typed> *list : {&typed, &formulas})
                    for (Typed &t : *list) {
                        int sheet = 0;
                        if (t.alive && office::sheet::adjustCell(edit, &sheet, &t.row, &t.col) == office::sheet::RefFate::Gone) t.alive = false;
                    }
            }
            QVERIFY(made > 150);
            QVERIFY(e.settle());
            crunch::EditSession::Snapshot snap;
            QString why;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            const std::vector<office::sheet::SavedCell> &cells = snap.changes.sheets[0].cells;
            // (the cells are in order of place, and each is a cell typed in that is alive, at its place, with its value, or a formula of the file's that is alive)
            int constants = 0, aliveTyped = 0;
            for (size_t i = 1; i < cells.size(); ++i) QVERIFY(cells[i - 1].row < cells[i].row || (cells[i - 1].row == cells[i].row && cells[i - 1].col < cells[i].col));
            for (const Typed &t : typed) aliveTyped += t.alive ? 1 : 0;
            for (const office::sheet::SavedCell &c : cells) {
                if (c.isFormula) {
                    bool known = false;
                    for (const Typed &f : formulas) known = known || (f.alive && f.row == c.row && f.col == c.col);
                    QVERIFY2(known, qPrintable(QStringLiteral("seed %1: a formula at %2 that is none of the file's").arg(seed).arg(cellName(c.row, c.col))));
                    continue;
                }
                ++constants;
                const Typed *at = nullptr;
                for (const Typed &t : typed)
                    if (t.alive && t.row == c.row && t.col == c.col) at = &t;
                QVERIFY2(at, qPrintable(QStringLiteral("seed %1: a cell at %2 that was not typed in").arg(seed).arg(cellName(c.row, c.col))));
                QCOMPARE(c.value.number, at->value);
            }
            QCOMPARE(constants, aliveTyped);
            QVERIFY(aliveTyped > 0);
            dead += int(typed.size()) - aliveTyped;
            // and the file made of them is what the window shows
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(saved), "the save failed");
            Window second;
            QVERIFY(second.open(e.copyOfFile()));
            QVERIFY(differences(e.win.w.calculation(), second.w.calculation(), {}).isEmpty());
            for (const Typed &t : typed)
                if (t.alive) QCOMPARE(second.w.calculation()->content(0, t.row, t.col, false).value.number(), t.value);
        }
        QVERIFY(dead > 0);   // (some of the cells were deleted with their rows or columns, and are not in the file)
    }

    // The order of the columns is put back to one run and the ids are renumbered (small limits make it happen in a few edits): the values the window holds are on the cells they were for (at once, before
    // the worker has told anything again), the marks of the cells typed in are on the cells they were for, and the rest of what was held by the ids is renumbered with them.
    void valuesAndMarksSurviveACompaction()
    {
        using office::sheet::StructEdit;
        EditWindow e;
        QStringList specs;
        for (int r = 1; r <= 6; ++r) specs << QStringLiteral("A%1=%2").arg(r).arg(r) << QStringLiteral("B%1==%2+0.5").arg(r).arg(r * 10);   // (formulas that read nothing: each has a value of its own)
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        jp::calc::LineLimits cols = jp::calc::LineLimits::cols();
        cols.idLimit = cols.firstNew + 40;
        cols.rebaseRuns = 8;
        cols.maxRuns = 100;
        s->setLineLimitsForTest(0, jp::calc::LineLimits::rows(), cols);
        struct Typed {
            quint32 row, col;
            bool alive;
            double value;
        };
        std::vector<Typed> typed;
        for (quint32 r = 0; r < 6; r += 2)
            for (quint32 c = 2; c < 4; ++c) {
                typed.push_back({r, c, true, double(10 * r + c)});
                QVERIFY(s->type(0, r, c, QString::number(typed.back().value)).ok);
            }
        QVERIFY(e.settle());
        Lcg rng(20261103);
        int compactions = 0, edits = 0, formulasSeen = 0;
        quint32 lastNext = s->calculation()->sheet(0).cols().nextId().value();
        for (int step = 0; step < 120; ++step) {
            const quint32 at = quint32(rng.bounded(7));
            const bool insert = rng.bounded(10) < 7;   // (more are inserted than deleted: the cells typed in and the formulas drift right, out of the way of the deletes, and stay)
            const StructEdit edit = insert ? StructEdit::insertColumns(0, at, 1) : StructEdit::deleteColumns(0, at, 1);
            const crunch::EditSession::Outcome o = insert ? s->insertColumns(0, at, 1) : s->deleteColumns(0, at, 1);
            if (!o.ok) continue;
            ++edits;
            for (Typed &t : typed) {
                int sheet = 0;
                if (t.alive && office::sheet::adjustCell(edit, &sheet, &t.row, &t.col) == office::sheet::RefFate::Gone) t.alive = false;
            }
            const quint32 next = s->calculation()->sheet(0).cols().nextId().value();
            const bool compacted = next < lastNext;
            lastNext = next;
            compactions += compacted ? 1 : 0;
            // (no event is processed: what the window holds is what the edit and the compaction left, with nothing the worker told since)
            const office::sheet::Calculation *calc = s->calculation();
            calc->sheet(0).cells.forEach([&](quint32 row, quint32 col, const office::sheet::Cell &c) {
                if (!c.hasFormula()) return;
                calc::Value held;
                QVERIFY2(e.win.w.values().find(0, c.rowId, c.colId, &held), qPrintable(QStringLiteral("step %1: no value for %2").arg(step).arg(cellName(row, col))));
                QVERIFY2(sameValue(held, calc->cell(0, row, col)), qPrintable(QStringLiteral("step %1: %2 shows %3").arg(step).arg(cellName(row, col), held.debug())));
                ++formulasSeen;
            });
            if (QTest::currentTestFailed()) return;
            if (compacted) {
                // the cells typed in are where they were, with the marks they had
                crunch::EditSession::Snapshot snap;
                QString why;
                QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
                int constants = 0, alive = 0;
                for (const Typed &t : typed) alive += t.alive ? 1 : 0;
                for (const office::sheet::SavedCell &c : snap.changes.sheets[0].cells) {
                    if (c.isFormula) continue;
                    ++constants;
                    bool found = false;
                    for (const Typed &t : typed) found = found || (t.alive && t.row == c.row && t.col == c.col && t.value == c.value.number);
                    QVERIFY2(found, qPrintable(QStringLiteral("step %1: a marked cell at %2").arg(step).arg(cellName(c.row, c.col))));
                }
                QCOMPARE(constants, alive);
            }
            QVERIFY(e.settle());
            QVERIFY(storeDiffers(e).isEmpty());
        }
        QVERIFY2(compactions >= 2, qPrintable(QString::number(compactions)));
        QVERIFY(edits > 60);
        QVERIFY2(formulasSeen > 60 * 3, qPrintable(QString::number(formulasSeen)));   // (the formulas were there to be looked at)
    }

    // Undo and Redo of edits of rows and columns put no mark and no value on another cell: after each, the cells typed in are where the edits done so far put them (adjusting each place edit by edit), the
    // file made from them is those cells, and the window's values are the calculation's.
    void undoAndRedoOfRowAndColumnEditsKeepValuesAndMarksOnTheirCells()
    {
        using office::sheet::StructEdit;
        EditWindow e;
        QStringList specs;
        for (int r = 1; r <= 8; ++r) specs << QStringLiteral("A%1=%2").arg(r).arg(r) << QStringLiteral("B%1==A%1+C%1").arg(r);
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        struct Typed {
            quint32 row, col;
            double value;
        };
        std::vector<Typed> typed;
        for (quint32 r = 0; r < 8; r += 3)
            for (quint32 c = 2; c < 4; ++c) {
                typed.push_back({r, c, double(10 * r + c)});
                QVERIFY(s->type(0, r, c, QString::number(typed.back().value)).ok);
            }
        QVERIFY(e.settle());
        std::vector<StructEdit> done, undone;
        Lcg rng(11);
        auto check = [&](int step) -> void {
            QVERIFY(e.settle());
            std::vector<Typed> where = typed;
            std::vector<bool> alive(where.size(), true);
            for (const StructEdit &edit : done)
                for (size_t i = 0; i < where.size(); ++i) {
                    int sheet = 0;
                    if (alive[i] && office::sheet::adjustCell(edit, &sheet, &where[i].row, &where[i].col) == office::sheet::RefFate::Gone) alive[i] = false;
                }
            crunch::EditSession::Snapshot snap;
            QString why;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            int constants = 0, expected = 0;
            for (size_t i = 0; i < where.size(); ++i) expected += alive[i] ? 1 : 0;
            for (const office::sheet::SavedCell &c : snap.changes.sheets[0].cells) {
                if (c.isFormula) {
                    // (the formulas the edits wrote again are written whole, and only those: with every edit undone, none is)
                    QVERIFY2(!done.empty(), qPrintable(QStringLiteral("step %1: a formula at %2 is marked with no edit done").arg(step).arg(cellName(c.row, c.col))));
                    continue;
                }
                ++constants;
                bool found = false;
                for (size_t i = 0; i < where.size(); ++i) found = found || (alive[i] && where[i].row == c.row && where[i].col == c.col && where[i].value == c.value.number);
                QVERIFY2(found, qPrintable(QStringLiteral("step %1: a marked cell at %2 holding %3").arg(step).arg(cellName(c.row, c.col)).arg(c.value.number)));
            }
            QCOMPARE(constants, expected);
            const QString stale = storeDiffers(e);
            QVERIFY2(stale.isEmpty(), qPrintable(QStringLiteral("step %1: %2").arg(step).arg(stale)));
        };
        for (int step = 0; step < 60; ++step) {
            const int roll = rng.bounded(10);
            if (roll < 3 && !done.empty()) {
                e.win.w.undoStack()->undo();
                undone.push_back(done.back());
                done.pop_back();
            } else if (roll < 5 && !undone.empty()) {
                e.win.w.undoStack()->redo();
                done.push_back(undone.back());
                undone.pop_back();
            } else {
                const quint32 at = quint32(rng.bounded(10));
                StructEdit edit;
                crunch::EditSession::Outcome o;
                switch (rng.bounded(4)) {
                case 0: edit = StructEdit::insertRows(0, at, 1); o = s->insertRows(0, at, 1); break;
                case 1: edit = StructEdit::deleteRows(0, at, 1); o = s->deleteRows(0, at, 1); break;
                case 2: edit = StructEdit::insertColumns(0, at % 5, 1); o = s->insertColumns(0, at % 5, 1); break;
                default: edit = StructEdit::deleteColumns(0, at % 5, 1); o = s->deleteColumns(0, at % 5, 1); break;
                }
                if (!o.ok) continue;
                done.push_back(edit);
                undone.clear();
            }
            check(step);
            if (QTest::currentTestFailed()) return;
        }
        QVERIFY(!done.empty());
        // and every edit undone, then done again
        while (!done.empty()) {
            e.win.w.undoStack()->undo();
            undone.push_back(done.back());
            done.pop_back();
        }
        check(100);
        if (QTest::currentTestFailed()) return;
        while (!undone.empty()) {
            e.win.w.undoStack()->redo();
            done.push_back(undone.back());
            undone.pop_back();
        }
        check(101);
    }
};

JP_TEST_CLASS(CrunchCellsTests)
#include "tst_crunch_cells.moc"
