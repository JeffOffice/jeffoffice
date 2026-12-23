// Tests of the outline of rows and columns: which groups there are, what collapsing, expanding, showing a level, grouping, and ungrouping change, how the session makes those changes (one step
// each, saved with the levels the file says the outline goes to), and the buttons in the margins. Every workbook is built here.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/outlinegutter.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "sheetedit/outline.h"
#include "editwindow.h"
#include "findbooks.h"
#include "grid/gridview.h"
#include "io/zip.h"
#include "office/package.h"
#include "savedok.h"
#include "testrunner.h"

#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QtTest>

using namespace jp;
using namespace crunchtest;
using jp::crunch::Outline;
using jp::crunch::OutlineChange;
using jp::crunch::OutlineLine;

namespace {

// Rows 1 to 8: row 1 a heading; rows 2 to 5 a group (level 1) with rows 3 and 4 a group inside it (level 2); row 5 is the inside group's summary and row 6 the outside group's; rows 7 and 8 plain.
// (Indexes from 0: the lines 1 to 4 have levels 1, 2, 2, 1.)
std::vector<OutlineLine> nested() { return {{1, 1, false, false}, {2, 2, false, false}, {3, 2, false, false}, {4, 1, false, false}}; }

QByteArray outlineSheet(bool summaryBelow = true)
{
    QString rows;
    const char *attrs[] = {"", " outlineLevel=\"1\"", " outlineLevel=\"2\"", " outlineLevel=\"2\"", " outlineLevel=\"1\"", "", "", ""};
    for (int r = 0; r < 8; ++r) rows += QStringLiteral("<row r=\"%1\"%2><c r=\"A%1\"><v>%3</v></c></row>").arg(r + 1).arg(QString::fromLatin1(attrs[r])).arg(r + 1);
    QString head = summaryBelow ? QString() : QStringLiteral("<sheetPr><outlinePr summaryBelow=\"0\" summaryRight=\"0\"/></sheetPr>");
    head += QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\" outlineLevelRow=\"2\"/>");
    return buildXlsx({worksheet(rows, QString(), head)});
}

struct State {
    bool hidden, collapsed;
    int level;
};

State rowState(EditWindow &e, quint32 row)
{
    for (const auto &r : e.win.w.session()->calculation()->rowSpecsIn(0, row, row))
        if (r.row == row) return {r.hidden, r.collapsed, r.outline};
    return {false, false, 0};
}

QByteArray savedSheet(EditWindow &e)
{
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    // (what went wrong is returned in place of the sheet, so the failing check prints it)
    if (!e.win.w.save()) return "save() refused: " + e.win.w.statusText().toUtf8();
    if (!savedOk(saved)) return "the save did not finish well: " + e.win.w.statusText().toUtf8();
    Package pk;
    QString why;
    if (!pk.readLazyFile(e.path, &why)) return QByteArray();
    return pk.part(QStringLiteral("xl/worksheets/sheet1.xml"));
}

// The sheet of outlineSheet() with the given `sheetPr` (empty for none).
QByteArray outlineSheetWith(const QString &sheetPr)
{
    QString rows;
    const char *attrs[] = {"", " outlineLevel=\"1\"", " outlineLevel=\"2\"", " outlineLevel=\"2\"", " outlineLevel=\"1\"", "", "", ""};
    for (int r = 0; r < 8; ++r) rows += QStringLiteral("<row r=\"%1\"%2><c r=\"A%1\"><v>%3</v></c></row>").arg(r + 1).arg(QString::fromLatin1(attrs[r])).arg(r + 1);
    // (with a list of named cell styles, as a real file has)
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" xfId=\"0\"/>"), QStringLiteral("<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"));
    return buildXlsx({worksheet(rows, QString(), sheetPr + QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\" outlineLevelRow=\"2\"/>"))}, QByteArray(), QString(), QString(), styles);
}

// The name of the cell style a cell format (a place among the cell formats) comes from.
QString styleNameOf(EditWindow &e, quint32 format)
{
    const jp::office::sheet::Styles &st = e.win.w.session()->workbook()->styles();
    if (format >= quint32(st.formats.size())) return QString();
    const quint32 xf = st.formats[int(format)].xfId;
    for (const auto &n : st.cellStyles)
        if (n.xfId == xf) return n.name;
    return QString();
}

QString rowStyle(EditWindow &e, quint32 row)
{
    for (const auto &r : e.win.w.session()->calculation()->rowSpecsIn(0, row, row))
        if (r.row == row) return styleNameOf(e, r.style);
    return QStringLiteral("Normal");
}

QString columnStyle(EditWindow &e, quint32 col)
{
    for (const auto &c : e.win.w.session()->calculation()->columnRuns(0, col, col))
        if (c.first <= col && col <= c.last) return styleNameOf(e, c.style);
    return QStringLiteral("Normal");
}

// A part of the file at `path`, and the file as the window now has it saved (the window is told to save and waited for).
QByteArray partOfFile(const QString &path, const QString &part)
{
    Package pk;
    QString why;
    if (!pk.readLazyFile(path, &why)) return QByteArray();
    return pk.part(part);
}

QByteArray fileBytes(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool saveNow(EditWindow &e)
{
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    return e.win.w.save() && savedOk(saved);
}

// Outline Settings answered with the places left as they are, the setting for the automatic styles, and whether Apply Styles was pressed.
void answerSettings(CrunchWindow &w, std::optional<bool> automatic, bool applyNow)
{
    w.setOutlineSettingsAsker([](bool *, bool *) { return true; });
    w.setOutlineStylesAsker([automatic, applyNow](bool *on, bool *now) {
        if (automatic) *on = *automatic;
        *now = applyNow;
    });
}

// Rows 0 to 5 grouped as nested() has them, and columns B to E (lines 1 to 4) the same: the summary columns are 4 (inner) and 5 (outer).
void groupBoth(crunch::EditSession *s)
{
    QVERIFY(s->changeOutline(0, true, s->outlineOf(0, true).group(1, 4), QStringLiteral("Group Columns")).ok);
    QVERIFY(s->changeOutline(0, true, s->outlineOf(0, true).group(2, 3), QStringLiteral("Group Columns")).ok);
}

// A workbook of one sheet with level styles in mind: style 1 is a currency with a green fill (as a total has), the workbook has fonts, fills, and a list of named styles, and `cellStyleXfs` and
// `cellStyles` add to the ones it has (Normal).
QByteArray levelBook(const QString &rows, const QString &sheetPr, const QString &styleXfs = QString(), const QString &cellStyles = QString(), int styleCount = 1)
{
    const QString styles = QStringLiteral(
                               "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                               "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"&quot;$&quot;#,##0.00\"/></numFmts>"
                               "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"14\"/><color rgb=\"FFC00000\"/><name val=\"Calibri\"/></font></fonts>"
                               "<fills count=\"4\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
                               "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFFFF00\"/></patternFill></fill><fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF00FF00\"/></patternFill></fill></fills>"
                               "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                               "<cellStyleXfs count=\"%1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>%2</cellStyleXfs>"
                               "<cellXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
                               "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"3\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\" applyFill=\"1\"/></cellXfs>"
                               "<cellStyles count=\"%1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>%3</cellStyles></styleSheet>")
                               .arg(styleCount)
                               .arg(styleXfs, cellStyles);
    return buildXlsx({worksheet(rows, QString(), sheetPr)}, QByteArray(), QString(), QString(), styles.toUtf8());
}

// Rows 1 to 3 (the first level of an outline when `levels`) and a total below them, all in the currency style 1.
QString totalRows(bool levels)
{
    const QString level = levels ? QStringLiteral(" outlineLevel=\"1\"") : QString();
    return QStringLiteral("<row r=\"1\"%1><c r=\"A1\" s=\"1\"><v>10</v></c></row><row r=\"2\"%1><c r=\"A2\" s=\"1\"><v>20</v></c></row><row r=\"3\"%1><c r=\"A3\" s=\"1\"><v>30</v></c></row>"
                          "<row r=\"4\"><c r=\"A4\" s=\"1\"><f>SUM(A1:A3)</f><v>60</v></c></row>")
        .arg(level);
}

// What a cell looks like: its number format, fill, whether its font is bold, its font size, and the name of its style.
struct Look {
    qint32 numFmt = 0;
    quint32 fill = 0;
    bool bold = false;
    double size = 0;
    QString style;
    bool operator==(const Look &o) const { return numFmt == o.numFmt && fill == o.fill && bold == o.bold && size == o.size && style == o.style; }
};

Look lookAt(EditWindow &e, quint32 row, quint32 col = 0)
{
    const jp::office::sheet::Styles &st = e.win.w.session()->workbook()->styles();
    const quint32 at = e.win.w.session()->calculation()->content(0, row, col, false).style;
    Look l;
    if (at >= quint32(st.formats.size())) return l;
    const auto &f = st.formats[int(at)];
    l.numFmt = f.numFmtId;
    l.fill = f.fill;
    l.bold = st.font(f.font).bold;
    l.size = st.font(f.font).size;
    l.style = styleNameOf(e, at);
    return l;
}

// A sheet of `groups` groups of two rows of numbers with a total below each, the rows' outline levels in the file (or, without them, the totals as formulas for Auto Outline to find).
QString groupRows(int groups, bool levels)
{
    QString rows;
    rows.reserve(groups * 200);
    for (int g = 0; g < groups; ++g) {
        const int r = g * 3 + 1;
        const QString level = levels ? QStringLiteral(" outlineLevel=\"1\"") : QString();
        rows += QStringLiteral("<row r=\"%1\"%4><c r=\"A%1\"><v>1</v></c></row><row r=\"%2\"%4><c r=\"A%2\"><v>2</v></c></row><row r=\"%3\"><c r=\"A%3\"><f>SUM(A%1:A%2)</f><v>3</v></c></row>")
                    .arg(r).arg(r + 1).arg(r + 2).arg(level);
    }
    return rows;
}

} // namespace

