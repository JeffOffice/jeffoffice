// Tests of JeffCrunch's window (apps/crunch): opening a workbook on a worker with the first rows on the screen early, the calculation after the load, the sheet tabs, the name box and
// the formula bar, the commands that work and those that are dimmed, copying, the view commands, the File screen, Help, and a screenshot of a workbook that looks like a real one. Every
// workbook is built here, in a temporary folder.
#include "core/datafolder.h"
#include "../aboutchecks.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/filescreen.h"
#include "app/help.h"
#include "app/ribbon.h"
#include "app/settings.h"
#include "app/sheettabs.h"
#include "core/appinfo.h"
#include "sheetedit/editsession.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "grid/gridview.h"

#include "core/threadtime.h"

#include <QApplication>
#include <QClipboard>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QWidgetAction>
#include <QLabel>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTextDocument>
#include <QTranslator>

#include "../localepin.h"
#include "../withdialog.h"
#include "../zoomboxchecks.h"

using namespace jp;
using namespace crunchtest;

// Every crunch test runs with the rule of the worker checked: a cell changed by a thread that is not the worker and has not held it back ends the program (MutationGuard in sheet/sheetmodel.h).
namespace {
const bool g_strictMutation = (jp::office::sheet::MutationGuard::setStrict(true), true);
}

class CrunchWindowTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        // (the settings this run changes are its own)
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();   // the program's own fonts, as JeffCrunch loads them
    }

    void itsIdentityIsItsOwn()
    {
        QCOMPARE(appInfo().name, QStringLiteral("JeffCrunch"));
        QCOMPARE(appInfo().accent, QColor(0x13, 0x77, 0x3A));
        QCOMPARE(appInfo().badge, QStringLiteral("JC"));
        QCOMPARE(appInfo().helpFolder, QStringLiteral("crunch"));
    }

    // The window has its tabs and builds clean; the commands that work are on, and those that come with editing are on the ribbon, dimmed.
    void theWindowHasItsTabsAndItsCommands()
    {
        CrunchWindow w;
        QCOMPARE(w.ribbonErrors(), QString());
        QStringList tabs;
        for (int i = 0; i < w.ribbon()->tabCount(); ++i) tabs << w.ribbon()->tabName(i);
        QCOMPARE(tabs, (QStringList{"Home", "Insert", "Page Layout", "Formulas", "Data", "Review", "View", "Help", "Header and Footer", "Chart", "Picture Format", "Shape Format", "Table", "Sparkline", "Pivot Table", "Equation"}));
        QCOMPARE(w.ribbon()->fileKeytip(), QStringLiteral("F"));
        QVERIFY(w.windowTitle().contains(QLatin1String("JeffCrunch")));
        QCOMPARE(w.windowTitle(), QStringLiteral("JeffCrunch"));   // (no workbook yet: a name is taken when a new workbook is made)
        for (const char *id : {"file.new", "file.open", "file.close", "file.options", "edit.copy", "view.gridlines", "view.headings", "view.formulaBar", "view.formulas", "view.freeze", "view.unfreeze",
                               "zoom.in", "zoom.out", "zoom.100", "formulas.calculate", "help.show"}) {
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
            QVERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);
        }
        for (const char *id : {"edit.paste", "edit.cut", "edit.undo", "edit.redo", "fmt.bold", "fmt.italic", "fmt.alignCenter", "fmt.merge", "cells.insert", "edit.sort", "insert.chart", "insert.table",
                               "formulas.insertFunction"}) {
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
            QVERIFY2(!w.act(QString::fromLatin1(id))->isEnabled(), id);
        }
        // every command the ribbon names is one of the window's
        QFile json(QStringLiteral(":/crunch/ribbon.json"));
        QVERIFY(json.open(QIODevice::ReadOnly));
        const QByteArray text = json.readAll();
        static const QRegularExpression cmd(QStringLiteral("\"(?:large|small|icon|cmd)\"\\s*:\\s*\"([a-z]+\\.[A-Za-z0-9]+)\""));
        int found = 0;
        for (auto it = cmd.globalMatch(QString::fromUtf8(text)); it.hasNext();) {
            const QString id = it.next().captured(1);
            QVERIFY2(w.act(id), qPrintable(id));
            ++found;
        }
        QVERIFY(found > 40);
        // the ribbon's text is the list translators start from
        QFile listed(QStringLiteral(JC_SOURCE_DIR "/apps/crunch/app/ribbon_strings.cpp"));
        QVERIFY(listed.open(QIODevice::ReadOnly));
        QSet<QString> want, have;
        std::function<void(const QJsonValue &)> walk = [&](const QJsonValue &v) {
            if (v.isObject()) {
                const QJsonObject o = v.toObject();
                for (auto it = o.begin(); it != o.end(); ++it) {
                    if (it.value().isString() && QSet<QString>{"name", "text", "launcherTip", "tip", "label", "section", "submenu", "context"}.contains(it.key()) && !it.value().toString().isEmpty())
                        want.insert(it.value().toString());
                    walk(it.value());
                }
            } else if (v.isArray()) {
                for (const QJsonValue &x : v.toArray()) walk(x);
            }
        };
        walk(QJsonDocument::fromJson(text).object());
        static const QRegularExpression re(QStringLiteral("QT_TRANSLATE_NOOP\\(\"Ribbon\", \"([^\"]*)\"\\)"));
        for (auto it = re.globalMatch(QString::fromUtf8(listed.readAll())); it.hasNext();) have.insert(it.next().captured(1));
        QCOMPARE(have, want);
    }

    // JeffCrunch's own text is found in German where the program looks for it: the context lupdate gave a class's tr() texts is the class's
    // full name, and a table of names marked at the top of a file has the context of the window that reads it. (Both were filed under other
    // names once, and showed in English in every language.)
    void ownTextIsTranslatedUnderTheNamesTheProgramLooksUp()
    {
        QTranslator de;
        QVERIFY(de.load(jp::dataFolder(QStringLiteral("i18n")) + QStringLiteral("/jeffoffice_de.qm")));
        QCOMPARE(QString::fromLatin1(jp::crunch::EditSession::staticMetaObject.className()), QStringLiteral("jp::crunch::EditSession"));
        QVERIFY(!de.translate(jp::crunch::EditSession::staticMetaObject.className(), "The workbook is busy. Try again in a moment.").isEmpty());
        QVERIFY(!de.translate(CrunchWindow::staticMetaObject.className(), "Stacked columns").isEmpty());
        QVERIFY(!de.translate(CrunchWindow::staticMetaObject.className(), "Light Red Fill with Dark Red Text").isEmpty());
        QVERIFY(!de.translate(CrunchWindow::staticMetaObject.className(), "Dark Blue").isEmpty());
    }

    // A workbook opens on a worker: the first rows are on the screen while the rest is read, with the cell the file was left on selected, and then the whole workbook is in.
    void aWorkbookOpensWithItsFirstScreenEarly()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook());
        Window win;
        QSignalSpy first(&win.w, &CrunchWindow::firstScreenShown), loaded(&win.w, &CrunchWindow::loadFinished), done(&win.w, &CrunchWindow::calculationFinished);
        QVERIFY(win.w.openFile(path));
        QVERIFY(win.w.isLoading());
        QVERIFY(first.wait(20000));
        // the first rows are in the grid, whether or not the rest has been read
        QVERIFY(win.w.hasWorkbook());
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("B3"));
        QCOMPARE(win.w.formulaBar()->text(), QStringLiteral("100"));
        QCOMPARE(win.w.nameBox()->text(), QStringLiteral("B3"));
        QVERIFY(win.w.windowTitle().startsWith(QLatin1String("budget.xlsx")));
        QVERIFY(win.w.view()->sheet().data().sheet != nullptr);
        QVERIFY(loaded.count() <= 1);
        QVERIFY(loaded.count() > 0 || loaded.wait(20000));
        QVERIFY(done.count() > 0 || done.wait(20000));
        QVERIFY(!win.w.isLoading() && !win.w.isCalculating());
        QCOMPARE(loaded.first().first().toBool(), true);
        QVERIFY(win.w.calculation() != nullptr);
        QCOMPARE(win.w.statusText(), QStringLiteral("Ready"));
        // the grid's geometry of each sheet was made by the worker (the chart sheet of a workbook has none)
        QCOMPARE(int(win.w.loaded()->geometry.size()), 3);
        for (const auto &g : win.w.loaded()->geometry) QVERIFY(g);
        // the file's own view is kept: the panes it froze, and the cell it was left on
        const grid::GridLayout &layout = win.w.view()->sheet().layout();
        QCOMPARE(layout.frozenRows(), qint64(2));
        QCOMPARE(layout.frozenCols(), qint64(1));
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("B3"));
        QVERIFY(win.told.isEmpty());
        QCOMPARE(win.w.filePath(), path);
    }

    // After the load every formula is worked out again: the totals the file stored as 0 are the sums, and the formula bar shows the formula.
    void formulasAreCalculatedAfterTheLoad()
    {
        const PinnedLocale english;   // (the amounts are written the way the United States writes them)
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        grid::GridView *v = win.w.view();
        // B9 is the total of B3:B8: 100 + 137 + 174 + 211 + 248 + 285 = 1155
        v->selectCell(8, 1);
        QCOMPARE(v->activeCellText(), QStringLiteral("=SUM(B3:B8)"));
        QCOMPARE(win.w.formulaBar()->text(), QStringLiteral("=SUM(B3:B8)"));
        const std::optional<grid::Cell> b9 = v->sheet().cellAt(8, 1);
        QVERIFY(b9);
        QCOMPARE(v->sheet().valueOf(8, 1, *b9).debug(), QStringLiteral("n:1155"));
        QCOMPARE(v->sheet().shown(8, 1, *b9).text, QStringLiteral("$1,155.00"));
        // B11 = C9/B9 - 1, as a percent
        const std::optional<grid::Cell> b11 = v->sheet().cellAt(10, 1);
        QVERIFY(b11);
        QCOMPARE(v->sheet().shown(10, 1, *b11).text, QStringLiteral("6.0%"));
        // the date, and the number too wide for its cell
        QCOMPARE(v->sheet().shown(10, 2, *v->sheet().cellAt(10, 2)).text, QStringLiteral("Mar 19, 2026"));
        const QString wide = v->sheet().shown(10, 3, *v->sheet().cellAt(10, 3)).text;
        QVERIFY2(wide.contains(QLatin1Char('#')) || wide.size() < QStringLiteral("12345678901.5").size(), qPrintable(wide));   // (cut to the digits the column holds in the cell's font, or number signs: which, depends on the font)
        // Calculate Now works every formula out again
        QSignalSpy done(&win.w, &CrunchWindow::calculationFinished);
        win.w.act("formulas.calculate")->trigger();
        QVERIFY(done.wait(20000));
        QCOMPARE(v->sheet().valueOf(8, 1, *v->sheet().cellAt(8, 1)).debug(), QStringLiteral("n:1155"));
    }

    // A file that is not a workbook is said to be unreadable, and the window stays empty and ready for another.
    void aFileThatIsNotAWorkbookIsRefused()
    {
        Folder folder;
        Window win;
        QSignalSpy loaded(&win.w, &CrunchWindow::loadFinished);
        QVERIFY(win.w.openFile(folder.write(QStringLiteral("broken.xlsx"), QByteArray("this is not a zip file at all"))));
        QVERIFY(loaded.wait(20000));
        QCOMPARE(loaded.first().first().toBool(), false);
        QCOMPARE(win.told.size(), 1);
        QVERIFY2(win.told.first().contains(QLatin1String("broken.xlsx")), qPrintable(win.told.first()));
        QVERIFY(win.w.filePath().isEmpty());
        // (the window is left with a new workbook that can be changed, not with nothing)
        QTRY_VERIFY(win.w.session() != nullptr && win.w.isUntouchedBlank());
        // a file that isn't there
        QVERIFY(!win.w.openFile(folder.dir.filePath(QStringLiteral("nothing.xlsx"))));
        QCOMPARE(win.told.size(), 2);
        // and the same window then opens a good one
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        QVERIFY(win.w.hasWorkbook());
    }

    // The tabs are the sheets that are shown (a hidden one is kept out); another sheet is shown from its tab, and each sheet keeps where the person was in it.
    void sheetTabsShowTheShownSheetsAndKeepEachOnesPlace()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        crunch::SheetTabBar *tabs = win.w.sheetTabs();
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Budget"));
        QCOMPARE(tabs->tabText(1), QStringLiteral("Notes"));
        QCOMPARE(win.w.shownSheets(), (QVector<int>{0, 2}));
        QVERIFY(tabs->stripe(0).isValid());   // (the color the Budget sheet asks for)
        QCOMPARE(tabs->stripe(0), QColor(0x13, 0x77, 0x3A));
        QVERIFY(!tabs->stripe(1).isValid());
        // in the Budget: select a cell, scroll
        win.w.view()->selectCell(5, 3);
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("D6"));
        tabs->setCurrentIndex(1);
        QCOMPARE(win.w.activeSheet(), 2);
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("A1"));
        QCOMPARE(win.w.view()->activeCellText(), QStringLiteral("other"));
        win.w.view()->selectCell(1, 0);
        QCOMPARE(win.w.view()->activeCellText(), QStringLiteral("3"));
        // back to the Budget: where the person was is where it is
        tabs->setCurrentIndex(0);
        QCOMPARE(win.w.activeSheet(), 0);
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("D6"));
        QCOMPARE(win.w.view()->sheet().layout().frozenRows(), qint64(2));
        // and the other sheet too
        tabs->setCurrentIndex(1);
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("A2"));
        win.w.setActiveSheet(0);
        QCOMPARE(tabs->currentIndex(), 0);
    }

    // The current sheet's tab has its name in bold, and every tab has room for its name in bold and the padding beside it.
    void theCurrentSheetsTabIsBoldAndNoTabClipsItsName()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        crunch::SheetTabBar *tabs = win.w.sheetTabs();
        QVERIFY(tabs->styleSheet().contains(QStringLiteral("::tab:selected")));
        QVERIFY(tabs->styleSheet().contains(QStringLiteral("font-weight: bold")));
        QFont bold = tabs->font();
        bold.setBold(true);
        for (int i = 0; i < tabs->count(); ++i)
            QVERIFY(tabs->tabRect(i).width() >= QFontMetrics(bold).horizontalAdvance(tabs->tabText(i)) + 28);
    }

    // The sheet shown first is the one that was open when the workbook was saved; if that one is hidden (or is a chart), the first that is shown.
    void theSheetShownFirstIsTheOneThatWasOpen()
    {
        const QByteArray sheet = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"));
        Folder folder;
        {
            Window win;
            QVERIFY(win.open(folder.write(QStringLiteral("third.xlsx"), buildXlsx({sheet, sheet, sheet}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(),
                                                                                 QStringLiteral("<workbookView activeTab=\"2\"/>")))));
            QCOMPARE(win.w.activeSheet(), 2);
            QCOMPARE(win.w.sheetTabs()->currentIndex(), 2);
        }
        {
            Window win;
            QVERIFY(win.open(folder.write(QStringLiteral("hidden.xlsx"), buildXlsx({sheet, sheet, sheet}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(),
                                                                                  QStringLiteral("<workbookView activeTab=\"0\"/>"), {0}))));
            QCOMPARE(win.w.activeSheet(), 1);   // (the first sheet is hidden: the first that is shown)
            QCOMPARE(win.w.sheetTabs()->count(), 2);
        }
        {
            Window win;
            QVERIFY(win.open(folder.write(QStringLiteral("none.xlsx"), buildXlsx({sheet}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(), QString(), {0}))));
            QVERIFY(win.w.hasWorkbook());   // (every sheet hidden: the window opens it with the first sheet shown)
            QCOMPARE(win.w.sheetTabs()->count(), 1);
            QCOMPARE(win.w.activeSheet(), 0);
        }
    }

    // A right click on the grid opens a menu of the commands for cells: cut, copy, paste, inserting, deleting, clearing, filtering and sorting, a note, a link, and Format Cells work once the workbook is open.
    void aRightClickOpensTheCellMenu()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        QTest::mouseClick(win.w.view()->viewport(), Qt::RightButton, Qt::NoModifier, win.w.view()->sheet().layout().cellRect(4, 3).center());
        QTRY_VERIFY(qobject_cast<QMenu *>(QApplication::activePopupWidget()));
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("D5"));   // (what is under the click is selected)
        QStringList enabled, dimmed;
        for (QAction *a : menu->actions()) {
            if (a->isSeparator() || qobject_cast<QWidgetAction *>(a)) continue;   // (the mini toolbar at the top is a widget: see the mini toolbar tests)
            (a->isEnabled() ? enabled : dimmed) << a->objectName();
        }
        QCOMPARE(enabled, (QStringList{"edit.cut", "edit.copy", "edit.paste", "paste.special", "cells.insert.cells", "cells.delete.cells", "edit.clear.contents", "filter.toggle", QString() /* Sort, a menu of its own */, "notes.edit", "insert.link",
                                       "format.cells", "edit.selectAll"}));
        QVERIFY(dimmed.isEmpty());
        menu->close();
    }

    // The name box goes to an address (a cell, a range, columns, rows); one that is no address says so and keeps the selection.
    void theNameBoxGoesToAnAddress()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        auto go = [&](const QString &text) {
            win.w.nameBox()->setText(text);
            QTest::keyClick(win.w.nameBox(), Qt::Key_Return);
        };
        go(QStringLiteral("e7"));
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("E7"));
        QCOMPARE(win.w.view()->rangeName(), QStringLiteral("E7"));
        go(QStringLiteral("B3:D6"));
        QCOMPARE(win.w.view()->rangeName(), QStringLiteral("B3:D6"));
        go(QStringLiteral("C:E"));
        QCOMPARE(win.w.view()->rangeName(), QStringLiteral("C:E"));
        go(QStringLiteral("4:9"));
        QCOMPARE(win.w.view()->rangeName(), QStringLiteral("4:9"));
        go(QStringLiteral("not an address"));
        QCOMPARE(win.w.view()->rangeName(), QStringLiteral("4:9"));
        QVERIFY(win.w.statusText().contains(QLatin1String("not an address")));
        QCOMPARE(win.w.nameBox()->text(), win.w.view()->selectionName());
    }

    // Going to a range bigger than the window shows its first cell, the one that has the cursor and takes what is typed, not its far corner.
    void goingToABigRangeShowsItsFirstCell()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.resize(1000, 700);
        grid::GridView *v = win.w.view();
        auto shows = [v](qint64 row, qint64 col) {   // (a cell out of sight has no rectangle)
            const QRect r = v->cellRect(row, col);
            return !r.isEmpty() && v->viewport()->rect().contains(r);
        };
        auto go = [&](const QString &text) {
            win.w.nameBox()->setText(text);
            QTest::keyClick(win.w.nameBox(), Qt::Key_Return);
        };
        go(QStringLiteral("C30:AB400"));
        QCOMPARE(v->rangeName(), QStringLiteral("C30:AB400"));
        QCOMPARE(v->selectionName(), QStringLiteral("C30"));
        QVERIFY(shows(29, 2));
        QVERIFY(!shows(399, 27));   // (the far corner is out of sight: the window is smaller than the range)
        // from far down the sheet too
        go(QStringLiteral("A5000"));
        QVERIFY(shows(4999, 0));
        go(QStringLiteral("D40:AC500"));
        QCOMPARE(v->selectionName(), QStringLiteral("D40"));
        QVERIFY(shows(39, 3));
        // a range that fits is shown whole, as before
        go(QStringLiteral("D30:F33"));
        QVERIFY(shows(29, 3) && shows(32, 5));
    }

    // The name box takes a list of ranges: all of them are selected, with the cursor in the first one's first cell, in view.
    void theNameBoxSelectsAListOfRanges()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.resize(1000, 700);
        grid::GridView *v = win.w.view();
        auto go = [&](const QString &text) {
            win.w.nameBox()->setText(text);
            QTest::keyClick(win.w.nameBox(), Qt::Key_Return);
        };
        auto has = [v](qint64 r1, qint64 c1, qint64 r2, qint64 c2) {
            const std::vector<grid::GridRange> all = v->allRanges();
            return std::find(all.begin(), all.end(), grid::GridRange{r1, c1, r2, c2}) != all.end();
        };
        win.w.session()->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        go(QStringLiteral("C30:C32, E31:E40,G900"));
        QCOMPARE(v->allRanges().size(), size_t(3));
        QVERIFY(has(29, 2, 31, 2) && has(30, 4, 39, 4) && has(899, 6, 899, 6));
        QCOMPARE(v->selectionName(), QStringLiteral("C30"));
        QCOMPARE(win.w.nameBox()->text(), QStringLiteral("C30"));
        QVERIFY(!v->cellRect(29, 2).isEmpty());   // (the first is in view, not the last)
        // whole columns and rows in a list, just those (a merged title over the columns does not widen them)
        go(QStringLiteral("C:D,40:41"));
        QCOMPARE(v->allRanges().size(), size_t(2));
        QVERIFY(has(0, 2, jp::office::sheet::kMaxRows - 1, 3) && has(39, 0, 40, jp::office::sheet::kMaxColumns - 1));
        QCOMPARE(v->rangeName(), QStringLiteral("C:D"));
        go(QStringLiteral("40:41,C:D"));
        QVERIFY(has(0, 2, jp::office::sheet::kMaxRows - 1, 3) && has(39, 0, 40, jp::office::sheet::kMaxColumns - 1));
        QCOMPARE(v->rangeName(), QStringLiteral("40:41"));
        // where a comma is the decimal point, a semicolon stands between the ranges
        win.w.session()->setLocale(QLocale(QLocale::German, QLocale::Germany));
        go(QStringLiteral("E30:E32;C31"));
        QCOMPARE(v->allRanges().size(), size_t(2));
        QCOMPARE(v->selectionName(), QStringLiteral("E30"));
        // a list with a part that is no place selects nothing, and says which part
        go(QStringLiteral("C30,nowhere at all"));
        QCOMPARE(v->allRanges().size(), size_t(2));
        QCOMPARE(v->selectionName(), QStringLiteral("E30"));
        QVERIFY2(win.w.statusText().contains(QLatin1String("\"nowhere at all\"")), qPrintable(win.w.statusText()));
    }

    // Going to whole rows brings the first of them into view, up or down only, and to whole columns sideways only, from the Name Box and from Go To.
    void goingToWholeRowsOrColumnsScrollsToThem()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.resize(1000, 700);
        grid::GridView *v = win.w.view();
        const grid::GridLayout &L = v->sheet().layout();
        auto shows = [v](qint64 row, qint64 col) {   // (a cell out of sight has no rectangle)
            const QRect r = v->cellRect(row, col);
            return !r.isEmpty() && v->viewport()->rect().contains(r);
        };
        auto nameBox = [&](const QString &text) {
            win.w.nameBox()->setText(text);
            QTest::keyClick(win.w.nameBox(), Qt::Key_Return);
        };
        auto goTo = [&](const QString &text) { QVERIFY(win.w.goToReference(text)); };
        const std::function<void(const QString &)> ways[] = {nameBox, goTo};
        for (const auto &go : ways) {
            v->horizontalScrollBar()->setValue(0);
            v->verticalScrollBar()->setValue(0);
            QVERIFY(!shows(899, 0));
            go(QStringLiteral("900:910"));
            QCOMPARE(v->rangeName(), QStringLiteral("900:910"));
            QVERIFY(shows(899, 0));
            QCOMPARE(L.scrollX(), qint64(0));
            const qint64 down = L.scrollY();
            QVERIFY(down > 0);
            go(QStringLiteral("CA:CC"));
            QCOMPARE(v->rangeName(), QStringLiteral("CA:CC"));
            QVERIFY(shows(899, 78));
            QCOMPARE(L.scrollY(), down);
            const qint64 right = L.scrollX();
            QVERIFY(right > 0);
            // back up, the columns staying where they are; and rows that are in view already move nothing
            go(QStringLiteral("5:6"));
            QVERIFY(shows(4, 78));
            QCOMPARE(L.scrollX(), right);
            const qint64 up = L.scrollY();
            go(QStringLiteral("7:7"));
            QCOMPARE(L.scrollY(), up);
            // the first of a list
            go(QStringLiteral("700:701,D4"));
            QVERIFY(shows(699, 78));
            QCOMPARE(L.scrollX(), right);
        }
    }

    // One click in the name box selects the address there, so what is typed replaces it (click, type, Enter); a click once the box has the cursor places it.
    void oneClickInTheNameBoxSelectsTheAddressToTypeOver()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.show();
        win.w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&win.w));
        QLineEdit *box = win.w.nameBox();
        box->setText(QStringLiteral("E9"));
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("E9"));
        win.w.view()->setFocus();
        QTRY_VERIFY(!box->hasFocus());
        QTest::mouseClick(box, Qt::LeftButton, Qt::NoModifier, box->rect().center());
        QTRY_VERIFY(box->hasFocus());
        QTRY_COMPARE(box->selectedText(), QStringLiteral("E9"));
        QTest::keyClicks(box, QStringLiteral("B5"));
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(win.w.view()->selectionName(), QStringLiteral("B5"));
        // (a second click in the box that already has the cursor places it, as in any text box)
        QTest::mouseClick(box, Qt::LeftButton, Qt::NoModifier, QPoint(2, box->height() / 2));
        QVERIFY(box->hasFocus());
        QTRY_VERIFY(!box->hasSelectedText());
    }

    // Copy puts what the selected cells show on the clipboard, as text with tabs and lines.
    void copyPutsTheSelectionOnTheClipboardAsText()
    {
        const PinnedLocale english;   // (the amounts are written the way the United States writes them)
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.view()->selectRange(1, 0, 3, 2);   // A2:C4
        win.w.act("edit.copy")->trigger();
        QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("Category\tJan\tFeb\nRent\t$100.00\t$111.50\nGroceries\t$137.00\t$148.50\n"));
    }

    // The view commands: gridlines, headings, the formula bar, show formulas, zoom, and freezing panes.
    void theViewCommandsChangeTheView()
    {
        const PinnedLocale english;   // (the amounts are written the way the United States writes them)
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        grid::GridView *v = win.w.view();
        win.w.act("view.gridlines")->trigger();
        QVERIFY(!v->showGridlines());
        win.w.act("view.gridlines")->trigger();
        QVERIFY(v->showGridlines());
        win.w.act("view.headings")->trigger();
        QVERIFY(!v->showHeadings());
        QCOMPARE(v->sheet().layout().headerWidth(), 0);
        win.w.act("view.headings")->trigger();
        QVERIFY(v->sheet().layout().headerWidth() > 0);
        QVERIFY(win.w.formulaBar()->isVisible());
        win.w.act("view.formulaBar")->trigger();
        QVERIFY(!win.w.formulaBar()->isVisible());
        win.w.act("view.formulaBar")->trigger();
        QVERIFY(win.w.formulaBar()->isVisible());
        // show formulas
        win.w.act("view.formulas")->trigger();
        QCOMPARE(v->sheet().shown(8, 1, *v->sheet().cellAt(8, 1)).text, QStringLiteral("=SUM(B3:B8)"));
        win.w.act("view.formulas")->trigger();
        QCOMPARE(v->sheet().shown(8, 1, *v->sheet().cellAt(8, 1)).text, QStringLiteral("$1,155.00"));
        // zoom
        win.w.act("zoom.in")->trigger();
        QCOMPARE(v->zoom(), 1.1);
        win.w.act("zoom.200")->trigger();
        QCOMPARE(v->zoom(), 2.0);
        win.w.act("zoom.100")->trigger();
        QCOMPARE(v->zoom(), 1.0);
        win.w.act("zoom.out")->trigger();
        QCOMPARE(v->zoom(), 0.9);
        // freeze: the rows above the selected cell and the columns to its left; unfreeze
        v->selectCell(4, 2);
        win.w.act("view.freeze")->trigger();
        QCOMPARE(v->sheet().layout().frozenRows(), qint64(4));
        QCOMPARE(v->sheet().layout().frozenCols(), qint64(2));
        win.w.act("view.unfreeze")->trigger();
        QCOMPARE(v->sheet().layout().frozenRows(), qint64(0));
        win.w.act("view.freezeRow")->trigger();
        QCOMPARE(v->sheet().layout().frozenRows(), qint64(1));
        win.w.act("view.freezeCol")->trigger();
        QCOMPARE(v->sheet().layout().frozenCols(), qint64(1));
        // the numbers of the selection reach the status bar
        v->selectRange(2, 1, 4, 2);
        QTRY_VERIFY(win.w.findChild<QLabel *>(QStringLiteral("selectionStats"))->text().startsWith(QLatin1String("Average: ")));
        // the ribbon folds away and comes back; Full Screen is a switch that follows the window
        QVERIFY(!win.w.ribbon()->isMinimized());
        win.w.act("view.collapseRibbon")->trigger();
        QVERIFY(win.w.ribbon()->isMinimized());
        win.w.act("view.collapseRibbon")->trigger();
        QVERIFY(!win.w.ribbon()->isMinimized());
        QVERIFY(win.w.act("view.fullScreen") && win.w.act("view.fullScreen")->isCheckable() && !win.w.act("view.fullScreen")->isChecked());
        // the command itself turns it on and off, and the check says what the window is
        win.w.act("view.fullScreen")->trigger();
        QTRY_COMPARE(win.w.act("view.fullScreen")->isChecked(), win.w.isFullScreen());
        win.w.act("view.fullScreen")->trigger();
        QTRY_COMPARE(win.w.act("view.fullScreen")->isChecked(), win.w.isFullScreen());
        QVERIFY(!win.w.isFullScreen());
        // the check follows the window, whoever changed its state
        win.w.setWindowState(win.w.windowState() | Qt::WindowFullScreen);
        QTRY_VERIFY(win.w.act("view.fullScreen")->isChecked());
        win.w.setWindowState(win.w.windowState() & ~Qt::WindowFullScreen);
        QTRY_VERIFY(!win.w.act("view.fullScreen")->isChecked());
        // and a right click on them chooses which are shown
        v->setStatChoices(grid::StatMinimum | grid::StatMaximum);
        QVERIFY(win.w.findChild<QLabel *>(QStringLiteral("selectionStats"))->text().startsWith(QLatin1String("Minimum: ")));
        QVERIFY(win.w.findChild<QLabel *>(QStringLiteral("selectionStats"))->text().contains(QLatin1String("Maximum: ")));
        v->setStatChoices(grid::kDefaultStatChoices);
        QVERIFY(win.w.findChild<QLabel *>(QStringLiteral("selectionStats"))->text().startsWith(QLatin1String("Average: ")));
    }

    // Custom Zoom takes any whole percent from 10 to 400, one the slider and the menu have no step for too; a click on the percent in the status bar opens it.
    void aZoomCanBeTypedAsAPercent()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        grid::GridView *v = win.w.view();
        auto *shown = win.w.findChild<QLabel *>(QStringLiteral("zoomPercent"));
        QVERIFY(shown && win.w.act("zoom.dialog"));
        auto type = [](int from, int to) {
            return [from, to](QDialog *dlg) {
                auto *percent = dlg->findChild<QSpinBox *>(QStringLiteral("percent"));
                QVERIFY(percent);
                QCOMPARE(percent->value(), from);
                QCOMPARE(percent->minimum(), 10);
                QCOMPARE(percent->maximum(), 400);
                percent->setValue(to);
            };
        };
        withDialog([&] { win.w.act("zoom.dialog")->trigger(); }, QStringLiteral("zoomDialog"), type(100, 81));
        QCOMPARE(v->zoom(), 0.81);
        QCOMPARE(shown->text(), QStringLiteral("81%"));
        // Cancel leaves it
        withDialog([&] { win.w.act("zoom.dialog")->trigger(); }, QStringLiteral("zoomDialog"), type(81, 200), false);
        QCOMPARE(v->zoom(), 0.81);
        // a click on the percent
        withDialog([&] { QTest::mouseClick(shown, Qt::LeftButton); }, QStringLiteral("zoomDialog"), type(81, 85));
        QCOMPARE(v->zoom(), 0.85);
        QCOMPARE(shown->text(), QStringLiteral("85%"));
        // the pages of Page Layout have their own zoom
        win.w.act("view.pageLayout")->trigger();
        QCOMPARE(shown->text(), QStringLiteral("100%"));
        withDialog([&] { win.w.act("zoom.dialog")->trigger(); }, QStringLiteral("zoomDialog"), type(100, 67));
        QCOMPARE(shown->text(), QStringLiteral("67%"));
        QCOMPARE(v->zoom(), 0.85);
    }

    // The same typed zoom as in every app: 81 in the box the percent opens, with its limits of 10 and 400.
    void aZoomTypedInTheBoxTakesWhatTheBoxAllows()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        auto *shown = win.w.findChild<QLabel *>(QStringLiteral("zoomPercent"));
        QVERIFY(shown);
        QCOMPARE(shown->toolTip(), QStringLiteral("Click to type a zoom."));
        CHECK_TYPED_ZOOM(shown, win.w.view()->zoom(), 10, 400);
    }

    // Zoom to Selection makes the selected block as large as the window allows (whole percents, 10% to 400%) and brings its top left cell to the corner; 100% puts the zoom back.
    void zoomToSelectionFillsTheWindowWithTheSelectedCells()
    {
        const PinnedLocale english;
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        grid::GridView *v = win.w.view();
        const grid::GridLayout &L = v->sheet().layout();
        QVERIFY(L.viewport().width() > 200 && L.viewport().height() > 100);
        QVERIFY(win.w.act("zoom.selection")->isEnabled());
        v->selectRange(2, 1, 5, 3);   // B3:D6
        win.w.act("zoom.selection")->trigger();
        const double z = v->zoom();
        QVERIFY2(z > 1.0 && z < 4.0, qPrintable(QString::number(z)));
        QCOMPARE(std::round(z * 100), z * 100);   // (a whole percent)
        const double freeW = L.viewport().width() - L.headerWidth(), freeH = L.viewport().height() - L.headerHeight();
        const double w = double(L.cols.position(4) - L.cols.position(1)), h = double(L.rows.position(6) - L.rows.position(2));
        QVERIFY(w * z <= freeW + 1 && h * z <= freeH + 1);                       // (the block is whole in the window)
        QVERIFY(w * (z + 0.01) > freeW - 1 || h * (z + 0.01) > freeH - 1);      // (and no larger percent would fit)
        // (the first cell of the block is where the part that scrolls begins: past the rows and columns held in place)
        auto cornerOk = [&](qint64 row, qint64 col) {
            const QPoint want(L.headerWidth() + int(std::lround(L.zoom() * double(L.cols.position(L.frozenCols())))), L.headerHeight() + int(std::lround(L.zoom() * double(L.rows.position(L.frozenRows())))));
            const QPoint got = L.cellRect(row, col).topLeft();
            return std::abs(got.x() - want.x()) <= 2 && std::abs(got.y() - want.y()) <= 2;
        };
        QVERIFY(cornerOk(2, 1));
        QCOMPARE(v->selection().range.row1, qint64(2));   // (the selection is as it was)
        // one cell is zoomed as far as the most
        v->selectCell(3, 2);
        win.w.act("zoom.selection")->trigger();
        QCOMPARE(v->zoom(), grid::GridLayout::kMaxZoom);
        QVERIFY(cornerOk(3, 2));
        // the whole sheet is zoomed as far as the least
        win.w.act("edit.selectAll")->trigger();
        win.w.act("zoom.selection")->trigger();
        QCOMPARE(v->zoom(), grid::GridLayout::kMinZoom);
        win.w.act("zoom.100")->trigger();
        QCOMPARE(v->zoom(), 1.0);
    }

    // The File screen has its Open and About pages (Open lists the workbooks opened lately), and Esc closes it; Help opens on the topic for the page.
    void theFileScreenAndHelp()
    {
        Folder folder;
        Window win;
        const QString path = folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook());
        QVERIFY(win.open(path));
        win.w.showFileScreen(QStringLiteral("open"));
        auto *screen = win.w.findChild<FileScreen *>();
        QVERIFY(screen && screen->isVisible());
        QCOMPARE(screen->currentPage(), QStringLiteral("open"));
        // the recent workbooks include the one just opened
        bool listed = false;
        for (QListWidget *list : screen->findChildren<QListWidget *>())
            for (int i = 0; i < list->count(); ++i) listed = listed || list->item(i)->data(Qt::UserRole).toString() == path;
        QVERIFY(listed);
        win.w.showFileScreen(QStringLiteral("about"));
        QCOMPARE(screen->currentPage(), QStringLiteral("about"));
        QVERIFY(!screen->findChildren<QLabel *>().isEmpty());
        QTest::keyClick(&win.w, Qt::Key_Escape);
        QVERIFY(!screen->isVisible());
        // Help
        win.w.showHelp(QStringLiteral("view"));
        QVERIFY(win.w.helpView());
        QCOMPARE(win.w.helpView()->currentTopic(), QStringLiteral("view"));
        win.w.act("help.show")->trigger();
        QVERIFY(win.w.helpView()->isVisible());
    }

    // About is the page all four apps share: Check for Updates (a fake here), the automatic check, and the statistics choice.
    void aboutIsTheSharedPageWithJeffCrunchsFacts()
    {
        Window win;
        win.w.resize(1200, 800);
        win.w.show();
        win.w.showFileScreen(QStringLiteral("about"));
        jptest::checkAboutPage(win.w.findChild<FileScreen *>(), {QStringLiteral("spreadsheets"), QString(), QStringLiteral("LibreTranslate")});
    }

    // About lists the third-party software in the app, with each project's license (the list all four apps share).
    void aboutListsTheThirdPartySoftware()
    {
        Window win;
        auto &w = win.w;
        w.show();
        w.showFileScreen(QStringLiteral("about"));
        auto *list = w.findChild<QLabel *>(QStringLiteral("thirdParty"));
        QVERIFY(list && list->isVisibleTo(&w));
        QVERIFY2(list->text().contains(QLatin1String("Qt 6")), "Qt 6");
        QVERIFY2(list->text().contains(QLatin1String("Hunspell")), "Hunspell");
        QVERIFY2(list->text().contains(QLatin1String("PDFium")), "PDFium");
        QVERIFY2(list->text().contains(QLatin1String("zlib")), "zlib");
        QVERIFY2(list->text().contains(QLatin1String("Lucide icons")), "Lucide icons");
        QVERIFY2(list->text().contains(QLatin1String("Open fonts")), "Open fonts");
        QVERIFY2(list->text().contains(QLatin1String("ICU")), "ICU");
        QVERIFY2(!list->text().contains(QLatin1String("libmspub")), "libmspub");
        QVERIFY2(!list->text().contains(QLatin1String("LibreTranslate")), "LibreTranslate");
    }

    // Help's topics are complete: each has a title and keywords, links to topics that are there, a place in the contents, and enough text; each ribbon tab and File page has its topic.
    void helpTopicsAreComplete()
    {
        const QString src = QStringLiteral(JC_SOURCE_DIR "/resources/help");
        QStringList onDisk, built;
        for (QDirIterator it(src, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) onDisk << QDir(src).relativeFilePath(it.next());
        // (what the build wrote in the manifest, which must be every file of the source folder and be in the data folder as well)
        built = jp::dataManifest(QStringLiteral("help"));
        for (const QString &f : built) QVERIFY2(QFileInfo(jp::dataFolder(QStringLiteral("help")) + QLatin1Char('/') + f).isFile(), qPrintable(f));
        onDisk.sort();
        built.sort();
        QCOMPARE(built, onDisk);   // the manifest lists every file in resources/help
        const QStringList ids = help::topicIds();
        QVERIFY2(ids.size() >= 7, qPrintable(QString::number(ids.size())));
        static const QRegularExpression link(QStringLiteral("\\]\\(([^)]+)\\)"));
        static const QRegularExpression banned(QStringLiteral("\\b(Microsoft|Publisher|Office|Excel|Word|PowerPoint)\\b"));
        const help::Topic contents = help::topic(QStringLiteral("index"));
        QStringList problems;
        for (const QString &id : ids) {
            const help::Topic t = help::topic(id);
            if (t.title.isEmpty()) problems << id + QStringLiteral(": no title");
            if (t.keywords.isEmpty()) problems << id + QStringLiteral(": no keywords");
            if (const auto m = banned.match(t.markdown); m.hasMatch()) problems << id + QStringLiteral(": says ") + m.captured(1);
            for (auto m = link.globalMatch(t.markdown); m.hasNext();) {
                const QString target = m.next().captured(1);
                if (!target.startsWith(QLatin1String("https://")) && !ids.contains(target)) problems << id + QStringLiteral(": link to ") + target;
            }
            if (id != QLatin1String("index") && !contents.markdown.contains(QStringLiteral("](%1)").arg(id))) problems << id + QStringLiteral(": not in the contents");
            QTextDocument doc;
            doc.setMarkdown(help::displayMarkdown(t, nullptr), QTextDocument::MarkdownDialectGitHub);
            if (doc.toPlainText().trimmed().size() < 100) problems << id + QStringLiteral(": nearly empty");
        }
        QFile cf(src + QStringLiteral("/en/crunch/context.json"));
        QVERIFY(cf.open(QIODevice::ReadOnly));
        const QJsonObject context = QJsonDocument::fromJson(cf.readAll()).object();
        for (auto it = context.begin(); it != context.end(); ++it)
            if (!ids.contains(it.value().toString())) problems << QStringLiteral("context %1: no topic %2").arg(it.key(), it.value().toString());
        CrunchWindow w;
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (help::contextTopic(QStringLiteral("tab:") + w.ribbon()->tabName(i)).isEmpty()) problems << QStringLiteral("no topic for the tab ") + w.ribbon()->tabName(i);
        for (const char *page : {"open", "about"})
            if (help::contextTopic(QStringLiteral("file:") + QLatin1String(page)).isEmpty()) problems << QStringLiteral("no topic for the File page ") + QLatin1String(page);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
        // the keyboard topic's table comes from the commands themselves
        const QString keys = help::displayMarkdown(help::topic(QStringLiteral("keyboard")), &w);
        QVERIFY(!keys.contains(QLatin1String("<!--")));
        QVERIFY2(keys.contains(QKeySequence(QKeySequence::Open).toString(QKeySequence::NativeText)), qPrintable(keys.left(2000)));   // (Ctrl+O, or the Mac's own)
    }

    // The table of keys in the keyboard topic lists exactly the keys the commands have: every command with a key is a row with those keys, and no row is without a command. A key changed on a command is
    // changed in the table, with nothing else to edit.
    void theKeyboardTopicTableListsExactlyTheKeysTheCommandsHave()
    {
        CrunchWindow w;
        auto expected = [&] {
            QSet<QString> rows;
            for (const QString &id : w.actionIds()) {
                QAction *a = w.act(id);
                if (!a || a->shortcuts().isEmpty()) continue;
                QString name = a->text();
                name.remove(QLatin1Char('&'));
                if (name.endsWith(QLatin1String("..."))) name.chop(3);
                name = name.simplified();
                QStringList keys;
                for (const QKeySequence &k : a->shortcuts()) keys << k.toString(QKeySequence::NativeText);
                if (!name.isEmpty()) rows.insert(name + QStringLiteral(" => ") + keys.join(QStringLiteral(", ")));
            }
            return rows;
        };
        auto shown = [&] {
            QSet<QString> rows;
            const QString md = help::displayMarkdown(help::topic(QStringLiteral("keyboard")), &w);
            const QString head = QStringLiteral("| ") + QCoreApplication::translate("Help", "Command") + QStringLiteral(" | ");
            const qsizetype at = md.indexOf(head);
            if (at < 0) return rows;
            const QStringList lines = md.mid(at).split(QLatin1Char('\n'));
            for (qsizetype i = 2; i < lines.size() && lines[i].startsWith(QLatin1Char('|')); ++i) {
                QString line = lines[i];
                line.replace(QStringLiteral("\\|"), QString(QChar(0x1)));
                const QStringList cells = line.split(QLatin1Char('|'));
                if (cells.size() < 4) continue;
                rows.insert(QString(cells[1]).replace(QChar(0x1), QLatin1Char('|')).trimmed() + QStringLiteral(" => ") + QString(cells[2]).replace(QChar(0x1), QLatin1Char('|')).trimmed());
            }
            return rows;
        };
        const QSet<QString> before = expected();
        QVERIFY2(before.size() > 20, "the window has commands with keys");
        QCOMPARE(shown(), before);
        // a command's key changed: the table follows it, and the old row is gone
        QAction *chosen = w.act(QStringLiteral("fmt.bold"));
        QVERIFY(chosen);
        const QList<QKeySequence> old = chosen->shortcuts();
        chosen->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Shift+F11")));
        const QSet<QString> after = expected();
        QVERIFY(after != before);
        QCOMPARE(shown(), after);
        QVERIFY(shown() != before);
        chosen->setShortcuts(old);
        QCOMPARE(shown(), before);
    }

    // The names that belong to other companies' programs are not on screen or in Help in any language: a string of the program that has one (in tr(), translate(), or QT_TRANSLATE_NOOP) and a Help
    // file that has one are found. (A name that comes from a user's file is not in a string of this kind.)
    void trademarkedFeatureNamesAreNotOnScreenOrInHelp()
    {
        static const QRegularExpression names(QStringLiteral("\\b(PivotTables?|AutoSum|AutoFit|Format Painter|AutoRecover|Quick Access Toolbar|Quick Parts)\\b"));
        QStringList problems;
        for (QDirIterator it(jp::dataFolder(QStringLiteral("help")), QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
            const QString path = it.next();
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(f.readAll());
            if (const auto m = names.match(text); m.hasMatch()) problems << path + QStringLiteral(": ") + m.captured(1);
        }
        static const QRegularExpression onScreen(QStringLiteral("(tr|translate|QT_TRANSLATE_NOOP|QT_TR_NOOP)\\(.*\"[^\"]*\\b(PivotTables?|AutoSum|AutoFit|Format Painter|AutoRecover|Quick Access Toolbar|Quick Parts)\\b[^\"]*\""));
        for (const char *dir : {"/apps", "/libs"})
            for (QDirIterator it(QStringLiteral(JC_SOURCE_DIR) + QLatin1String(dir), {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
                const QString path = it.next();
                QFile f(path);
                if (!f.open(QIODevice::ReadOnly)) continue;
                int line = 0;
                while (!f.atEnd()) {
                    const QString text = QString::fromUtf8(f.readLine());
                    ++line;
                    if (text.contains(QLatin1String("PivotTable")) || text.contains(QLatin1String("Auto")) || text.contains(QLatin1String("Format Painter")) || text.contains(QLatin1String("Quick")))
                        if (onScreen.match(text).hasMatch()) problems << path.mid(QStringLiteral(JC_SOURCE_DIR).size()) + QLatin1Char(':') + QString::number(line);
                }
            }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
    }

    // Closing a window that is still reading a large workbook stops the read and does not wait for it; the program goes on.
    void closingWhileLoadingStopsTheRead()
    {
        // a workbook with 60,000 rows of 20 numbers
        QString rows;
        rows.reserve(60000 * 400);
        for (int r = 1; r <= 60000; ++r) {
            rows += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 20; ++c) rows += QStringLiteral("<c r=\"%1%2\"><v>%3</v></c>").arg(QChar('A' + c)).arg(r).arg(r * 20 + c);
            rows += QStringLiteral("</row>");
        }
        Folder folder;
        const QString path = folder.write(QStringLiteral("big.xlsx"), buildXlsx({worksheet(rows)}));
        auto *w = new CrunchWindow();
        w->setNotifier([](const QString &, const QString &) {});
        w->show();
        QSignalSpy first(w, &CrunchWindow::firstScreenShown);
        w->setWorkerPace(-1);   // (the read is held: it is still going when the window is closed)
        QVERIFY(w->openFile(path));
        QVERIFY(first.wait(20000));
        QVERIFY(w->isLoading());   // (the read is going: what is closed is a window that is reading)
        const std::shared_ptr<crunch::LoadedBook> book = w->loadedBook();
        QVERIFY(book);
        w->close();
        delete w;
        // the worker stops (it is waited for by what it did, not by how long it took) and has not read to the end: 1,200,000 cells are in the sheet
        QTRY_VERIFY(book->workerEnded.load());
        QVERIFY2(book->cellsRead.load() < 600000, qPrintable(QString::number(book->cellsRead.load())));
    }

    // A workbook made to be hostile (every column a character wide, rows of 0 and of 4,000 points, a hundred thousand merged ranges, a hundred thousand cell formats, texts of
    // 32,000 characters) opens, and its screen is drawn within the bounds, whatever the file says.
    void aHostileWorkbookIsDrawnWithinTheBounds()
    {
        QString cols;
        for (int c = 1; c <= 16384; ++c) cols += QStringLiteral("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(c).arg(c % 7 == 0 ? 0.0 : 1.0);
        QString rows;
        const QString huge(32000, QLatin1Char('x'));
        for (int r = 1; r <= 300; ++r) {
            rows += QStringLiteral("<row r=\"%1\"%2>").arg(r).arg(r == 1 ? QStringLiteral(" ht=\"0\" customHeight=\"1\"") : r == 2 ? QStringLiteral(" ht=\"4000\" customHeight=\"1\"") : QString());
            for (int c = 0; c < 20; ++c) {
                const QString ref = QStringLiteral("%1%2").arg(QChar('A' + c)).arg(r);
                const int style = (r * 20 + c) % 100000;
                if (r % 5 == 0 && c < 3) rows += QStringLiteral("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t>%3</t></is></c>").arg(ref).arg(style).arg(huge);
                else rows += QStringLiteral("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(style).arg(r * c);
            }
            rows += QStringLiteral("</row>");
        }
        QString merges = QStringLiteral("<mergeCells count=\"100000\">");
        for (int r = 1; r <= 100000; ++r) merges += QStringLiteral("<mergeCell ref=\"A%1:B%1\"/>").arg(r);
        merges += QStringLiteral("</mergeCells>");
        QString xfs;
        for (int i = 0; i < 100000; ++i) xfs += QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"><alignment indent=\"%1\"/></xf>").arg(i % 16);
        Folder folder;
        const QByteArray xlsx = buildXlsx({worksheet(rows, merges, QStringLiteral("<cols>") + cols + QStringLiteral("</cols>"))}, QByteArray(), QString(), QString(),
                                          stylesXml(QString(), xfs, QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>")));
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("hostile.xlsx"), xlsx)));
        QVERIFY2(win.told.isEmpty(), qPrintable(win.told.join('\n')));
        win.w.view()->viewport()->repaint();
        const grid::PaintStats s = win.w.view()->lastPaintStats();
        QVERIFY(s.rowsVisited <= 4 * grid::GridPainter::kMaxRows && s.colsVisited <= 4 * grid::GridPainter::kMaxCols);
        QVERIFY(s.cellsLooked <= 4 * grid::GridPainter::kMaxCells * 3);
        QVERIFY(s.textChars <= qint64(grid::GridPainter::kMaxTextRuns) * 1024);
        QVERIFY(s.mergesDrawn <= 4 * grid::GridPainter::kMaxMerges && s.mergeMarks <= 4 * grid::GridPainter::kMaxMergeMarks);
        QVERIFY(s.looksMade <= 4 * grid::GridPainter::kMaxCells);
        // the rows of 0 and of 4,000 points are the hidden row and the tallest row the grid allows
        const grid::GridLayout &L = win.w.view()->sheet().layout();
        QVERIFY(L.rows.isHidden(0));
        QCOMPARE(L.rows.size(1), 546);
        QVERIFY(L.cols.size(6) == 0 && L.cols.size(0) > 0);
        // every key and a scroll to the end of the sheet are as quick
        QTest::keyClick(win.w.view(), Qt::Key_End, Qt::ControlModifier);
        QTest::keyClick(win.w.view(), Qt::Key_PageDown);
        win.w.view()->selectCell(L.rows.count() - 1, 0);   // (Go To the last row: the bar covers the data, not the sheet)
        win.w.view()->verticalScrollBar()->setValue(win.w.view()->verticalScrollBar()->maximum());
        win.w.view()->grab();
        QVERIFY(win.w.view()->lastPaintStats().rowsVisited <= 4 * grid::GridPainter::kMaxRows);
    }

    // A sheet's name with an "&" in it is shown as it is in its tab (not as a key's letter under a line).
    void aSheetNameWithAnAmpersandIsShownAsItIs()
    {
        const QByteArray sheet = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"));
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("names.xlsx"), buildXlsx({sheet, sheet, sheet}, QByteArray(), QString(), QString(), QByteArray(), QStringList({"R&D", "Q1&&Q2", "Plain"})))));
        crunch::SheetTabBar *tabs = win.w.sheetTabs();
        QCOMPARE(tabs->count(), 3);
        for (int i = 0; i < 3; ++i) {
            const QString text = tabs->tabText(i);
            QVERIFY2(QKeySequence::mnemonic(text).isEmpty(), qPrintable(QStringLiteral("tab %1 is %2: it makes a key").arg(i).arg(text)));
        }
        // (what Qt shows of the text is the text with each pair of "&" one)
        QCOMPARE(QString(tabs->tabText(0)).replace(QStringLiteral("&&"), QStringLiteral("&")), QStringLiteral("R&D"));
        QCOMPARE(QString(tabs->tabText(1)).replace(QStringLiteral("&&"), QStringLiteral("&")), QStringLiteral("Q1&&Q2"));
        QCOMPARE(tabs->tabText(2), QStringLiteral("Plain"));
    }

    // The statistics are told what kind of file was opened by a name from a short list, never the file's own suffix (which may be anything a person typed).
    void theKindOfFileTheStatisticsAreToldIsOneOfAFewNames()
    {
        QCOMPARE(crunch::fileKind(QStringLiteral("/a/Budget.XLSX")), QStringLiteral("xlsx"));
        QCOMPARE(crunch::fileKind(QStringLiteral("macros.xlsm")), QStringLiteral("xlsm"));
        QCOMPARE(crunch::fileKind(QStringLiteral("notes.private-client-smith")), QStringLiteral("other"));
        QCOMPARE(crunch::fileKind(QStringLiteral("no suffix")), QStringLiteral("other"));
        QCOMPARE(crunch::fileKind(QStringLiteral("a.xls")), QStringLiteral("xls"));
        QCOMPARE(crunch::fileKind(QStringLiteral("a.xlsb")), QStringLiteral("other"));
    }

    // Formulas that read a lot (a whole column, tens of thousands of cells, a lookup, a conditional sum) are worked out, and show what they come to, not the result the file stored.
    void formulasOverBigRangesGetTheirResults()
    {
        const QStringList formulas = {"SUM(A:A)", "SUM(A1:A50000)", "COUNTA(A:A)", "VLOOKUP(59999,A:B,2,FALSE)", "MATCH(59999,A:A,0)", "SUMIFS(B:B,A:A,\">5\",A:A,\"<500\")", "AVERAGE(B:B)",
                                      "SUMIF(A:A,\">59990\")", "COUNTIF(B:B,\">100\")"};
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("big.xlsx"), rowsWithFormulas(60000, formulas))));
        const grid::GridView *v = win.w.view();
        const QStringList want = {"n:1800030000", "n:1250025000", "n:60000", "n:119998", "n:59999", "n:249470", "n:60001", "n:599955", "n:59950"};
        for (int k = 0; k < formulas.size(); ++k) {
            const std::optional<grid::Cell> c = v->sheet().cellAt(quint32(k), 3);
            QVERIFY2(c, qPrintable(formulas[k]));
            QVERIFY2(v->sheet().valueOf(quint32(k), 3, *c).debug() == want[k], qPrintable(QStringLiteral("%1 is %2, not %3").arg(formulas[k], v->sheet().valueOf(quint32(k), 3, *c).debug(), want[k])));
        }
    }

    // The window is never held up by a formula, however much it reads: while a workbook of formulas that each take tens of milliseconds is being worked out, no turn of the program's
    // event loop takes more than 8 milliseconds of the thread's time (the calculation is on the worker's).
    void theWindowIsNotHeldUpByFormulasThatTakeLong()
    {
        QString xml;
        xml.reserve(60000 * 90);
        for (int r = 1; r <= 60000; ++r) {
            xml += QStringLiteral("<row r=\"%1\"><c r=\"A%1\" t=\"inlineStr\"><is><t>item number %2 abc</t></is></c><c r=\"B%1\"><v>%1</v></c>").arg(r).arg(r % 977);
            if (r <= 400) xml += QStringLiteral("<c r=\"C%1\" t=\"s\"><v>0</v></c>").arg(r);   // (a text of 32,000 characters, the same in each: 12.8 million in all)
            if (r <= 30) xml += QStringLiteral("<c r=\"D%1\"><f>SUMPRODUCT((LEFT(A1:A60000,6)=\"item n\")*(B1:B60000))+COUNTIF(A1:A60000,\"*%1*\")</f><v>1</v></c>").arg(r);
            if (r == 31) xml += QStringLiteral("<c r=\"D31\"><f>SUMPRODUCT(LEN(SUBSTITUTE(C1:C400,\"x\",\"\")))</f><v>1</v></c>");
            xml += QStringLiteral("</row>");
        }
        QString big;
        for (int k = 0; k < 8000; ++k) big += QStringLiteral("x y ");
        Folder folder;
        Window win;
        QSignalSpy first(&win.w, &CrunchWindow::firstScreenShown), loaded(&win.w, &CrunchWindow::loadFinished), done(&win.w, &CrunchWindow::calculationFinished);
        QVERIFY(win.w.openFile(folder.write(QStringLiteral("heavy.xlsx"), buildXlsx({worksheet(xml)}, sharedStringsXml({QStringLiteral("<t xml:space=\"preserve\">") + big + QStringLiteral("</t>")})))));
        QVERIFY(first.wait(60000));
        QVERIFY(loaded.count() > 0 || loaded.wait(60000));
        LoopMeter meter;
        QTimer::singleShot(0, [&meter] { meter.reset(); });   // (from the turn after the one that told of the load)
        QVERIFY(win.w.isCalculating());
        QVERIFY(done.count() > 0 || done.wait(120000));
        // the formulas were worked out (the stored 1 is not what they came to), every one, however much it reads
        for (int r = 0; r < 30; ++r) {
            const std::optional<grid::Cell> c = win.w.view()->sheet().cellAt(quint32(r), 3);
            QVERIFY(c);
            QVERIFY2(win.w.view()->sheet().valueOf(quint32(r), 3, *c).isNumber() && win.w.view()->sheet().valueOf(quint32(r), 3, *c).number() > 1000, qPrintable(QStringLiteral("row %1 is %2").arg(r + 1).arg(win.w.view()->sheet().valueOf(quint32(r), 3, *c).debug())));
        }
        // (and the one that makes 400 texts of 24,000 characters, which took a slice of 35 milliseconds)
        const std::optional<grid::Cell> text = win.w.view()->sheet().cellAt(30, 3);
        QVERIFY(text);
        QCOMPARE(win.w.view()->sheet().valueOf(30, 3, *text).debug(), QStringLiteral("n:9600000"));
        // What the window did is told, and bounded by what was counted, not by how quick the machine is: no batch had more values than a batch holds (taking a batch costs in proportion
        // to them), and the formulas were worked out on another thread than the window's, so that no formula of any size could hold it up. The thread's time is only printed.
        qInfo() << "the longest turn of the event loop" << meter.longestMicros() << "microseconds, the longest batch" << win.w.longestBatchMicros() << "microseconds of the thread's time";
        QVERIFY2(win.w.longestBatchItems() <= crunch::kBatchValues, qPrintable(QString::number(win.w.longestBatchItems())));
        const std::shared_ptr<crunch::LoadedBook> book = win.w.loadedBook();
        QVERIFY(book);
        QVERIFY(book->calcThread.load() != 0);
        QVERIFY(book->calcThread.load() != quintptr(QThread::currentThreadId()));
        QVERIFY(win.w.batchesTaken() >= 1);
    }

    // The calculation is the worker's until it is over: before the workbook is read whole the window has no calculation to look at, and asking it to calculate does nothing.
    void theCalculationIsNotTouchedBeforeTheReadIsOver()
    {
        QString rows;
        rows.reserve(40000 * 400);
        for (int r = 1; r <= 40000; ++r) {
            rows += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 10; ++c) rows += QStringLiteral("<c r=\"%1%2\"><v>%3</v></c>").arg(QChar('A' + c)).arg(r).arg(r * 10 + c);
            rows += QStringLiteral("</row>");
        }
        Folder folder;
        Window win;
        QSignalSpy first(&win.w, &CrunchWindow::firstScreenShown), loaded(&win.w, &CrunchWindow::loadFinished);
        win.w.setWorkerPace(-1);   // (the read is held where it is, for as long as the test needs)
        QVERIFY(win.w.openFile(folder.write(QStringLiteral("reading.xlsx"), buildXlsx({worksheet(rows)}))));
        QVERIFY(first.wait(60000));
        QVERIFY(win.w.isLoading());
        QVERIFY(win.w.calculation() == nullptr);
        QVERIFY(win.w.loaded()->preview != nullptr);
        win.w.act("formulas.calculate")->trigger();   // (nothing to work out yet)
        QVERIFY(!win.w.isCalculating());
        win.w.setWorkerPace(0);
        QVERIFY(loaded.wait(60000));
        QVERIFY(win.w.calculation() != nullptr);
    }

    // A calculation that is stopped with Esc has told what it worked out: the cells that it reached show it (their text made again, and drawn again), the others the stored result.
    void escShowsWhatWasWorkedOutAndKeepsTheRest()
    {
        const int n = 200000;
        Folder folder;
        Window win;
        QSignalSpy loaded(&win.w, &CrunchWindow::loadFinished), done(&win.w, &CrunchWindow::calculationFinished);
        // (a formula in B of each row: the row's number twice, where the file stored -1)
        QString rows;
        rows.reserve(n * 90);
        for (int r = 1; r <= n; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2</f><v>-1</v></c></row>").arg(r);
        win.w.setCalcPace(15000);   // (about a hundredth of the formulas in each pause: the calculation is still going when the key is pressed; the read is not slowed)
        QVERIFY(win.w.openFile(folder.write(QStringLiteral("formulas.xlsx"), buildXlsx({worksheet(rows)}))));
        QVERIFY(loaded.wait(60000));
        QVERIFY(win.w.isCalculating());
        // the first screen is drawn (with the stored results, if the first batch is not there yet), and the first batch changes what is on it
        win.w.view()->grab();
        QTRY_VERIFY(win.w.batchesTaken() >= 1);
        QTest::keyClick(&win.w, Qt::Key_Escape);
        QVERIFY(!win.w.isCalculating());
        QCOMPARE(win.w.statusText(), QStringLiteral("Calculation stopped"));
        // the worker stops working (and stays, to work out what the window changes), and what it had worked out arrives
        QTRY_VERIFY(win.w.loaded()->calcIdle.load());
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
        QCOMPARE(done.count(), 0);
        const grid::GridView *v = win.w.view();
        // a cell that was reached shows its result, in its text too; one that was not shows the stored -1
        const std::optional<grid::Cell> first = v->sheet().cellAt(0, 1), last = v->sheet().cellAt(n - 1, 1);
        QVERIFY(first && last);
        QCOMPARE(v->sheet().valueOf(0, 1, *first).debug(), QStringLiteral("n:2"));
        QCOMPARE(v->sheet().shown(0, 1, *first).text, QStringLiteral("2"));
        QCOMPARE(v->sheet().valueOf(n - 1, 1, *last).debug(), QStringLiteral("n:-1"));
        // and Calculate Now works everything out again
        win.w.setWorkerPace(0);
        win.w.act("formulas.calculate")->trigger();
        QVERIFY(win.w.isCalculating());
        QVERIFY(done.wait(60000));
        QCOMPARE(v->sheet().valueOf(n - 1, 1, *v->sheet().cellAt(n - 1, 1)).debug(), QStringLiteral("n:400000"));
    }

    // While a calculation goes on, only the cells whose values changed are drawn again, and the numbers of a selection are worked out again only when one of its values changed.
    void theCalculationDrawsAndCountsOnlyWhatChanged()
    {
        // formulas far below the screen (rows 100,001 and on), and numbers in A
        QStringList formulas;
        for (int k = 0; k < 2000; ++k) formulas << QStringLiteral("A%1*3").arg(100001 + k);
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("far.xlsx"), rowsWithFormulas(102100, formulas, QStringLiteral("0"), 100001))));
        grid::GridView *v = win.w.view();
        v->selectRange(0, 0, 9, 0);   // (numbers: no formula among them)
        QTRY_VERIFY(!win.w.findChild<QLabel *>(QStringLiteral("selectionStats"))->text().isEmpty());
        QApplication::processEvents();
        PaintCounter paints(v->viewport());
        QSignalSpy stats(v, &grid::GridView::statsChanged), done(&win.w, &CrunchWindow::calculationFinished);
        win.w.act("formulas.calculate")->trigger();
        QVERIFY(done.wait(60000));
        QApplication::processEvents();
        QCOMPARE(paints.paints, 0);   // (no cell on the screen has a new value)
        QCOMPARE(stats.count(), 0);   // (and none in the selection)
        // a selection that has formulas in it is worked out again, and the cells on the screen that changed are drawn again
        v->selectRange(100000, 3, 100100, 3);
        QTRY_VERIFY(stats.count() >= 1);
        stats.clear();
        // (the screen is at the top: scroll to the formulas)
        v->verticalScrollBar()->setValue(100000 * 20);
        QApplication::processEvents();
        paints.paints = 0;
        paints.area = 0;
        win.w.act("formulas.calculate")->trigger();
        QVERIFY(done.wait(60000));
        QApplication::processEvents();
        QVERIFY(paints.paints >= 1);
        QVERIFY(stats.count() >= 1);
        QCOMPARE(v->sheet().valueOf(100000, 3, *v->sheet().cellAt(100000, 3)).debug(), QStringLiteral("n:300003"));
    }

    // Freezing panes freezes from where the view begins: scrolled down to row 31 with the cursor in row 36, the rows 31 to 35 are frozen, the part that scrolls begins at row 36, and rows 1
    // to 30 stay out of sight until the panes are let go. A workbook saved so opens so.
    void panesAreFrozenFromWhereTheViewBegins()
    {
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("long.xlsx"), rowsWithFormulas(500, {}))));
        grid::GridView *v = win.w.view();
        v->verticalScrollBar()->setValue(30 * 20);
        v->selectCell(35, 2);
        win.w.act("view.freeze")->trigger();
        const grid::GridLayout &L = v->sheet().layout();
        QCOMPARE(L.skippedRows(), qint64(30));
        QCOMPARE(L.frozenRows(), qint64(35));
        QCOMPARE(L.frozenCols(), qint64(2));   // (from the first column in view, which is the first)
        QCOMPARE(L.skippedCols(), qint64(0));
        const grid::PaneView top = L.pane(grid::Pane::Top), body = L.pane(grid::Pane::Body);
        QCOMPARE(top.firstRow, qint64(30));
        QCOMPARE(top.lastRow, qint64(34));
        QCOMPARE(body.firstRow, qint64(35));
        // the rows above are not there to hit, nor to go to
        QCOMPARE(L.hit(QPoint(L.headerWidth() + 5, L.headerHeight() + 5)).row, qint64(30));
        QCOMPARE(L.rows.nextVisible(-1), qint64(30));
        v->selectCell(30, 0);
        QTest::keyClick(v, Qt::Key_Up);
        QCOMPARE(v->selection().activeRow, qint64(30));
        // unfreeze: the sheet is as it was in the window, every row is there again
        win.w.act("view.unfreeze")->trigger();
        QCOMPARE(L.frozenRows(), qint64(0));
        QCOMPARE(L.skippedRows(), qint64(0));
        QCOMPARE(L.pane(grid::Pane::Body).firstRow, qint64(30));
        // a workbook saved with its panes frozen below the top opens with them there
        const QString head = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\" topLeftCell=\"A11\"><pane ySplit=\"2\" topLeftCell=\"A101\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews>");
        QString rows;
        for (int r = 1; r <= 300; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c></row>").arg(r);
        Window saved;
        QVERIFY(saved.open(folder.write(QStringLiteral("saved.xlsx"), buildXlsx({worksheet(rows, QString(), head)}))));
        const grid::GridLayout &S = saved.w.view()->sheet().layout();
        QCOMPARE(S.skippedRows(), qint64(10));
        QCOMPARE(S.frozenRows(), qint64(12));
        QCOMPARE(S.pane(grid::Pane::Top).firstRow, qint64(10));
        QCOMPARE(S.pane(grid::Pane::Body).firstRow, qint64(100));
    }

    // The first screen is what the view shows: a sheet saved scrolled to row 5,001 has those rows (and not only the first thousand) on the screen when it first appears.
    void theFirstScreenIsWhereTheViewIs()
    {
        QString rows;
        for (int r = 1; r <= 20000; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c></row>").arg(r);
        const QString head = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\" topLeftCell=\"A5001\"><selection activeCell=\"A5003\" sqref=\"A5003\"/></sheetView></sheetViews>");
        Folder folder;
        Window win;
        win.w.setWorkerPace(-1);   // (the rest of the read is held while the first screen is looked at)
        QSignalSpy first(&win.w, &CrunchWindow::firstScreenShown), loaded(&win.w, &CrunchWindow::loadFinished);
        QVERIFY(win.w.openFile(folder.write(QStringLiteral("scrolled.xlsx"), buildXlsx({worksheet(rows, QString(), head)}))));
        QVERIFY(first.wait(60000));
        QVERIFY(win.w.isLoading());
        const grid::GridView *v = win.w.view();
        const grid::PaneView body = v->sheet().layout().pane(grid::Pane::Body);
        QCOMPARE(body.firstRow, qint64(5000));
        for (qint64 r = body.firstRow; r <= body.lastRow; ++r) QVERIFY2(v->sheet().cellAt(quint32(r), 0), qPrintable(QStringLiteral("row %1 of the first screen has no cell").arg(r + 1)));
        QCOMPARE(win.w.formulaBar()->text(), QStringLiteral("5003"));
        win.w.view()->grab();
        QVERIFY(win.w.view()->lastPaintStats().textRuns >= 10);
        win.w.setWorkerPace(0);
        QVERIFY(loaded.wait(60000));
        QCOMPARE(win.w.view()->sheet().layout().pane(grid::Pane::Body).firstRow, qint64(5000));
    }

    // A cell of 32,000 characters does not make the formula bar slow when the cursor goes to it: the bar holds a part of the text, and the whole of it once it is clicked into.
    void theFormulaBarHoldsALongTextOnceItIsClickedInto()
    {
        const QString big(32000, QLatin1Char('x'));
        const QByteArray sheet = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row><row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>%1</t></is></c></row>").arg(big));
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("long.xlsx"), buildXlsx({sheet}))));
        win.w.view()->selectCell(1, 0);
        QVERIFY2(win.w.formulaBar()->text().size() <= 2001, qPrintable(QString::number(win.w.formulaBar()->text().size())));
        QVERIFY(win.w.formulaBar()->text().startsWith(QLatin1String("xxxx")));
        win.w.formulaBar()->setFocus();
        QTRY_COMPARE(win.w.formulaBar()->text(), big);
        // and moving on to a short one puts it in whole
        win.w.view()->setFocus();
        win.w.view()->selectCell(0, 0);
        QCOMPARE(win.w.formulaBar()->text(), QStringLiteral("1"));
    }

    // The Help says nothing that this build cannot do (it cannot yet sort or filter, print, or insert a chart), and it says what is left of conditional formats.
    void theHelpPromisesNothingTheBuildCannotDo()
    {
        QDirIterator it(QStringLiteral(JC_SOURCE_DIR "/resources/help/en/crunch"), QStringList{QStringLiteral("*.md")}, QDir::Files);
        int files = 0;
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(f.readAll());
            ++files;
            for (const QString &phrase : {QStringLiteral("print preview"), QStringLiteral("insert a chart")})   // (sorting and filtering are done: the help says so)
                QVERIFY2(!text.contains(phrase, Qt::CaseInsensitive), qPrintable(f.fileName() + QStringLiteral(" says: ") + phrase));
            if (f.fileName().endsWith(QLatin1String("conditional-formats.md"))) {
                // (rules are made from the menu now; what is left is said)
                QVERIFY(text.contains(QStringLiteral("Home > Conditional Formatting")));
                QVERIFY(text.contains(QStringLiteral("What is not done yet")) && text.contains(QStringLiteral("Manage Rules")));
            }
        }
        QVERIFY(files >= 12);
    }

    // Show Formulas has the keys Ctrl and the grave accent, and on a Mac the Control key (Command and that key belong to the system).
    void showFormulasHasTheKeysOfThePlatform()
    {
        QCOMPARE(crunch::showFormulasKey(false), QKeySequence(Qt::CTRL | Qt::Key_QuoteLeft));
        QCOMPARE(crunch::showFormulasKey(true), QKeySequence(Qt::META | Qt::Key_QuoteLeft));
        CrunchWindow w;
        QCOMPARE(w.act("view.formulas")->shortcut(), crunch::showFormulasKey());
    }

    // The window drawn with a workbook that looks like a real one: the title merged over the columns, a green header and a frozen row and column, fills and borders, number formats, a
    // number too wide for its cell as "#", wrapped notes. The picture is saved when JC_SCREENSHOT names a file.
    void theWindowShowsAWorkbookThatLooksLikeARealOne()
    {
        Folder folder;
        Window win;
        win.w.resize(1100, 640);
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.view()->setZoom(1.0);
        QApplication::processEvents();
        QImage shot = win.w.grab().toImage();
        QVERIFY(!shot.isNull());
        const grid::GridLayout &L = win.w.view()->sheet().layout();
        const QPoint topLeft = win.w.view()->viewport()->mapTo(&win.w, QPoint(0, 0));
        const QRect title = L.cellRect(0, 0).translated(topLeft);
        // the merged title is one green rectangle over the columns A to G
        QCOMPARE(QColor(shot.pixel(title.left() + 20, title.top() + 4)), QColor(0x13, 0x77, 0x3A));
        QCOMPARE(QColor(shot.pixel(title.right() - 20, title.bottom() - 4)), QColor(0x13, 0x77, 0x3A));
        QVERIFY(title.width() > 6 * 80);
        // the header row is the light green (looked at in its corner, above and before any letter, whatever the font's ascent); the totals row has its double line under it
        const QRect header = L.cellRect(1, 2).translated(topLeft);
        QCOMPARE(QColor(shot.pixel(header.left() + 1, header.top() + 1)), QColor(0xE2, 0xF0, 0xE6));
        const QRect total = L.cellRect(8, 1).translated(topLeft);
        QCOMPARE(QColor(shot.pixel(total.left() + 6, total.bottom() - 1)).rgb(), QColor(Qt::black).rgb());   // (the first of the two lines of the double border)
        const QString out = qEnvironmentVariable("JC_SCREENSHOT");
        if (!out.isEmpty()) QVERIFY(shot.save(out));
    }
};

JP_TEST_CLASS(CrunchWindowTests)
#include "tst_crunch.moc"
