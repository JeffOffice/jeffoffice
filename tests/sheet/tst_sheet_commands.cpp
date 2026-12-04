// Tests of the worksheet commands a hosted session offers by id (libs/shell/sheetedit/sheetcommands.h): every command of the first group is run through its action on a hosted in-thread
// session with a prepared selection, and what it must make is written here as a literal (the oracle is not a call into the code under test); one Undo puts the sheet back as it was; and the
// enabled and checked states of the actions follow the session and the selection. The workbook is made here from text.
#include "sheethelpers.h"
#include "../localepin.h"

#include "core/fonts.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"
#include "sheetedit/loader.h"
#include "sheetedit/sheetcommands.h"
#include "sheetedit/sheetpane.h"

#include <QAction>
#include <QCoreApplication>
#include <QSignalSpy>
#include <QTest>
#include <QUndoStack>

#include <functional>
#include <memory>

using namespace jp;
using jp::crunch::SheetCommands;
using jp::crunch::SheetPane;
using namespace jp::office::sheet;

namespace {

// Eight rows of numbers: A is the row, B twice it, C ten times it; D1 holds a long text so that Fit has something to hold; E and F are empty.
QByteArray eightRows()
{
    QString rows;
    for (int r = 1; r <= 8; ++r) {
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><v>%2</v></c><c r=\"C%1\"><v>%3</v></c>").arg(r).arg(r * 2).arg(r * 10);
        if (r == 1) rows += QStringLiteral("<c r=\"D1\" t=\"inlineStr\"><is><t>a text that is much longer than the usual width of a column of the sheet</t></is></c>");
        rows += QStringLiteral("</row>");
    }
    const QString lists = QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font></fonts>"
                                         "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    const QByteArray styles = sheettest::stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"), lists);
    return sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), QString(), styles);
}