class CrunchOutlineTests : public QObject {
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

    // The groups are the runs of lines of a level or deeper; a group's summary is the line after it (before it where the sheet puts its summaries above), and says whether it is collapsed.
    void groupsAreRunsOfLevels()
    {
        const Outline o(nested(), 100, true);
        QCOMPARE(o.deepest(), 2);
        const auto all = o.groups(0, 99);
        QCOMPARE(int(all.size()), 2);
        QCOMPARE(all[0].level, 1);
        QCOMPARE(all[0].first, quint32(1));
        QCOMPARE(all[0].last, quint32(4));
        QCOMPARE(all[0].summary, qint64(5));
        QCOMPARE(all[1].level, 2);
        QCOMPARE(all[1].first, quint32(2));
        QCOMPARE(all[1].last, quint32(3));
        QCOMPARE(all[1].summary, qint64(4));
        QVERIFY(!all[0].collapsed && !all[1].collapsed);
        QCOMPARE(int(o.groups(6, 99).size()), 0);          // (none has a line there)
        QCOMPARE(int(o.groups(3, 3).size()), 2);
        const Outline above(nested(), 100, false);
        QCOMPARE(above.groups(0, 99)[0].summary, qint64(0));
        QCOMPARE(above.groups(0, 99)[1].summary, qint64(1));
        // a group at the top of the sheet with its summary above has none
        const Outline top({{0, 1, false, false}}, 10, false);
        QCOMPARE(top.groups(0, 9)[0].summary, qint64(-1));
        // a gap ends a group: two groups of the same level
        const Outline two({{1, 1, false, false}, {2, 1, false, false}, {4, 1, false, false}}, 10, true);
        QCOMPARE(int(two.groups(0, 9).size()), 2);
    }

    void collapsingAndExpandingChangeTheLinesAndTheSummary()
    {
        const Outline o(nested(), 100, true);
        const auto all = o.groups(0, 99);
        const auto inner = o.collapse(all[1]);
        QCOMPARE(int(inner.size()), 3);                       // lines 2 and 3 hidden, line 4 marked
        QCOMPARE(inner[0].index, quint32(2));
        QCOMPARE(inner[0].hidden, 1);
        QCOMPARE(inner[2].index, quint32(4));
        QCOMPARE(inner[2].collapsed, 1);
        // with the inner group collapsed, collapsing the outer one and expanding it again leaves the inner lines hidden
        std::vector<OutlineLine> state = nested();
        state[1].hidden = state[2].hidden = true;
        state[3].collapsed = true;
        const Outline innerCollapsed(state, 100, true);
        const auto groupsNow = innerCollapsed.groups(0, 99);
        QVERIFY(groupsNow[1].collapsed);
        const auto outer = innerCollapsed.collapse(groupsNow[0]);
        QVERIFY(std::any_of(outer.begin(), outer.end(), [](const OutlineChange &c) { return c.index == 1 && c.hidden == 1; }));
        QVERIFY(std::any_of(outer.begin(), outer.end(), [](const OutlineChange &c) { return c.index == 5 && c.collapsed == 1; }));
        for (OutlineLine &l : state) l.hidden = true;
        state.push_back({5, 0, false, true});
        const Outline allCollapsed(state, 100, true);
        const auto back = allCollapsed.expand(allCollapsed.groups(0, 99)[0]);
        auto find = [&](quint32 i) {
            for (const OutlineChange &c : back)
                if (c.index == i) return c;
            return OutlineChange{i, -1, -1, -1};
        };
        QCOMPARE(find(1).hidden, 0);       // the outer group's own line comes back
        QCOMPARE(find(2).hidden, -1);      // the lines of the collapsed group inside stay hidden
        QCOMPARE(find(3).hidden, -1);
        QCOMPARE(find(5).collapsed, 0);
    }

    // Expanding a group looks at each line a few times, not once for each group inside it: a group of 20,000 lines with every other line a group of its own, collapsed, takes about 20,000 looks.
    void expandingIsLinearInTheLines()
    {
        std::vector<OutlineLine> lines;
        const quint32 n = 20000;
        for (quint32 i = 0; i < n; ++i) {
            const bool inner = i % 2 == 1;
            lines.push_back({i + 1, quint8(inner ? 2 : 1), inner, false});
        }
        lines.push_back({n + 1, 0, false, true});   // (the summary of the whole, marked collapsed)
        for (OutlineLine &l : lines)
            if (l.level == 2) l.hidden = true;
        // the inner groups' summaries are the lines of level 1 after them, marked collapsed
        for (OutlineLine &l : lines)
            if (l.level == 1 && l.index > 1 && l.index <= n) l.collapsed = true;
        const Outline o(lines, 2000000, true);
        const auto all = o.groups(0, 0xFFFFFFFFu);
        QCOMPARE(all.front().level, 1);
        const auto changes = o.expand(all.front());
        QVERIFY2(o.stepsTaken() < qint64(n) * 20, qPrintable(QString::number(o.stepsTaken())));
        // the lines of the collapsed inner groups stay hidden, and the group's own summary is shown again
        QVERIFY(std::any_of(changes.begin(), changes.end(), [&](const OutlineChange &c) { return c.index == n + 1 && c.collapsed == 0; }));
        QVERIFY(std::none_of(changes.begin(), changes.end(), [](const OutlineChange &c) { return c.hidden == 0 && c.index % 2 == 0; }));
    }

    // A line that is hidden and in no group is hidden by hand: the level buttons leave it as it is.
    void theLevelButtonsLeaveLinesHiddenByHandAlone()
    {
        const Outline o({{1, 1, false, false}, {3, 1, true, false}, {4, 0, false, true}, {10, 0, true, false}}, 100, true);
        for (int button = 1; button <= 3; ++button)
            for (const OutlineChange &c : o.showButton(button)) QVERIFY2(c.index != 10, "a line in no group, hidden by hand, was changed");
        const auto three = o.showButton(3);
        QVERIFY(std::any_of(three.begin(), three.end(), [](const OutlineChange &c) { return c.index == 3 && c.hidden == 0; }));
    }

    void aLevelButtonShowsTheLinesOfLessThanThatLevel()
    {
        const Outline o(nested(), 100, true);
        auto states = [&](int button) {
            std::vector<OutlineLine> lines = nested();
            for (const OutlineChange &c : o.showButton(button)) {
                auto it = std::find_if(lines.begin(), lines.end(), [&](const OutlineLine &l) { return l.index == c.index; });
                if (it == lines.end()) {
                    lines.push_back({c.index, 0, false, false});
                    it = lines.end() - 1;
                }
                if (c.hidden >= 0) it->hidden = c.hidden != 0;
                if (c.collapsed >= 0) it->collapsed = c.collapsed != 0;
            }
            return lines;
        };
        auto lineOf = [](const std::vector<OutlineLine> &lines, quint32 i) {
            for (const OutlineLine &l : lines)
                if (l.index == i) return l;
            return OutlineLine{i, 0, false, false};
        };
        const auto one = states(1);   // only the lines with no level: all the groups collapsed
        QVERIFY(lineOf(one, 1).hidden && lineOf(one, 2).hidden && lineOf(one, 3).hidden && lineOf(one, 4).hidden);
        QVERIFY(lineOf(one, 4).collapsed && lineOf(one, 5).collapsed);
        const auto two = states(2);   // the lines of level 1 too: the inner group collapsed
        QVERIFY(!lineOf(two, 1).hidden && lineOf(two, 2).hidden && lineOf(two, 3).hidden && !lineOf(two, 4).hidden);
        QVERIFY(lineOf(two, 4).collapsed && !lineOf(two, 5).collapsed);
        const auto three = states(3);  // everything
        for (quint32 i = 1; i <= 4; ++i) QVERIFY(!lineOf(three, i).hidden);
        QVERIFY(!lineOf(three, 4).collapsed && !lineOf(three, 5).collapsed);
    }

    void groupingAndUngroupingShiftTheLevels()
    {
        const Outline o(nested(), 100, true);
        const auto grouped = o.group(6, 7);
        QCOMPARE(int(grouped.size()), 2);
        QCOMPARE(grouped[0].level, 1);
        const auto deeper = o.group(2, 3);
        QCOMPARE(deeper[0].level, 3);
        const auto ungrouped = o.ungroup(1, 4);
        QCOMPARE(ungrouped[0].level, 0);   // 1 to 0
        QCOMPARE(ungrouped[1].level, 1);   // 2 to 1
        // at the deepest: no change
        std::vector<OutlineLine> deep;
        for (quint32 i = 0; i < 3; ++i) deep.push_back({i, 7, false, false});
        QCOMPARE(int(Outline(deep, 10, true).group(0, 2).size()), 0);
        QCOMPARE(int(Outline(deep, 10, true).ungroup(5, 6).size()), 0);
        // ungrouping a collapsed group shows its lines and clears its summary's mark
        std::vector<OutlineLine> collapsed = {{1, 1, true, false}, {2, 1, true, false}, {3, 0, false, true}};
        const auto undone = Outline(collapsed, 10, true).ungroup(1, 2);
        QVERIFY(std::any_of(undone.begin(), undone.end(), [](const OutlineChange &c) { return c.index == 1 && c.level == 0 && c.hidden == 0; }));
        QVERIFY(std::any_of(undone.begin(), undone.end(), [](const OutlineChange &c) { return c.index == 3 && c.collapsed == 0; }));
    }

