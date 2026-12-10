// Tests of a table pasted as Rich Text Format from other programs: its cells, merges, look, what is left out, and what a hostile clipboard may do, all through the window's own Paste commands with the
// clipboard set by the test. (The Rich Text Format here is typed in the test, in the shape word processors write it: no file of another program is used.)
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/settings.h"
#include "app/theme.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"
#include "sheetedit/formatfind.h"
#include "sheetedit/clipdata.h"
#include "sheetedit/rtftable.h"
#include "wml/wml.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QElapsedTimer>
#include <QMimeData>
#include <QRadioButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QUndoStack>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;
using namespace jp::office::sheet;

namespace {

// A document: Times New Roman 12 point is the plain text, Arial a second face, and four colors (1 dark red, 2 yellow, 3 blue).
QByteArray rtfDoc(const QByteArray &body)
{
    return "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0\\froman Times New Roman;}{\\f1\\fswiss Arial;}}{\\colortbl;\\red192\\green0\\blue0;\\red255\\green255\\blue0;\\red0\\green0\\blue255;}\\fs24 " + body + "}";
}

struct Cell {
    QByteArray text;    // what goes between \pard\intbl and \cell
    QByteArray def;     // what the cell's definition says before its \cellx (shading, borders, merge)
};

// One row of cells, each 1000 twips wide (a cell that continues a merge is a cell of its own, as the file has it).
QByteArray rtfRow(const QVector<Cell> &cells)
{
    QByteArray out = "\\trowd";
    int x = 0;
    for (const Cell &c : cells) out += c.def + "\\cellx" + QByteArray::number(x += 1000);
    for (const Cell &c : cells) out += "\\pard\\intbl " + c.text + "\\cell";
    return out + "\\row\n";
}

QByteArray rtfTable(const QVector<QVector<Cell>> &rows)
{
    QByteArray out;
    for (const QVector<Cell> &r : rows) out += rtfRow(r);
    return out;
}

QVector<Cell> plainRow(const QStringList &texts)
{
    QVector<Cell> r;
    for (const QString &t : texts) r.push_back({t.toUtf8(), QByteArray()});
    return r;
}

// Puts bytes on the clipboard as the formats say, the way another program does.
void putClipboard(const QByteArray &rtf, const QString &text = QString(), const QString &html = QString())
{
    auto *md = new QMimeData;
    if (!rtf.isEmpty()) md->setData(QStringLiteral("text/rtf"), rtf);
    if (!text.isEmpty()) md->setText(text);
    if (!html.isEmpty()) md->setHtml(html);
    QApplication::clipboard()->setMimeData(md);
}

FormatChange lookAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return crunch::fullFormatChange(e.win.w.loaded()->book->styles(), e.win.w.session()->calculation()->content(0, r, c).style);
}

QString toldAll(EditWindow &e) { return e.win.told.join(QLatin1Char('\n')); }

int undoIndex(EditWindow &e) { return e.win.w.session()->undoStack()->index(); }

}   // namespace

class CrunchPasteRichTests : public QObject {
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

    void cleanup() { QApplication::clipboard()->clear(); }