// A host: a pane with the workbook open in the in-thread way, and its commands.
struct Host {
    SheetPane pane;
    SheetCommands *commands = nullptr;
    bool open(const QByteArray &bytes)
    {
        if (!pane.openBytes(bytes, true)) return false;
        pane.resize(900, 500);
        commands = pane.controller()->commands();
        return true;
    }
    QAction *act(const char *id) { return commands->action(QString::fromLatin1(id)); }
    void trigger(const char *id)
    {
        QAction *a = act(id);
        QVERIFY2(a, id);
        a->trigger();
    }
    // The selection: cells ("B2:C3"), whole rows ("r3:4", from 1), or whole columns ("cB:C").
    void select(const QString &spec)
    {
        grid::GridView *v = pane.view();
        if (spec.startsWith(QLatin1Char('r'))) {
            const QStringList n = spec.mid(1).split(QLatin1Char(':'));
            v->selectRows(n[0].toInt() - 1, n.last().toInt() - 1);
        } else if (spec.startsWith(QLatin1Char('c'))) {
            const QStringList n = spec.mid(1).split(QLatin1Char(':'));
            quint32 r = 0, c1 = 0, c2 = 0;
            parseCellRef(n[0] + QLatin1Char('1'), &r, &c1);
            parseCellRef(n.last() + QLatin1Char('1'), &r, &c2);
            v->selectColumns(c1, c2);
        } else {
            const QStringList n = spec.split(QLatin1Char(':'));
            quint32 r1 = 0, c1 = 0, r2 = 0, c2 = 0;
            parseCellRef(n[0], &r1, &c1);
            parseCellRef(n.last(), &r2, &c2);
            v->selectRange(r1, c1, r2, c2);
            v->setSelection([&] {
                grid::Selection s = v->selection();
                s.activeRow = r1;
                s.activeCol = c1;
                return s;
            }());
        }
    }
    // The event loop turned a counted number of times (what a command made is shown in the turns after it, as in a window).
    static void turns()
    {
        for (int i = 0; i < 20; ++i) QCoreApplication::processEvents();
    }
    QString text(const QString &ref)
    {
        quint32 r = 0, c = 0;
        parseCellRef(ref, &r, &c);
        const std::optional<grid::Cell> cell = pane.view()->sheet().cellAt(r, c);
        return cell ? pane.view()->sheet().textOf(r, c, *cell) : QString();
    }
    // The format of a cell as the workbook has it now.
    CellFormat formatOf(const QString &ref)
    {
        quint32 r = 0, c = 0;
        parseCellRef(ref, &r, &c);
        const grid::GridSheet &gs = pane.view()->sheet();
        const Styles &st = pane.controller()->loaded()->book->styles();
        const quint32 xf = gs.styleOf(r, c, gs.cellAt(r, c));
        return xf < quint32(st.formats.size()) ? st.formats[int(xf)] : CellFormat();
    }
    const FontSpec &fontOf(const QString &ref) { return pane.controller()->loaded()->book->styles().font(formatOf(ref).font); }
    BorderSpec borderOf(const QString &ref) { return pane.controller()->loaded()->book->styles().border(formatOf(ref).border); }
    bool merged(const QString &ref)
    {
        quint32 r = 0, c = 0;
        parseCellRef(ref, &r, &c);
        return pane.view()->sheet().layout().merges.count() > 0 && pane.view()->sheet().layout().merges.at(r, c) >= 0;
    }
    // One letter for the line a border side has: - none, t thin, T thick, d double, o other.
    static QChar lineLetter(const BorderSide &s)
    {
        switch (s.style) {
        case BorderStyle::None: return QLatin1Char('-');
        case BorderStyle::Thin: return QLatin1Char('t');
        case BorderStyle::Thick: return QLatin1Char('T');
        case BorderStyle::Double: return QLatin1Char('d');
        default: return QLatin1Char('o');
        }
    }
    // The lines drawn on a block of cells whose corners are `first` and `last` (two rows and two columns of cells), whichever cell of the pair holds a line: top, bottom, left, right, between the
    // rows, between the columns.
    QString lines(const QString &first, const QString &second, const QString &third, const QString &last, const QString &above, const QString &below, const QString &leftOf, const QString &rightOf)
    {
        auto either = [&](const BorderSide &a, const BorderSide &b) { return a.style != BorderStyle::None ? lineLetter(a) : lineLetter(b); };
        QString s;
        s += either(borderOf(first).top, borderOf(above).bottom);
        s += either(borderOf(last).bottom, borderOf(below).top);
        s += either(borderOf(first).left, borderOf(leftOf).right);
        s += either(borderOf(last).right, borderOf(rightOf).left);
        s += either(borderOf(first).bottom, borderOf(third).top);
        s += either(borderOf(first).right, borderOf(second).left);
        return s;
    }
    QString blockLines() { return lines(QStringLiteral("B2"), QStringLiteral("C2"), QStringLiteral("B3"), QStringLiteral("C3"), QStringLiteral("B1"), QStringLiteral("C4"), QStringLiteral("A2"), QStringLiteral("D3")); }
    double columnWidth(int col) { return pane.view()->sheet().layout().cols.size(col); }
    bool rowHidden(int row) { return pane.view()->sheet().layout().rows.isHidden(row); }
    bool columnHidden(int col) { return pane.view()->sheet().layout().cols.isHidden(col); }
    int sheets()
    {
        int n = 0;
        for (const auto &s : pane.controller()->loaded()->book->info().sheets) n += s.deleted ? 0 : 1;
        return n;
    }
    // Everything the commands of this test can change, in one string: the texts, the formats, the merges, the hidden and the widths.
    QString signature()
    {
        turns();
        QString s;
        for (int r = 1; r <= 9; ++r)
            for (int c = 0; c < 6; ++c) {
                const QString ref = columnName(quint32(c)) + QString::number(r);
                const CellFormat f = formatOf(ref);
                const FontSpec &font = fontOf(ref);
                s += QStringLiteral("%1=%2|%3%4%5%6|%7%8%9|%10|%11|").arg(ref, text(ref)).arg(font.bold).arg(font.italic).arg(int(font.underline)).arg(font.strike).arg(int(f.horizontal)).arg(int(f.vertical)).arg(f.wrap).arg(f.indent).arg(f.rotation);
                const BorderSpec b = borderOf(ref);
                s += QStringLiteral("%1%2%3%4|%5|").arg(lineLetter(b.left), lineLetter(b.top), lineLetter(b.right), lineLetter(b.bottom)).arg(merged(ref));
                s += session()->formatCodeOf(0, quint32(r - 1), quint32(c)) + QLatin1Char(';');
            }
        for (int r = 0; r < 10; ++r) s += rowHidden(r) ? QLatin1Char('h') : QLatin1Char('v');
        for (int c = 0; c < 8; ++c) s += columnHidden(c) ? QLatin1Char('h') : QLatin1Char('v');
        for (int c = 0; c < 8; ++c) s += QString::number(columnWidth(c), 'f', 1) + QLatin1Char(',');
        s += QString::number(sheets());
        return s;
    }
    crunch::EditSession *session() { return pane.session(); }
};

