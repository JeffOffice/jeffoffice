// Tests of Paste Special's Validation, of Paste Special's All Using Source Theme, and of RTF text pasted from other programs, all through the window's own copy and paste commands.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/pastedefaults.h"
#include "app/settings.h"
#include "app/theme.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "findbooks.h"
#include "grid/gridview.h"
#include "savedok.h"
#include "sheet/refshift.h"
#include "sheetedit/clipdata.h"
#include "sheetedit/formatfind.h"

#include <QAction>
#include <QDialog>
#include <QElapsedTimer>
#include <QRadioButton>
#include <QSignalSpy>
#include <QTimer>
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QMimeData>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUndoStack>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;
using namespace jp::office::sheet;

namespace {

Validation wholeNumber(const QString &where, const QString &low, const QString &high, const QString &error = QStringLiteral("Whole numbers from 1 to 10"))
{
    Validation v;
    v.type = Validation::Type::Whole;
    v.compare = Validation::Compare::Between;
    v.formula1 = low;
    v.formula2 = high;
    v.showError = true;
    v.errorTitle = QStringLiteral("Not allowed");
    v.error = error;
    v.ranges.push_back(rangeOf(where));
    return v;
}

const Validation *ruleAt(EditWindow &e, const QString &ref, int sheet = 0)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.win.w.session()->calculation()->validationAt(sheet, r, c);
}

// The look a cell has in its workbook, whole.
FormatChange lookAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return crunch::fullFormatChange(e.win.w.loaded()->book->styles(), e.win.w.session()->calculation()->content(0, r, c).style);
}

// A look with something of everything a paste between workbooks is to carry.
FormatChange busyLook()
{
    FormatChange f;
    f.fontName = QStringLiteral("Arial");
    f.fontSize = 14.0;
    f.bold = true;
    f.italic = true;
    f.fontColor = ColorSpec::fromRgb(0xC00000);
    FillSpec fill;
    fill.pattern = PatternKind::Solid;
    fill.fg = ColorSpec::fromRgb(0xFFFF00);
    f.fill = fill;
    BorderSide side;
    side.style = BorderStyle::Thin;
    side.color = ColorSpec::fromRgb(0x0000FF);
    f.left = f.right = f.top = f.bottom = side;
    f.horizontal = HAlign::Center;
    f.wrap = true;
    f.numberFormat = QStringLiteral("0.00");
    return f;
}


CondRule greaterThan(const QString &where, const QString &limit, quint32 fill)
{
    CondRule r;
    r.type = CondRule::Type::CellIs;
    r.op = CondRule::Operator::GreaterThan;
    r.formula1 = limit;
    r.ranges.push_back(rangeOf(where));
    return r;
}

DifferentialFormat filled(quint32 rgb)
{
    DifferentialFormat f;
    f.hasFill = true;
    f.fill.pattern = PatternKind::Solid;
    f.fill.fg = ColorSpec::fromRgb(rgb);
    f.bold = true;
    return f;
}

// The rule of the sheet that covers the cell, and the look it gives.
const CondRule *condAt(EditWindow &e, const QString &ref, QVector<CondRule> *keep)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    *keep = e.win.w.session()->condRules(0);
    for (const CondRule &rule : std::as_const(*keep))
        for (const CellRange &x : rule.ranges)
            if (x.row1 <= r && x.row2 >= r && x.col1 <= c && x.col2 >= c) return &rule;
    return nullptr;
}

void setTheme(EditWindow &e, int place, quint32 rgb) { const_cast<Styles &>(e.win.w.loaded()->book->styles()).theme[place] = rgb; }

}   // namespace

class CrunchPasteSpecialTests : public QObject {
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