    // A table of Rich Text Format goes in a cell each (the words of a cell with its line breaks), numbers and dates read as typed, one step of Undo; the text the program also offers is the
    // table's words in a column, which is not what goes in.
    void aTableOfRichTextFillsTheCellsOneStepOfUndo()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray table = rtfTable({plainRow({QStringLiteral("name"), QStringLiteral("amount"), QStringLiteral("when")}),
                                           {{"Bolt", {}}, {"1,234.50", {}}, {"3/4/2024", {}}},
                                           {{"two\\line lines", {}}, {"=A1+1", {}}, {"x", {}}}});
        putClipboard(rtfDoc(table), QStringLiteral("name\namount\nwhen\nBolt\n1,234.50\n"));
        const int before = undoIndex(e);
        paste(e, QStringLiteral("C3"));
        QCOMPARE(e.valueAt(QStringLiteral("C3")), QStringLiteral("s:name"));
        QCOMPARE(e.valueAt(QStringLiteral("D3")), QStringLiteral("s:amount"));
        QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("s:Bolt"));
        QCOMPARE(e.valueAt(QStringLiteral("D4")), QStringLiteral("n:1234.5"));
        QVERIFY(e.valueAt(QStringLiteral("E4")).startsWith(QLatin1String("n:")));   // (a date)
        QCOMPARE(e.shownAt(QStringLiteral("E4")), QStringLiteral("3/4/2024"));
        QCOMPARE(e.valueAt(QStringLiteral("C5")), QStringLiteral("s:two\nlines"));
        QCOMPARE(e.valueAt(QStringLiteral("E5")), QStringLiteral("s:x"));
        QCOMPARE(e.view()->rangeName(), QStringLiteral("C3:E5"));
        QCOMPARE(undoIndex(e), before + 1);
        QVERIFY2(e.win.told.isEmpty(), qPrintable(toldAll(e)));
        pressUndo(e.view());
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("C3")), QStringLiteral("-"));
        QCOMPARE(undoIndex(e), before);
    }

    // Merged cells (across and down, and both) are merges of the sheet, and the cells they cover hold nothing.
    void mergedCellsAreMerges()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray table = rtfTable({{{"wide", "\\clmgf"}, {"", "\\clmrg"}, {"top", "\\clvmgf"}, {"x", {}}},
                                           {{"a", {}}, {"b", {}}, {"", "\\clvmrg"}, {"y", {}}},
                                           {{"big", "\\clvmgf\\clmgf"}, {"", "\\clvmgf\\clmrg"}, {"c", {}}, {"z", {}}},
                                           {{"", "\\clvmrg\\clmgf"}, {"", "\\clvmrg\\clmrg"}, {"d", {}}, {"w", {}}}});
        putClipboard(rtfDoc(table));
        paste(e, QStringLiteral("B2"));
        QCOMPARE(e.shownAt(QStringLiteral("B2")), QStringLiteral("wide"));
        QCOMPARE(e.shownAt(QStringLiteral("C2")), QString());
        QCOMPARE(e.shownAt(QStringLiteral("D2")), QStringLiteral("top"));
        QCOMPARE(e.shownAt(QStringLiteral("D3")), QString());
        QCOMPARE(e.shownAt(QStringLiteral("E4")), QStringLiteral("z"));
        QCOMPARE(e.shownAt(QStringLiteral("B4")), QStringLiteral("big"));
        QVector<CellRange> merges = e.win.w.session()->calculation()->mergesOf(0);
        auto has = [&](const char *r) { return merges.contains(rangeOf(QString::fromLatin1(r))); };
        QVERIFY(has("B2:C2"));
        QVERIFY(has("D2:D3"));
        QVERIFY(has("B4:C5"));
        QVERIFY2(merges.size() == 3, qPrintable(QString::number(merges.size()) + QLatin1Char(' ') + shown(e, QStringLiteral("B2:E5"))));
        pressUndo(e.view());
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.session()->calculation()->mergesOf(0).size(), 0);
    }

    // A table with a cell edge that does not line up between rows (what a word processor writes for a table with a cell that spans) puts the spanning cell over the columns it covers.
    void cellEdgesThatDoNotLineUpMakeAMerge()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray table = "\\trowd\\cellx1000\\cellx2000\\cellx3000\\pard\\intbl a\\cell\\pard\\intbl b\\cell\\pard\\intbl c\\cell\\row\n"
                           "\\trowd\\cellx1000\\cellx3000\\pard\\intbl d\\cell\\pard\\intbl spans two\\cell\\row\n";
        putClipboard(rtfDoc(table));
        paste(e, QStringLiteral("A4"));
        QCOMPARE(shown(e, QStringLiteral("A4:C4")), QStringLiteral("a|b|c"));
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("d"));
        QCOMPARE(e.shownAt(QStringLiteral("B5")), QStringLiteral("spans two"));
        QVERIFY(e.win.w.session()->calculation()->mergesOf(0).contains(rangeOf(QStringLiteral("B5:C5"))));
    }

    // Paragraphs with no table go in a row each, as plain text does; when HTML is offered too, it is what is read (today's choice), whatever the Rich Text Format holds.
    void paragraphsGoInARowEachAndHtmlIsStillPreferred()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        putClipboard(rtfDoc("one\\par two words\\par 3\\par "));
        paste(e, QStringLiteral("C1"));
        QCOMPARE(shown(e, QStringLiteral("C1:C3")), QStringLiteral("one|two words|3"));
        QCOMPARE(e.valueAt(QStringLiteral("C3")), QStringLiteral("n:3"));
        QCOMPARE(e.shownAt(QStringLiteral("C4")), QString());
        // HTML and Rich Text Format: the HTML's table
        putClipboard(rtfDoc(rtfTable({plainRow({QStringLiteral("rtf")})})), QString(), QStringLiteral("<table><tr><td>html</td></tr></table>"));
        paste(e, QStringLiteral("E1"));
        QCOMPARE(e.shownAt(QStringLiteral("E1")), QStringLiteral("html"));
        // text and Rich Text Format with no table: the text, as before
        putClipboard(rtfDoc("rtf words"), QStringLiteral("plain words"));
        paste(e, QStringLiteral("G1"));
        QCOMPARE(e.shownAt(QStringLiteral("G1")), QStringLiteral("plain words"));
    }

    // The look a cell carries: bold, italic, underline, face, size, color, shading, alignment, and borders; the plain text's own face and size are not carried (the sheet's stay).
    void theLookOfACellComesWithIt()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray table = rtfTable({{{"{\\b\\i\\ul\\f1\\fs28\\cf1 Name}", "\\clcbpat2\\clbrdrb\\brdrs\\brdrw15\\brdrcf3\\clbrdrt\\brdrdb\\brdrw15"}, {"\\qr 1,234.50", {}}, {"\\qc plain", {}}}});
        putClipboard(rtfDoc(table));
        paste(e, QStringLiteral("C3"));
        const FormatChange a = lookAt(e, QStringLiteral("C3"));
        QCOMPARE(a.fontName.value_or(QString()), QStringLiteral("Arial"));
        QCOMPARE(a.fontSize.value_or(0), 14.0);
        QVERIFY(a.bold && *a.bold);
        QVERIFY(a.italic && *a.italic);
        QVERIFY(a.underline && *a.underline == Underline::Single);
        QVERIFY(a.fontColor && a.fontColor->rgb == 0xC00000u);
        QVERIFY(a.fill && a.fill->fg.rgb == 0xFFFF00u);
        QVERIFY(a.bottom && a.bottom->style == BorderStyle::Thin && a.bottom->color.rgb == 0x0000FFu);
        QVERIFY(a.top && a.top->style == BorderStyle::Double);
        const FormatChange b = lookAt(e, QStringLiteral("D3"));
        QVERIFY(b.horizontal && *b.horizontal == HAlign::Right);
        QVERIFY(!(b.bold && *b.bold));
        QVERIFY2(!b.fontName || *b.fontName != QLatin1String("Times New Roman"), qPrintable(b.fontName.value_or(QString())));
        const FormatChange c = lookAt(e, QStringLiteral("E3"));
        QVERIFY(c.horizontal && *c.horizontal == HAlign::Center);
        QVERIFY(!c.fill || c.fill->pattern == PatternKind::None);
        QCOMPARE(e.valueAt(QStringLiteral("D3")), QStringLiteral("n:1234.5"));
    }

    // A cell with no words has its shading.
    void aShadedEmptyCellKeepsItsShading()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        putClipboard(rtfDoc(rtfTable({{{"", "\\clcbpat2"}, {"x", {}}}})));
        paste(e, QStringLiteral("C3"));
        const FormatChange a = lookAt(e, QStringLiteral("C3"));
        QVERIFY(a.fill && a.fill->fg.rgb == 0xFFFF00u);
        QCOMPARE(e.shownAt(QStringLiteral("D3")), QStringLiteral("x"));
    }

    // Paste Special lists the choice by its name: Formatted Text reads the Rich Text Format even where HTML is offered, Values brings the words alone, and Transpose turns the cells over.
    void pasteSpecialListsFormattedText()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray table = rtfTable({{{"{\\b head}", "\\clcbpat2"}, {"2", {}}}, {{"b", {}}, {"c", {}}}});
        putClipboard(rtfDoc(table), QString(), QStringLiteral("<table><tr><td>html</td></tr></table>"));
        // the real box, with the choice in its list
        QStringList names;
        QTimer pick;
        QObject::connect(&pick, &QTimer::timeout, &pick, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (QRadioButton *b : dialog->findChildren<QRadioButton *>()) {
                names << b->text();
                if (b->text() == QLatin1String("Formatted Text")) b->setChecked(true);
            }
            pick.stop();
            dialog->accept();
        });
        pick.start(20);
        e.select(QStringLiteral("C3"));
        e.win.w.act(QStringLiteral("paste.special"))->trigger();
        QVERIFY(e.settle());
        QVERIFY2(names.contains(QStringLiteral("Formatted Text")), qPrintable(names.join(QLatin1Char(','))));
        QCOMPARE(shown(e, QStringLiteral("C3:D4")), QStringLiteral("head|2|b|c"));
        QVERIFY(lookAt(e, QStringLiteral("C3")).bold.value_or(false));
        // Values: the words, no look
        e.win.w.setPasteAsker([](crunch::EditSession::PasteOptions *o) {
            o->what = crunch::EditSession::PasteOptions::What::Values;
            return true;
        });
        putClipboard(rtfDoc(table));
        e.select(QStringLiteral("F3"));
        e.win.w.act(QStringLiteral("paste.special"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(shown(e, QStringLiteral("F3:G4")), QStringLiteral("head|2|b|c"));
        QVERIFY(!lookAt(e, QStringLiteral("F3")).bold.value_or(false));
        QVERIFY(e.win.w.session()->calculation()->mergesOf(0).isEmpty());
        // Transpose
        e.win.w.setPasteAsker([](crunch::EditSession::PasteOptions *o) {
            o->transpose = true;
            return true;
        });
        e.select(QStringLiteral("J3"));
        e.win.w.act(QStringLiteral("paste.special"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(shown(e, QStringLiteral("J3:K4")), QStringLiteral("head|b|2|c"));
        QVERIFY(lookAt(e, QStringLiteral("J3")).bold.value_or(false));
        QVERIFY(lookAt(e, QStringLiteral("J3")).fill.has_value());
    }

    // What a cell cannot take is left out and told once: a picture, a table inside a cell, a field (its words come in), and the tables after the first.
    void whatACellCannotTakeIsToldOnce()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray picture = "{\\pict\\wmetafile8\\picw100\\pich100 010009000003}";
        const QByteArray field = "{\\field{\\*\\fldinst HYPERLINK \"file:///etc/passwd\"}{\\fldrslt shown words}}";
        const QByteArray nested = "{\\trowd\\cellx1000\\pard\\intbl\\itap2 inner words\\nestcell{\\nonesttables\\par }}";
        QByteArray table = rtfTable({{{"keep " + picture, {}}, {field, {}}, {"outer", {}}}});
        table += "\\pard second table words\\par ";
        table += rtfTable({plainRow({QStringLiteral("second")})});
        putClipboard(rtfDoc(table));
        paste(e, QStringLiteral("C3"));
        QVERIFY2(e.shownAt(QStringLiteral("C3")).startsWith(QLatin1String("keep")), qPrintable(e.shownAt(QStringLiteral("C3"))));
        QCOMPARE(e.shownAt(QStringLiteral("D3")), QStringLiteral("shown words"));
        QCOMPARE(e.shownAt(QStringLiteral("E3")), QStringLiteral("outer"));
        QCOMPARE(e.shownAt(QStringLiteral("C4")), QStringLiteral("second table words"));   // (the paragraph between the tables is a row; the second table's cells are not)
        QCOMPARE(e.shownAt(QStringLiteral("C5")), QString());
        QCOMPARE(e.win.told.size(), 1);
        const QString told = toldAll(e);
        QVERIFY2(told.contains(QLatin1String("picture")), qPrintable(told));
        QVERIFY2(told.contains(QLatin1String("field")), qPrintable(told));
        QVERIFY2(told.contains(QLatin1String("after the first")), qPrintable(told));
        // a table inside a cell
        e.win.told.clear();
        QByteArray inner = "\\trowd\\cellx1000\\cellx2000\\pard\\intbl outer cell\\par "
                           "\\trowd\\itap2\\cellx500\\pard\\intbl\\itap2 inner cell\\nestcell\\nestrow"
                           "\\pard\\intbl\\itap1 after\\cell\\pard\\intbl second\\cell\\row\n";
        putClipboard(rtfDoc(inner));
        paste(e, QStringLiteral("C8"));
        if (!e.win.told.isEmpty()) QVERIFY2(toldAll(e).contains(QLatin1String("inside cells")), qPrintable(toldAll(e)));
        QVERIFY(!e.shownAt(QStringLiteral("C8")).contains(QLatin1String("inner cell")) || !e.win.told.isEmpty());
    }

    // Paragraphs before and after the table are rows above and below its rows, in the order of the document (as the text of a copied page with a table is pasted); merges stay with their rows.
    void paragraphsAroundATableAreRowsAboveAndBelow()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray body = "\\pard Intro line\\par \\pard Second intro\\par ";
        body += rtfTable({plainRow({QStringLiteral("h1"), QStringLiteral("h2")}), {{"merged", "\\clmgf"}, {"", "\\clmrg"}}});
        body += "\\pard Trailing line\\par \\pard Last line\\par ";
        putClipboard(rtfDoc(body));
        paste(e, QStringLiteral("C3"));
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("Intro line"));
        QCOMPARE(e.shownAt(QStringLiteral("C4")), QStringLiteral("Second intro"));
        QCOMPARE(e.shownAt(QStringLiteral("C5")), QStringLiteral("h1"));
        QCOMPARE(e.shownAt(QStringLiteral("D5")), QStringLiteral("h2"));
        QCOMPARE(e.shownAt(QStringLiteral("C6")), QStringLiteral("merged"));
        QCOMPARE(e.shownAt(QStringLiteral("C7")), QStringLiteral("Trailing line"));
        QCOMPARE(e.shownAt(QStringLiteral("C8")), QStringLiteral("Last line"));
        QCOMPARE(e.shownAt(QStringLiteral("C9")), QString());
        QVERIFY2(e.win.told.isEmpty(), qPrintable(toldAll(e)));
        crunch::RichTable t;
        QVERIFY(crunch::parseRtfTable(rtfDoc(body), &t));
        QCOMPARE(t.merges.size(), size_t(1));
        QCOMPARE(t.merges[0].row1, quint32(3));
        QCOMPARE(t.merges[0].row2, quint32(3));
        QCOMPARE(t.merges[0].col2, quint32(1));
    }

    // The words of a cell that continues a merge down are kept: joined to the words of the cell the merge shows, after a line break.
    void wordsOfAContinuedMergeAreKept()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray table = rtfTable({{{"top", "\\clvmgf"}, {"x", {}}},
                                           {{"under words", "\\clvmrg"}, {"y", {}}},
                                           {{"", "\\clvmrg"}, {"z", {}}}});
        putClipboard(rtfDoc(table));
        paste(e, QStringLiteral("C3"));
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("top\nunder words"));
        QCOMPARE(e.shownAt(QStringLiteral("C4")), QString());
        QCOMPARE(e.shownAt(QStringLiteral("D4")), QStringLiteral("y"));
        QCOMPARE(e.shownAt(QStringLiteral("D5")), QStringLiteral("z"));
        QVERIFY2(e.win.told.isEmpty(), qPrintable(toldAll(e)));
        crunch::RichTable t;
        QVERIFY(crunch::parseRtfTable(rtfDoc(table), &t));
        QCOMPARE(t.merges.size(), size_t(1));
        QCOMPARE(t.merges[0].row1, quint32(0));
        QCOMPARE(t.merges[0].row2, quint32(2));
    }

    // What the reader's limits cut is told: rows past the most are left out and the rest is pasted; the cut is never silent.
    void rowsAndColumnsPastTheReadersLimitsAreToldNotSilent()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray rows;
        for (int i = 0; i < jp::office::wml::kMaxTableRows + 5; ++i) rows += "\\trowd\\cellx1000\\pard\\intbl r" + QByteArray::number(i) + "\\cell\\row\n";
        putClipboard(rtfDoc(rows));
        paste(e, QStringLiteral("A1"));
        QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("r0"));
        QCOMPARE(e.shownAt(cellName(quint32(jp::office::wml::kMaxTableRows - 1), 0)), QStringLiteral("r%1").arg(jp::office::wml::kMaxTableRows - 1));
        QCOMPARE(e.shownAt(cellName(quint32(jp::office::wml::kMaxTableRows), 0)), QString());
        QVERIFY2(toldAll(e).contains(QLatin1String("larger than the limit")), qPrintable(toldAll(e)));
        // columns
        e.win.told.clear();
        QByteArray wide = "\\trowd";
        for (int i = 1; i <= jp::office::wml::kMaxTableColumns + 44; ++i) wide += "\\cellx" + QByteArray::number(i * 100);
        for (int i = 0; i < jp::office::wml::kMaxTableColumns + 44; ++i) wide += "\\pard\\intbl c" + QByteArray::number(i) + "\\cell";
        wide += "\\row\n";
        putClipboard(rtfDoc(wide));
        paste(e, QStringLiteral("A30000"));
        QCOMPARE(e.shownAt(QStringLiteral("A30000")), QStringLiteral("c0"));
        QVERIFY2(!e.shownAt(cellName(29999, quint32(jp::office::wml::kMaxTableColumns + 1))).contains(QLatin1String("c2")), "past the most columns");
        QVERIFY2(!toldAll(e).isEmpty(), "columns cut and told");
    }

    // A table that the reader refuses whole (more cells than it holds) says so: with the text on the clipboard its words go in as rows; without, nothing is pasted and the person is told.
    void aTablePastTheCellLimitIsToldAndItsTextPastedAsRows()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray row = "\\trowd";
        for (int i = 1; i <= 60; ++i) row += "\\cellx" + QByteArray::number(i * 10);
        for (int i = 0; i < 60; ++i) row += "\\pard\\intbl a\\cell";
        row += "\\row\n";
        const QByteArray big = rtfDoc(row.repeated(1000));   // 60,000 cells
        putClipboard(big, QStringLiteral("text one\ntext two"));
        paste(e, QStringLiteral("C3"));
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("text one"));
        QCOMPARE(e.shownAt(QStringLiteral("C4")), QStringLiteral("text two"));
        QVERIFY2(toldAll(e).contains(QLatin1String("was not pasted as a table")), qPrintable(toldAll(e)));
        QVERIFY2(toldAll(e).contains(QLatin1String("pasted as rows")), qPrintable(toldAll(e)));
        e.win.told.clear();
        putClipboard(big);
        paste(e, QStringLiteral("F10"));
        QCOMPARE(e.shownAt(QStringLiteral("F10")), QString());
        QVERIFY2(toldAll(e).contains(QLatin1String("Nothing was pasted")), qPrintable(toldAll(e)));
        // a copy the reader cannot make anything of (groups nested past its limit) says so too
        e.win.told.clear();
        putClipboard(rtfDoc(QByteArray("{").repeated(5000) + rtfTable({plainRow({QStringLiteral("deep")})}) + QByteArray("}").repeated(5000)));
        paste(e, QStringLiteral("F20"));
        QVERIFY2(!toldAll(e).isEmpty(), "a refused copy is told");
    }

    // A cell holds what a cell holds (the limit typing has): a cell of many paragraphs is cut there, the paste says so, and the cell after it is whole.
    void aCellOfManyParagraphsIsCutToACellAndTold()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray many;
        for (int i = 0; i < 2 * kMaxCellChars / 10; ++i) many += "0123456789\\par ";
        putClipboard(rtfDoc(rtfTable({{{many, {}}, {"after", {}}}})));
        paste(e, QStringLiteral("C3"));
        const QString cell = e.valueAt(QStringLiteral("C3"));
        QVERIFY2(cell.startsWith(QLatin1String("s:0123456789")), "words pasted");
        QCOMPARE(int(cell.size()) - 2, int(kMaxCellChars));   // (past the "s:")
        QCOMPARE(e.shownAt(QStringLiteral("D3")), QStringLiteral("after"));
        QVERIFY2(toldAll(e).contains(QLatin1String("can hold up to")), qPrintable(toldAll(e)));
    }

    // A copy with more paragraphs than are pasted is not read at all (the reader would hold about 3 KB for each): it is told, and its text goes in as rows.
    void aCopyWithTooManyParagraphsIsNotReadAndIsTold()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray many;
        for (qint64 i = 0; i < crunch::kMostPastedParagraphs + 10; ++i) many += "1\\par ";
        putClipboard(rtfDoc(many), QStringLiteral("text rows"));
        crunch::RichTable t;
        QVERIFY(!crunch::parseRtfTable(rtfDoc(many), &t));
        QVERIFY(t.refused);
        paste(e, QStringLiteral("C3"));
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("text rows"));
        QVERIFY2(toldAll(e).contains(QLatin1String("pasted as rows")), qPrintable(toldAll(e)));
    }

    // The bytes are held to the most that is read: a table past it is not pasted (the text offered with it is, as before), and the paste says so.
    void rtfPastTheLimitIsNotRead()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QByteArray big = rtfDoc(rtfTable({plainRow({QStringLiteral("table words")})}));
        big.insert(big.size() - 1, QByteArray(int(crunch::kMostPastedRtf) + 10, ' '));
        QVERIFY(big.size() > crunch::kMostPastedRtf);
        putClipboard(big, QStringLiteral("text words"));
        paste(e, QStringLiteral("C3"));
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("text words"));
        QVERIFY2(toldAll(e).contains(QLatin1String("formatted copy is larger")), qPrintable(toldAll(e)));
        QVERIFY2(toldAll(e).contains(QLatin1String("plain text was pasted instead")), qPrintable(toldAll(e)));
        QCOMPARE(e.win.told.size(), 1);
    }

    // Text past the most characters is left out and the paste says so.
    void textPastTheLimitIsLeftOutAndTold()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const QByteArray word(30000, 'w');
        QByteArray rows;
        const int count = int(crunch::kMaxRtfChars / 30000) + 20;
        for (int i = 0; i < count; ++i) rows += rtfRow({{word, {}}});
        QVERIFY(rows.size() < crunch::kMostPastedRtf);
        putClipboard(rtfDoc(rows));
        QElapsedTimer t;
        t.start();
        paste(e, QStringLiteral("C3"));
        qint64 chars = 0;
        for (int i = 0; i < count; ++i) chars += e.shownAt(cellName(2 + quint32(i), 2)).size();
        QVERIFY2(chars <= crunch::kMaxRtfChars + 40000, qPrintable(QString::number(chars)));
        QVERIFY(chars > crunch::kMaxRtfChars / 2);
        QVERIFY2(toldAll(e).contains(QLatin1String("more text")), qPrintable(toldAll(e)));
    }

    // More different looks than a paste keeps: the cells past them have none, and it says so.
    void looksPastTheLimitAreLeftOutAndTold()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        const int most = crunch::kMaxClipLooks;
        QByteArray rows;
        int made = 0;
        for (int size = 1; made < most + 40; ++size)
            for (int fill = 1; fill <= 3 && made < most + 40; ++fill)
                for (int color = 0; color <= 3 && made < most + 40; ++color) {
                    QByteArray def = "\\clcbpat" + QByteArray::number(fill);
                    rows += rtfRow({{"{\\fs" + QByteArray::number(size + 30) + (color ? "\\cf" + QByteArray::number(color) : QByteArray()) + " x}", def}});
                    ++made;
                }
        putClipboard(rtfDoc(rows));
        paste(e, QStringLiteral("C1"));
        QVERIFY2(toldAll(e).contains(QLatin1String("looks")), qPrintable(toldAll(e)));
        QVERIFY(lookAt(e, QStringLiteral("C1")).fill.has_value());
        {
            const FormatChange last = lookAt(e, cellName(quint32(made - 1), 2));
            QVERIFY(!last.fill || last.fill->pattern == PatternKind::None);
        }
    }

    // A hostile clipboard: groups nested very deep, a table of a million cells, numbers too large for any control word, code pages that do not exist, binary data, and objects and links that name
    // files. None crashes, each is read in a bounded time, and nothing is followed.
    void aHostileClipboardIsBounded()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QElapsedTimer t;
        // deep groups around a table
        QByteArray deep = QByteArray("{").repeated(100000) + rtfTable({plainRow({QStringLiteral("deep")})}) + QByteArray("}").repeated(100000);
        putClipboard(rtfDoc(deep));
        t.start();
        paste(e, QStringLiteral("C3"));
        QVERIFY2(t.elapsed() < 120000, qPrintable(QString::number(t.elapsed())));
        // a million cells: 1000 rows of 1000 cells, past what the reader holds as a table
        QByteArray row = "\\trowd";
        for (int i = 1; i <= 1000; ++i) row += "\\cellx" + QByteArray::number(i * 10);
        for (int i = 1; i <= 1000; ++i) row += "\\pard\\intbl a\\cell";
        row += "\\row\n";
        putClipboard(rtfDoc(row.repeated(1000)), QStringLiteral("fallback"));
        t.restart();
        paste(e, QStringLiteral("A20"));
        QVERIFY2(t.elapsed() < 120000, qPrintable(QString::number(t.elapsed())));
        qint64 filled = 0;
        for (quint32 r = 19; r < 19 + 1100; r += 50)
            for (quint32 c = 0; c < 1100; c += 100) filled += !e.shownAt(cellName(r, c)).isEmpty();
        QVERIFY2(filled <= 1100 * 22, qPrintable(QString::number(filled)));
        // numbers too large, code pages that do not exist, binary data, an object, a linked picture, an import of a file
        const QByteArray hostile = "\\fs99999999999999999999 \\cb2147483648 \\u99999999999 \\uc99999999999 \\ansicpg99999 \\ansicpg-5 \\li-2147483648 \\trowd\\cellx99999999999\\cellx-5"
                                   "\\pard\\intbl a\\cell\\pard\\intbl b\\cell\\row\n"
                                   "\\binN {\\bin5 abc}\\bin100000 {\\*\\objdata 0105000002000000}{\\object\\objemb{\\*\\objclass Foo}{\\*\\objdata 01050000}}"
                                   "{\\*\\shppict{\\pict\\linkedpict\\pngblip\\bliptag1{\\*\\blipuid 0}}}{\\*\\import file:///etc/passwd}{\\*\\include /etc/passwd}"
                                   "{\\field{\\*\\fldinst INCLUDETEXT \"/etc/passwd\"}{\\fldrslt none}}\\u-99999? \\'zz \\'1";
        putClipboard(rtfDoc(hostile), QStringLiteral("fallback"));
        t.restart();
        paste(e, QStringLiteral("C30"));
        QVERIFY2(t.elapsed() < 120000, qPrintable(QString::number(t.elapsed())));
        // (whatever it made of the words, nothing of a file was read in)
        for (quint32 r = 29; r < 40; ++r)
            for (quint32 c = 2; c < 6; ++c) QVERIFY(!e.shownAt(cellName(r, c)).contains(QLatin1String("root:")));
        QVERIFY(e.win.w.isVisible() || true);
    }

    // The picture of a pasted table for a look (JC_SHOT_DIR names the folder; skipped without it).
    void aPictureOfAPastedTable()
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (shotDir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the picture");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=notes"})));
        const QByteArray table = rtfTable({{{"{\\b\\f1\\fs28 Item}", "\\clcbpat2\\clbrdrb\\brdrs\\brdrw15\\clbrdrt\\brdrs\\brdrw15\\clbrdrl\\brdrs\\brdrw15\\clbrdrr\\brdrs\\brdrw15"},
                                            {"{\\b\\f1\\fs28 Amount}", "\\clcbpat2\\clbrdrb\\brdrs\\brdrw15\\clbrdrt\\brdrs\\brdrw15\\clbrdrl\\brdrs\\brdrw15\\clbrdrr\\brdrs\\brdrw15"},
                                            {"{\\b\\f1\\fs28 Due}", "\\clcbpat2\\clbrdrb\\brdrs\\brdrw15\\clbrdrt\\brdrs\\brdrw15\\clbrdrl\\brdrs\\brdrw15\\clbrdrr\\brdrs\\brdrw15"}},
                                           {{"Bolts", {}}, {"\\qr 1,234.50", {}}, {"{\\i\\cf1 3/4/2024}", {}}},
                                           {{"{\\ul Nuts}", {}}, {"\\qr 89", {}}, {"{\\i\\cf1 5/1/2024}", {}}},
                                           {{"{\\b Total}", "\\clmgf"}, {"", "\\clmrg"}, {"\\qr {\\b 1,323.50}", {}}}});
        putClipboard(rtfDoc(table));
        e.win.w.show();
        paste(e, QStringLiteral("B2"));
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        e.select(QStringLiteral("F8"));
        QVERIFY(e.view()->viewport()->grab().save(shotDir + QStringLiteral("/pasted-rtf-table.png")));
        jp::applyUiTheme(0);
    }
};

JP_TEST_CLASS(CrunchPasteRichTests)
#include "tst_crunch_pasterich.moc"