// What a row expects, from a literal or a string.
struct Expect {
    QString text;
    Expect(const char *literal) : text(QString::fromUtf8(literal)) {}
    Expect(const QString &string) : text(string) {}
};

// One command of the table: what is selected, what is done first (through other commands), the id, and what the sheet must show after it, as a literal.
struct Row {
    const char *id;
    const char *selection;
    std::vector<std::pair<const char *, const char *>> prepare;   // (selection, id) pairs run first
    std::function<QString(Host &)> probe;
    QString expect;
};

QString boldOf(Host &h, const char *ref) { return QString::number(h.fontOf(QString::fromLatin1(ref)).bold); }

std::vector<Row> rows()
{
    std::vector<Row> t;
    auto fmt = [&](const char *id, const char *sel, std::function<QString(Host &)> probe, const Expect &expect, std::vector<std::pair<const char *, const char *>> prepare = {}) { t.push_back({id, sel, prepare, probe, expect.text}); };
    // lines and sizes
    fmt("cells.insert.rows", "r3:3", [](Host &h) { return h.text(QStringLiteral("A3")) + QLatin1Char('/') + h.text(QStringLiteral("A4")); }, "/3");
    fmt("cells.insert.columns", "cB:B", [](Host &h) { return h.text(QStringLiteral("B2")) + QLatin1Char('/') + h.text(QStringLiteral("C2")); }, "/4");
    fmt("cells.delete.rows", "r2:2", [](Host &h) { return h.text(QStringLiteral("A2")) + QLatin1Char('/') + h.text(QStringLiteral("A8")); }, "3/");
    fmt("cells.delete.columns", "cB:B", [](Host &h) { return h.text(QStringLiteral("B2")) + QLatin1Char('/') + h.text(QStringLiteral("C2")); }, "20/");
    fmt("format.fitColumn", "D1:D1", [](Host &h) { return h.columnWidth(3) > 150 ? QStringLiteral("wide") : QStringLiteral("narrow"); }, "wide");
    fmt("format.fitRow", "A1:A1", [](Host &h) { return h.pane.view()->sheet().layout().rows.size(0) > h.pane.view()->sheet().layout().rows.size(7) ? QStringLiteral("taller") : QStringLiteral("same"); }, "taller",
        {{"A1:A1", "fmt.growFont"}, {"A1:A1", "fmt.growFont"}, {"A1:A1", "fmt.growFont"}, {"A1:A1", "fmt.growFont"}});
    fmt("format.hideRows", "r2:3", [](Host &h) { return QStringLiteral("%1%2%3%4").arg(h.rowHidden(0)).arg(h.rowHidden(1)).arg(h.rowHidden(2)).arg(h.rowHidden(3)); }, "0110");
    fmt("format.hideColumns", "cB:C", [](Host &h) { return QStringLiteral("%1%2%3%4").arg(h.columnHidden(0)).arg(h.columnHidden(1)).arg(h.columnHidden(2)).arg(h.columnHidden(3)); }, "0110");
    fmt("format.unhideRows", "r1:4", [](Host &h) { return QStringLiteral("%1%2%3").arg(h.rowHidden(1)).arg(h.rowHidden(2)).arg(h.rowHidden(3)); }, "000", {{"r2:3", "format.hideRows"}});
    fmt("format.unhideColumns", "cA:D", [](Host &h) { return QStringLiteral("%1%2%3").arg(h.columnHidden(1)).arg(h.columnHidden(2)).arg(h.columnHidden(3)); }, "000", {{"cB:C", "format.hideColumns"}});
    // fill
    fmt("fill.down", "A2:A4", [](Host &h) { return h.text(QStringLiteral("A2")) + h.text(QStringLiteral("A3")) + h.text(QStringLiteral("A4")); }, "222");
    fmt("fill.right", "A2:C2", [](Host &h) { return h.text(QStringLiteral("A2")) + h.text(QStringLiteral("B2")) + h.text(QStringLiteral("C2")); }, "222");
    fmt("fill.up", "A2:A4", [](Host &h) { return h.text(QStringLiteral("A2")) + h.text(QStringLiteral("A3")) + h.text(QStringLiteral("A4")); }, "444");
    fmt("fill.left", "A2:C2", [](Host &h) { return h.text(QStringLiteral("A2")) + h.text(QStringLiteral("B2")) + h.text(QStringLiteral("C2")); }, "202020");
    fmt("edit.fill", "A2:A4", [](Host &h) { return h.text(QStringLiteral("A2")) + h.text(QStringLiteral("A3")) + h.text(QStringLiteral("A4")); }, "222");
    // clear
    fmt("edit.clear.all", "B2:B3", [](Host &h) { return h.text(QStringLiteral("B2")) + QLatin1Char('/') + h.text(QStringLiteral("B3")) + QLatin1Char('/') + boldOf(h, "B2"); }, "//0", {{"B2:B2", "fmt.bold"}});
    fmt("edit.clear.formats", "B2:B2", [](Host &h) { return h.text(QStringLiteral("B2")) + QLatin1Char('/') + boldOf(h, "B2"); }, "4/0", {{"B2:B2", "fmt.bold"}});
    fmt("edit.clear.contents", "B2:B3", [](Host &h) { return h.text(QStringLiteral("B2")) + QLatin1Char('/') + h.text(QStringLiteral("B3")) + QLatin1Char('/') + boldOf(h, "B2"); }, "//1", {{"B2:B2", "fmt.bold"}});
    fmt("edit.clear", "B2:B3", [](Host &h) { return h.text(QStringLiteral("B2")) + QLatin1Char('/') + h.text(QStringLiteral("B3")); }, "/");
    // the font
    fmt("fmt.bold", "B2:C3", [](Host &h) { return boldOf(h, "B2") + boldOf(h, "C3"); }, "11");
    fmt("fmt.italic", "B2:C3", [](Host &h) { return QString::number(h.fontOf(QStringLiteral("B2")).italic) + QString::number(h.fontOf(QStringLiteral("C3")).italic); }, "11");
    fmt("fmt.underline", "B2:B2", [](Host &h) { return QString::number(int(h.fontOf(QStringLiteral("B2")).underline)); }, "1");
    fmt("fmt.underline.single", "B2:B2", [](Host &h) { return QString::number(int(h.fontOf(QStringLiteral("B2")).underline)); }, "1");
    fmt("fmt.underline.double", "B2:B2", [](Host &h) { return QString::number(int(h.fontOf(QStringLiteral("B2")).underline)); }, "2");
    fmt("fmt.strike", "B2:B2", [](Host &h) { return QString::number(h.fontOf(QStringLiteral("B2")).strike); }, "1");
    fmt("fmt.growFont", "B2:B2", [](Host &h) { return QString::number(h.fontOf(QStringLiteral("B2")).size); }, "12");
    fmt("fmt.shrinkFont", "B2:B2", [](Host &h) { return QString::number(h.fontOf(QStringLiteral("B2")).size); }, "10");
    // alignment
    auto horizontal = [](Host &h) { return QString::number(int(h.formatOf(QStringLiteral("B2")).horizontal)); };
    auto vertical = [](Host &h) { return QString::number(int(h.formatOf(QStringLiteral("B2")).vertical)); };
    fmt("fmt.alignLeft", "B2:B2", horizontal, QString::number(int(HAlign::Left)));
    fmt("fmt.alignCenter", "B2:B2", horizontal, QString::number(int(HAlign::Center)));
    fmt("fmt.alignRight", "B2:B2", horizontal, QString::number(int(HAlign::Right)));
    fmt("fmt.alignTop", "B2:B2", vertical, QString::number(int(VAlign::Top)));
    fmt("fmt.alignMiddle", "B2:B2", vertical, QString::number(int(VAlign::Center)));
    fmt("fmt.alignBottom", "B2:B2", vertical, QString::number(int(VAlign::Bottom)), {{"B2:B2", "fmt.alignTop"}});
    fmt("fmt.wrap", "B2:B2", [](Host &h) { return QString::number(h.formatOf(QStringLiteral("B2")).wrap); }, "1");
    auto indent = [](Host &h) { return QString::number(h.formatOf(QStringLiteral("B2")).indent) + QLatin1Char('/') + QString::number(int(h.formatOf(QStringLiteral("B2")).horizontal)); };
    fmt("fmt.indentInc", "B2:B2", indent, QStringLiteral("1/") + QString::number(int(HAlign::Left)));
    fmt("fmt.indentDec", "B2:B2", indent, QStringLiteral("0/") + QString::number(int(HAlign::General)), {{"B2:B2", "fmt.indentInc"}});
    // merges (on empty cells, so that nothing is lost)
    auto merges = [](Host &h) { return QStringLiteral("%1%2%3%4").arg(h.merged(QStringLiteral("E2"))).arg(h.merged(QStringLiteral("F2"))).arg(h.merged(QStringLiteral("E3"))).arg(h.merged(QStringLiteral("F3"))); };
    fmt("fmt.merge", "E2:F3", merges, "1111");
    fmt("fmt.merge.center", "E2:F3", merges, "1111");
    fmt("fmt.merge.cells", "E2:F3", merges, "1111");
    fmt("fmt.merge.across", "E2:F3", [](Host &h) { return QStringLiteral("%1%2").arg(h.merged(QStringLiteral("E2"))).arg(h.merged(QStringLiteral("F3"))); }, "11");
    fmt("fmt.merge.unmerge", "E2:F3", merges, "0000", {{"E2:F3", "fmt.merge.cells"}});
    // orientation
    auto rotation = [](Host &h) { return QString::number(h.formatOf(QStringLiteral("B2")).rotation); };
    fmt("fmt.turn.none", "B2:B2", rotation, "0", {{"B2:B2", "fmt.turn.up"}});
    fmt("fmt.turn.ccw", "B2:B2", rotation, "45");
    fmt("fmt.turn.cw", "B2:B2", rotation, "135");
    fmt("fmt.turn.vertical", "B2:B2", rotation, "255");
    fmt("fmt.turn.up", "B2:B2", rotation, "90");
    fmt("fmt.turn.down", "B2:B2", rotation, "180");
    // numbers
    auto code = [](Host &h) { return h.session()->formatCodeOf(0, 1, 1); };
    fmt("fmt.numberGeneral", "B2:B2", code, "General", {{"B2:B2", "fmt.percent"}});
    fmt("fmt.percent", "B2:B2", code, "0%");
    fmt("fmt.currency", "B2:B2", [](Host &h) { const QString c = h.session()->formatCodeOf(0, 1, 1); return QStringLiteral("%1%2").arg(c.contains(QLatin1Char('$'))).arg(c.contains(QStringLiteral("0.00"))); }, "11");
    fmt("fmt.comma", "B2:B2", [](Host &h) { const QString c = h.session()->formatCodeOf(0, 1, 1); return QStringLiteral("%1%2").arg(c.contains(QLatin1Char('$'))).arg(c.contains(QStringLiteral("0.00"))); }, "01");
    fmt("fmt.accounting.usd", "B2:B2", [](Host &h) { const QString c = h.session()->formatCodeOf(0, 1, 1); return QStringLiteral("%1%2").arg(c.contains(QLatin1Char('$'))).arg(c.contains(QStringLiteral("0.00"))); }, "11");
    fmt("fmt.accounting.gbp", "B2:B2", [](Host &h) { return QString::number(h.session()->formatCodeOf(0, 1, 1).contains(QChar(0x00a3))); }, "1");
    fmt("fmt.accounting.eur", "B2:B2", [](Host &h) { return QString::number(h.session()->formatCodeOf(0, 1, 1).contains(QChar(0x20ac))); }, "1");
    fmt("fmt.accounting.jpy", "B2:B2", [](Host &h) { const QString c = h.session()->formatCodeOf(0, 1, 1); return QStringLiteral("%1%2").arg(c.contains(QChar(0x00a5))).arg(c.contains(QStringLiteral("0.00"))); }, "10");
    fmt("fmt.accounting.cny", "B2:B2", [](Host &h) { const QString c = h.session()->formatCodeOf(0, 1, 1); return QStringLiteral("%1%2").arg(c.contains(QChar(0x00a5))).arg(c.contains(QStringLiteral("0.00"))); }, "11");
    fmt("fmt.accounting.chf", "B2:B2", [](Host &h) { return QString::number(h.session()->formatCodeOf(0, 1, 1).contains(QStringLiteral("Fr."))); }, "1");
    fmt("fmt.decimalInc", "B2:B2", code, "0.0");
    fmt("fmt.decimalDec", "B2:B2", code, "0.0", {{"B2:B2", "fmt.decimalInc"}, {"B2:B2", "fmt.decimalInc"}});
    // borders, on B2:C3: top, bottom, left, right, between the rows, between the columns
    auto border = [](const char *id, const char *expect) { return std::make_pair(id, expect); };
    for (const auto &b : {border("fmt.border.bottom", "-t----"), border("fmt.border.top", "t-----"), border("fmt.border.left", "--t---"), border("fmt.border.right", "---t--"), border("fmt.border.none", "------"),
                          border("fmt.border.all", "tttttt"), border("fmt.border.outside", "tttt--"), border("fmt.border.thickOutside", "TTTT--"), border("fmt.border.bottomDouble", "-d----"),
                          border("fmt.border.thickBottom", "-T----"), border("fmt.border.topBottom", "tt----"), border("fmt.border.topThickBottom", "tT----"), border("fmt.border.topDoubleBottom", "td----"),
                          border("fmt.border.insideH", "----t-"), border("fmt.border.insideV", "-----t"), border("fmt.border.inside", "----tt"), border("fmt.borders", "-t----")})
        fmt(b.first, "B2:C3", [](Host &h) { return h.blockLines(); }, b.second, std::string(b.first) == "fmt.border.none" ? std::vector<std::pair<const char *, const char *>>{{"B2:C3", "fmt.border.all"}} : std::vector<std::pair<const char *, const char *>>{});
    // sheets
    fmt("sheet.insert", "A1:A1", [](Host &h) { return QString::number(h.sheets()); }, "2");
    fmt("sheet.insertEnd", "A1:A1", [](Host &h) { return QString::number(h.sheets()); }, "2");
    return t;
}

} // namespace

class SheetCommandsTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // The ids offered, and that a command of a dialog, a pane, or the window itself is not among them.
    void theFirstGroupIsOfferedByIdAndTheRestIsNot()
    {
        PinnedLocale locale;
        Host h;
        QVERIFY(h.open(eightRows()));
        const QStringList ids = h.commands->ids();
        QVERIFY2(ids.size() >= 80, qPrintable(QString::number(ids.size())));
        for (const char *id : {"format.cells", "fmt.painter", "sort.custom", "pivot.refresh", "file.print", "view.zoom", "paste.special", "nonsense"}) {
            QVERIFY2(!h.commands->has(QString::fromLatin1(id)), id);
            QVERIFY2(h.commands->action(QString::fromLatin1(id)) == nullptr, id);
        }
        // every id has the words, the icon name (or none), and the key of JeffCrunch's own
        for (const QString &id : ids) {
            const SheetCommands::Spec s = h.commands->spec(id);
            QCOMPARE(s.id, id);
            QVERIFY2(!s.text.isEmpty(), qPrintable(id));
        }
        QCOMPARE(h.commands->spec(QStringLiteral("fmt.bold")).text, QStringLiteral("Bold"));
        QCOMPARE(h.commands->spec(QStringLiteral("fmt.bold")).key.toString(QKeySequence::PortableText), QKeySequence(Qt::CTRL | Qt::Key_B).toString(QKeySequence::PortableText));
        QCOMPARE(h.commands->spec(QStringLiteral("fmt.bold")).icon, QStringLiteral("bold"));
        QVERIFY(h.commands->spec(QStringLiteral("fmt.bold")).checkable);
    }

    // Each command of the table through its action: what it makes, and one Undo puts the sheet back.
    void everyCommandThroughItsActionDoesWhatItMustAndOneUndoRestores()
    {
        PinnedLocale locale;
        const std::vector<Row> table = rows();
        QStringList covered;
        for (const Row &row : table) {
            Host h;
            QVERIFY(h.open(eightRows()));
            for (const auto &p : row.prepare) {
                h.select(QString::fromLatin1(p.first));
                h.trigger(p.second);
            }
            h.select(QString::fromLatin1(row.selection));
            const QString before = h.signature();
            const int steps = h.session()->undoStack()->count();
            h.trigger(row.id);
            QCOMPARE_NE(h.session()->undoStack()->count(), steps);   // (it was a step)
            Host::turns();
            QCOMPARE(row.probe(h), row.expect);
            if (QTest::currentTestFailed()) QFAIL(row.id);
            h.session()->undoStack()->undo();
            const QString after = h.signature();
            QVERIFY2(after == before, row.id);
            if (QTest::currentTestFailed()) QFAIL(row.id);
            covered << QString::fromLatin1(row.id);
        }
        // Undo, Redo, and Select All have their own checks below; every other id of the table is here
        QStringList missing;
        Host h;
        QVERIFY(h.open(eightRows()));
        for (const QString &id : h.commands->ids())
            if (!covered.contains(id) && id != QLatin1String("edit.undo") && id != QLatin1String("edit.redo") && id != QLatin1String("edit.selectAll")) missing << id;
        QVERIFY2(missing.isEmpty(), qPrintable(missing.join(QLatin1Char(' '))));
    }

    // "Fails when off", run: the same table with every action turned off (a disabled action does nothing when triggered) must fail every row, so that no row passes by what the sheet already held.
    void everyRowFailsWhenItsCommandIsOff()
    {
        PinnedLocale locale;
        const std::vector<Row> table = rows();
        QStringList passedOff;
        int families = 0;
        QSet<QString> seen;
        for (const Row &row : table) {
            Host h;
            QVERIFY(h.open(eightRows()));
            for (const auto &p : row.prepare) {
                h.select(QString::fromLatin1(p.first));
                h.trigger(p.second);
            }
            h.select(QString::fromLatin1(row.selection));
            QAction *a = h.act(row.id);
            QVERIFY2(a, row.id);
            const int steps = h.session()->undoStack()->count();
            a->setEnabled(false);
            a->trigger();
            QCOMPARE(h.session()->undoStack()->count(), steps);
            if (row.probe(h) == row.expect) passedOff << QString::fromLatin1(row.id);
            seen.insert(QString::fromLatin1(row.id).section(QLatin1Char('.'), 0, 0));
        }
        families = int(seen.size());
        QVERIFY2(passedOff.isEmpty(), qPrintable(passedOff.join(QLatin1Char(' '))));
        QVERIFY(table.size() >= 75);
        QVERIFY(families >= 4);   // (cells, format, fill, edit, fmt, sheet)
    }

    void undoRedoAndSelectAll()
    {
        Host h;
        QVERIFY(h.open(eightRows()));
        h.select(QStringLiteral("B2:B2"));
        QVERIFY(!h.act("edit.undo")->isEnabled());
        h.trigger("fmt.bold");
        QCOMPARE(boldOf(h, "B2"), QStringLiteral("1"));
        QVERIFY(h.act("edit.undo")->isEnabled());
        QVERIFY(!h.act("edit.redo")->isEnabled());
        h.trigger("edit.undo");
        QCOMPARE(boldOf(h, "B2"), QStringLiteral("0"));
        QVERIFY(h.act("edit.redo")->isEnabled());
        h.trigger("edit.redo");
        QCOMPARE(boldOf(h, "B2"), QStringLiteral("1"));
        h.trigger("edit.selectAll");
        QVERIFY(h.pane.view()->selection().whole == grid::Selection::Whole::All);
    }

    // Enabled and checked states follow the session and the selection.
    void statesFollowTheSessionAndTheSelection()
    {
        {
            SheetPane none;   // (no workbook: nothing to change)
            QAction *a = none.controller()->commands()->action(QStringLiteral("fmt.bold"));
            QVERIFY(a);
            QVERIFY(!a->isEnabled());
        }
        Host h;
        QVERIFY(h.open(eightRows()));
        QAction *bold = h.act("fmt.bold");
        QAction *wrap = h.act("fmt.wrap");
        QAction *merge = h.act("fmt.merge");
        QVERIFY(bold->isCheckable() && bold->isEnabled());
        h.select(QStringLiteral("B2:B2"));
        QVERIFY(!bold->isChecked());
        h.trigger("fmt.bold");
        QVERIFY(bold->isChecked());   // (bold shows checked on a bold cell)
        h.select(QStringLiteral("C3:C3"));
        QVERIFY(!bold->isChecked());
        h.select(QStringLiteral("B2:B2"));
        QVERIFY(bold->isChecked());
        h.select(QStringLiteral("B2:B2"));
        QVERIFY(!wrap->isChecked());
        h.trigger("fmt.wrap");
        QVERIFY(wrap->isChecked());
        h.select(QStringLiteral("E2:F3"));
        QVERIFY(!merge->isChecked());
        h.trigger("fmt.merge");
        QVERIFY(merge->isChecked());
        h.trigger("fmt.merge");   // (the button turns off what it did)
        QVERIFY(!merge->isChecked());
        QVERIFY(!h.merged(QStringLiteral("E2")));
        // a session that cannot be changed turns every action off
        h.pane.setSession(nullptr);
        h.commands->refresh();
        QVERIFY(!bold->isEnabled());
    }

    // A command that would make more cells than a hosted session may hold is refused in words, once, and no step is made.
    void aCommandPastTheCellCapIsRefusedOnce()
    {
        QString rows;
        const int cells = int(jp::crunch::kInThreadMaxCells);
        for (int i = 0; i < cells; i += 20) {
            rows += QStringLiteral("<row r=\"%1\">").arg(i / 20 + 1);
            for (int c = 0; c < 20 && i + c < cells; ++c) rows += QStringLiteral("<c r=\"%1%2\"><v>%3</v></c>").arg(columnName(quint32(c))).arg(i / 20 + 1).arg(i + c);
            rows += QStringLiteral("</row>");
        }
        Host h;
        QVERIFY(h.open(sheettest::buildXlsx({sheettest::worksheet(rows)})));
        QSignalSpy refused(h.pane.controller(), &jp::crunch::SheetController::refused);
        h.select(QStringLiteral("T1:V1"));
        const int steps = h.session()->undoStack()->count();
        const crunch::EditSession::Outcome o = h.commands->run(QStringLiteral("fill.right"));
        QVERIFY(!o.ok);
        QCOMPARE(refused.count(), 1);
        QVERIFY(!refused.first().at(1).toString().isEmpty());
        QCOMPARE(h.session()->undoStack()->count(), steps);
        QCOMPARE(h.text(QStringLiteral("U1")), QString());
    }
};

JP_TEST_CLASS(SheetCommandsTests)
#include "tst_sheet_commands.moc"