    // Paste Special > Validation: the rules of the copied cells go onto the cells pasted at, and the cells keep what they hold.
    void pasteSpecialValidationBringsTheRulesAndLeavesTheCells()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "A2=6", "C1=keep", "C2=me"})));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1:A2"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        QVERIFY(!ruleAt(e, QStringLiteral("C1")));
        copyRange(e, QStringLiteral("A1:A2"));
        paste(e, QStringLiteral("C1"), "paste.validation");
        for (const char *ref : {"C1", "C2"}) {
            const Validation *r = ruleAt(e, QString::fromLatin1(ref));
            QVERIFY2(r, ref);
            QCOMPARE(r->type, Validation::Type::Whole);
            QCOMPARE(r->formula1, QStringLiteral("1"));
            QCOMPARE(r->formula2, QStringLiteral("10"));
            QCOMPARE(r->error, QStringLiteral("Whole numbers from 1 to 10"));
            QCOMPARE(r->errorTitle, QStringLiteral("Not allowed"));
        }
        QVERIFY(!ruleAt(e, QStringLiteral("C3")));
        QCOMPARE(shown(e, QStringLiteral("C1:C2")), QStringLiteral("keep|me"));   // (the cells are as they were)
        QVERIFY(ruleAt(e, QStringLiteral("A1")));                                 // (and the copied cells keep theirs)
        QVERIFY(e.win.told.isEmpty());
    }

    // A plain paste of everything brings the rules too, and Undo takes cells and rules back as one step.
    void aPlainPasteBringsTheRulesAndOneUndoTakesThemBack()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "A2=6"})));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1:A2"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1:A2"));
        const int before = e.win.w.session()->undoStack()->index();
        paste(e, QStringLiteral("C1"));
        QVERIFY(ruleAt(e, QStringLiteral("C1")) && ruleAt(e, QStringLiteral("C2")));
        QCOMPARE(shown(e, QStringLiteral("C1:C2")), QStringLiteral("5|6"));
        QCOMPARE(e.win.w.session()->undoStack()->index(), before + 1);
        pressUndo(e.view());
        QVERIFY(e.settle());
        QVERIFY(!ruleAt(e, QStringLiteral("C1")));
        QCOMPARE(shown(e, QStringLiteral("C1:C2")), QStringLiteral("|"));
        pressRedo(e.view());
        QVERIFY(e.settle());
        QVERIFY(ruleAt(e, QStringLiteral("C2")));
    }

    // Paste Special > Validation from cells that have no rule takes the rules off the cells pasted at (the paste writes over them as it writes over their contents), and only those cells.
    void cellsWithNoRuleTakeTheRulesOffTheCellsPastedAt()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "C1=2", "C2=3"})));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("C1:C2"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1"));
        paste(e, QStringLiteral("C1"), "paste.validation");
        QVERIFY(!ruleAt(e, QStringLiteral("C1")));
        QVERIFY(ruleAt(e, QStringLiteral("C2")));   // (the cell below keeps its own)
    }

    // A rule's formula is written for the first cell of the rule's first range: pasted elsewhere it reads the cells that are as far from its new place as they were from its old one.
    void aRuleThatReadsOtherCellsMovesWithTheCells()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "A2=6", "B1=1", "B2=1"})));
        Validation custom;
        custom.type = Validation::Type::Custom;
        custom.formula1 = QStringLiteral("B1>0");
        custom.showError = true;
        custom.error = QStringLiteral("Needs a positive number next to it");
        custom.ranges.push_back(rangeOf(QStringLiteral("A1:A2")));
        QVERIFY(e.win.w.session()->setValidations(0, {custom}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1:A2"));
        paste(e, QStringLiteral("D3"), "paste.validation");
        const Validation *r = ruleAt(e, QStringLiteral("D4"));
        QVERIFY(r);
        QCOMPARE(r->formula1, QStringLiteral("E3>0"));
        QCOMPARE(r->ranges.size(), 1);
        QCOMPARE(r->ranges.front().row1, 2u);
        // a copy of only the second cell: the rule's formula is for the cell above it
        copyRange(e, QStringLiteral("A2"));
        paste(e, QStringLiteral("G7"), "paste.validation");
        r = ruleAt(e, QStringLiteral("G7"));
        QVERIFY(r);
        QCOMPARE(r->formula1, QStringLiteral("H7>0"));   // (G7 is where A2 went: as A2 was one row below the rule's first cell, G7 reads H7, the cell beside it, as A2 reads B2)
    }

    // To another workbook the rules go, but a rule that reads a sheet cannot be followed there: it is not pasted, and the person is told.
    void aRuleGoesToAnotherWorkbookAndOneThatReadsASheetIsToldAbout()
    {
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=5", "A2=6"})));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        Validation list;
        list.type = Validation::Type::List;
        list.formula1 = QStringLiteral("\"red,green\"");
        list.ranges.push_back(rangeOf(QStringLiteral("A1")));
        Validation reads;
        reads.type = Validation::Type::List;
        reads.formula1 = QStringLiteral("Sheet2!$A$1:$A$3");
        reads.ranges.push_back(rangeOf(QStringLiteral("A2")));
        QVERIFY(a.win.w.session()->setValidations(0, {list, reads}, QStringLiteral("rules")).ok);
        QVERIFY(a.settle());
        copyRange(a, QStringLiteral("A1:A2"));
        b.win.w.show();
        paste(b, QStringLiteral("C1"), "paste.validation");
        const Validation *r = ruleAt(b, QStringLiteral("C1"));
        QVERIFY(r);
        QCOMPARE(r->formula1, QStringLiteral("\"red,green\""));
        QVERIFY(!ruleAt(b, QStringLiteral("C2")));
        QTRY_VERIFY(!b.win.told.isEmpty());
        QVERIFY2(b.win.told.join(QLatin1Char('\n')).contains(QLatin1String("were not pasted")), qPrintable(b.win.told.join(QLatin1Char('\n'))));
    }

    // A copy holds up to kMaxClipRules rules; more are left out, and the paste says so.
    void aCopyHoldsAtMostSomeRulesAndTheRestIsToldAbout()
    {
        EditWindow e;
        const int count = crunch::kMaxClipRules + 20;
        QStringList cells;
        for (int i = 1; i <= count; ++i) cells << QStringLiteral("A%1=1").arg(i);
        QVERIFY(e.open(sheetOf(cells)));
        QVector<Validation> many;
        for (int i = 0; i < count; ++i) many.push_back(wholeNumber(QStringLiteral("A%1").arg(i + 1), QStringLiteral("%1").arg(i), QStringLiteral("1000")));
        QVERIFY(e.win.w.session()->setValidations(0, many, QStringLiteral("rules")).ok);
        QVERIFY(e.settle());
        const crunch::ClipData clip = e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:A%1").arg(count)), false);
        QCOMPARE(int(clip.rules.size()), crunch::kMaxClipRules);
        QVERIFY(clip.rulesLeftOut);
        copyRange(e, QStringLiteral("A1:A%1").arg(count));
        paste(e, QStringLiteral("C1"));
        QVERIFY(ruleAt(e, QStringLiteral("C1")));
        QVERIFY(!ruleAt(e, QStringLiteral("C%1").arg(count)));
        QTRY_VERIFY(!e.win.told.isEmpty());
        QVERIFY2(e.win.told.join(QLatin1Char('\n')).contains(QLatin1String("left out")), qPrintable(e.win.told.join(QLatin1Char('\n'))));
    }

    // A rule over a whole column is more cells than a copy carries rules for: the paste says that it was left out (a rule within the copy's reach is carried, and nothing is said).
    void aRuleOverAWholeColumnIsToldWhenItIsLeftOut()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2"})));
        Validation list;
        list.type = Validation::Type::List;
        list.formula1 = QStringLiteral("\"red,green\"");
        list.ranges.push_back(rangeOf(QStringLiteral("D1:D1048576")));
        QVERIFY(e.win.w.session()->setValidations(0, {list}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        QVERIFY(!e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("D1:D100")), false).rulesLeftOut);
        QVERIFY(e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("D1:D1048576")), false).rulesLeftOut);
        copyRange(e, QStringLiteral("D1:D1048576"));
        paste(e, QStringLiteral("F1"));
        QTRY_VERIFY(!e.win.told.isEmpty());
        const QString told = e.win.told.join(QLatin1Char('\n'));
        QVERIFY2(told.contains(QLatin1String("rules for what may be entered were left out")), qPrintable(told));
        QCOMPARE(e.win.told.size(), 1);
    }

    // What another program (or a damaged clipboard) says about rules is not believed: a count past the limit, or a place outside the block, is refused.
    void aClipboardWithBadRulesIsRefused()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5"})));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        crunch::ClipData clip = e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1")), false);
        QCOMPARE(int(clip.rules.size()), 1);
        crunch::ClipData back;
        QVERIFY(crunch::ClipData::fromBytes(clip.toBytes(), &back));
        QCOMPARE(int(back.rules.size()), 1);
        QCOMPARE(back.rules.front().rule.error, clip.rules.front().rule.error);
        clip.rules.front().rule.ranges.front().row2 = 5;   // (past the one row the block has)
        QVERIFY(!crunch::ClipData::fromBytes(clip.toBytes(), &back));
        clip.rules.front().rule.ranges.front().row2 = 0;
        clip.rules.front().rule.formula1 = QString(crunch::kMaxClipRuleFormula + 1, QLatin1Char('1'));
        QVERIFY(!crunch::ClipData::fromBytes(clip.toBytes(), &back));
    }

    // A cut and paste moves the rules with the cells (the rules the cells to the side keep stay), in the one step that moves them, and Undo gives all back.
    void aCutAndPasteMovesTheRulesWithTheCells()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "A2=6", "A3=7", "A4=8"})));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1:A4"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1:A2"), "edit.cut");
        const int before = e.win.w.session()->undoStack()->index();
        paste(e, QStringLiteral("C1"));
        QCOMPARE(e.win.w.session()->undoStack()->index(), before + 1);
        QCOMPARE(shown(e, QStringLiteral("C1:C2")), QStringLiteral("5|6"));
        QVERIFY(ruleAt(e, QStringLiteral("C1")) && ruleAt(e, QStringLiteral("C2")));
        QVERIFY(!ruleAt(e, QStringLiteral("A1")) && !ruleAt(e, QStringLiteral("A2")));
        QVERIFY(ruleAt(e, QStringLiteral("A3")) && ruleAt(e, QStringLiteral("A4")));
        QVERIFY(!ruleAt(e, QStringLiteral("C3")));
        pressUndo(e.view());
        QVERIFY(e.settle());
        QVERIFY(ruleAt(e, QStringLiteral("A1")) && ruleAt(e, QStringLiteral("A2")));
        QVERIFY(!ruleAt(e, QStringLiteral("C1")));
        pressRedo(e.view());
        QVERIFY(e.settle());
        QVERIFY(ruleAt(e, QStringLiteral("C2")) && !ruleAt(e, QStringLiteral("A2")));
    }

    // The Paste Options button and Set Default Paste have Validation with the other choices.
    void pasteOptionsAndSetDefaultPasteListValidation()
    {
        using What = crunch::EditSession::PasteOptions::What;
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "A2=6"})));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1:A2"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        auto buttonOf = [&] { return e.view()->viewport()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton")); };
        copyRange(e, QStringLiteral("A1:A2"));
        const int stepsBefore = e.win.w.undoStack()->count();
        paste(e, QStringLiteral("C1"));
        QVERIFY(buttonOf());
        QTRY_VERIFY(!buttonOf()->isHidden());
        QMenu *menu = buttonOf()->menu();
        menu->popup(buttonOf()->mapToGlobal(QPoint(0, buttonOf()->height())));
        QTRY_VERIFY(menu->isVisible());
        QAction *choice = menu->findChild<QAction *>(QStringLiteral("pasteOption%1").arg(int(What::Validation)));
        QVERIFY(choice);
        QCOMPARE(choice->text(), QStringLiteral("Validation"));
        choice->trigger();
        if (QWidget *p = QApplication::activePopupWidget()) p->close();
        QTRY_VERIFY(!QApplication::activePopupWidget());
        QVERIFY(e.settle());
        QCOMPARE(shown(e, QStringLiteral("C1:C2")), QStringLiteral("|"));   // (the rules only)
        QVERIFY(ruleAt(e, QStringLiteral("C1")) && ruleAt(e, QStringLiteral("C2")));
        QCOMPARE(e.win.w.undoStack()->count(), stepsBefore + 1);   // (one step: the first paste taken back and done again)
        // the default
        Settings &st = Settings::get();
        const QVariant was = st.value(QStringLiteral("crunch/defaultPaste"));
        int asked = -1;
        e.win.w.setDefaultPasteAsker([&](int *what) {
            asked = *what;
            *what = int(What::Validation);
            return true;
        });
        QVERIFY(e.win.w.setDefaultPaste());
        e.win.w.setDefaultPasteAsker(nullptr);
        QCOMPARE(st.value(QStringLiteral("crunch/defaultPaste")).toInt(), int(What::Validation));
        const QVector<PasteDefaultRow> rows = CrunchWindow::pasteDefaultRows();
        bool listed = !rows.isEmpty();
        for (const PasteDefaultRow &row : rows) {
            bool has = false;
            for (const PasteDefaultChoice &c : row.choices) has = has || c.value == int(What::Validation);
            listed = listed && has;
        }
        QVERIFY(listed);
        QCOMPARE(PasteDefaultsSection::value(rows.first()), int(What::Validation));
        copyRange(e, QStringLiteral("A1:A2"));
        paste(e, QStringLiteral("E1"));
        QCOMPARE(shown(e, QStringLiteral("E1:E2")), QStringLiteral("|"));
        QVERIFY(ruleAt(e, QStringLiteral("E1")));
        if (was.isValid()) st.setValue(QStringLiteral("crunch/defaultPaste"), was);
        else st.remove(QStringLiteral("crunch/defaultPaste"));
    }

    // A list that is filtered: the rules go on the rows that show (those the filter hides keep what they have), and a copy of the list leaves the hidden rows out of the rules as it does of the cells.
    void rulesPastedIntoAndCopiedFromAFilteredListFollowTheRowsThatShow()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=h", "A2=5", "A3=20", "A4=7", "A5=30", "A6=1", "J7=x", "J8=y", "J9=z"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setValidations(0, {wholeNumber(QStringLiteral("J7:J9"), QStringLiteral("1"), QStringLiteral("10")), wholeNumber(QStringLiteral("A2:A4"), QStringLiteral("0"), QStringLiteral("99"), QStringLiteral("Up to 99"))}, QStringLiteral("rules")).ok);
        AutoFilter f;
        f.ref = rangeOf(QStringLiteral("A1:A6"));
        FilterColumn c;
        c.column = 0;
        c.kind = FilterColumn::Kind::Custom;
        c.conditions.append({FilterColumn::Op::Greater, QStringLiteral("10")});
        f.columns.append(c);
        QVERIFY(s->setFilter(0, f, QStringLiteral("Filtering")).ok);
        QVERIFY(e.settle());
        crunch::EditSession::PasteOptions o;
        o.what = crunch::EditSession::PasteOptions::What::Validation;
        // J7:J9 go to the next three rows that show from L2: rows 3, 5, and 7
        const crunch::ClipData three = s->copyCells(0, rangeOf(QStringLiteral("J7:J9")), false);
        const int before = s->undoStack()->index();
        QVERIFY(s->paste(0, rangeOf(QStringLiteral("L2")), three, o).ok);
        QCOMPARE(s->undoStack()->index(), before + 1);
        for (const char *ref : {"L3", "L5", "L7"}) QVERIFY2(ruleAt(e, QString::fromLatin1(ref)), ref);
        for (const char *ref : {"L2", "L4", "L6", "L8"}) QVERIFY2(!ruleAt(e, QString::fromLatin1(ref)), ref);
        // A1:A6 copied leaves the rows 2, 4, and 6 out: the rule over A2:A4 is on the one of them that shows (A3), the second place of the block
        const crunch::ClipData list = s->copyCells(0, rangeOf(QStringLiteral("A1:A6")), false);
        QVERIFY(s->paste(0, rangeOf(QStringLiteral("N10")), list, o).ok);   // (N10 is not filtered)
        QVERIFY(!ruleAt(e, QStringLiteral("N10")) && !ruleAt(e, QStringLiteral("N12")) && !ruleAt(e, QStringLiteral("N13")));
        QVERIFY(ruleAt(e, QStringLiteral("N11")));
        QCOMPARE(ruleAt(e, QStringLiteral("N11"))->error, QStringLiteral("Up to 99"));
    }

    // Rules that cannot be followed to where a paste turns the cells are left out, and the paste says so; the ones that need no following are turned with the cells.
    void aTurnedPasteMovesTheRulesItCanAndTellsOfTheOthers()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "A2=6", "B1=1", "B2=1"})));
        Validation list;
        list.type = Validation::Type::List;
        list.formula1 = QStringLiteral("\"red,green\"");
        list.ranges.push_back(rangeOf(QStringLiteral("A1:A2")));
        Validation custom;
        custom.type = Validation::Type::Custom;
        custom.formula1 = QStringLiteral("B1>0");
        custom.ranges.push_back(rangeOf(QStringLiteral("B1:B2")));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setValidations(0, {list, custom}, QStringLiteral("rules")).ok);
        QVERIFY(e.settle());
        const crunch::ClipData clip = s->copyCells(0, rangeOf(QStringLiteral("A1:B2")), false);
        crunch::EditSession::PasteOptions o;
        o.what = crunch::EditSession::PasteOptions::What::Validation;
        o.transpose = true;
        const crunch::EditSession::Outcome out = s->paste(0, rangeOf(QStringLiteral("D1")), clip, o);
        QVERIFY(out.ok);
        QVERIFY2(out.problem.contains(QLatin1String("turned around")), qPrintable(out.problem));
        QVERIFY(ruleAt(e, QStringLiteral("D1")) && ruleAt(e, QStringLiteral("E1")));   // (A1:A2 turned: the row D1:E1)
        QCOMPARE(ruleAt(e, QStringLiteral("D1"))->type, Validation::Type::List);
        QVERIFY(!ruleAt(e, QStringLiteral("D2")) && !ruleAt(e, QStringLiteral("E2")));   // (the rule that reads cells is left out)
    }

    // Rules a sheet keeps in the file's extension part (a list that reads another sheet): a copy of them goes to another sheet of the workbook; a paste of rules onto that sheet is done as on any other.
    void rulesInTheExtensionPartAreCarriedOrTold()
    {
        const QString after = QStringLiteral(
            "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"B2\" showErrorMessage=\"1\"><formula1>1</formula1><formula2>9</formula2></dataValidation></dataValidations>"
            "<extLst><ext uri=\"{CCE6A557-97BC-48b1-807F-77E2F8E8F89B}\"><x14:dataValidations xmlns:x14=\"urn:x14\" xmlns:xm=\"urn:xm\" count=\"1\">"
            "<x14:dataValidation type=\"list\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>D2</xm:sqref></x14:dataValidation></x14:dataValidations></ext></extLst>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rowsOfSpecs({"A1=x", "B2=5", "D2=red"}), after), worksheet(rowsOfSpecs({"A1=ann", "A2=bob", "A3=cy"}))}, QByteArray(), QString(), QString(), findStyles())));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(ruleAt(e, QStringLiteral("D2")));
        crunch::EditSession::PasteOptions o;
        o.what = crunch::EditSession::PasteOptions::What::Validation;
        // the copy of D2 goes to the other sheet of the workbook, where the sheet it reads is still there
        const crunch::ClipData clip = s->copyCells(0, rangeOf(QStringLiteral("D2")), false);
        QCOMPARE(int(clip.rules.size()), 1);
        const crunch::EditSession::Outcome there = s->paste(1, rangeOf(QStringLiteral("C1")), clip, o);
        QVERIFY2(there.ok && there.problem.isEmpty(), qPrintable(there.problem));
        QVERIFY(ruleAt(e, QStringLiteral("C1"), 1));
        QCOMPARE(ruleAt(e, QStringLiteral("C1"), 1)->formula1, QStringLiteral("Sheet2!$A$1:$A$3"));
        // on the sheet that keeps rules in the extension part they are pasted as on any other: Paste Special says nothing, and a paste of everything pastes the cells and their rules
        copyRange(e, QStringLiteral("B2"));
        e.win.told.clear();
        paste(e, QStringLiteral("F2"), "paste.validation");
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('\n'))));
        QVERIFY(ruleAt(e, QStringLiteral("F2")));
        QCOMPARE(ruleAt(e, QStringLiteral("F2"))->formula2, QStringLiteral("9"));
        QVERIFY(ruleAt(e, QStringLiteral("D2"))->inExtension);   // (the rule that reads the other sheet is still where the file keeps it)
        paste(e, QStringLiteral("F3"));
        QTRY_COMPARE(shown(e, QStringLiteral("F3")), QStringLiteral("5"));
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('\n'))));
        QVERIFY(ruleAt(e, QStringLiteral("F3")));
    }

    // Cells moved to another sheet take their rules with them (the sheet they left has none over them), and Undo gives both back as one step.
    void cellsMovedToAnotherSheetTakeTheirRules()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=5", "A2=6", "A3=7"}, {"B1=x"}})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setValidations(0, {wholeNumber(QStringLiteral("A1:A3"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
        const int before = s->undoStack()->index();
        const crunch::EditSession::Outcome moved = s->moveCells(0, rangeOf(QStringLiteral("A1:A2")), 1, 4, 2);   // (C5:C6 of the second sheet)
        QVERIFY2(moved.ok && moved.problem.isEmpty(), qPrintable(moved.problem));
        QCOMPARE(s->undoStack()->index(), before + 1);
        QVERIFY(ruleAt(e, QStringLiteral("C5"), 1) && ruleAt(e, QStringLiteral("C6"), 1));
        QVERIFY(!ruleAt(e, QStringLiteral("C7"), 1));
        QVERIFY(!ruleAt(e, QStringLiteral("A1")) && !ruleAt(e, QStringLiteral("A2")));
        QVERIFY(ruleAt(e, QStringLiteral("A3")));
        s->undoStack()->undo();
        QVERIFY(ruleAt(e, QStringLiteral("A1")) && ruleAt(e, QStringLiteral("A3")));
        QVERIFY(!ruleAt(e, QStringLiteral("C5"), 1));
    }

    // A paste that repeats the copied cells (the selection is a whole number of times the block) makes ONE rule for each copied rule, over all the cells, not one rule for each repeat.
    void aRepeatedPasteMakesOneRuleForEachCopiedRule()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5"})));
        Validation custom;
        custom.type = Validation::Type::Custom;
        custom.formula1 = QStringLiteral("B1>0");
        custom.showError = true;
        custom.ranges.push_back(rangeOf(QStringLiteral("A1")));
        QVERIFY(e.win.w.session()->setValidations(0, {custom}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1"));
        const int before = e.win.w.session()->undoStack()->index();
        const CellRange to = rangeOf(QStringLiteral("C1:E1000"));
        e.view()->selectRange(to.row1, to.col1, to.row2, to.col2);
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.session()->undoStack()->index(), before + 1);
        const QVector<Validation> rules = e.win.w.session()->validationsOf(0);
        QCOMPARE(rules.size(), 2);   // (the one on A1, and the one on all the cells pasted)
        QCOMPARE(rules.back().ranges.size(), 1);
        QCOMPARE(rules.back().formula1, QStringLiteral("D1>0"));
        QVERIFY(ruleAt(e, QStringLiteral("E1000")));
        QVERIFY(!ruleAt(e, QStringLiteral("F1000")) && !ruleAt(e, QStringLiteral("C1001")));
        QVERIFY(e.win.told.isEmpty());
    }

    // What one paste of rules may cost is bounded in the places of the rules times the repeats, and in the characters of the formulas that are read; past a bound the rules are left out and the person is told.
    void aPasteOfManyRulesIsBoundedAndTold()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "AAZ1=keep"})));
        QVERIFY(e.settle());
        auto clipOf = [&](int rules, const QString &f1, const QString &f2) {
            crunch::ClipData d;
            d.token = e.win.w.session()->token();
            d.serial = 12345;
            d.source = rangeOf(QStringLiteral("A1"));
            d.rows = d.cols = 1;
            for (int i = 0; i < rules; ++i) {
                crunch::ClipRule r;
                r.rule = wholeNumber(QStringLiteral("A1"), f1, f2);
                d.rules.push_back(r);
            }
            auto *md = new QMimeData;
            md->setData(QLatin1String(crunch::kClipMime), d.toBytes());
            QApplication::clipboard()->setMimeData(md);
        };
        auto pasteInto = [&](const QString &range) {
            const CellRange r = rangeOf(range);
            e.view()->selectRange(r.row1, r.col1, r.row2, r.col2);
            e.win.told.clear();
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            QVERIFY(e.settle());
        };
        // 200 rules over 4,990 repeats: inside the bound, 200 rules over the one range
        clipOf(crunch::kMaxClipRules, QStringLiteral("1"), QStringLiteral("10"));
        pasteInto(QStringLiteral("C1:C4990"));
        QCOMPARE(e.win.w.session()->validationsOf(0).size(), crunch::kMaxClipRules);
        QVERIFY(e.win.told.isEmpty());
        QVERIFY(ruleAt(e, QStringLiteral("C4990")));
        pressUndo(e.view());
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.session()->validationsOf(0).size(), 0);
        // and past it: nothing of the rules is pasted, and the person is told
        pasteInto(QStringLiteral("C1:C5010"));
        QCOMPARE(e.win.w.session()->validationsOf(0).size(), 0);
        QTRY_VERIFY(e.win.told.join(QLatin1Char(' ')).contains(QLatin1String("too many cells and rules")));
        QCOMPARE(e.shownAt(QStringLiteral("AAZ1")), QStringLiteral("keep"));
        // formulas that are long are read once for each rule: 100 of 1,200 characters are inside the bound, 200 are not
        QString read;
        while (read.size() < 1200) read += QStringLiteral("B1+");
        read += QStringLiteral("1");
        clipOf(100, read, QString());
        pasteInto(QStringLiteral("C1:C3"));
        QCOMPARE(e.win.w.session()->validationsOf(0).size(), 100);
        pressUndo(e.view());
        QVERIFY(e.settle());
        clipOf(200, read, QString());
        pasteInto(QStringLiteral("C1:C3"));
        QCOMPARE(e.win.w.session()->validationsOf(0).size(), 0);
        QTRY_VERIFY(e.win.told.join(QLatin1Char(' ')).contains(QLatin1String("too many cells and rules")));
    }

    // The clipboards that froze the window for minutes (200 rules with the longest formulas, pasted over tens of thousands of cells) are left out at once and the person is told: the rules
    // that read another workbook are not even read, and the ones that are read are counted before any is.
    void aHostileClipboardIsLeftOutAtOnce()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "AAZ1=keep"})));
        QVERIFY(e.settle());
        for (const bool other : {true, false}) {
            QString f = other ? QStringLiteral("Other!A1+") : QString();
            while (f.size() < crunch::kMaxClipRuleFormula - 3) f += QStringLiteral("A1+");
            f += QStringLiteral("1");
            crunch::ClipData d;
            d.token = other ? 0 : e.win.w.session()->token();
            d.serial = 12345;
            d.source = rangeOf(QStringLiteral("A1"));
            d.rows = d.cols = 1;
            for (int i = 0; i < crunch::kMaxClipRules; ++i) {
                crunch::ClipRule r;
                r.rule = wholeNumber(QStringLiteral("A1"), f, f);
                d.rules.push_back(r);
            }
            auto *md = new QMimeData;
            md->setData(QLatin1String(crunch::kClipMime), d.toBytes());
            QApplication::clipboard()->setMimeData(md);
            const CellRange to = rangeOf(QStringLiteral("C1:C20000"));
            e.view()->selectRange(to.row1, to.col1, to.row2, to.col2);
            e.win.told.clear();
            QElapsedTimer timer;
            timer.start();
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            QVERIFY(e.settle());
            qInfo() << "hostile paste" << (other ? "other workbook" : "own workbook") << timer.elapsed() << "ms";
            QCOMPARE(e.win.w.session()->validationsOf(0).size(), 0);
            QTRY_VERIFY(!e.win.told.isEmpty());
            QCOMPARE(e.shownAt(QStringLiteral("AAZ1")), QStringLiteral("keep"));
        }
    }

    // What a rule reads for a cell is written for the first cell of its first range. When a paste or a cut takes that cell out of the rule, the cells that keep the rule go on reading what they read:
    // each of them, with a relative, a fixed, and a mixed reference, reads the same cell as before.
    void cellsThatKeepARuleKeepWhatItReads()
    {
        const QStringList formulas = {QStringLiteral("B1>0"), QStringLiteral("$B$1>0"), QStringLiteral("$B1>0"), QStringLiteral("B$1>0")};
        // the formula the rule has for the cell: as written for its first cell, moved to that cell
        auto readBy = [&](EditWindow &e, const QString &ref) {
            quint32 r = 0, c = 0;
            parseCellRef(ref, &r, &c);
            const Validation *v = ruleAt(e, ref);
            return v ? offsetFormula(v->formula1, qint32(r) - qint32(v->ranges.front().row1), qint32(c) - qint32(v->ranges.front().col1)) : QStringLiteral("-");
        };
        for (const QString &formula : formulas) {
            for (int how = 0; how < 3; ++how) {
                EditWindow e;
                QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4=4", "E1=x", "E2=y"})));
                Validation custom;
                custom.type = Validation::Type::Custom;
                custom.formula1 = formula;
                custom.showError = true;
                custom.ranges.push_back(rangeOf(QStringLiteral("A1:A4")));
                QVERIFY(e.win.w.session()->setValidations(0, {custom}, QStringLiteral("rule")).ok);
                QVERIFY(e.settle());
                QStringList before;
                for (int r = 1; r <= 4; ++r) before << readBy(e, QStringLiteral("A%1").arg(r));
                QStringList kept;   // the rows that keep the rule
                if (how == 0) {   // cells with no rule pasted over the first two
                    copyRange(e, QStringLiteral("E1:E2"));
                    paste(e, QStringLiteral("A1"));
                    kept = {QStringLiteral("A3"), QStringLiteral("A4")};
                } else if (how == 1) {   // the first two cut away
                    copyRange(e, QStringLiteral("A1:A2"), "edit.cut");
                    paste(e, QStringLiteral("G1"));
                    kept = {QStringLiteral("A3"), QStringLiteral("A4")};
                } else {   // the first cell only, with no rule, pasted over
                    copyRange(e, QStringLiteral("E1"));
                    paste(e, QStringLiteral("A1"));
                    kept = {QStringLiteral("A2"), QStringLiteral("A3"), QStringLiteral("A4")};
                }
                for (const QString &ref : kept) {
                    const int row = ref.mid(1).toInt();
                    QVERIFY2(ruleAt(e, ref), qPrintable(formula + " " + ref));
                    QCOMPARE(readBy(e, ref), before.at(row - 1));
                }
                QVERIFY(!ruleAt(e, QStringLiteral("A1")));
            }
        }
        // a cut from the middle leaves the first cell where it was: nothing is rewritten
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4=4"})));
        Validation custom;
        custom.type = Validation::Type::Custom;
        custom.formula1 = QStringLiteral("B1>0");
        custom.showError = true;
        custom.ranges.push_back(rangeOf(QStringLiteral("A1:A4")));
        QVERIFY(e.win.w.session()->setValidations(0, {custom}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A2:A3"), "edit.cut");
        paste(e, QStringLiteral("G1"));
        QCOMPARE(readBy(e, QStringLiteral("A1")), QStringLiteral("B1>0"));
        QCOMPARE(readBy(e, QStringLiteral("A4")), QStringLiteral("B4>0"));
        QCOMPARE(readBy(e, QStringLiteral("G1")), QStringLiteral("H1>0"));
        QCOMPARE(readBy(e, QStringLiteral("G2")), QStringLiteral("H2>0"));
    }

    // A conditional format keeps its meaning when a paste, a cut, or a clear takes its first cells: it is written for its first cell, so the cells left read what they read before. In the file too.
    void aConditionalFormatThatLosesItsFirstCellsKeepsWhatItReads()
    {
        // the formula the rule has for the cell: as written for its first cell, moved to that cell
        auto readBy = [&](EditWindow &e, const QString &ref) {
            quint32 r = 0, c = 0;
            parseCellRef(ref, &r, &c);
            QVector<CondRule> keep;
            const CondRule *rule = condAt(e, ref, &keep);
            if (!rule) return QStringLiteral("-");
            const CellRange &first = rule->ranges.front();
            return offsetFormula(rule->formula1, qint32(r) - qint32(first.row1), qint32(c) - qint32(first.col1));
        };
        auto ruled = [&](EditWindow &e, const QString &formula, const QString &where) {
            CondRule rule;
            rule.type = CondRule::Type::Expression;
            rule.formula1 = formula;
            rule.ranges.push_back(rangeOf(where));
            return e.win.w.session()->addCondRule(0, rule, filled(0x00FF00)).ok && e.settle();
        };
        auto cells = [&]() {
            QStringList list = {QStringLiteral("E1=x"), QStringLiteral("E2=y")};
            for (int i = 1; i <= 10; ++i) list << QStringLiteral("B%1=1").arg(i);
            return list;
        };
        const QStringList formulas = {QStringLiteral("B1>0"), QStringLiteral("$B$1>0"), QStringLiteral("$B1>0"), QStringLiteral("B$1>0")};
        for (const QString &formula : formulas) {
            for (int how = 0; how < 4; ++how) {
                EditWindow e;
                QVERIFY(e.open(sheetOf(cells())));
                QVERIFY(ruled(e, formula, QStringLiteral("C1:C10")));
                QStringList before;
                for (int r = 1; r <= 10; ++r) before << readBy(e, QStringLiteral("C%1").arg(r));
                QStringList kept;
                if (how == 0) {   // cells with no rule pasted over the first two
                    copyRange(e, QStringLiteral("E1:E2"));
                    paste(e, QStringLiteral("C1"));
                    kept = {QStringLiteral("C3"), QStringLiteral("C10")};
                } else if (how == 1) {   // the first two cut away: a cut leaves a rule that is larger than the cells as it is
                    copyRange(e, QStringLiteral("C1:C2"), "edit.cut");
                    paste(e, QStringLiteral("G1"));
                    kept = {QStringLiteral("C1"), QStringLiteral("C3"), QStringLiteral("C10")};
                } else if (how == 2) {   // a cut from the middle: the first cell stays
                    copyRange(e, QStringLiteral("C4:C5"), "edit.cut");
                    paste(e, QStringLiteral("G1"));
                    kept = {QStringLiteral("C1"), QStringLiteral("C3"), QStringLiteral("C6"), QStringLiteral("C10")};
                } else {   // Clear Rules from the first two
                    QVERIFY(e.win.w.session()->clearCondRules(0, rangeOf(QStringLiteral("C1:C2"))).ok);
                    kept = {QStringLiteral("C3"), QStringLiteral("C10")};
                }
                QVERIFY(e.settle());
                for (const QString &ref : kept) QCOMPARE(readBy(e, ref), before.at(ref.mid(1).toInt() - 1));
                if (how == 0 || how == 3) {
                    QVector<CondRule> keep;
                    QVERIFY2(!condAt(e, QStringLiteral("C1"), &keep), qPrintable(formula + QString::number(how) + [&] { QString t; for (const CondRule &r : keep) for (const CellRange &x : r.ranges) t += QStringLiteral(" [%1:%2,%3:%4 %5]").arg(x.row1).arg(x.col1).arg(x.row2).arg(x.col2).arg(r.formula1); return t; }()));
                }
                // and in the file
                const QString xlsx = e.folder.dir.filePath(QStringLiteral("saved.xlsx"));
                QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
                QVERIFY(e.win.w.saveAs(xlsx));
                QVERIFY(savedOk(saved));
                EditWindow again;
                QFile f(xlsx);
                QVERIFY(f.open(QIODevice::ReadOnly));
                QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
                for (const QString &ref : kept) QCOMPARE(readBy(again, ref), before.at(ref.mid(1).toInt() - 1));
            }
        }
        // two columns: the first cell goes and the second column keeps the rule it had for D
        EditWindow e;
        QVERIFY(e.open(sheetOf(cells())));
        QVERIFY(ruled(e, QStringLiteral("B1>0"), QStringLiteral("C1:D10")));
        copyRange(e, QStringLiteral("E1:E2"));
        paste(e, QStringLiteral("C1"));
        QCOMPARE(readBy(e, QStringLiteral("C3")), QStringLiteral("B3>0"));
        QCOMPARE(readBy(e, QStringLiteral("D1")), QStringLiteral("C1>0"));
        QCOMPARE(readBy(e, QStringLiteral("D10")), QStringLiteral("C10>0"));
    }

    // A paste into a filtered list is over the rows that show only: the conditional formats and the looks of the rows the filter hides stay as they were (and show again when the filter is cleared).
    void aPasteIntoAFilteredListLeavesTheHiddenRowsConditionalFormatsAndLooks()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=h", "A2=5", "A3=10", "A4=15", "A5=200", "A6=300", "A7=400", "A8=500", "A9=600", "E2=p", "E3=q", "E4=r"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->addCondRule(0, greaterThan(QStringLiteral("A2:A9"), QStringLiteral("100"), 0), filled(0x00FF00)).ok);
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("A2:A4")), busyLook(), QStringLiteral("look")).ok);
        AutoFilter f;
        f.ref = rangeOf(QStringLiteral("A1:A9"));
        FilterColumn c;
        c.column = 0;
        c.kind = FilterColumn::Kind::Custom;
        c.conditions.append({FilterColumn::Op::Greater, QStringLiteral("20")});
        f.columns.append(c);
        QVERIFY(s->setFilter(0, f, QStringLiteral("Filtering")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("E2:E4"));
        paste(e, QStringLiteral("A2"));   // (lands on A5:A7)
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("p"));
        QCOMPARE(e.shownAt(QStringLiteral("A4")), QStringLiteral("15.00"));
        QVector<CondRule> keep;
        for (const char *ref : {"A2", "A3", "A4", "A8", "A9"}) QVERIFY2(condAt(e, QString::fromLatin1(ref), &keep), ref);   // (the hidden rows, and the rows below the paste)
        for (const char *ref : {"A5", "A6", "A7"}) QVERIFY2(!condAt(e, QString::fromLatin1(ref), &keep), ref);
        for (const char *ref : {"A2", "A3", "A4"}) QVERIFY2(lookAt(e, QString::fromLatin1(ref)).bold.value_or(false), ref);
        for (const char *ref : {"A5", "A6", "A7"}) QVERIFY2(!lookAt(e, QString::fromLatin1(ref)).bold.value_or(false), ref);
        // one step of Undo takes it all back
        e.win.w.session()->undoStack()->undo();
        QVERIFY(e.settle());
        for (const char *ref : {"A5", "A6", "A7", "A8", "A9"}) QVERIFY2(condAt(e, QString::fromLatin1(ref), &keep), ref);
    }

    // A paste of everything brings the link and the note of a cell, within one workbook and into another, as one step of Undo; the cells pasted over lose the link they had; what a kind of paste leaves
    // out by its nature (Values, Formulas, Formats) is not told as lost. A link to a place in the workbook it came from is not made where that place is not.
    void aPasteOfEverythingBringsALinkAndANote()
    {
        auto link = [](const QString &target, const QString &location = QString()) {
            LinkSpec l;
            l.target = target;
            l.location = location;
            l.tip = QStringLiteral("tip");
            return l;
        };
        auto linkText = [](EditWindow &e, const QString &ref) {
            quint32 r = 0, c = 0;
            parseCellRef(ref, &r, &c);
            const LinkSpec *l = e.win.w.session()->anchors().linkAt(0, r, c);
            return l ? l->target + QLatin1Char('|') + l->location + QLatin1Char('|') + l->tip : QStringLiteral("-");
        };
        auto noteText = [](EditWindow &e, const QString &ref) {
            quint32 r = 0, c = 0;
            parseCellRef(ref, &r, &c);
            const NoteInfo *n = e.win.w.session()->anchors().noteAt(0, r, c);
            return n ? n->text : QStringLiteral("-");
        };
        auto fill = [&](EditWindow &a) {
            QVERIFY(a.open(sheetOf({"A1=site", "A2=ten", "A3=place", "C1=old", "C2=keep"})));
            crunch::EditSession *s = a.win.w.session();
            QVERIFY(s->setLink(0, rangeOf(QStringLiteral("A1")), link(QStringLiteral("https://example.org/")), QStringLiteral("link")).ok);
            QVERIFY(s->setNote(0, 1, 0, QStringLiteral("a note"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
            QVERIFY(s->setLink(0, rangeOf(QStringLiteral("A3")), link(QString(), QStringLiteral("Sheet1!B2")), QStringLiteral("link")).ok);
            QVERIFY(s->setLink(0, rangeOf(QStringLiteral("C1")), link(QStringLiteral("https://old.example/")), QStringLiteral("link")).ok);
            QVERIFY(a.settle());
        };
        // within one workbook (the pasted cell with no link takes the link off the one it lands on)
        {
            EditWindow e;
            fill(e);
            copyRange(e, QStringLiteral("A1:A3"));
            const int before = e.win.w.session()->undoStack()->index();
            e.win.told.clear();
            paste(e, QStringLiteral("C1"));
            QCOMPARE(e.win.w.session()->undoStack()->index(), before + 1);
            QCOMPARE(linkText(e, QStringLiteral("C1")), QStringLiteral("https://example.org/||tip"));
            QCOMPARE(linkText(e, QStringLiteral("C3")), QStringLiteral("|Sheet1!B2|tip"));
            QCOMPARE(noteText(e, QStringLiteral("C2")), QStringLiteral("a note"));
            QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('\n'))));
            e.win.w.session()->undoStack()->undo();
            QCOMPARE(linkText(e, QStringLiteral("C1")), QStringLiteral("https://old.example/||tip"));
            QCOMPARE(linkText(e, QStringLiteral("C3")), QStringLiteral("-"));
            QCOMPARE(noteText(e, QStringLiteral("C2")), QStringLiteral("-"));
            // a plain cell pasted over a cell that has a link takes the link off it
            copyRange(e, QStringLiteral("A2"));
            paste(e, QStringLiteral("C1"));
            QCOMPARE(linkText(e, QStringLiteral("C1")), QStringLiteral("-"));
            // the kinds that leave them out by their nature
            for (const char *kind : {"paste.values", "paste.formulas", "paste.formats"}) {
                EditWindow v;
                fill(v);
                copyRange(v, QStringLiteral("A1:A3"));
                v.win.told.clear();
                paste(v, QStringLiteral("E1"), kind);
                QCOMPARE(linkText(v, QStringLiteral("E1")), QStringLiteral("-"));
                QVERIFY2(v.win.told.isEmpty(), kind);
            }
        }
        // into another workbook, and saved and opened again
        EditWindow a, b;
        fill(a);
        QVERIFY(b.open(sheetOf({"A1=x"})));
        copyRange(a, QStringLiteral("A1:A3"));
        b.win.told.clear();
        paste(b, QStringLiteral("B1"));
        QCOMPARE(linkText(b, QStringLiteral("B1")), QStringLiteral("https://example.org/||tip"));
        QCOMPARE(linkText(b, QStringLiteral("B3")), QStringLiteral("|Sheet1!B2|tip"));   // (this workbook has a Sheet1 too)
        QCOMPARE(noteText(b, QStringLiteral("B2")), QStringLiteral("a note"));
        QVERIFY2(b.win.told.isEmpty(), qPrintable(b.win.told.join(QLatin1Char('\n'))));
        const QString xlsx = b.folder.dir.filePath(QStringLiteral("saved.xlsx"));
        QSignalSpy saved(&b.win.w, &CrunchWindow::saved);
        QVERIFY(b.win.w.saveAs(xlsx));
        QVERIFY(savedOk(saved));
        EditWindow again;
        QFile f(xlsx);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(linkText(again, QStringLiteral("B1")), QStringLiteral("https://example.org/||tip"));
        QCOMPARE(noteText(again, QStringLiteral("B2")), QStringLiteral("a note"));
        // a link to a place in a sheet this workbook does not have is left out, and the paste says so
        EditWindow c;
        QVERIFY(c.open(sheetOf({"A1=x"})));
        QVERIFY(c.win.w.session()->setLink(0, rangeOf(QStringLiteral("A1")), link(QString(), QStringLiteral("Elsewhere!A1")), QStringLiteral("link")).ok);
        copyRange(c, QStringLiteral("A1"));
        QCOMPARE(linkText(b, QStringLiteral("D1")), QStringLiteral("-"));
        b.win.told.clear();
        paste(b, QStringLiteral("D1"));
        QCOMPARE(linkText(b, QStringLiteral("D1")), QStringLiteral("-"));
        QVERIFY(!b.win.told.isEmpty());
    }

    // Paste All with Skip blanks leaves a skipped cell's own conditional format where it is, and puts the copy's on the cells that were written only.
    void skipBlanksLeavesTheConditionalFormatOfASkippedCell()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"C1=1", "C2=1", "C3=1", "C4=1", "C5=1", "C6=1", "E1=9", "E2=9", "E4=9"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->addCondRule(0, greaterThan(QStringLiteral("C1:C6"), QStringLiteral("100"), 0), filled(0x00FF00)).ok);
        QVERIFY(s->addCondRule(0, greaterThan(QStringLiteral("E1:E4"), QStringLiteral("8"), 0), filled(0xFF0000)).ok);
        QVERIFY(e.settle());
        const crunch::ClipData clip = s->copyCells(0, rangeOf(QStringLiteral("E1:E4")), false);   // (E3 is blank)
        crunch::EditSession::PasteOptions o;
        o.skipBlanks = true;
        QVERIFY(s->paste(0, rangeOf(QStringLiteral("C1")), clip, o).ok);
        QCOMPARE(e.shownAt(QStringLiteral("C3")), QStringLiteral("1"));
        QVector<CondRule> keep;
        for (const char *ref : {"C1", "C2", "C4"}) {
            const CondRule *r = condAt(e, QString::fromLatin1(ref), &keep);
            QVERIFY2(r, ref);
            QCOMPARE(r->formula1, QStringLiteral("8"));
        }
        const CondRule *skipped = condAt(e, QStringLiteral("C3"), &keep);
        QVERIFY(skipped);
        QCOMPARE(skipped->formula1, QStringLiteral("100"));   // (its own)
        for (const char *ref : {"C5", "C6"}) QCOMPARE(condAt(e, QString::fromLatin1(ref), &keep)->formula1, QStringLiteral("100"));
        s->undoStack()->undo();
        QCOMPARE(condAt(e, QStringLiteral("C1"), &keep)->formula1, QStringLiteral("100"));
    }

    // Every workbook window names its copies with a number of its own that no other program running at the same time makes (a counter that starts at 1 in every program does not).
    void everyWorkbookWindowHasAClipboardNameOfItsOwn()
    {
        std::vector<qint64> seen;
        for (int i = 0; i < 6; ++i) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1"})));
            const qint64 token = e.win.w.session()->token();
            QVERIFY(token > (qint64(1) << 32));
            for (qint64 t : seen) QVERIFY(t != token);
            seen.push_back(token);
        }
    }

    // A rule is kept by a file with at most 64 ranges, so a paste that makes more (the rows of a filtered list are not next to each other) makes several rules: after Save As and open again, in
    // .xlsx and in .ods, every cell has its rule.
    void aPasteIntoAFilteredListKeepsEveryCellsRuleInTheFile()
    {
        EditWindow e;
        QStringList cells = {QStringLiteral("B1=h")};
        for (int i = 2; i <= 400; ++i) cells << QStringLiteral("B%1=%2").arg(i).arg(i % 2 == 0 ? 20 : 5);   // (the filter keeps the even rows)
        QVERIFY(e.open(sheetOf(cells)));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1:A400"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("r")).ok);
        AutoFilter filter;
        filter.ref = rangeOf(QStringLiteral("B1:B400"));
        FilterColumn column;
        column.column = 0;
        column.kind = FilterColumn::Kind::Custom;
        column.conditions.append({FilterColumn::Op::Greater, QStringLiteral("10")});
        filter.columns.append(column);
        QVERIFY(e.win.w.session()->setFilter(0, filter, QStringLiteral("Filtering")).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1:A400"));
        paste(e, QStringLiteral("C1"));
        int ruled = 0, most = 0;
        for (const Validation &v : e.win.w.session()->validationsOf(0)) most = std::max(most, int(v.ranges.size()));
        for (int i = 1; i <= 400; i += (i == 1 ? 1 : 2)) ruled += ruleAt(e, QStringLiteral("C%1").arg(i)) ? 1 : 0;
        QCOMPARE(ruled, 201);   // (the first row, and the 200 even rows)
        QVERIFY(most <= int(kMaxValidationRanges));
        QVERIFY(e.win.told.isEmpty());
        auto kept = [&](EditWindow &again) {
            int n = 0;
            for (int i = 1; i <= 400; i += (i == 1 ? 1 : 2)) n += ruleAt(again, QStringLiteral("C%1").arg(i)) ? 1 : 0;
            for (int i = 3; i <= 399; i += 2) n += ruleAt(again, QStringLiteral("C%1").arg(i)) ? 1000 : 0;   // (and none of the rows the filter hides)
            return n;
        };
        const QString xlsx = e.folder.dir.filePath(QStringLiteral("saved.xlsx"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(xlsx));
        QVERIFY(savedOk(saved));
        EditWindow again;
        QFile f(xlsx);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(kept(again), 201);
        const QString ods = e.folder.dir.filePath(QStringLiteral("copy.ods"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return ods; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QFile g(ods);
        QVERIFY(g.open(QIODevice::ReadOnly));
        EditWindow again2;
        QVERIFY(again2.open(g.readAll(), QStringLiteral("again.ods")));
        QCOMPARE(kept(again2), 201);
    }

    // Copied places that lie next to each other are one place, so a copy over a filtered list pasted into plain cells is one range.
    void placesOfAFilteredCopyAreJoined()
    {
        EditWindow e;
        QStringList cells;
        for (int i = 1; i <= 400; ++i) cells << QStringLiteral("A%1=%2").arg(i).arg(i);
        QVERIFY(e.open(sheetOf(cells)));
        QVERIFY(e.win.w.session()->setValidations(0, {wholeNumber(QStringLiteral("A1:A400"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("r")).ok);
        crunch::EditSession::SizeChange hide;
        hide.setHidden = true;
        hide.hidden = true;
        for (int r = 1; r < 400; r += 2) QVERIFY(e.win.w.session()->resizeRows(0, quint32(r), quint32(r), hide, QStringLiteral("hide")).ok);
        QVERIFY(e.settle());
        const crunch::ClipData clip = e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:A400")), false);
        QCOMPARE(int(clip.rules.size()), 1);
        QCOMPARE(clip.rules.front().rule.ranges.size(), 1);
        QCOMPARE(clip.rules.front().rule.ranges.front().row2, 199u);
    }

    // On a protected sheet the rule of a locked cell is as fixed as what it holds: Paste Special > Validation, a plain paste, and the Data Validation dialog all refuse, and say why.
    void aLockedCellsRuleIsNotChangedOnAProtectedSheet()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=5", "C1=1", "C2=2", "E1=7"})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setValidations(0, {wholeNumber(QStringLiteral("C1:C2"), QStringLiteral("100"), QStringLiteral("200"))}, QStringLiteral("rule")).ok);
        jp::office::sheet::SheetProtection p;
        p.enabled = true;
        QVERIFY(s->setSheetProtection(0, p, QStringLiteral("protect")).ok);
        QVERIFY(e.settle());
        const QVector<Validation> before = s->validationsOf(0);
        auto unchanged = [&] { return s->validationsOf(0).size() == before.size() && s->validationsOf(0).front().ranges == before.front().ranges && s->validationsOf(0).front().formula1 == before.front().formula1; };
        for (const char *action : {"paste.validation", "edit.paste"}) {
            copyRange(e, QStringLiteral("E1"));
            e.win.told.clear();
            paste(e, QStringLiteral("C1"), action);
            QTRY_VERIFY(!e.win.told.isEmpty());
            QVERIFY2(e.win.told.join(QLatin1Char(' ')).contains(QLatin1String("protected")), action);
            QVERIFY2(unchanged(), action);
        }
        // the dialog's own change: taking the rule off C1 is refused
        e.win.told.clear();
        QVERIFY(!e.win.w.setValidationOn(rangeOf(QStringLiteral("C1")), std::nullopt));
        QVERIFY(e.win.told.join(QLatin1Char(' ')).contains(QLatin1String("protected")));
        QVERIFY(unchanged());
        // and with the sheet not protected the same changes go through
        QVERIFY(s->setSheetProtection(0, jp::office::sheet::SheetProtection(), QStringLiteral("unprotect")).ok);
        QVERIFY(e.settle());
        QVERIFY(e.win.w.setValidationOn(rangeOf(QStringLiteral("C1")), std::nullopt));
        QVERIFY(!ruleAt(e, QStringLiteral("C1")) && ruleAt(e, QStringLiteral("C2")));
    }

    // A copy carries the rules of empty cells too: a column of drop-down lists with nothing entered in it is copied to another column, and every cell has its list. Undo takes them back, and the
    // file kept in .xlsx and in .ods has them.
    void aCopyCarriesTheRulesOfEmptyCells()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1", "A2=2", "A3=3", "A4=4", "A5=5"})));   // (the cells of the sheet end at A5; the lists are on D1:D100, past them)
        Validation list;
        list.type = Validation::Type::List;
        list.formula1 = QStringLiteral("\"red,green\"");
        list.ranges.push_back(rangeOf(QStringLiteral("D1:D100")));
        QVERIFY(e.win.w.session()->setValidations(0, {list}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        auto ruled = [&](EditWindow &w, const QString &col, int from, int to) {
            int n = 0;
            for (int i = from; i <= to; ++i) n += ruleAt(w, col + QString::number(i)) ? 1 : 0;
            return n;
        };
        copyRange(e, QStringLiteral("D1:D100"));
        const int before = e.win.w.session()->undoStack()->index();
        paste(e, QStringLiteral("F1"));
        QCOMPARE(ruled(e, QStringLiteral("F"), 1, 100), 100);
        QVERIFY(!ruleAt(e, QStringLiteral("F101")));
        QCOMPARE(ruleAt(e, QStringLiteral("F100"))->formula1, QStringLiteral("\"red,green\""));
        QVERIFY(e.win.told.isEmpty());
        QCOMPARE(e.win.w.session()->undoStack()->index(), before + 1);
        // the cells are what they were: nothing is written past A5 (the copy of cells is the cells the sheet has)
        QCOMPARE(shown(e, QStringLiteral("F1:F3")), QStringLiteral("||"));
        // a block of several columns, and one with cells in it: the part past the cells keeps its rules too
        copyRange(e, QStringLiteral("A1:D100"));
        paste(e, QStringLiteral("H1"));
        QCOMPARE(ruled(e, QStringLiteral("K"), 1, 100), 100);
        QCOMPARE(shown(e, QStringLiteral("H1:H5")), QStringLiteral("1|2|3|4|5"));
        QCOMPARE(ruled(e, QStringLiteral("H"), 1, 100), 0);
        // the clipboard's own bytes: a copy whose rules are within its cells is as it was (no more bytes), and one that reaches past them says how far
        const crunch::ClipData within = e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:A5")), false);
        QCOMPARE(within.ruleRows, 0u);
        crunch::ClipData back;
        QVERIFY(crunch::ClipData::fromBytes(within.toBytes(), &back));
        QCOMPARE(back.toBytes(), within.toBytes());
        const crunch::ClipData past = e.win.w.session()->copyCells(0, rangeOf(QStringLiteral("D1:D100")), false);
        QCOMPARE(past.rulesRows(), 100u);
        QVERIFY(crunch::ClipData::fromBytes(past.toBytes(), &back));
        QCOMPARE(back.rulesRows(), 100u);
        QCOMPARE(back.rows, past.rows);
        pressUndo(e.view());
        QVERIFY(e.settle());
        pressUndo(e.view());
        QVERIFY(e.settle());
        QCOMPARE(ruled(e, QStringLiteral("F"), 1, 100), 0);
        QCOMPARE(ruled(e, QStringLiteral("K"), 1, 100), 0);
        pressRedo(e.view());
        QVERIFY(e.settle());
        QCOMPARE(ruled(e, QStringLiteral("F"), 1, 100), 100);
        // the file
        const QString xlsx = e.folder.dir.filePath(QStringLiteral("saved.xlsx"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(xlsx));
        QVERIFY(savedOk(saved));
        EditWindow again;
        QFile f(xlsx);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(ruled(again, QStringLiteral("F"), 1, 100), 100);
        QVERIFY(!ruleAt(again, QStringLiteral("F101")));
        const QString ods = e.folder.dir.filePath(QStringLiteral("copy.ods"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return ods; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QFile g(ods);
        QVERIFY(g.open(QIODevice::ReadOnly));
        EditWindow again2;
        QVERIFY(again2.open(g.readAll(), QStringLiteral("again.ods")));
        QCOMPARE(ruled(again2, QStringLiteral("F"), 1, 100), 100);
        QVERIFY(!ruleAt(again2, QStringLiteral("F101")));
    }

    // A plain paste onto cells that are not locked, on a protected sheet, pastes the rules as it pastes the values: the lock that counts is the one the cells had before the paste, not the one they take
    // from the copied (locked) cells.
    void aPlainPasteOntoUnlockedCellsOfAProtectedSheetBringsTheRules()
    {
        const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"0\" applyProtection=\"1\"><protection locked=\"0\"/></xf>"));
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"D1\" s=\"1\"><v>1</v></c><c r=\"E1\"><v>7</v></c></row><row r=\"2\"><c r=\"D2\" s=\"1\"><v>2</v></c><c r=\"E2\"><v>8</v></c></row>");
        {
            const bool turned = false;
            EditWindow e;
            QVERIFY(e.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles)));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->setValidations(0, {wholeNumber(QStringLiteral("E1:E2"), QStringLiteral("1"), QStringLiteral("10"))}, QStringLiteral("rule")).ok);
            jp::office::sheet::SheetProtection p;
            p.enabled = true;
            QVERIFY(s->setSheetProtection(0, p, QStringLiteral("protect")).ok);
            QVERIFY(e.settle());
            QVERIFY(!s->cellIsLocked(0, 0, 3) && s->cellIsLocked(0, 0, 4));
            copyRange(e, QStringLiteral("E1:E2"));
            e.win.told.clear();
            crunch::EditSession::PasteOptions o;
            o.transpose = turned;
            const crunch::ClipData clip = s->copyCells(0, rangeOf(QStringLiteral("E1:E2")), false);
            QVERIFY(s->paste(0, rangeOf(QStringLiteral("D1")), clip, o).ok);
            QCOMPARE(e.shownAt(QStringLiteral("D1")), QStringLiteral("7"));   // (the values were pasted)
            QVERIFY(ruleAt(e, QStringLiteral("D1")));                          // (and so were the rules)
            QVERIFY(ruleAt(e, turned ? QStringLiteral("E1") : QStringLiteral("D2")));
            // through the window as well
            if (!turned) {
                pressUndo(e.view());
                QVERIFY(e.settle());
                QVERIFY(!ruleAt(e, QStringLiteral("D1")));
                e.win.told.clear();
                paste(e, QStringLiteral("D1"));
                QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char(' '))));
                QVERIFY(ruleAt(e, QStringLiteral("D1")) && ruleAt(e, QStringLiteral("D2")));
                QCOMPARE(e.shownAt(QStringLiteral("D2")), QStringLiteral("8"));
            }
        }
    }

    // Paste with Skip blanks leaves what a skipped cell has: its rule too, not only its value.
    void skipBlanksLeavesTheRuleOfASkippedCell()
    {
        for (const bool turned : {false, true}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=5", "C1=1", "C2=2", "D1=3", "D2=4"})));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->setValidations(0, {wholeNumber(QStringLiteral("A1:A2"), QStringLiteral("1"), QStringLiteral("10")), wholeNumber(QStringLiteral("C1:D2"), QStringLiteral("100"), QStringLiteral("200"))}, QStringLiteral("rules")).ok);
            QVERIFY(e.settle());
            // A1 holds 5 and A2 is blank: the paste takes A1's value and rule, and leaves what C2 (or D1, turned) holds, with its rule
            const crunch::ClipData clip = s->copyCells(0, rangeOf(QStringLiteral("A1:A2")), false);
            crunch::EditSession::PasteOptions o;
            o.skipBlanks = true;
            o.transpose = turned;
            QVERIFY(s->paste(0, rangeOf(QStringLiteral("C1")), clip, o).ok);
            QCOMPARE(e.shownAt(QStringLiteral("C1")), QStringLiteral("5"));
            const QString skipped = turned ? QStringLiteral("D1") : QStringLiteral("C2");
            QCOMPARE(e.shownAt(skipped), turned ? QStringLiteral("3") : QStringLiteral("2"));
            QVERIFY(ruleAt(e, QStringLiteral("C1")));
            QCOMPARE(ruleAt(e, QStringLiteral("C1"))->formula1, QStringLiteral("1"));   // (the rule of A1)
            QVERIFY(ruleAt(e, skipped));
            QCOMPARE(ruleAt(e, skipped)->formula1, QStringLiteral("100"));   // (and the skipped cell's own)
            QCOMPARE(ruleAt(e, QStringLiteral("D2"))->formula1, QStringLiteral("100"));
            // the same without skipping: the blank cell's rule (A2's) goes onto the cell
            crunch::EditSession::PasteOptions all;
            all.transpose = turned;
            QVERIFY(s->paste(0, rangeOf(QStringLiteral("C1")), clip, all).ok);
            QCOMPARE(ruleAt(e, skipped)->formula1, QStringLiteral("1"));
        }
    }

    // After a cut and paste on a sheet that keeps some rules in the extension part, the person is told nothing: the rule of a cell that moves
    // is moved with it, so there is nothing to tell.
    void aCutOnASheetWithRulesInTheExtensionPartTellsNothingFalse()
    {
        const QString after = QStringLiteral(
            "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"B2\" showErrorMessage=\"1\"><formula1>1</formula1><formula2>9</formula2></dataValidation></dataValidations>"
            "<extLst><ext uri=\"{CCE6A557-97BC-48b1-807F-77E2F8E8F89B}\"><x14:dataValidations xmlns:x14=\"urn:x14\" xmlns:xm=\"urn:xm\" count=\"1\">"
            "<x14:dataValidation type=\"list\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>D2</xm:sqref></x14:dataValidation></x14:dataValidations></ext></extLst>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rowsOfSpecs({"A1=x", "B2=5", "D2=red"}), after), worksheet(rowsOfSpecs({"A1=ann", "A2=bob", "A3=cy"}))}, QByteArray(), QString(), QString(), findStyles())));
        QVERIFY(ruleAt(e, QStringLiteral("B2")));
        copyRange(e, QStringLiteral("B2"), "edit.cut");
        e.win.told.clear();
        paste(e, QStringLiteral("F2"));
        QCOMPARE(e.shownAt(QStringLiteral("F2")), QStringLiteral("5"));
        QVERIFY(ruleAt(e, QStringLiteral("F2")));
        QVERIFY(!ruleAt(e, QStringLiteral("B2")));
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('\n'))));
    }

    // The two pictures of Paste Special > Validation for the docs and for a look: the box with the choice, and a pasted cell with its drop-down (JC_SHOT_DIR names the folder; the test is skipped without it).
    void picturesOfTheChoiceAndOfAPastedCellForTheDocs()
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (shotDir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the pictures");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=red", "A2=green", "C1=old", "C2=old"})));
        Validation list;
        list.type = Validation::Type::List;
        list.formula1 = QStringLiteral("\"red,green,blue\"");
        list.ranges.push_back(rangeOf(QStringLiteral("A1:A2")));
        QVERIFY(e.win.w.session()->setValidations(0, {list}, QStringLiteral("rule")).ok);
        QVERIFY(e.settle());
        e.win.w.show();
        copyRange(e, QStringLiteral("A1:A2"));
        e.select(QStringLiteral("C1"));
        bool saved = false;
        QTimer look;
        QObject::connect(&look, &QTimer::timeout, &look, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (QRadioButton *b : dialog->findChildren<QRadioButton *>())
                if (b->text() == QLatin1String("Validation")) b->setChecked(true);
            saved = dialog->grab().save(shotDir + QStringLiteral("/paste-special-validation.png"));
            look.stop();
            dialog->accept();
        });
        look.start(20);
        e.win.w.act(QStringLiteral("paste.special"))->trigger();
        QVERIFY(saved);
        QVERIFY(e.settle());
        QVERIFY(ruleAt(e, QStringLiteral("C1")));
        QCOMPARE(shown(e, QStringLiteral("C1:C2")), QStringLiteral("old|old"));
        e.select(QStringLiteral("C1"));
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        QVERIFY(e.view()->viewport()->grab().save(shotDir + QStringLiteral("/pasted-cell-drop-down.png")));
    }

    // A paste in another workbook brings how the cells look: number format, font, fill, borders, and alignment.
    void aPasteInAnotherWorkbookKeepsHowTheCellsLook()
    {
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=2", "B1=3"})));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1:B1")), busyLook(), QStringLiteral("look")).ok);
        QVERIFY(a.settle());
        copyRange(a, QStringLiteral("A1:B1"));
        b.win.w.show();
        const int before = b.win.w.session()->undoStack()->index();
        paste(b, QStringLiteral("D5"));
        QCOMPARE(b.win.w.session()->undoStack()->index(), before + 1);
        QCOMPARE(shown(b, QStringLiteral("D5:E5")), QStringLiteral("2.00|3.00"));
        for (const char *ref : {"D5", "E5"}) {
            const FormatChange l = lookAt(b, QString::fromLatin1(ref));
            QCOMPARE(*l.fontName, QStringLiteral("Arial"));
            QCOMPARE(*l.fontSize, 14.0);
            QVERIFY(*l.bold && *l.italic);
            QCOMPARE(l.fontColor->rgb, 0xC00000u);
            QCOMPARE(l.fill->fg.rgb, 0xFFFF00u);
            QCOMPARE(l.left->style, BorderStyle::Thin);
            QCOMPARE(l.bottom->color.rgb, 0x0000FFu);
            QCOMPARE(*l.horizontal, HAlign::Center);
            QVERIFY(*l.wrap);
            QCOMPARE(*l.numberFormat, QStringLiteral("0.00"));
        }
        // one step of Undo takes the cells and their look back
        pressUndo(b.view());
        QVERIFY(b.settle());
        QCOMPARE(shown(b, QStringLiteral("D5:E5")), QStringLiteral("|"));
        QVERIFY(!lookAt(b, QStringLiteral("D5")).bold.value_or(false));
        pressRedo(b.view());
        QVERIFY(b.settle());
        QVERIFY(*lookAt(b, QStringLiteral("E5")).bold);
        // the workbook the cells came from is as it was
        QCOMPARE(lookAt(a, QStringLiteral("A1")).fill->fg.rgb, 0xFFFF00u);
    }

    // Colors that name the theme arrive as the colors they showed when the two workbooks have different themes, and stay theme colors when the themes are the same.
    void aThemeColorArrivesAsTheColorItShowed()
    {
        EditWindow a, b, c;
        QVERIFY(a.open(sheetOf({"A1=1"})));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        QVERIFY(c.open(sheetOf({"A1=x"})));
        setTheme(a, 4, 0xFF0000);
        FormatChange f;
        FillSpec fill;
        fill.pattern = PatternKind::Solid;
        ColorSpec accent;
        accent.kind = ColorSpec::Kind::Theme;
        accent.index = 4;
        fill.fg = accent;
        f.fill = fill;
        f.fontColor = accent;
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1")), f, QStringLiteral("look")).ok);
        QVERIFY(a.settle());
        setTheme(b, 4, 0x00AA00);   // (another theme)
        copyRange(a, QStringLiteral("A1"));
        b.win.w.show();
        paste(b, QStringLiteral("C3"));
        FormatChange l = lookAt(b, QStringLiteral("C3"));
        QCOMPARE(l.fill->fg.kind, ColorSpec::Kind::Rgb);
        QCOMPARE(l.fill->fg.rgb, 0xFF0000u);
        QCOMPARE(l.fontColor->kind, ColorSpec::Kind::Rgb);
        QCOMPARE(l.fontColor->rgb, 0xFF0000u);
        // the same theme: the color still names it
        setTheme(c, 4, 0xFF0000);
        c.win.w.show();
        paste(c, QStringLiteral("C3"));
        l = lookAt(c, QStringLiteral("C3"));
        QCOMPARE(l.fill->fg.kind, ColorSpec::Kind::Theme);
        QCOMPARE(l.fill->fg.index, 4);
    }

    // The look is written after everything else, and only when a cell has one: the bytes of cells with no look are what they were, the rest of a copy with looks is unchanged, and bytes
    // written before looks were (which end where the rules do) still paste.
    void aCopyWritesItsLooksAfterEverythingElseAndOnlyWhenThereAreSome()
    {
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=2", "B1=3"})));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        crunch::ClipData plain = a.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:B1")), false);
        QVERIFY(plain.looks.empty());
        QVERIFY(!plain.toBytes().contains("LOOK"));
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1")), busyLook(), QStringLiteral("look")).ok);
        QVERIFY(a.settle());
        crunch::ClipData styled = a.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:B1")), false);
        QCOMPARE(int(styled.looks.size()), 1);
        QCOMPARE(styled.cells[0].look, 0);
        QCOMPARE(styled.cells[1].look, -1);
        const QByteArray bytes = styled.toBytes();
        const int at = bytes.indexOf("LOOK");
        QVERIFY(at > 0);
        crunch::ClipData bare = styled;
        bare.looks.clear();
        bare.resolvedLooks.clear();
        bare.themeKey.clear();
        for (crunch::ClipCell &c : bare.cells) c.look = -1;
        QCOMPARE(bytes.left(at), bare.toBytes());
        crunch::ClipData old;
        QVERIFY(crunch::ClipData::fromBytes(bytes.left(at), &old));   // (bytes as they were written before: no looks)
        QVERIFY(old.looks.empty());
        QCOMPARE(int(old.cells.size()), 2);
        crunch::ClipData back;
        QVERIFY(crunch::ClipData::fromBytes(bytes, &back));
        QCOMPARE(int(back.looks.size()), 1);
        QCOMPARE(back.cells[0].look, 0);
        QCOMPARE(*back.looks[0].fontName, QStringLiteral("Arial"));
        QCOMPARE(back.themeKey, styled.themeKey);
        // old bytes on the clipboard paste as they always did: the values and number formats, no look
        auto *mime = new QMimeData;
        mime->setData(QString::fromLatin1(crunch::kClipMime), bytes.left(at));
        mime->setText(QStringLiteral("2\t3"));
        QApplication::clipboard()->setMimeData(mime);
        b.win.w.show();
        paste(b, QStringLiteral("D5"));
        QCOMPARE(b.valueAt(QStringLiteral("D5")), QStringLiteral("n:2"));
        QVERIFY(!lookAt(b, QStringLiteral("D5")).bold.value_or(false));
    }

    // What the bytes say about looks is not believed: cut short anywhere, a count past the limit, a look that is not there, a color that is not one, or a size that is not a size: no look, nothing
    // made past the limit, no crash.
    void aClipboardWithBadLooksIsRefused()
    {
        EditWindow a;
        QVERIFY(a.open(sheetOf({"A1=2", "B1=3"})));
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1")), busyLook(), QStringLiteral("look")).ok);
        QVERIFY(a.settle());
        const crunch::ClipData styled = a.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:B1")), false);
        const QByteArray bytes = styled.toBytes();
        const int at = bytes.indexOf("LOOK");
        QVERIFY(at > 0);
        crunch::ClipData out;
        // (cut anywhere in the looks: never ok with the look half read)
        for (int n = at + 1; n < bytes.size(); ++n) {
            crunch::ClipData cut;
            if (crunch::ClipData::fromBytes(bytes.left(n), &cut)) QVERIFY2(false, qPrintable(QStringLiteral("cut at %1 of %2 was taken").arg(n).arg(bytes.size())));
        }
        QVERIFY(crunch::ClipData::fromBytes(bytes, &out));
        // a look index past the looks there are
        crunch::ClipData bad = styled;
        bad.cells[0].look = 5;
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        // more looks than a copy holds
        bad = styled;
        for (int i = 0; i < crunch::kMaxClipLooks; ++i) {
            bad.looks.push_back(styled.looks[0]);
            bad.resolvedLooks.push_back(styled.looks[0]);
        }
        QCOMPARE(int(bad.looks.size()), crunch::kMaxClipLooks + 1);
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad.looks.pop_back();
        bad.resolvedLooks.pop_back();
        QVERIFY(crunch::ClipData::fromBytes(bad.toBytes(), &out));
        QCOMPARE(int(out.looks.size()), crunch::kMaxClipLooks);
        // a color that is no color, a size that is not a size, a name that is far too long, a gradient with more stops than there can be
        auto refused = [&](const std::function<void(FormatChange *)> &spoil, const char *what) {
            crunch::ClipData d = styled;
            spoil(&d.looks[0]);
            d.resolvedLooks[0] = d.looks[0];
            crunch::ClipData o;
            QVERIFY2(!crunch::ClipData::fromBytes(d.toBytes(), &o), what);
        };
        refused([](FormatChange *f) { f->fontColor->tint = 5; }, "tint");
        refused([](FormatChange *f) { f->fontColor->rgb = 0x1FFFFFF; }, "rgb");
        refused([](FormatChange *f) { f->fontSize = 100000; }, "size");
        refused([](FormatChange *f) { f->fontSize = std::nan(""); }, "nan size");
        refused([](FormatChange *f) { f->fontName = QString(crunch::kMaxClipLookText + 1, QLatin1Char('x')); }, "name");
        refused([](FormatChange *f) { f->left->style = BorderStyle(200); }, "border");
        refused([](FormatChange *f) {
            for (int i = 0; i <= jp::office::sheet::kMaxGradientStops; ++i) f->fill->stops.push_back(jp::office::sheet::GradientStop());
        }, "stops");
    }

    // A copy of cells with more looks than a copy holds keeps the first kMaxClipLooks, and the paste says that some cells came without theirs.
    void moreLooksThanACopyHoldsAreLeftOutAndToldAbout()
    {
        EditWindow a, b;
        const int count = crunch::kMaxClipLooks + 20;
        QStringList cells;
        for (int i = 1; i <= count; ++i) cells << QStringLiteral("A%1=1").arg(i);
        QVERIFY(a.open(sheetOf(cells)));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        for (int i = 0; i < count; ++i) {
            FormatChange f;
            FillSpec fill;
            fill.pattern = PatternKind::Solid;
            fill.fg = ColorSpec::fromRgb(0x100000u + quint32(i));
            f.fill = fill;
            QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A%1").arg(i + 1)), f, QStringLiteral("look")).ok);
        }
        QVERIFY(a.settle());
        const crunch::ClipData clip = a.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:A%1").arg(count)), false);
        QCOMPARE(int(clip.looks.size()), crunch::kMaxClipLooks);
        QVERIFY(clip.looksLeftOut);
        QVERIFY(crunch::kMaxClipLooks >= 4000);   // (the most one sheet of the practice files uses is 618)
        QVERIFY(clip.cells[3999].look >= 0 && clip.cells[4000].look < 0);   // (look 4,001 on is the first that is left out)
        copyRange(a, QStringLiteral("A1:A%1").arg(count));
        b.win.w.show();
        paste(b, QStringLiteral("C1"));
        QCOMPARE(lookAt(b, QStringLiteral("C1")).fill->fg.rgb, 0x100000u);
        QVERIFY(!lookAt(b, QStringLiteral("C%1").arg(count)).fill || lookAt(b, QStringLiteral("C%1").arg(count)).fill->pattern == PatternKind::None);
        QTRY_VERIFY(!b.win.told.isEmpty());
        QVERIFY2(b.win.told.join(QLatin1Char('\n')).contains(QLatin1String("more looks")), qPrintable(b.win.told.join(QLatin1Char('\n'))));
    }

    // Paste Special > Match Destination Theme: the colors and the fonts that name the theme follow the workbook pasted in, and the rest of the look is as the copy had it. The same choice is in the
    // Paste Options button and in Set Default Paste. A paste of everything keeps what the theme colors showed.
    void matchDestinationThemeMakesThemeColorsAndFontsFollowThisWorkbook()
    {
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=1"})));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        setTheme(a, 4, 0xFF0000);
        const_cast<Styles &>(a.win.w.loaded()->book->styles()).minorFont = QStringLiteral("SourceBody");
        setTheme(b, 4, 0x00AA00);
        const_cast<Styles &>(b.win.w.loaded()->book->styles()).minorFont = QStringLiteral("DestinationBody");
        FormatChange f = busyLook();
        ColorSpec accent;
        accent.kind = ColorSpec::Kind::Theme;
        accent.index = 4;
        f.fill->fg = accent;
        f.fontColor = accent;
        f.fontName = QStringLiteral("SourceBody");
        f.fontScheme = QStringLiteral("minor");
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1")), f, QStringLiteral("look")).ok);
        QVERIFY(a.settle());
        QCOMPARE(*lookAt(a, QStringLiteral("A1")).fontName, QStringLiteral("SourceBody"));
        copyRange(a, QStringLiteral("A1"));
        b.win.w.show();
        paste(b, QStringLiteral("B2"));   // (Keep Source Formatting is what a paste does)
        FormatChange l = lookAt(b, QStringLiteral("B2"));
        QCOMPARE(l.fill->fg.kind, ColorSpec::Kind::Rgb);
        QCOMPARE(l.fill->fg.rgb, 0xFF0000u);
        QCOMPARE(*l.fontName, QStringLiteral("SourceBody"));
        paste(b, QStringLiteral("C3"), "paste.matchTheme");
        l = lookAt(b, QStringLiteral("C3"));
        QCOMPARE(l.fill->fg.kind, ColorSpec::Kind::Theme);
        QCOMPARE(l.fill->fg.index, 4);
        QCOMPARE(l.fontColor->kind, ColorSpec::Kind::Theme);
        QCOMPARE(*l.fontName, QStringLiteral("DestinationBody"));
        QCOMPARE(*l.fontSize, 14.0);   // (the rest of the look is the copy's)
        QVERIFY(*l.bold);
        QCOMPARE(l.left->color.rgb, 0x0000FFu);
        QCOMPARE(*l.horizontal, HAlign::Center);
        QCOMPARE(shown(b, QStringLiteral("C3")), QStringLiteral("1.00"));
        QCOMPARE(b.win.w.session()->undoStack()->undoText(), QStringLiteral("Pasting"));
        // the choice is in Set Default Paste
        bool listed = true;
        for (const PasteDefaultRow &row : CrunchWindow::pasteDefaultRows()) {
            bool has = false;
            for (const PasteDefaultChoice &c : row.choices) has = has || c.value == int(crunch::EditSession::PasteOptions::What::MatchDestinationTheme);
            listed = listed && has;
        }
        QVERIFY(listed);
        // and in the Paste Options button, which pastes the first paste again that way (one step)
        copyRange(a, QStringLiteral("A1"));
        const int stepsBefore = b.win.w.undoStack()->count();
        paste(b, QStringLiteral("E5"));
        auto buttonOf = [&] { return b.view()->viewport()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton")); };
        QVERIFY(buttonOf());
        QTRY_VERIFY(!buttonOf()->isHidden());
        QMenu *menu = buttonOf()->menu();
        menu->popup(buttonOf()->mapToGlobal(QPoint(0, buttonOf()->height())));
        QTRY_VERIFY(menu->isVisible());
        QAction *choice = menu->findChild<QAction *>(QStringLiteral("pasteOption%1").arg(int(crunch::EditSession::PasteOptions::What::MatchDestinationTheme)));
        QVERIFY(choice);
        QCOMPARE(choice->text(), QStringLiteral("Match Destination Theme"));
        choice->trigger();
        if (QWidget *p = QApplication::activePopupWidget()) p->close();
        QTRY_VERIFY(!QApplication::activePopupWidget());
        QVERIFY(b.settle());
        QCOMPARE(lookAt(b, QStringLiteral("E5")).fill->fg.kind, ColorSpec::Kind::Theme);
        QCOMPARE(b.win.w.undoStack()->count(), stepsBefore + 1);
    }

    // Merged cells and conditional formats inside the copied block go to another workbook: the merge is made again, and the rule is put on the cells pasted at, with its formula moved and the look
    // it gave in the workbook it came from. The rule covers only the cells that were copied, and the rules the cells had there are taken off them. One step of Undo.
    void mergedCellsAndConditionalFormatsGoToAnotherWorkbook()
    {
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=title", "A2=3", "A3=9", "B2=1", "B3=1", "A4=9"})));
        QVERIFY(b.open(sheetOf({"D5=old", "D6=old"})));
        QVERIFY(a.win.w.session()->mergeCells(0, rangeOf(QStringLiteral("A1:B1")), crunch::EditSession::MergeKind::Merge).ok);
        QVERIFY(a.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("A2:A4"), QStringLiteral("5"), 0), filled(0x00FF00)).ok);   // (one cell is not copied)
        CondRule expr;
        expr.type = CondRule::Type::Expression;
        expr.formula1 = QStringLiteral("B2>0");
        expr.ranges.push_back(rangeOf(QStringLiteral("A2:A3")));
        QVERIFY(a.win.w.session()->addCondRule(0, expr, filled(0x0000FF)).ok);
        QVERIFY(a.settle());
        // a rule of the other workbook that lies over the cells pasted on and past them
        QVERIFY(b.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("D5:D9"), QStringLiteral("1"), 0), filled(0x123456)).ok);
        QVERIFY(b.settle());
        copyRange(a, QStringLiteral("A1:B3"));
        b.win.w.show();
        const int before = b.win.w.session()->undoStack()->index();
        paste(b, QStringLiteral("D5"));
        QCOMPARE(b.win.w.session()->undoStack()->index(), before + 1);
        // the merge
        const auto merges = b.win.w.session()->calculation()->mergesOf(0);
        QCOMPARE(merges.size(), 1);
        QCOMPARE(merges[0].row1, 4u);
        QCOMPARE(merges[0].col2, 4u);
        // the rules
        QVector<CondRule> keep;
        QVector<CondRule> all = b.win.w.session()->condRules(0);
        const CondRule *great = nullptr;
        for (const CondRule &r : std::as_const(all))
            if (r.formula1 == QLatin1String("5")) great = &r;
        QVERIFY(great);
        QCOMPARE(great->type, CondRule::Type::CellIs);
        QCOMPARE(great->formula1, QStringLiteral("5"));
        QCOMPARE(b.win.w.session()->condLookOf(*great).fill.fg.rgb, 0x00FF00u);
        QCOMPARE(great->ranges.size(), 1);
        QCOMPARE(great->ranges.front().row1, 5u);   // (D6:D7: the rows of A2:A3, not A4)
        QCOMPARE(great->ranges.front().row2, 6u);
        bool found = false;
        for (const CondRule &r : std::as_const(all))
            if (r.type == CondRule::Type::Expression) {
                found = true;
                QCOMPARE(r.formula1, QStringLiteral("E6>0"));   // (the cell beside the first cell of the rule, as it was)
                QCOMPARE(b.win.w.session()->condLookOf(r).fill.fg.rgb, 0x0000FFu);
            }
        QVERIFY(found);
        // the rule the cells had: gone from the cells pasted on, kept below them
        bool oldKept = false, oldOnPasted = false;
        for (const CondRule &r : std::as_const(all))
            if (r.formula1 == QLatin1String("1"))
                for (const CellRange &x : r.ranges) {
                    oldKept = oldKept || (x.row1 == 7 && x.row2 == 8);   // (D8:D9)
                    oldOnPasted = oldOnPasted || (x.row1 <= 6 && x.row2 >= 4 && x.col1 <= 4 && x.col2 >= 3);
                }
        QVERIFY(oldKept);
        QVERIFY(!oldOnPasted);
        // Undo takes all of it back in one step
        pressUndo(b.view());
        QVERIFY(b.settle());
        QCOMPARE(b.win.w.session()->condRules(0).size(), 1);
        QCOMPARE(b.win.w.session()->condRules(0).front().ranges.front().row1, 4u);
        QCOMPARE(b.win.w.session()->calculation()->mergesOf(0).size(), 0);
        pressRedo(b.view());
        QVERIFY(b.settle());
        QCOMPARE(b.win.w.session()->condRules(0).size(), 3);
    }

    // A rule that reads another sheet cannot follow its cells to another workbook: it is not pasted, and the person is told. Cells pasted by Values bring no rules.
    void aConditionalFormatThatReadsASheetIsToldAbout()
    {
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=3", "A2=9"})));
        QVERIFY(b.open(sheetOf({"A1=x"})));
        CondRule reads;
        reads.type = CondRule::Type::Expression;
        reads.formula1 = QStringLiteral("Sheet2!A1>0");
        reads.ranges.push_back(rangeOf(QStringLiteral("A1")));
        QVERIFY(a.win.w.session()->addCondRule(0, reads, filled(0xFF0000)).ok);
        QVERIFY(a.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("A2"), QStringLiteral("5"), 0), filled(0x00FF00)).ok);
        QVERIFY(a.settle());
        copyRange(a, QStringLiteral("A1:A2"));
        b.win.w.show();
        paste(b, QStringLiteral("C1"), "paste.values");
        QCOMPARE(b.win.w.session()->condRules(0).size(), 0);
        paste(b, QStringLiteral("C1"));
        QVector<CondRule> keep;
        QVERIFY(!condAt(b, QStringLiteral("C1"), &keep));
        QVERIFY(condAt(b, QStringLiteral("C2"), &keep));
        QTRY_VERIFY(!b.win.told.isEmpty());
        QVERIFY2(b.win.told.join(QLatin1Char('\n')).contains(QLatin1String("conditional formats were not pasted")), qPrintable(b.win.told.join(QLatin1Char('\n'))));
    }

    // The same cells pasted in the workbook they were copied in bring their rules too, and a paste of Formats brings them (the look of the cells and of the rule go together).
    void aPasteInTheSameWorkbookBringsTheConditionalFormatsToo()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=3", "A2=9"})));
        QVERIFY(e.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("A1:A2"), QStringLiteral("5"), 0), filled(0x00FF00)).ok);
        QVERIFY(e.settle());
        copyRange(e, QStringLiteral("A1:A2"));
        paste(e, QStringLiteral("C1"), "paste.formats");
        QVector<CondRule> keep;
        QVERIFY(condAt(e, QStringLiteral("C2"), &keep));
        paste(e, QStringLiteral("E1"));
        QVERIFY(condAt(e, QStringLiteral("E2"), &keep));
        QCOMPARE(keep.size(), 3);
        QVERIFY(condAt(e, QStringLiteral("A2"), &keep));   // (the copied cells keep theirs)
    }

    // What the bytes say about rules is not believed: cut short anywhere, a count past the limit, a place outside the block, or a kind that is not one: refused. A copy holds at most kMaxClipConds.
    void aClipboardWithBadConditionalFormatsIsRefusedAndTheLimitHolds()
    {
        EditWindow a;
        const int count = crunch::kMaxClipConds + 20;
        QStringList cells;
        for (int i = 1; i <= count; ++i) cells << QStringLiteral("A%1=1").arg(i);
        QVERIFY(a.open(sheetOf(cells)));
        const DifferentialFormat look = filled(0x00FF00);
        for (int i = 0; i < count; ++i) QVERIFY(a.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("A%1").arg(i + 1), QString::number(i), 0), look).ok);
        QVERIFY(a.settle());
        const crunch::ClipData big = a.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:A%1").arg(count)), false);
        QCOMPARE(int(big.conds.size()), crunch::kMaxClipConds);
        QVERIFY(big.condsLeftOut);
        copyRange(a, QStringLiteral("A1:A%1").arg(count));
        EditWindow b;
        QVERIFY(b.open(sheetOf({"A1=x"})));
        b.win.w.show();
        paste(b, QStringLiteral("C1"));
        QCOMPARE(b.win.w.session()->condRules(0).size(), crunch::kMaxClipConds);
        QTRY_VERIFY(!b.win.told.isEmpty());
        QVERIFY2(b.win.told.join(QLatin1Char('\n')).contains(QLatin1String("more conditional formats")), qPrintable(b.win.told.join(QLatin1Char('\n'))));
        // bytes
        EditWindow c;
        QVERIFY(c.open(sheetOf({"A1=5"})));
        QVERIFY(c.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("A1"), QStringLiteral("1"), 0), filled(0x00FF00)).ok);
        const crunch::ClipData one = c.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1")), false);
        QCOMPARE(int(one.conds.size()), 1);
        const QByteArray bytes = one.toBytes();
        const int at = bytes.indexOf("COND");
        QVERIFY(at > 0);
        crunch::ClipData out;
        QVERIFY(crunch::ClipData::fromBytes(bytes, &out));
        QCOMPARE(int(out.conds.size()), 1);
        QCOMPARE(out.conds.front().rule.formula1, QStringLiteral("1"));
        QCOMPARE(out.conds.front().look.fill.fg.rgb, 0x00FF00u);
        crunch::ClipData bare = one;
        bare.conds.clear();
        QCOMPARE(bytes.left(at), bare.toBytes());   // (the bytes before the rules are what they were)
        for (int n = at + 1; n < bytes.size(); ++n) {
            crunch::ClipData cut;
            if (crunch::ClipData::fromBytes(bytes.left(n), &cut)) QVERIFY2(false, qPrintable(QStringLiteral("cut at %1 of %2 was taken").arg(n).arg(bytes.size())));
        }
        crunch::ClipData bad = one;
        bad.conds.front().rule.ranges.front().row2 = 5000000;
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad = one;   // (a place outside the block, inside the sheet: past its rows, past its columns)
        bad.conds.front().rule.ranges.front().row2 = 1;
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad = one;
        bad.conds.front().rule.ranges.front().col2 = 16383;
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad = one;
        bad.conds.front().rule.type = CondRule::Type(200);
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad = one;
        bad.conds.front().rule.rank = -4;
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad = one;
        for (int i = 0; i < crunch::kMaxClipCondValues + 1; ++i) bad.conds.front().rule.colors.push_back(ColorSpec::fromRgb(1));
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));
        bad = one;
        for (int i = 0; i < crunch::kMaxClipConds; ++i) bad.conds.push_back(one.conds.front());
        QVERIFY(!crunch::ClipData::fromBytes(bad.toBytes(), &out));   // (one more than a copy holds)
        // looks and rules together
        crunch::ClipData both = one;
        both.looks.push_back(busyLook());
        both.resolvedLooks.push_back(busyLook());
        both.cells.front().look = 0;
        QVERIFY(crunch::ClipData::fromBytes(both.toBytes(), &out));
        QCOMPARE(int(out.looks.size()), 1);
        QCOMPARE(int(out.conds.size()), 1);
    }

    // Pictures for Jeff (JC_SHOT_DIR): a formatted block in one workbook, the other workbook before the paste, and after it.
    void picturesOfAFormattedBlockPastedBetweenWorkbooks()
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (shotDir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the pictures");
        jp::applyUiTheme(1);
        EditWindow a, b;
        QVERIFY(a.open(sheetOf({"A1=Quarter", "B1=Sales", "C1=Share", "A2=Q1", "B2=1250.5", "C2=0.25", "A3=Q2", "B3=3100", "C3=0.5", "A4=Q3", "B4=99.25", "C4=0.1"})));
        QVERIFY(b.open(sheetOf({"A1=Other workbook", "A2=1", "A3=2"})));
        FormatChange head = busyLook();
        head.numberFormat = QStringLiteral("General");
        head.fontSize = 11.0;
        head.fontColor = ColorSpec::fromRgb(0xFFFFFF);
        head.fill->fg = ColorSpec::fromRgb(0x1F4E79);
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1:C1")), head, QStringLiteral("head")).ok);
        FormatChange money;
        money.numberFormat = QStringLiteral("#,##0.0");
        money.italic = true;
        money.fontName = QStringLiteral("Times New Roman");
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("B2:B4")), money, QStringLiteral("money")).ok);
        FormatChange percent;
        percent.numberFormat = QStringLiteral("0%");
        percent.horizontal = HAlign::Center;
        QVERIFY(a.win.w.session()->formatCells(0, rangeOf(QStringLiteral("C2:C4")), percent, QStringLiteral("percent")).ok);
        QVERIFY(a.win.w.session()->addCondRule(0, greaterThan(QStringLiteral("B2:B4"), QStringLiteral("1000"), 0), filled(0xC6EFCE)).ok);
        QVERIFY(a.settle());
        a.win.w.resize(900, 720);
        b.win.w.resize(900, 720);
        a.win.w.show();
        b.win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&a.win.w));
        QVERIFY(QTest::qWaitForWindowExposed(&b.win.w));
        QVERIFY(a.view()->viewport()->grab().save(shotDir + QStringLiteral("/block-in-the-first-workbook.png")));
        QVERIFY(b.view()->viewport()->grab().save(shotDir + QStringLiteral("/other-workbook-before-the-paste.png")));
        copyRange(a, QStringLiteral("A1:C4"));
        paste(b, QStringLiteral("C3"));
        b.select(QStringLiteral("A1"));
        QVERIFY(QTest::qWaitForWindowExposed(&b.win.w));
        QVERIFY(b.view()->viewport()->grab().save(shotDir + QStringLiteral("/other-workbook-after-the-paste.png")));
        jp::applyUiTheme(0);
    }
};

JP_TEST_CLASS(CrunchPasteSpecialTests)
#include "tst_crunch_pastespecial.moc"