    // The session makes the changes as one step each, Undo takes them back, and the save writes the levels, the hidden rows, the collapsed mark, and how deep the outline goes.
    void theSessionChangesTheOutlineAndTheSaveWritesIt()
    {
        EditWindow e;
        QVERIFY(e.open(outlineSheet()));
        crunch::EditSession *s = e.win.w.session();
        const Outline o = s->outlineOf(0, false);
        QCOMPARE(o.deepest(), 2);
        const auto groups = o.groups(0, 100);
        QCOMPARE(int(groups.size()), 2);
        QCOMPARE(groups[1].summary, qint64(4));
        QVERIFY(s->changeOutline(0, false, o.collapse(groups[1]), QStringLiteral("Hide Detail")).ok);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QVERIFY(rowState(e, 2).hidden && rowState(e, 3).hidden && !rowState(e, 1).hidden);
        QVERIFY(rowState(e, 4).collapsed);
        const Outline now = s->outlineOf(0, false);
        QVERIFY(now.groups(0, 100)[1].collapsed);
        // group two plain rows: the outline gets deeper only if they were in a group; a new group of level 1
        QVERIFY(s->changeOutline(0, false, now.group(6, 7), QStringLiteral("Group")).ok);
        QCOMPARE(rowState(e, 6).level, 1);
        const QByteArray xml = savedSheet(e);
        QVERIFY(!xml.isEmpty());
        QVERIFY2(QRegularExpression(QStringLiteral("<row r=\"3\"[^>]*outlineLevel=\"2\"[^>]*hidden=\"1\"|<row r=\"3\"[^>]*hidden=\"1\"[^>]*outlineLevel=\"2\"")).match(QString::fromUtf8(xml)).hasMatch(), xml.left(1500).constData());
        QVERIFY2(QRegularExpression(QStringLiteral("<row r=\"5\"[^>]*collapsed=\"1\"")).match(QString::fromUtf8(xml)).hasMatch(), xml.left(1500).constData());
        QVERIFY(QRegularExpression(QStringLiteral("<row r=\"7\"[^>]*outlineLevel=\"1\"")).match(QString::fromUtf8(xml)).hasMatch());
        QVERIFY(xml.contains("outlineLevelRow=\"2\""));
        // Undo (twice) takes it all back
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QVERIFY(!rowState(e, 2).hidden && !rowState(e, 4).collapsed && rowState(e, 6).level == 0);
        // columns: a group of two, the sheet told how deep
        QVERIFY(s->changeOutline(0, true, s->outlineOf(0, true).group(1, 2), QStringLiteral("Group")).ok);
        const QByteArray cols = savedSheet(e);
        QVERIFY2(QRegularExpression(QStringLiteral("<col [^>]*min=\"2\"[^>]*max=\"3\"[^>]*outlineLevel=\"1\"|<col [^>]*outlineLevel=\"1\"[^>]*min=\"2\"[^>]*max=\"3\"")).match(QString::fromUtf8(cols)).hasMatch(), cols.left(1500).constData());
        QVERIFY(cols.contains("outlineLevelCol=\"1\""));
        // and ungrouped again: no outline at all in the columns
        QVERIFY(s->changeOutline(0, true, s->outlineOf(0, true).ungroup(1, 2), QStringLiteral("Ungroup")).ok);
        const QByteArray none = savedSheet(e);
        QVERIFY(!none.contains("outlineLevelCol"));
    }

    // Beside the rows there is a bracket for each group and a button on the line that sums it up; a click on the button hides the group's lines (one step), another shows them, and the level
    // buttons show the outline down to a level. The margin above the columns is there only while the columns have an outline.
    void theMarginsDrawTheGroupsAndTheButtonsWork()
    {
        EditWindow e;
        QVERIFY(e.open(outlineSheet()));
        e.win.w.resize(1000, 600);
        OutlineGutter *rows = e.win.w.rowGutter(), *columns = e.win.w.columnGutter();
        QVERIFY(rows && columns);
        QTRY_VERIFY(rows->isVisible());
        QVERIFY(columns->isHidden());
        QCOMPARE(rows->width(), OutlineGutter::thicknessFor(2));
        const auto groups = rows->visibleGroups();
        QCOMPARE(int(groups.size()), 2);
        // the button of the inner group is on its summary line (row 5), in the second column of the margin; the outer group's on row 6, in the first
        const crunch::Outline::Group inner = groups[1], outer = groups[0];
        const QRect button = rows->groupButton(inner);
        QVERIFY(!button.isEmpty());
        const QRect fifth = e.view()->cellRect(4, 0);
        const int center = rows->mapFromGlobal(e.view()->viewport()->mapToGlobal(fifth.center())).y();
        QVERIFY2(std::abs(button.center().y() - center) <= 1, qPrintable(QString::number(button.center().y()) + QStringLiteral(" ") + QString::number(center)));
        QVERIFY(rows->groupButton(outer).center().x() < button.center().x());
        QCOMPARE(rows->hitAt(button.center()).kind, OutlineGutter::Hit::Kind::Group);
        QCOMPARE(rows->hitAt(button.center()).group.level, 2);
        QCOMPARE(rows->hitAt(QPoint(1, rows->height() - 2)).kind, OutlineGutter::Hit::Kind::None);
        // a click hides the lines of the inner group
        QTest::mouseClick(rows, Qt::LeftButton, Qt::NoModifier, button.center());
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QVERIFY(rowState(e, 2).hidden && rowState(e, 3).hidden && !rowState(e, 1).hidden && rowState(e, 4).collapsed);
        QTRY_VERIFY(rows->visibleGroups()[1].collapsed);
        // and another shows them
        QTest::mouseClick(rows, Qt::LeftButton, Qt::NoModifier, rows->groupButton(rows->visibleGroups()[1]).center());
        QVERIFY(!rowState(e, 2).hidden && !rowState(e, 3).hidden && !rowState(e, 4).collapsed);
        QCOMPARE(e.win.w.undoStack()->count(), 2);
        // the buttons of the levels: 1 shows the lines of no level
        QCOMPARE(rows->hitAt(rows->levelButton(1).center()).kind, OutlineGutter::Hit::Kind::Level);
        QTest::mouseClick(rows, Qt::LeftButton, Qt::NoModifier, rows->levelButton(1).center());
        for (quint32 r = 1; r <= 4; ++r) QVERIFY(rowState(e, r).hidden);
        QVERIFY(!rowState(e, 0).hidden && !rowState(e, 5).hidden);
        QTest::mouseClick(rows, Qt::LeftButton, Qt::NoModifier, rows->levelButton(3).center());
        for (quint32 r = 0; r <= 7; ++r) QVERIFY(!rowState(e, r).hidden);
        // the symbols can be turned off
        e.win.w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(rows->isHidden());
        e.win.w.act(QStringLiteral("view.outline"))->trigger();
        QVERIFY(rows->isVisible());
    }

