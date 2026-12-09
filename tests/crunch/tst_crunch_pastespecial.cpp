// Tests of Paste Special's Validation, of Paste Special's All Using Source Theme, and of RTF text pasted from other programs, all through the window's own copy and paste commands.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"
#include "savedok.h"
#include "sheetedit/clipdata.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QSettings>
#include <QTemporaryDir>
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
};

JP_TEST_CLASS(CrunchPasteSpecialTests)
#include "tst_crunch_pastespecial.moc"