    // Group and Ungroup on the Data tab give the rows (columns) selected a level more (less); the margins appear with the first group and go with the last.
    void groupAndUngroupAreCommands()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        e.win.w.resize(1000, 600);
        QVERIFY(e.win.w.act(QStringLiteral("outline.groupRows")) && e.win.w.act(QStringLiteral("outline.ungroupColumns")));
        QVERIFY(e.win.w.rowGutter()->isHidden());
        e.view()->selectRows(1, 2);
        e.win.w.act(QStringLiteral("outline.groupRows"))->trigger();
        QCOMPARE(rowState(e, 1).level, 1);
        QCOMPARE(rowState(e, 2).level, 1);
        QTRY_VERIFY(e.win.w.rowGutter()->isVisible());
        QVERIFY(e.win.w.columnGutter()->isHidden());
        e.win.w.act(QStringLiteral("outline.groupRows"))->trigger();   // a second time: a group inside
        QCOMPARE(rowState(e, 1).level, 2);
        QCOMPARE(e.win.w.rowGutter()->width(), OutlineGutter::thicknessFor(2));
        e.win.w.act(QStringLiteral("outline.ungroupRows"))->trigger();
        e.win.w.act(QStringLiteral("outline.ungroupRows"))->trigger();
        QCOMPARE(rowState(e, 1).level, 0);
        QTRY_VERIFY(e.win.w.rowGutter()->isHidden());
        // columns
        e.view()->selectColumns(1, 3);
        e.win.w.act(QStringLiteral("outline.groupColumns"))->trigger();
        QTRY_VERIFY(e.win.w.columnGutter()->isVisible());
        QCOMPARE(e.win.w.columnGutter()->height(), OutlineGutter::thicknessFor(1));
        // nothing to ungroup: told
        e.view()->selectRows(5, 6);
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("outline.ungroupRows"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.told.isEmpty());
        // Undo takes the margin away
        for (int i = 0; i < steps; ++i) e.win.w.undoStack()->undo();
        QTRY_VERIFY(e.win.w.columnGutter()->isHidden());
    }

    // Auto Outline makes the groups the formulas call for (a formula that adds up lines wholly before or after its own), nested where the sums nest, for rows and columns together as one
    // step; the file keeps the levels. Clear Outline takes them all away as one step. Nothing to make or clear is told in words, and a protected sheet is refused.
    void autoOutlineMakesGroupsFromFormulasAndClearOutlineTakesThemAway()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4==SUM(A1:A3)", "A5=10", "A6==SUM(A1:A5)", "C8=1", "D8=2", "E8==SUM(C8:D8)"})));
        QVERIFY(e.settle());
        auto colLevel = [&](quint32 c) {
            for (const auto &s : e.win.w.session()->calculation()->columnRuns(0, c, c))
                if (s.first <= c && c <= s.last) return int(s.outline);
            return 0;
        };
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Auto Outline"));
        for (quint32 r = 0; r < 3; ++r) QCOMPARE(rowState(e, r).level, 2);
        QCOMPARE(rowState(e, 3).level, 1);
        QCOMPARE(rowState(e, 4).level, 1);
        QCOMPARE(rowState(e, 5).level, 0);
        QCOMPARE(colLevel(1), 0);
        QCOMPARE(colLevel(2), 1);
        QCOMPARE(colLevel(3), 1);
        QCOMPARE(colLevel(4), 0);
        QVERIFY(e.win.told.isEmpty());
        // (a second time changes nothing and says so)
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QVERIFY(!e.win.told.isEmpty());
        // (the file keeps the levels, through the window's own save)
        const QByteArray xml = savedSheet(e);
        QVERIFY2(xml.contains("outlineLevel=\"2\""), xml.left(300).constData());
        QVERIFY(xml.contains("outlineLevel=\"1\""));
        e.win.told.clear();
        e.win.w.act(QStringLiteral("outline.clear"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        for (quint32 r = 0; r < 6; ++r) QCOMPARE(rowState(e, r).level, 0);
        QCOMPARE(colLevel(2), 0);
        e.win.w.undoStack()->undo();
        QCOMPARE(rowState(e, 0).level, 2);
        QCOMPARE(colLevel(3), 1);
        e.win.w.undoStack()->undo();
        QCOMPARE(rowState(e, 0).level, 0);
        QCOMPARE(colLevel(3), 0);
        e.win.w.act(QStringLiteral("outline.clear"))->trigger();   // (nothing to clear: told)
        QVERIFY(!e.win.told.isEmpty());
    }

    // A sheet that has an outline is asked about before Auto Outline replaces it: Replace makes the groups the formulas call for (a group that was collapsed is shown again, and what the formulas do
    // not call for is no longer in a group); Cancel changes nothing, adds no step of Undo, and says nothing.
    void autoOutlineAsksBeforeItReplacesTheOutlineThereIs()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3==SUM(A1:A2)", "A6=1", "A7=2"})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->changeOutline(0, false, s->outlineOf(0, false).group(5, 6), QStringLiteral("Group")).ok);
        QVERIFY(s->changeOutline(0, false, s->outlineOf(0, false).collapse(s->outlineOf(0, false).groups(5, 6).front()), QStringLiteral("Hide")).ok);
        QVERIFY(rowState(e, 5).hidden);
        int asked = 0;
        bool answer = false;
        e.win.w.setOutlineReplaceAsker([&] {
            ++asked;
            return answer;
        });
        // (Cancel: nothing is changed, nothing is said, no step is made)
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(asked, 1);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(e.win.told.isEmpty());
        QCOMPARE(rowState(e, 0).level, 0);
        QVERIFY(rowState(e, 5).hidden && rowState(e, 6).hidden && rowState(e, 6).level == 1);
        // (Replace)
        answer = true;
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(asked, 2);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(rowState(e, 0).level, 1);
        QCOMPARE(rowState(e, 1).level, 1);
        for (quint32 r = 2; r < 8; ++r) {
            QCOMPARE(rowState(e, r).level, 0);
            QVERIFY(!rowState(e, r).hidden);
            QVERIFY(!rowState(e, r).collapsed);
        }
        // (a sheet with no outline is not asked about, and neither is one the formulas leave as it is)
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(asked, 2);
    }

    // Auto Outline reads the formulas with the worker held back (the worker is working in the calculation), and refuses in words, with nothing done, when it cannot be held.
    void autoOutlineHoldsTheWorkerWhileItReadsTheFormulas()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4==SUM(A1:A3)", "A5=10", "A6==SUM(A1:A5)"})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.setWorkerPace(-1);   // (the worker stays where it waits, in the middle of working the formulas out)
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("100"));
        QVERIFY(w.isCalculating());
        const qint64 holds = w.workbookLoader().holdsTaken();
        const int steps = w.undoStack()->count();
        w.act(QStringLiteral("outline.auto"))->trigger();
        QVERIFY(w.workbookLoader().holdsTaken() > holds);
        QCOMPARE(w.undoStack()->count(), steps + 1);
        for (quint32 r = 0; r < 3; ++r) QCOMPARE(rowState(e, r).level, 2);
        QCOMPARE(rowState(e, 3).level, 1);
        QCOMPARE(rowState(e, 4).level, 1);
        QCOMPARE(rowState(e, 5).level, 0);
        // (the same again changes nothing, so the only hold is the one the reading of the formulas takes)
        const qint64 beforeAgain = w.workbookLoader().holdsTaken();
        crunch::EditSession::AutoOutlineReport again;
        QVERIFY(w.session()->autoOutline(0, &again, true).ok);
        QVERIFY(again.groupsFound && !again.changed);
        QVERIFY(w.workbookLoader().holdsTaken() > beforeAgain);
        // (a worker that cannot be held: the same answer as other changes give, and nothing done)
        w.undoStack()->undo();
        for (quint32 r = 0; r < 6; ++r) QCOMPARE(rowState(e, r).level, 0);
        w.workbookLoader().refuseHolds(1000);
        const int before = w.undoStack()->count();
        w.act(QStringLiteral("outline.auto"))->trigger();
        w.workbookLoader().refuseHolds(0);
        QCOMPARE(w.undoStack()->count(), before);
        QVERIFY(!e.win.told.isEmpty());
        QCOMPARE(rowState(e, 0).level, 0);
        w.setWorkerPace(0);
        QVERIFY(e.settle());
    }

    // Nothing the formulas call for: the status says no totals were found and nothing is changed, whatever outline the sheet has (a hand outline is not cleared, and no step is made).
    void autoOutlineThatFindsNoTotalsChangesNothingAndSaysSo()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4==A1+A2"})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->changeOutline(0, false, s->outlineOf(0, false).group(0, 1), QStringLiteral("Group")).ok);
        e.win.w.setOutlineReplaceAsker([] {
            return true;
        });
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QCOMPARE(rowState(e, 0).level, 1);
        QCOMPARE(rowState(e, 1).level, 1);
        QCOMPARE(e.win.told.size(), 1);
        QVERIFY2(e.win.told.last().contains(QLatin1String("No totals were found")), qPrintable(e.win.told.last()));
        QVERIFY(!e.win.w.statusText().contains(QLatin1String("Outline made")));
        // (the same at the session: nothing found, and nothing done)
        crunch::EditSession::AutoOutlineReport report;
        QVERIFY(s->autoOutline(0, &report, true).ok);
        QVERIFY(!report.groupsFound && !report.changed);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
    }

    // Totals far apart (a thousand rows or a hundred thousand) are not refused for the span between them: the groups are made in pieces under one step of Undo, and one Undo takes all of them back.
    void autoOutlineOfTotalsFarApartMakesAllTheGroupsAsOneStep()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3==SUM(A1:A2)", "A250001=1", "A250002=2", "A250003==SUM(A250001:A250002)"})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        const int steps = e.win.w.undoStack()->count();
        crunch::EditSession::AutoOutlineReport report;
        const auto made = s->autoOutline(0, &report, false);
        QVERIFY2(made.ok, qPrintable(made.problem));
        QVERIFY(report.groupsFound && report.changed);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Auto Outline"));
        for (quint32 r : {0u, 1u, 250000u, 250001u}) QCOMPARE(rowState(e, r).level, 1);
        QCOMPARE(rowState(e, 2).level, 0);
        QCOMPARE(rowState(e, 250002).level, 0);
        e.win.w.undoStack()->undo();
        for (quint32 r : {0u, 1u, 250000u, 250001u}) QCOMPARE(rowState(e, r).level, 0);
        QCOMPARE(e.win.w.undoStack()->index(), steps);
        // (a run that is longer than a group is made for is left out, and said: nothing else is lost)
        EditWindow f;
        QVERIFY(f.open(sheetOf({"A1==SUM(A3:A150002)", "A2=1", "A3=1", "A4==SUM(A2:A3)"})));
        QVERIFY(f.settle());
        crunch::EditSession::AutoOutlineReport longer;
        QVERIFY(f.win.w.session()->autoOutline(0, &longer, false).ok);
        QCOMPARE(longer.tooLong, 1);
        QVERIFY(longer.groupsFound);
        QCOMPARE(rowState(f, 1).level, 1);
        QCOMPARE(rowState(f, 2).level, 1);
        QCOMPARE(rowState(f, 100).level, 0);
        f.win.w.act(QStringLiteral("outline.clear"))->trigger();
        f.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QVERIFY(f.win.w.statusText().contains(QLatin1String("were left out")));
    }

    // Groups inside groups deeper than an outline goes are the last level, and the status says so once with the real limit.
    void autoOutlineClampsTheLevelsAndSaysSo()
    {
        QStringList specs;
        for (int i = 1; i <= 12; ++i) specs << QStringLiteral("A%1=1").arg(i);
        // (each total reads from the top down to a row further than the one before: twelve groups inside one another from row 1)
        for (int k = 0; k < 10; ++k) specs << QStringLiteral("B%1==SUM(A1:A%2)").arg(20 + k).arg(2 + k);
        EditWindow e;
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(rowState(e, 0).level, crunch::kMaxOutlineLevel);
        QVERIFY2(e.win.w.statusText().contains(QStringLiteral("at most %1 levels").arg(crunch::kMaxOutlineLevel)), qPrintable(e.win.w.statusText()));
        QCOMPARE(e.win.w.statusText().count(QLatin1String("at most")), 1);
        // (a sheet whose groups all fit says nothing of the kind)
        EditWindow f;
        QVERIFY(f.open(sheetOf({"A1=1", "A2=2", "A3==SUM(A1:A2)"})));
        QVERIFY(f.settle());
        f.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QVERIFY(!f.win.w.statusText().contains(QLatin1String("at most")));
    }

    // A formula that adds up a block (rows and columns both) makes one group, in the direction the total lies from it: below or above, rows; left or right, columns; in a corner, the nearer way.
    void autoOutlineMakesOneGroupForABlock()
    {
        auto colLevel = [](EditWindow &e, quint32 c) {
            for (const auto &s : e.win.w.session()->calculation()->columnRuns(0, c, c))
                if (s.first <= c && c <= s.last) return int(s.outline);
            return 0;
        };
        const QStringList block{"A1=1", "B1=2", "C1=3", "A2=4", "B2=5", "C2=6", "A3=7", "B3=8", "C3=9"};
        struct Case {
            const char *total;
            bool rows;
        };
        // (below the block; to its right, level with a row of it; in a corner, nearer in rows; in a corner, nearer in columns)
        for (const Case &c : {Case{"B6==SUM(A1:C3)", true}, Case{"F2==SUM(A1:C3)", false}, Case{"E4==SUM(A1:C3)", true}, Case{"D7==SUM(A1:C3)", false}}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf(block + QStringList{QString::fromLatin1(c.total)})));
            QVERIFY(e.settle());
            e.win.w.act(QStringLiteral("outline.auto"))->trigger();
            for (quint32 i = 0; i < 3; ++i) {
                QCOMPARE(rowState(e, i).level, c.rows ? 1 : 0);
                QCOMPARE(colLevel(e, i), c.rows ? 0 : 1);
            }
            QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Auto Outline"));
        }
    }

    // The formulas are looked at, not every cell: only a cell that holds a formula has its content read.
    void autoOutlineReadsTheFormulasAndNotEveryCell()
    {
        QStringList specs;
        for (int r = 1; r <= 60; ++r)
            for (const char *col : {"A", "B", "C", "D"}) specs << QStringLiteral("%1%2=%2").arg(QLatin1String(col)).arg(r);
        specs << "E1==SUM(A1:A60)" << "E2==SUM(B1:B60)" << "E3==A1+B1";
        EditWindow e;
        QVERIFY(e.open(sheetOf(specs)));
        QVERIFY(e.settle());
        crunch::EditSession::AutoOutlineReport report;
        QVERIFY(e.win.w.session()->autoOutline(0, &report, true).ok);
        QCOMPARE(report.cellsRead, qint64(3));
    }

    // A protected sheet refuses both, in words, with nothing done; a sheet with more formulas than the limit is refused whole, not outlined in part.
    void autoOutlineRefusesAProtectedSheetAndTooManyFormulas()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(crunchtest::rowsOfSpecs({"A1=1", "A2=2", "A3==SUM(A1:A2)"}), QStringLiteral("<sheetProtection sheet=\"1\"/>"))})));
        QVERIFY(e.settle());
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("outline.auto"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.told.isEmpty());
        QCOMPARE(rowState(e, 0).level, 0);
        EditWindow f;
        QVERIFY(f.open(sheetOf({"A1=1", "A2=2", "A3==SUM(A1:A2)", "A4==A3+1", "A5==A4+1"})));
        QVERIFY(f.settle());
        crunch::EditSession *s = f.win.w.session();
        const auto refused = s->autoOutline(0, nullptr, false, 2);
        QVERIFY(!refused.ok && !refused.problem.isEmpty());
        QCOMPARE(f.win.w.undoStack()->count(), steps);
        QVERIFY(s->autoOutline(0, nullptr, false, 3).ok);
        QCOMPARE(rowState(f, 0).level, 1);
    }

    // Recalculate All counts as a change the window has seen to the end: a step after it that leaves the workbook's values alone (a group) must not leave the window "calculating" for good, which
    // would make a Save wait for a calculation that never comes (the checks of every command waited 20 seconds for it, again and again).
    void aStepThatChangesNoValueAfterRecalculatingLeavesTheWindowReady()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        e.win.w.act(QStringLiteral("formulas.calculate"))->trigger();
        QVERIFY(e.settle());
        e.view()->selectRows(1, 2);
        e.win.w.act(QStringLiteral("outline.groupRows"))->trigger();
        QCOMPARE(rowState(e, 1).level, 1);
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isCalculating(), 30000);
    }

    // Drawing the margin looks at the lines in view of each part of the grid, not at every line between the frozen part and the part that scrolls: with row 1 frozen and a group of 99,999 lines, a view
    // 50,000 lines down is drawn from a few hundred looks, the groups are worked out once for the outline and not for each paint or click, and a change that is not to the lines (a merge) does not
    // make the outline again.
    void theMarginIsDrawnFromTheLinesInView()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        e.win.w.resize(1000, 600);
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->changeOutline(0, false, s->outlineOf(0, false).group(1, 99999), QStringLiteral("Group")).ok);
        OutlineGutter *rows = e.win.w.rowGutter();
        QTRY_VERIFY(rows->isVisible());
        e.win.w.act(QStringLiteral("view.freezeRow"))->trigger();
        e.view()->selectCell(50000, 0);
        QCoreApplication::processEvents();
        const qint64 built = rows->groupsBuilt();
        rows->resetWork();
        QImage image(rows->size(), QImage::Format_ARGB32);
        for (int i = 0; i < 3; ++i) rows->render(&image);
        QVERIFY2(rows->workDone() < 1500, qPrintable(QString::number(rows->workDone())));
        QCOMPARE(rows->groupsBuilt(), built);     // (three paints, no groups made again)
        rows->resetWork();
        for (int y = 0; y < 200; y += 20) rows->hitAt(QPoint(5, y));
        QVERIFY2(rows->workDone() < 1500, qPrintable(QString::number(rows->workDone())));
        QCOMPARE(rows->groupsBuilt(), built);
        // a merge changes how the sheet is laid out and not its lines: the outline is the one it was
        const qint64 outlines = s->outlinesBuilt();
        QVERIFY(s->mergeCells(0, rangeOf(QStringLiteral("F20:G21")), crunch::EditSession::MergeKind::Merge).ok);
        QCOMPARE(s->outlinesBuilt(), outlines);
        // and one that is to them makes it again, once for the rows and once for the columns
        QVERIFY(s->changeOutline(0, false, s->outlineOf(0, false).group(5, 6), QStringLiteral("Group")).ok);
        QCOMPARE(s->outlinesBuilt(), outlines + 1 + 2);
    }

    // The setting of the automatic styles is read from the file, kept when the file is saved and opened again (on, and off), changed by Outline Settings as one step of Undo, and left
    // as the file has it when no one changes it.
    void theAutomaticStylesSettingSurvivesSaveAndReopen()
    {
        const QString on = QStringLiteral("<sheetPr><outlinePr applyStyles=\"1\"/></sheetPr>");
        struct Case {
            QString sheetPr;
            std::optional<bool> set;   // what Outline Settings is told to make it
            bool want;
        };
        const Case cases[] = {{QString(), true, true}, {on, false, false}, {on, std::nullopt, true}, {QString(), std::nullopt, false}, {on, true, true}};
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.open(outlineSheetWith(c.sheetPr)));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            QCOMPARE(w.session()->sheetFormat(0).applyStyles, !c.sheetPr.isEmpty());
            if (c.set) {
                answerSettings(w, c.set, false);
                const int steps = w.undoStack()->count();
                w.act(QStringLiteral("outline.settings"))->trigger();
                QCOMPARE(w.undoStack()->count(), *c.set == !c.sheetPr.isEmpty() ? steps : steps + 1);
                if (w.undoStack()->count() > steps) {
                    pressUndo(&w);
                    QCOMPARE(w.session()->sheetFormat(0).applyStyles, !c.sheetPr.isEmpty());
                    QVERIFY(w.undoStack()->canRedo());
                    w.undoStack()->redo();
                }
                w.setOutlineSettingsAsker(nullptr);
                w.setOutlineStylesAsker(nullptr);
            }
            QVERIFY(w.session()->type(0, 9, 5, QStringLiteral("7"), false).ok);   // (a save of a file no one changed writes nothing)
            QVERIFY2(saveNow(e), "the save failed");
            const QByteArray xml = partOfFile(e.path, QStringLiteral("xl/worksheets/sheet1.xml"));
            QCOMPARE(xml.contains("applyStyles=\"1\""), c.want);
            EditWindow again;
            QVERIFY(again.open(fileBytes(e.path)));
            QVERIFY(again.settle());
            QCOMPARE(again.win.w.session()->sheetFormat(0).applyStyles, c.want);
            // the places of the summary lines are not touched by it
            QVERIFY(again.win.w.session()->sheetFormat(0).summaryBelow && again.win.w.session()->sheetFormat(0).summaryRight);
        }
    }

    // Apply Styles gives each summary row and summary column the style of its level (the outer group's where one line sums up two), below and above, as one step of Undo; what is not a summary
    // line is left alone. The styles are kept by a save, a second save is the same file, and a sheet with no outline is not changed.
    void applyStylesGivesEachSummaryLineTheStyleOfItsLevel()
    {
        for (const bool below : {true, false}) {
            EditWindow e;
            QVERIFY(e.open(outlineSheetWith(below ? QString() : QStringLiteral("<sheetPr><outlinePr summaryBelow=\"0\" summaryRight=\"0\"/></sheetPr>"))));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            crunch::EditSession *s = w.session();
            QVERIFY(s->type(0, 9, 5, QStringLiteral("7"), false).ok);   // (a save of a file no one changed writes nothing)
            groupBoth(s);
            e.select(QStringLiteral("A1"));
            answerSettings(w, std::nullopt, true);
            const int steps = w.undoStack()->count();
            w.act(QStringLiteral("outline.settings"))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(w.undoStack()->count() == steps + 1, qPrintable(e.win.told.join(QLatin1Char('|'))));
            QCOMPARE(w.undoStack()->undoText(), QStringLiteral("Apply Styles"));
            // (rows: lines 1 to 4 are the outer group and 2 to 3 the inner; columns the same)
            const quint32 rowOuter = below ? 5 : 0, rowInner = below ? 4 : 1, colOuter = below ? 5 : 0, colInner = below ? 4 : 1;
            for (quint32 r = 0; r < 8; ++r) {
                const QString want = r == rowOuter ? QStringLiteral("RowLevel_1") : r == rowInner ? QStringLiteral("RowLevel_2") : QStringLiteral("Normal");
                QCOMPARE(rowStyle(e, r), want);
                // (with the summary columns on the left, every cell of column A is in one: the column's style, given last, is the cell's)
                if (below) QCOMPARE(styleNameOf(e, s->calculation()->content(0, r, 0, false).style), want);
            }
            for (quint32 c = 0; c < 8; ++c)
                QCOMPARE(columnStyle(e, c), c == colOuter ? QStringLiteral("ColLevel_1") : c == colInner ? QStringLiteral("ColLevel_2") : QStringLiteral("Normal"));
            // the level styles: the outer bold, the next italic
            const auto &st = s->workbook()->styles();
            for (const auto &n : st.cellStyles)
                if (n.name == QLatin1String("RowLevel_1") || n.name == QLatin1String("RowLevel_2")) {
                    const auto &f = st.font(st.styleXfs[int(n.xfId)].font);
                    QCOMPARE(f.bold, n.name == QLatin1String("RowLevel_1"));
                    QCOMPARE(f.italic, n.name == QLatin1String("RowLevel_2"));
                }
            // saved, opened again, and saved again: the same styles, and the same file
            QVERIFY2(saveNow(e), "the save failed");
            const QByteArray first = fileBytes(e.path);
            const QByteArray styles = partOfFile(e.path, QStringLiteral("xl/styles.xml"));
            QVERIFY2(styles.contains("name=\"RowLevel_1\" xfId=") && styles.contains("builtinId=\"1\"") && styles.contains("builtinId=\"2\"") && styles.contains("iLevel=\"1\""), styles.constData());
            EditWindow again;
            QVERIFY(again.open(first));
            QVERIFY(again.settle());
            QCOMPARE(rowStyle(again, rowOuter), QStringLiteral("RowLevel_1"));
            QCOMPARE(rowStyle(again, rowInner), QStringLiteral("RowLevel_2"));
            QCOMPARE(columnStyle(again, colOuter), QStringLiteral("ColLevel_1"));
            QCOMPARE(columnStyle(again, colInner), QStringLiteral("ColLevel_2"));
            QVERIFY(again.win.w.session()->type(0, 9, 5, QStringLiteral("8"), false).ok);   // (a save of a file no one changed writes nothing)
            QVERIFY2(saveNow(again), "the second save failed");
            QCOMPARE(partOfFile(again.path, QStringLiteral("xl/styles.xml")), styles);
            // Undo is one step and puts back every row and column
            w.undoStack()->undo();
            QVERIFY(e.settle());
            for (quint32 r = 0; r < 8; ++r) QVERIFY2(rowStyle(e, r) == QLatin1String("Normal"), qPrintable(QStringLiteral("row %1 is %2, undo index %3 of %4, %5").arg(r).arg(rowStyle(e, r)).arg(w.undoStack()->index()).arg(steps).arg(w.undoStack()->redoText())));
            for (quint32 c = 0; c < 8; ++c) QCOMPARE(columnStyle(e, c), QStringLiteral("Normal"));
            QCOMPARE(w.undoStack()->count(), steps + 1);
            QVERIFY(w.undoStack()->canRedo());
            w.undoStack()->redo();
            QCOMPARE(rowStyle(e, rowOuter), QStringLiteral("RowLevel_1"));
            w.setOutlineSettingsAsker(nullptr);
            w.setOutlineStylesAsker(nullptr);
        }
    }

    // A range chooses the groups that have a line in it; a sheet with nothing grouped is told so and keeps its steps and its styles.
    void applyStylesOnARangeAndOnASheetWithNoOutline()
    {
        EditWindow e;
        QVERIFY(e.open(outlineSheetWith(QString())));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        groupBoth(s);
        // only the inner group has a row in rows 3 and 4 (0-based 2 to 3)? both do: the outer group contains them; a range below the groups has none
        int styled = -1;
        CellRange below;
        below.valid = true;
        below.row1 = 6;
        below.row2 = 7;
        below.col1 = 0;
        below.col2 = 0;
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(s->applyOutlineStyles(0, below, QStringLiteral("Apply Styles"), &styled).ok);
        QCOMPARE(styled, 0);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        EditWindow plain;
        QVERIFY(plain.open(sheetOf({"A1=1", "A2=2"}, true)));
        QVERIFY(plain.settle());
        answerSettings(plain.win.w, std::nullopt, true);
        const int plainSteps = plain.win.w.undoStack()->count();
        const QStringList toldBefore = plain.win.told;
        plain.win.w.act(QStringLiteral("outline.settings"))->trigger();
        QCOMPARE(plain.win.w.undoStack()->count(), plainSteps);
        QCOMPARE(plain.win.told.size(), toldBefore.size() + 1);
        QVERIFY2(plain.win.told.last().contains(QStringLiteral("no grouped rows or columns")), qPrintable(plain.win.told.last()));
        QCOMPARE(rowStyle(plain, 0), QStringLiteral("Normal"));
        plain.win.w.setOutlineSettingsAsker(nullptr);
        plain.win.w.setOutlineStylesAsker(nullptr);
    }

    // With the setting on, Auto Outline and Subtotal style the summary lines they make, in the same step of Undo; with it off they do not.
    void autoOutlineAndSubtotalApplyTheStylesWhenTheSettingIsOn()
    {
        for (const bool on : {true, false}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4==SUM(A1:A3)"}, true)));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            QVERIFY(w.session()->setOutlineDirection(0, true, true, QStringLiteral("Outline Settings"), false, on).ok);
            const int steps = w.undoStack()->count();
            w.act(QStringLiteral("outline.auto"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(w.undoStack()->count(), steps + 1);
            QCOMPARE(rowStyle(e, 3), on ? QStringLiteral("RowLevel_1") : QStringLiteral("Normal"));
            QCOMPARE(rowStyle(e, 1), QStringLiteral("Normal"));
            pressUndo(&w);
            QVERIFY(e.settle());
            QCOMPARE(rowStyle(e, 3), QStringLiteral("Normal"));
            QCOMPARE(w.session()->outlineOf(0, false).deepest(), 0);
        }
        for (const bool on : {true, false}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=Region", "B1=Sales", "A2=East", "B2=10", "A3=East", "B3=20", "A4=West", "B4=5"}, true)));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            QVERIFY(w.session()->setOutlineDirection(0, true, true, QStringLiteral("Outline Settings"), false, on).ok);
            e.select(QStringLiteral("A2"));
            const int steps = w.undoStack()->count();
            QVERIFY(w.subtotalIn(0, 9, {1}, true, false, true));
            QVERIFY(e.settle());
            QCOMPARE(w.undoStack()->count(), steps + 1);
            // rows: East, East, East Total (3), West, West Total (5), Grand Total (6)
            QCOMPARE(rowStyle(e, 3), on ? QStringLiteral("RowLevel_1") : QStringLiteral("Normal"));
            QCOMPARE(rowStyle(e, 5), on ? QStringLiteral("RowLevel_1") : QStringLiteral("Normal"));
            QCOMPARE(rowStyle(e, 6), QStringLiteral("Normal"));
            QCOMPARE(rowStyle(e, 1), QStringLiteral("Normal"));
        }
    }

    // An .ods copy keeps the look the level styles gave the summary lines (not their names), and says the setting is not kept.
    void aCopyAsOdsKeepsTheStylesAndSaysTheSettingIsNotKept()
    {
        EditWindow e;
        QVERIFY(e.open(outlineSheetWith(QString())));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setOutlineDirection(0, true, true, QStringLiteral("Outline Settings"), false, true).ok);
        e.select(QStringLiteral("A1"));
        QVERIFY(s->applyOutlineStyles(0, CellRange(), QStringLiteral("Apply Styles")).ok);
        QCOMPARE(rowStyle(e, 5), QStringLiteral("RowLevel_1"));
        const QString copy = e.folder.dir.filePath(QStringLiteral("levels.ods"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return copy; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        e.win.told.clear();
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QVERIFY(made.first().at(1).toBool());
        QVERIFY2(e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("automatic styles")), qPrintable(e.win.told.join(QLatin1Char('|'))));
        EditWindow again;
        QVERIFY(again.open(fileBytes(copy), QStringLiteral("levels.ods")));
        QVERIFY(again.settle());
        QVERIFY(!again.win.w.session()->sheetFormat(0).applyStyles);
        // (the names of the styles are not kept by the copy; the look each gives is: the outer level bold, the next italic)
        auto fontOf = [&](quint32 row) {
            const auto &st = again.win.w.session()->workbook()->styles();
            return st.font(st.formats[int(again.win.w.session()->calculation()->content(0, row, 0, false).style)].font);
        };
        QVERIFY(fontOf(5).bold && !fontOf(5).italic);
        QVERIFY(fontOf(4).italic && !fontOf(4).bold);
        QVERIFY(!fontOf(0).bold && !fontOf(0).italic);
    }

    // A level style gives a summary cell only the font look it sets (bold, italic): the cell keeps its number format, fill, border, and alignment, and its own font size, whichever way the
    // styles are made, and after a save and an open.
    void aLevelStyleKeepsTheLookOfTheSummaryCells()
    {
        const QString on = QStringLiteral("<sheetPr><outlinePr applyStyles=\"1\"/></sheetPr>");
        const Look plain = {164, 3, false, 11, QStringLiteral("Normal")};
        auto isStyled = [&](EditWindow &e, quint32 row) {
            const Look l = lookAt(e, row);
            return l.numFmt == 164 && l.fill == 3 && l.bold && l.size == 11 && l.style == QLatin1String("RowLevel_1");
        };
        // Apply Styles, and the file saved and opened again
        {
            EditWindow e;
            QVERIFY(e.open(levelBook(totalRows(true), on)));
            QVERIFY(e.settle());
            QCOMPARE(lookAt(e, 3), (Look{164, 3, false, 11, QStringLiteral("Normal")}));
            e.select(QStringLiteral("A1"));
            answerSettings(e.win.w, std::nullopt, true);
            e.win.w.act(QStringLiteral("outline.settings"))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(isStyled(e, 3), qPrintable(lookAt(e, 3).style));
            QCOMPARE(lookAt(e, 0), plain);
            e.win.w.setOutlineSettingsAsker(nullptr);
            e.win.w.setOutlineStylesAsker(nullptr);
            QVERIFY2(saveNow(e), "the save failed");
            EditWindow again;
            QVERIFY(again.open(fileBytes(e.path)));
            QVERIFY(again.settle());
            QVERIFY2(isStyled(again, 3), qPrintable(lookAt(again, 3).style));
            QCOMPARE(lookAt(again, 1), plain);
            // applied again to the file as it was saved: the same
            QVERIFY(again.win.w.session()->applyOutlineStyles(0, CellRange(), QStringLiteral("Apply Styles")).ok);
            QVERIFY2(isStyled(again, 3), qPrintable(lookAt(again, 3).style));
        }
        // Auto Outline
        {
            EditWindow e;
            QVERIFY(e.open(levelBook(totalRows(false), on)));
            QVERIFY(e.settle());
            e.win.w.act(QStringLiteral("outline.auto"))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(isStyled(e, 3), qPrintable(lookAt(e, 3).style));
            QCOMPARE(lookAt(e, 2), plain);
            QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Auto Outline"));
        }
        // Subtotal: the subtotal cells look as they do with the setting off, and are bold
        Look subtotalOn, subtotalOff;
        for (const bool setting : {true, false}) {
            EditWindow e;
            const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Region</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Sales</t></is></c></row>"
                                                "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>East</t></is></c><c r=\"B2\" s=\"1\"><v>10</v></c></row>"
                                                "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>East</t></is></c><c r=\"B3\" s=\"1\"><v>20</v></c></row>"
                                                "<row r=\"4\"><c r=\"A4\" t=\"inlineStr\"><is><t>West</t></is></c><c r=\"B4\" s=\"1\"><v>5</v></c></row>");
            QVERIFY(e.open(levelBook(rows, setting ? on : QString())));
            QVERIFY(e.settle());
            e.select(QStringLiteral("A2"));
            QVERIFY(e.win.w.subtotalIn(0, 9, {1}, true, false, true));
            QVERIFY(e.settle());
            (setting ? subtotalOn : subtotalOff) = lookAt(e, 3, 1);
            if (setting) QCOMPARE(lookAt(e, 3, 1).style, QStringLiteral("RowLevel_1"));
        }
        QVERIFY(subtotalOn.bold);
        QCOMPARE(subtotalOn.numFmt, subtotalOff.numFmt);
        QCOMPARE(subtotalOn.fill, subtotalOff.fill);
        QCOMPARE(subtotalOn.size, subtotalOff.size);
        // the other built-in styles are as they were: one that sets a fill, and one that sets a number format
        {
            EditWindow e;
            QVERIFY(e.open(levelBook(totalRows(false), QString())));
            QVERIFY(e.settle());
            QVERIFY(e.win.w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("A1")), QStringLiteral("Percent"), QStringLiteral("Cell Style")).ok);
            QCOMPARE(lookAt(e, 0).numFmt, 9);
            QCOMPARE(lookAt(e, 0).fill, 0u);   // (as before: a built-in style gives every part, so the style's own plain fill replaces the cell's)
            QVERIFY(e.win.w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("A2")), QStringLiteral("Good"), QStringLiteral("Cell Style")).ok);
            QVERIFY(lookAt(e, 1).fill != 3u);   // (a style that sets a fill replaces it)
            QCOMPARE(lookAt(e, 1).style, QStringLiteral("Good"));
        }
    }

    // A workbook's own RowLevel_1 with a custom look gives what its flags say (here, all of it): it is found by name, kept by a save and an open, and used again by Apply Styles. A file that
    // gives huge, negative, or no number as its level does not break the open.
    void aWorkbooksOwnLevelStyleIsKeptAndUsed()
    {
        const QString on = QStringLiteral("<sheetPr><outlinePr applyStyles=\"1\"/></sheetPr>");
        const QString custom = QStringLiteral("<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\"/>");
        const QString named = QStringLiteral("<cellStyle name=\"RowLevel_1\" xfId=\"1\" builtinId=\"1\"/>");
        EditWindow e;
        QVERIFY(e.open(levelBook(totalRows(true), on, custom, named, 2)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->applyOutlineStyles(0, CellRange(), QStringLiteral("Apply Styles")).ok);
        const Look l = lookAt(e, 3);
        QCOMPARE(l.style, QStringLiteral("RowLevel_1"));
        QCOMPARE(l.fill, 2u);   // (its own fill, as its flags give the fill)
        QCOMPARE(l.size, 14.0);
        QVERIFY(l.bold);
        QCOMPARE(l.numFmt, 0);   // (and its own number format: General)
        QCOMPARE(int(s->workbook()->styles().styleXfs.size()), 2);
        QVERIFY2(saveNow(e), "the save failed");
        const QByteArray styles = partOfFile(e.path, QStringLiteral("xl/styles.xml"));
        QCOMPARE(int(styles.count("name=\"RowLevel_1\"")), 1);
        EditWindow again;
        QVERIFY(again.open(fileBytes(e.path)));
        QVERIFY(again.settle());
        QCOMPARE(int(again.win.w.session()->workbook()->styles().styleXfs.size()), 2);
        QCOMPARE(lookAt(again, 3), l);
        QVERIFY(again.win.w.session()->applyOutlineStyles(0, CellRange(), QStringLiteral("Apply Styles")).ok);
        QCOMPARE(int(again.win.w.session()->workbook()->styles().styleXfs.size()), 2);
        QCOMPARE(lookAt(again, 3), l);
        // an iLevel that is huge, negative, not a number, or missing
        for (const QString &level : {QStringLiteral(" iLevel=\"99999999999999\""), QStringLiteral(" iLevel=\"-5\""), QStringLiteral(" iLevel=\"1000\""), QStringLiteral(" iLevel=\"abc\""), QString(), QStringLiteral(" iLevel=\"6\"")}) {
            EditWindow h;
            QVERIFY(h.open(levelBook(totalRows(true), on, custom, QStringLiteral("<cellStyle name=\"RowLevel_1\" xfId=\"1\" builtinId=\"1\"%1/>").arg(level), 2)));
            QVERIFY2(h.settle(), qPrintable(level));
            for (const auto &n : h.win.w.session()->workbook()->styles().cellStyles) QVERIFY2(n.level <= 6, qPrintable(level));
            QVERIFY2(h.win.w.session()->applyOutlineStyles(0, CellRange(), QStringLiteral("Apply Styles")).ok, qPrintable(level));
            QCOMPARE(lookAt(h, 3).style, QStringLiteral("RowLevel_1"));
            QVERIFY2(saveNow(h), qPrintable(level));
        }
    }

    // The setting is kept by the older binary form too, and a file that never had it is written as it was: a sheet with the summary rows above and no setting has the same outline element
    // the program wrote before the setting was known.
    void theSettingIsKeptByTheOlderBinaryFormAndAbsentIsWrittenAsBefore()
    {
        for (const bool setting : {true, false}) {
            EditWindow e;
            const QString pr = setting ? QStringLiteral("<sheetPr><outlinePr summaryBelow=\"0\" applyStyles=\"1\"/></sheetPr>") : QStringLiteral("<sheetPr><outlinePr summaryBelow=\"0\"/></sheetPr>");
            QVERIFY(e.open(outlineSheetWith(pr)));
            QVERIFY(e.settle());
            QCOMPARE(e.win.w.session()->sheetFormat(0).applyStyles, setting);
            const QString xls = e.folder.dir.filePath(QStringLiteral("copy.xls"));
            {
                QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
                QVERIFY(e.win.w.saveAs(xls, true));
                QVERIFY(exported.count() > 0 || exported.wait(20000));
                QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            }
            QVERIFY2(!e.win.told.join(QLatin1Char('|')).contains(QLatin1String("automatic styles")), qPrintable(e.win.told.join(QLatin1Char('|'))));
            Window old;
            QVERIFY(old.open(xls));
            QCOMPARE(old.w.session()->sheetFormat(0).applyStyles, setting);
            QVERIFY(!old.w.session()->sheetFormat(0).summaryBelow);
            // (a workbook that was read from the older form is written in full: its outline element)
            const QString back = e.folder.dir.filePath(QStringLiteral("back.xlsx"));
            QSignalSpy exported(&old.w, &CrunchWindow::copyExported);
            QVERIFY(old.w.saveAs(back, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY(exported.first().at(1).toBool());
            const QByteArray xml = partOfFile(back, QStringLiteral("xl/worksheets/sheet1.xml"));
            const qsizetype at = xml.indexOf("<outlinePr");
            QVERIFY2(at >= 0, xml.left(600).constData());
            const QByteArray element = xml.mid(at, xml.indexOf("/>", at) + 2 - at);
            QCOMPARE(element, setting ? QByteArray("<outlinePr applyStyles=\"1\" summaryBelow=\"0\" summaryRight=\"1\"/>") : QByteArray("<outlinePr summaryBelow=\"0\" summaryRight=\"1\"/>"));
        }
    }

    // Apply Styles after a change of the setting in the box is one step of Undo, and Undo puts back both.
    void applyStylesAfterASettingChangeIsOneStep()
    {
        EditWindow e;
        QVERIFY(e.open(levelBook(totalRows(true), QString())));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A1"));
        answerSettings(w, true, true);
        const int steps = w.undoStack()->count();
        w.act(QStringLiteral("outline.settings"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(w.undoStack()->undoText(), QStringLiteral("Apply Styles"));
        QVERIFY(w.session()->sheetFormat(0).applyStyles);
        QCOMPARE(lookAt(e, 3).style, QStringLiteral("RowLevel_1"));
        pressUndo(&w);
        QVERIFY(e.settle());
        QVERIFY(!w.session()->sheetFormat(0).applyStyles);
        QCOMPARE(lookAt(e, 3).style, QStringLiteral("Normal"));
        w.setOutlineSettingsAsker(nullptr);
        w.setOutlineStylesAsker(nullptr);
    }

    // A workbook with no list of named styles: Auto Outline and Subtotal keep what they make and leave the styles, saying why; Apply Styles says why, and changes nothing.
    void aWorkbookWithNoNamedStylesKeepsTheOutline()
    {
        {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4==SUM(A1:A3)"})));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            QVERIFY(w.session()->setOutlineDirection(0, true, true, QStringLiteral("Outline Settings"), false, true).ok);
            const int steps = w.undoStack()->count();
            w.act(QStringLiteral("outline.auto"))->trigger();
            const QString said = w.statusText();   // (before the sheet is calculated again: that says "Ready")
            QVERIFY(e.settle());
            QCOMPARE(w.undoStack()->count(), steps + 1);
            QVERIFY(w.session()->outlineOf(0, false).deepest() > 0);
            QCOMPARE(rowStyle(e, 3), QStringLiteral("Normal"));
            QVERIFY2(said.contains(QLatin1String("no place to keep the style")), qPrintable(said));
            // Apply Styles: said, and nothing done
            answerSettings(w, std::nullopt, true);
            e.select(QStringLiteral("A1"));
            e.win.told.clear();
            w.act(QStringLiteral("outline.settings"))->trigger();
            QCOMPARE(w.undoStack()->count(), steps + 1);
            QVERIFY2(e.win.told.join(QLatin1Char('|')).contains(QLatin1String("no place to keep the style")), qPrintable(e.win.told.join(QLatin1Char('|'))));
            w.setOutlineSettingsAsker(nullptr);
            w.setOutlineStylesAsker(nullptr);
        }
        {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=Region", "B1=Sales", "A2=East", "B2=10", "A3=East", "B3=20", "A4=West", "B4=5"})));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            QVERIFY(w.session()->setOutlineDirection(0, true, true, QStringLiteral("Outline Settings"), false, true).ok);
            e.select(QStringLiteral("A2"));
            QVERIFY(w.subtotalIn(0, 9, {1}, true, false, true));
            const QString said = w.statusText();
            QVERIFY(e.settle());
            QVERIFY(w.session()->outlineOf(0, false).deepest() > 0);
            QCOMPARE(rowStyle(e, 3), QStringLiteral("Normal"));
            QVERIFY2(said.contains(QLatin1String("no place to keep the style")), qPrintable(said));
        }
    }

    // Past the most summary lines styled at once (kMaxOutlineStyled): Auto Outline keeps its outline and skips the styles, saying nothing about selecting; Apply Styles says so. The styling of a
    // sheet that reaches the limit takes the time printed.
    void pastTheLimitAutoOutlineKeepsTheOutlineAndSkipsTheStyles()
    {
        const QString on = QStringLiteral("<sheetPr><outlinePr applyStyles=\"1\"/></sheetPr>");
        const int limit = int(crunch::EditSession::kMaxOutlineStyled);
        {
            EditWindow e;
            QVERIFY(e.open(levelBook(groupRows(limit + 1, false), on)));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            e.win.told.clear();
            w.act(QStringLiteral("outline.auto"))->trigger();
            QVERIFY(e.settle());
            QVERIFY(w.session()->outlineOf(0, false).deepest() > 0);
            QCOMPARE(rowStyle(e, 2), QStringLiteral("Normal"));
            QVERIFY2(!w.statusText().contains(QLatin1String("Select")) && e.win.told.isEmpty(), qPrintable(w.statusText() + e.win.told.join(QLatin1Char('|'))));
            QVERIFY(w.statusText().contains(QLatin1String("Outline made")));
            // Apply Styles keeps its message
            answerSettings(w, std::nullopt, true);
            e.select(QStringLiteral("A1"));
            const int steps = w.undoStack()->count();
            w.act(QStringLiteral("outline.settings"))->trigger();
            QCOMPARE(w.undoStack()->count(), steps);
            QVERIFY2(e.win.told.join(QLatin1Char('|')).contains(QLatin1String("Select fewer")), qPrintable(e.win.told.join(QLatin1Char('|'))));
            w.setOutlineSettingsAsker(nullptr);
            w.setOutlineStylesAsker(nullptr);
        }
        {
            EditWindow e;
            QVERIFY(e.open(levelBook(groupRows(limit, true), on)));
            QVERIFY(e.settle());
            QElapsedTimer clock;
            clock.start();
            int styled = 0;
            QVERIFY(e.win.w.session()->applyOutlineStyles(0, CellRange(), QStringLiteral("Apply Styles"), &styled).ok);
            qInfo("styling %d summary lines took %.2f seconds", styled, clock.elapsed() / 1000.0);
            QCOMPARE(styled, limit);
            QCOMPARE(rowStyle(e, 2), QStringLiteral("RowLevel_1"));
            QCOMPARE(rowStyle(e, 3 * (limit - 1) + 2), QStringLiteral("RowLevel_1"));
        }
    }

    // A sheet whose summaries are above the rows (and to the left of the columns) has the buttons on the line before a group.
    void aSheetWithItsSummariesAboveIsRead()
    {
        EditWindow e;
        QVERIFY(e.open(outlineSheet(false)));
        const Outline o = e.win.w.session()->outlineOf(0, false);
        const auto groups = o.groups(0, 100);
        QCOMPARE(groups[0].summary, qint64(0));
        QCOMPARE(groups[1].summary, qint64(1));
    }
};

JP_TEST_CLASS(CrunchOutlineTests)
#include "tst_crunch_outline.moc"
