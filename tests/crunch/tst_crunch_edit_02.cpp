#include "tst_crunch_edit.h"
#include "core/printjob.h"
#include "app/recovery.h"
#include "app/packandgo.h"
#include "app/versionstore.h"

#include <QThread>
#include "../cardchecks.h"
#include "core/invalidcells.h"
#include "sheetedit/sortspec.h"
#include "core/workbookstats.h"
#include "core/workthread.h"
#include <algorithm>
#include <mutex>
#include <string>
#include <vector>
using jp::crunch::EditSession;
using jp::crunch::SortSpec;
using jp::crunch::SortLevel;


void CrunchEditTests::saveAsWritesAnotherFileAndTheWindowIsThatFile()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    QVERIFY(e.settle());
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    const QString other = e.folder.dir.filePath(QStringLiteral("copy"));   // (no ending: it is given one)
    QVERIFY(e.win.w.saveAs(other));
    QVERIFY2(savedOk(saved), "the save failed");
    QCOMPARE(saved.first().at(0).toString(), other + QStringLiteral(".xlsx"));
    QVERIFY(QFileInfo::exists(other + QStringLiteral(".xlsx")));
    QCOMPARE(e.win.w.filePath(), other + QStringLiteral(".xlsx"));
    // the first file is as it was
    Package p;
    QVERIFY(p.readLazyFile(e.path));
    Workbook b;
    QVERIFY(b.open(p));
    Sheet s;
    QVERIFY(b.readSheet(0, &s));
    QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("A1")), QStringLiteral("n:1"));
    // a wrong ending is refused
    QVERIFY(!e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("x.xlsm"))));
    QCOMPARE(e.win.told.size(), 1);
    QVERIFY(e.win.told[0].contains(QLatin1String(".xlsx")));
}


// F2 on a cell a spill fills, then Return with the text as it was, puts nothing in the cell and the spill stays; Escape changes nothing; another value in the cell blocks the spill.
void CrunchEditTests::editingACellASpillFillsAndLeavingItAsItWasChangesNothing()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
    const int steps = e.win.w.undoStack()->count();
    // the formula bar shows the formula of the cell that fills it, greyed: it is not the cell's own
    QLineEdit *bar = e.win.w.formulaBar();
    e.select(QStringLiteral("A1"));
    const QColor own = bar->palette().color(QPalette::Text);
    e.select(QStringLiteral("A2"));
    QCOMPARE(bar->text(), QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(bar->palette().color(QPalette::Text) != own);
    e.select(QStringLiteral("A1"));
    QVERIFY(bar->palette().color(QPalette::Text) == own);
    // F2, then Return
    e.select(QStringLiteral("A2"));
    QTest::keyClick(e.view(), Qt::Key_F2);
    QVERIFY(e.win.w.isEditing());
    QCOMPARE(e.win.w.cellEditor()->text(), QStringLiteral("=SEQUENCE(3)"));
    e.key(Qt::Key_Return);
    QVERIFY(e.settle());
    QVERIFY(!e.win.w.isEditing());
    QCOMPARE(e.win.w.undoStack()->count(), steps);
    QVERIFY(e.win.w.session()->calculation()->isSpillMember(0, 1, 0));
    QVERIFY(!e.win.w.session()->calculation()->content(0, 1, 0, false).isFormula);
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
    // F2, then Escape
    QTest::keyClick(e.view(), Qt::Key_F2);
    QVERIFY(e.win.w.isEditing());
    e.key(Qt::Key_Escape);
    QVERIFY(e.settle());
    QCOMPARE(e.win.w.undoStack()->count(), steps);
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
    // a different value there blocks the spill
    e.select(QStringLiteral("A2"));
    e.enter(QStringLiteral("9"));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("e:#SPILL!"));
    QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("n:9"));
}

namespace {

// A formula typed in A1 of a new window, saved as an .xlsx by the window, and opened in another window: the spill is a spill there, with the cells it filled and the metadata part.
void spillRoundTrip(CrunchEditTests *test, const QString &typed, const QString &expectedFormulaPart)
{
    Q_UNUSED(test);
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(typed);
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    const QString target = e.folder.dir.filePath(QStringLiteral("spill.xlsx"));
    QVERIFY(e.win.w.saveAs(target));
    QVERIFY2(savedOk(saved), "the save failed");
    QFile f(target);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray bytes = f.readAll();
    f.close();
    QMap<QString, QByteArray> parts;
    QVERIFY(jp::readZip(bytes, parts));
    QVERIFY(parts.contains(QStringLiteral("xl/metadata.xml")));
    const QString sheet = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
    QVERIFY2(sheet.contains(QStringLiteral("cm=\"1\"")) && sheet.contains(QStringLiteral("t=\"array\" ref=\"A1:A3\"")) && sheet.contains(expectedFormulaPart), qPrintable(sheet));
    EditWindow again;
    QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")));
    QVERIFY(again.settle());
    const Calculation *calc = again.win.w.session()->calculation();
    QVERIFY(calc->isSpillAnchor(0, 0, 0));
    QVERIFY(calc->isSpillMember(0, 1, 0) && calc->isSpillMember(0, 2, 0));
    QCOMPARE(again.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
    QCOMPARE(again.valueAt(QStringLiteral("A2")), QStringLiteral("n:2"));
    QCOMPARE(again.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
}

} // namespace

void CrunchEditTests::aSpillTypedInTheWindowIsSavedAndOpenedAgainAsASpill()
{
    spillRoundTrip(this, QStringLiteral("=SEQUENCE(3)"), QStringLiteral("_xlfn.SEQUENCE(3)"));
}

void CrunchEditTests::aLetThatSpillsTypedInTheWindowIsSavedAndOpenedAgain()
{
    spillRoundTrip(this, QStringLiteral("=LET(n,3,SEQUENCE(n))"), QStringLiteral("_xlfn.LET(_xlpm.n,3,_xlfn.SEQUENCE(_xlpm.n))"));
}

namespace {

QString blockOf(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    const CellRange b = e.win.w.session()->calculation()->spillBlock(0, r, c);
    return b.valid ? rangeName(b) : QString();
}

} // namespace

// Rows and columns put in or taken out above, left of, or through a block move it with its formula; a delete that cuts the block works the formula out again.
void CrunchEditTests::aSpillBlockFollowsRowsAndColumnsInsertedAndDeleted()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("B2"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B2")), QStringLiteral("B2:B4"));
    EditSession *s = e.win.w.session();
    QVERIFY(s->insertRows(0, 0, 1).ok);
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B3")), QStringLiteral("B3:B5"));
    QCOMPARE(e.valueAt(QStringLiteral("B5")), QStringLiteral("n:3"));
    QVERIFY(s->insertColumns(0, 0, 1).ok);
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("C3")), QStringLiteral("C3:C5"));
    QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:2"));
    // a row put in through the block: the formula's block is as large as before
    { const auto o = s->insertRows(0, 3, 1); QVERIFY2(o.ok, qPrintable(o.problem)); }
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("C3")), QStringLiteral("C3:C5"));
    QCOMPARE(e.valueAt(QStringLiteral("C5")), QStringLiteral("n:3"));
    QVERIFY(s->calculation()->isSpillMember(0, 4, 2));
    // a delete through the block: the formula is worked out again and fills three cells
    QVERIFY(s->deleteRows(0, 3, 1).ok);
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("C3")), QStringLiteral("C3:C5"));
    QCOMPARE(e.valueAt(QStringLiteral("C5")), QStringLiteral("n:3"));
    // the column of the formula deleted takes it away; the cells it filled are empty
    QVERIFY(s->deleteColumns(0, 2, 1).ok);
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("-"));
    // Undo puts the block back
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("C3")), QStringLiteral("C3:C5"));
    QCOMPARE(e.valueAt(QStringLiteral("C4")), QStringLiteral("n:2"));
}

// The formula cell moved (a cut and paste) takes its block along; a sort that moves the formula's row does too.
void CrunchEditTests::aSpillBlockFollowsAMoveAndASort()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("B2"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    EditSession *s = e.win.w.session();
    { const auto o = s->moveCells(0, rangeOf(QStringLiteral("B2")), 0, 5, 3); QVERIFY2(o.ok, qPrintable(o.problem)); }
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("D6")), QStringLiteral("D6:D8"));
    QCOMPARE(e.valueAt(QStringLiteral("D8")), QStringLiteral("n:3"));
    QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("-"));
    QVERIFY(!s->calculation()->isSpillMember(0, 2, 1));
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B2")), QStringLiteral("B2:B4"));
    QCOMPARE(e.valueAt(QStringLiteral("D8")), QStringLiteral("-"));
    e.win.w.undoStack()->redo();
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("D6")), QStringLiteral("D6:D8"));
    // a sort that puts the formula's row second (keys in column A: 2 for the formula's row, none under it, 1 in the third row)
    EditWindow f;
    QVERIFY(f.openBlank());
    f.select(QStringLiteral("A1"));
    f.enter(QStringLiteral("2"));
    f.select(QStringLiteral("B1"));
    f.enter(QStringLiteral("=SEQUENCE(2)"));
    f.select(QStringLiteral("A3"));
    f.enter(QStringLiteral("1"));
    QVERIFY(f.settle());
    SortSpec spec;
    SortLevel level;
    level.key = 0;
    spec.levels.push_back(level);
    QVERIFY(f.win.w.session()->sortRange(0, rangeOf(QStringLiteral("A1:B3")), spec).ok);
    QVERIFY(f.settle());
    QCOMPARE(f.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
    QCOMPARE(f.valueAt(QStringLiteral("A2")), QStringLiteral("n:2"));
    QCOMPARE(blockOf(f, QStringLiteral("B2")), QStringLiteral("B2:B3"));
    QCOMPARE(f.valueAt(QStringLiteral("B3")), QStringLiteral("n:2"));
    QVERIFY(!f.win.w.session()->calculation()->isSpillMember(0, 0, 1));
    f.win.w.undoStack()->undo();
    QVERIFY(f.settle());
    QCOMPARE(blockOf(f, QStringLiteral("B1")), QStringLiteral("B1:B2"));
    QCOMPARE(f.valueAt(QStringLiteral("B2")), QStringLiteral("n:2"));
}

// A cell in the way is emptied: the formula's cell is worked out again and fills its block, whether it is deleted, moved, or its row is.
void CrunchEditTests::aSpillIsCheckedAgainWhenWhatBlockedItIsEmptied()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A3"));
    e.enter(QStringLiteral("x"));
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("=SEQUENCE(4)"));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("e:#SPILL!"));
    e.select(QStringLiteral("A3"));
    QTest::keyClick(e.view(), Qt::Key_Delete);
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
    QCOMPARE(e.valueAt(QStringLiteral("A4")), QStringLiteral("n:4"));
    QCOMPARE(blockOf(e, QStringLiteral("A1")), QStringLiteral("A1:A4"));
    // one step of Undo for the Delete: the cell is back and the spill is blocked again
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("e:#SPILL!"));
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("s:x"));
    // the blocking cell moved away
    QVERIFY(e.win.w.session()->moveCells(0, rangeOf(QStringLiteral("A3")), 0, 8, 5).ok);
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A4")), QStringLiteral("n:4"));
    // a row deleted that held the blocking cell
    EditWindow f;
    QVERIFY(f.openBlank());
    f.select(QStringLiteral("D1"));
    f.enter(QStringLiteral("=SEQUENCE(3,1,5)"));
    f.select(QStringLiteral("D2"));
    f.enter(QStringLiteral("y"));
    QVERIFY(f.settle());
    QCOMPARE(f.valueAt(QStringLiteral("D1")), QStringLiteral("e:#SPILL!"));
    QVERIFY(f.win.w.session()->deleteRows(0, 1, 1).ok);
    QVERIFY(f.settle());
    QCOMPARE(f.valueAt(QStringLiteral("D1")), QStringLiteral("n:5"));
    QCOMPARE(f.valueAt(QStringLiteral("D3")), QStringLiteral("n:7"));
}

// A1# in other functions, in a name, in a rule of validation, and in a conditional format.
void CrunchEditTests::aSpillRangeWorksInFunctionsNamesValidationsAndFormats()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("=SEQUENCE(4,1,10,10)"));
    const char *const formulas[] = {"=SUM(A1#)", "=ROWS(A1#)", "=INDEX(A1#,2)", "=SUMPRODUCT(A1#*2)", "=COUNTIF(A1#,\">15\")", "=MAX(A1#)+MIN(A1#)", "=ROWS(FILTER(A1#,A1#>15))"};
    const char *const expected[] = {"n:100", "n:4", "n:20", "n:200", "n:3", "n:50", "n:3"};
    for (int i = 0; i < 7; ++i) {
        e.select(QStringLiteral("C%1").arg(i + 1));
        e.enter(QString::fromLatin1(formulas[i]));
    }
    QVERIFY(e.settle());
    for (int i = 0; i < 7; ++i)
        QCOMPARE(e.valueAt(QStringLiteral("C%1").arg(i + 1)), QString::fromLatin1(expected[i]));
    // a name that stands for the block
    EditSession::NameDraft draft;
    draft.name = QStringLiteral("Prices");
    draft.text = QStringLiteral("=Sheet1!$A$1#");
    QVERIFY(e.win.w.session()->defineName(draft).ok);
    e.select(QStringLiteral("C9"));
    e.enter(QStringLiteral("=SUM(Prices)"));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("C9")), QStringLiteral("n:100"));
    // a list for validation that is the block
    Validation v;
    v.type = Validation::Type::List;
    v.formula1 = QStringLiteral("$A$1#");
    v.ranges.push_back(rangeOf(QStringLiteral("E1")));
    v.showError = true;
    QVERIFY(e.win.w.session()->setValidations(0, {v}, QStringLiteral("Validation")).ok);
    QVERIFY(e.settle());
    const Calculation *calc = e.win.w.session()->calculation();
    const Validation *rule = calc->validationAt(0, 0, 4);
    QVERIFY(rule);
    QVERIFY(calc->entryAllowed(0, 0, 4, *rule, Value::number(20), QStringLiteral("20")));
    QVERIFY(!calc->entryAllowed(0, 0, 4, *rule, Value::number(21), QStringLiteral("21")));
    // a conditional format whose formula reads the block
    CondRule rule2;
    rule2.type = CondRule::Type::Expression;
    rule2.formula1 = QStringLiteral("SUM($A$1#)>50");
    rule2.ranges.push_back(rangeOf(QStringLiteral("F1:F3")));
    { const auto o = e.win.w.session()->addCondRule(0, rule2, DifferentialFormat()); QVERIFY2(o.ok, qPrintable(o.problem)); }
    QVERIFY(e.settle());
}

// A formula of a file written before dynamic arrays that would now give a block: the old rule (one value of it) and the mark @ where it applies; unchanged it is written back as it was.
void CrunchEditTests::aFormulaOfAnOlderFileShowsItsImplicitIntersection()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("5"));
    EditSession *s = e.win.w.session();
    // (the worker may still be working out the 5: the cells are changed with it held back, as the window does, never beside it)
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    {
        auto hold = e.win.w.workbookLoader().hold();
        QVERIFY(hold);
        QVERIFY(hold->calculation()->setFormula(0, 1, 0, QStringLiteral("A1:A3*2"), Calculation::Marking::Now, nullptr, false));
        QVERIFY(hold->calculation()->setFormula(0, 1, 1, QStringLiteral("SUM(A1:A3)"), Calculation::Marking::Now, nullptr, false));
        QVERIFY(hold->calculation()->setFormula(0, 1, 2, QStringLiteral("FILTER(A1:A3,A1:A3>0)"), Calculation::Marking::Now, nullptr, false));
        hold->changed();
    }
    QVERIFY(e.settle());
    QCOMPARE(s->barText(0, 1, 0, QStringLiteral("=A1:A3*2")), QStringLiteral("=@A1:A3*2"));
    QCOMPARE(s->barText(0, 1, 1, QStringLiteral("=SUM(A1:A3)")), QStringLiteral("=SUM(A1:A3)"));
    QCOMPARE(s->barText(0, 1, 2, QStringLiteral("=FILTER(A1:A3,A1:A3>0)")), QStringLiteral("=@FILTER(A1:A3,A1:A3>0)"));
    QCOMPARE(s->editText(0, 1, 0), QStringLiteral("=@A1:A3*2"));
    // F2 then Return with the text as shown changes nothing, and the formula stays as the file wrote it
    const int steps = e.win.w.undoStack()->count();
    e.select(QStringLiteral("A2"));
    QTest::keyClick(e.view(), Qt::Key_F2);
    QCOMPARE(e.win.w.cellEditor()->text(), QStringLiteral("=@A1:A3*2"));
    e.key(Qt::Key_Return);
    QVERIFY(e.settle());
    QCOMPARE(e.win.w.undoStack()->count(), steps);
    QCOMPARE(calc->content(0, 1, 0, false).formula, QStringLiteral("A1:A3*2"));
    QVERIFY(!calc->content(0, 1, 0, false).dynamic);
    // typed without the mark, a formula that can give a block spills as it does in a new file
    e.select(QStringLiteral("E1"));
    e.enter(QStringLiteral("=A1:A3*2"));
    QVERIFY(e.settle());
    QVERIFY(calc->isSpillAnchor(0, 0, 4));
}

namespace {
std::mutex g_violationLock;
std::vector<std::string> g_violations;
void recordViolation(const char *what)
{
    const std::lock_guard<std::mutex> lock(g_violationLock);
    g_violations.emplace_back(what);
}
// Puts the program's violation handler back to none however the test ends (a failed check leaves a scope early: a handler left set would count, or hide, another test's violations).
struct ViolationHandlerReset {
    ~ViolationHandlerReset() { jp::office::sheet::MutationGuard::setViolationHandler(nullptr); }
};
} // namespace

// The rule of the worker: a change to the cells made by a thread that is not the worker and has not held it back is named by strict mode, for every way in (the cell edits, the edits of rows and
// columns, the sizes of columns and rows, arrays, and the store itself; the private ones, rebaseCopy and rewriteArrayText, check too); with the worker held, none is. Fails when a check is taken out: its name is missing.
void CrunchEditTests::everyChangeToTheCellsChecksThatTheWorkerIsHeld()
{
    using jp::office::sheet::MutationGuard;
    using jp::office::sheet::StructEdit;
    EditWindow e;
    QVERIFY(e.open(editBook()));
    QVERIFY(e.settle());
    auto &loader = e.win.w.workbookLoader();
    Calculation *calc = const_cast<Calculation *>(e.win.w.session()->calculation());   // (the session gives it const: a test changes it, with and without the hold)
    jp::office::sheet::CellStore store;   // (a store of its own, given the calculation's guard, to change it directly)
    store.guardWith(&calc->mutationGuard());
    // (all of them name a sheet that is not there, a cell that is not there, or an edit that is not valid: they check first, and change nothing)
    StructEdit edit;
    edit.sheet = 99;
    Calculation::EditRecord record;
    record.edit = edit;
    const Calculation::CellContent none;
    auto all = [&] {
        calc->setValue(99, 0, 0, jp::calc::Value::number(1));
        calc->setFormula(99, 0, 0, QStringLiteral("1"));
        calc->setStyle(99, 0, 0, 0);
        calc->applyEdit(edit, &record);
        calc->undoEdit(record, nullptr);
        calc->setColumnRuns(99, 0, 0, {});
        calc->setRowSpecs(99, 0, 0, {});
        calc->putArray(99, 0, 0, none, Calculation::Marking::Now);
        calc->dissolveArrayAt(99, 0, 0);
        store.set(0, 0, jp::office::sheet::Cell());
        store.erase(0, 0);
    };
    const std::vector<std::string> expected = {"Calculation::setValue", "Calculation::setFormula", "Calculation::setStyle", "Calculation::applyEdit", "Calculation::undoEdit",
                                               "Calculation::setColumnRuns", "Calculation::setRowSpecs", "Calculation::putArray", "Calculation::dissolveArrayAt",
                                               "CellStore::set", "CellStore::erase"};
    const ViolationHandlerReset resetHandler;
    MutationGuard::setViolationHandler(recordViolation);
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        g_violations.clear();
    }
    all();
    std::vector<std::string> unheld;
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        unheld = g_violations;
        g_violations.clear();
    }
    {
        auto hold = loader.hold();
        QVERIFY(hold);
        all();
    }
    std::vector<std::string> held;
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        held = g_violations;
    }
    MutationGuard::setViolationHandler(nullptr);
    for (const std::string &name : expected) QVERIFY2(std::find(unheld.begin(), unheld.end(), name) != unheld.end(), name.c_str());
    QVERIFY(held.empty());
}

// A hold is noted for the thread that took it, as many times as it was taken, and no other thread has it.
void CrunchEditTests::aHoldBelongsToTheThreadThatTookIt()
{
    jp::office::sheet::MutationGuard guard;
    QVERIFY(!guard.heldHere());
    guard.enter();
    guard.enter();
    QVERIFY(guard.heldHere());
    bool elsewhere = true, leftNothing = false;
    jp::WorkThread other([&] {
        elsewhere = guard.heldHere();
        guard.leave();   // (a thread lets go of a hold it did not take: nothing is noted of it)
        guard.enter();
        guard.leave();
        leftNothing = !guard.heldHere();
    });
    other.join();
    QVERIFY(!elsewhere);
    QVERIFY(leftNothing);
    QVERIFY(guard.heldHere());
    guard.leave();
    QVERIFY(guard.heldHere());   // (the second hold)
    guard.leave();
    QVERIFY(!guard.heldHere());
}

// A save, a copy, and a recovery copy write what takeSnapshot reads, which is one moment of the workbook only if the worker is held back for the whole read; a thread that has the worker held
// already does not hold it again (it would wait for itself). Fails when takeSnapshot does not hold the worker (no hold is taken).
void CrunchEditTests::aSnapshotHoldsTheWorkerForItsWholeRead()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    QVERIFY(e.settle());
    auto &loader = e.win.w.workbookLoader();
    EditSession *session = e.win.w.session();
    const qint64 holds = loader.holdsTaken();
    EditSession::Snapshot snapshot;
    QString why;
    QVERIFY2(session->takeSnapshot(&snapshot, &why), qPrintable(why));
    QCOMPARE(loader.holdsTaken(), holds + 1);
    QVERIFY(!loader.holdingHere());
    {
        auto hold = loader.hold();
        QVERIFY(hold);
        QVERIFY(loader.holdingHere());
        const qint64 now = loader.holdsTaken();
        EditSession::Snapshot inside;
        QVERIFY2(session->takeSnapshot(&inside, &why), qPrintable(why));
        QCOMPARE(loader.holdsTaken(), now);
    }
    QVERIFY(!loader.holdingHere());
}

// A hold that changed nothing has nothing for the worker to work out when it is let go: it is not woken (a hold taken to read is not a change). Fails when every hold wakes it.
void CrunchEditTests::aHoldThatChangedNothingDoesNotWakeTheWorker()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    QVERIFY(e.settle());
    auto &loader = e.win.w.workbookLoader();
    const qint64 wakes = loader.holdWakes();
    {
        auto hold = loader.hold();
        QVERIFY(hold);
    }
    QCOMPARE(loader.holdWakes(), wakes);
    {
        auto hold = loader.hold();
        QVERIFY(hold);
        QVERIFY(hold->calculation()->setValue(0, 0, 0, jp::calc::Value::number(7)));
        hold->changed();
    }
    QCOMPARE(loader.holdWakes(), wakes + 1);
    QVERIFY(e.settle());
}

// A delete that takes the row or the column of a formula that spills takes its block with it: no cell is left filling nothing; Undo brings the block back.
void CrunchEditTests::aSpillBlockIsClearedWhenTheCellOfItsFormulaIsDeleted()
{
    for (const bool rows : {true, false}) {
        EditWindow e;
        QVERIFY(e.openBlank());
        e.select(QStringLiteral("B2"));
        e.enter(rows ? QStringLiteral("=SEQUENCE(3)") : QStringLiteral("=SEQUENCE(1,3)"));
        QVERIFY(e.settle());
        EditSession *s = e.win.w.session();
        const Calculation *calc = s->calculation();
        QVERIFY(rows ? s->deleteRows(0, 1, 1).ok : s->deleteColumns(0, 1, 1).ok);
        QVERIFY(e.settle());
        for (quint32 r = 0; r < 6; ++r)
            for (quint32 c = 0; c < 6; ++c) {
                QVERIFY2(!calc->isSpillMember(0, r, c) && !calc->isSpillAnchor(0, r, c), qPrintable(QStringLiteral("%1,%2").arg(r).arg(c)));
                QCOMPARE(s->valueAt(0, r, c).isEmpty(), true);
            }
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(blockOf(e, QStringLiteral("B2")), rows ? QStringLiteral("B2:B4") : QStringLiteral("B2:D2"));
        QCOMPARE(e.valueAt(rows ? QStringLiteral("B4") : QStringLiteral("D2")), QStringLiteral("n:3"));
    }
}

// A sort of only part of a block is refused; one that holds the formula's cell moves the formula, and the values it sorts by are those shown.
void CrunchEditTests::aSortOfPartOfASpillBlockIsRefused()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    e.select(QStringLiteral("A2"));
    e.enter(QStringLiteral("a"));
    e.select(QStringLiteral("A3"));
    e.enter(QStringLiteral("b"));
    QVERIFY(e.settle());
    SortSpec spec;
    SortLevel level;
    level.key = 0;
    level.descending = true;
    spec.levels.push_back(level);
    const auto o = e.win.w.session()->sortRange(0, rangeOf(QStringLiteral("A2:B3")), spec);
    QVERIFY(!o.ok);
    QVERIFY2(o.problem.contains(QLatin1String("Nothing was sorted")), qPrintable(o.problem));
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B3"));
    QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("n:3"));
    QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("s:a"));
    // the formula's cell inside, the block whole: sorted by the values shown in column B, descending, the formula goes last and its block is filled where it lands
    spec.levels[0].key = 1;
    QVERIFY(e.win.w.session()->sortRange(0, rangeOf(QStringLiteral("A1:B3")), spec).ok);
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("s:b"));
    QCOMPARE(e.valueAt(QStringLiteral("A2")), QStringLiteral("s:a"));
}

// A1# of another sheet follows rows put in above the block, and the block moved whole as a rectangle.
void CrunchEditTests::aSpillRangeOfAnotherSheetFollowsTheBlock()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    QVERIFY(s->insertSheet(1, QStringLiteral("Other")).ok);
    e.select(QStringLiteral("B2"));
    e.enter(QStringLiteral("=SEQUENCE(3,1,10,10)"));
    QVERIFY(e.settle());
    QVERIFY(s->type(1, 0, 0, QStringLiteral("=SUM(Sheet1!B2#)")).ok);
    QVERIFY(e.settle());
    QCOMPARE(s->valueAt(1, 0, 0).number(), 60.0);
    QVERIFY(s->insertRows(0, 0, 2).ok);
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B4")), QStringLiteral("B4:B6"));
    QCOMPARE(s->valueAt(1, 0, 0).number(), 60.0);
    // the whole rectangle of the block cut and pasted: the formula's cell goes, and the block is filled where it lands
    QVERIFY(s->moveCells(0, rangeOf(QStringLiteral("B4:B6")), 0, 9, 4).ok);
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("E10")), QStringLiteral("E10:E12"));
    QCOMPARE(s->valueAt(1, 0, 0).number(), 60.0);
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B4")), QStringLiteral("B4:B6"));
    QCOMPARE(s->valueAt(1, 0, 0).number(), 60.0);
}

// Copying a sheet whose formula spills gives the copy the block (its cells are not in the store: the copy's table holds the rectangle), and moving the sheet leaves it where it was.
void CrunchEditTests::aSpillBlockSurvivesACopyAndAMoveOfItsSheet()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("B2"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    int made = -1;
    const EditSession::Outcome copied = s->copySheet(0, -1, QStringLiteral("Copy"), &made);
    QVERIFY2(copied.ok, qPrintable(copied.problem));
    QVERIFY(made > 0);
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    QVERIFY(calc->isSpillMember(made, 3, 1));
    QCOMPARE(calc->spillBlock(made, 1, 1).row2, quint32(3));
    QCOMPARE(calc->shown(made, 3, 1).debug(), QStringLiteral("n:3"));
    QVERIFY(s->moveSheet(0, -1).ok);
    QVERIFY(e.settle());
    QVERIFY(calc->isSpillMember(0, 3, 1) && calc->isSpillMember(made, 3, 1));
    QCOMPARE(calc->shown(0, 3, 1).debug(), QStringLiteral("n:3"));
    qint64 held = 0;
    calc->sheet(made).cells.forEachReal([&](quint32, quint32, const Cell &) { ++held; });
    QCOMPARE(held, qint64(1));   // (the copy made no cell for the block either)
}

// A formula that is taken out of the sheet (its row deleted) fills no block: the table has none of it, and what was in its place reads empty.
void CrunchEditTests::aSpillFormulaTakenOutOfASheetLeavesNoBlock()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("B2"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    QVERIFY(s->calculation()->isSpillMember(0, 2, 1));
    QVERIFY(s->deleteRows(0, 1, 1).ok);   // (the formula's row)
    QVERIFY(e.settle());
    const SpillPublisher *pub = s->calculation()->sheet(0).cells.spills();
    QVERIFY(pub);
    QVERIFY(pub->mine().empty());
    for (quint32 row = 0; row < 5; ++row) QVERIFY(!s->calculation()->isSpillMember(0, row, 1));
    QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("-"));
    e.win.w.undoStack()->undo();   // (Undo makes the formula again: the block is back)
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B2")), QStringLiteral("B2:B4"));
    QVERIFY(s->calculation()->isSpillMember(0, 3, 1));
}

namespace {

// The cell the store holds at a place (none made from a block).
std::optional<Cell> realAt(const CellStore &cells, quint32 row, quint32 col)
{
    std::optional<Cell> out;
    cells.forEachInRangeReal(row, col, row, col, [&](quint32, quint32, const Cell &x) {
        out = x;
        return false;
    });
    return out;
}

// What a window saved, as bytes (empty when it did not).
QByteArray savedBytes(EditWindow &e, const QString &name)
{
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    const QString target = e.folder.dir.filePath(name);
    if (!e.win.w.saveAs(target) || !savedOk(saved, 20000)) return QByteArray();
    QFile f(target);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// A book whose B1 is =SEQUENCE(A1) with A1 = n, as saved with the values of the block (a file's spill has them: they are the cells' own when it is loaded).
QByteArray spillingBook(int n)
{
    EditWindow w;
    if (!w.openBlank()) return QByteArray();
    w.select(QStringLiteral("A1"));
    w.enter(QString::number(n));
    w.select(QStringLiteral("B1"));
    w.enter(QStringLiteral("=SEQUENCE(A1)"));
    if (!w.settle()) return QByteArray();
    return savedBytes(w, QStringLiteral("spilling.xlsx"));
}

} // namespace

// The cells a loaded spill had stored are cells of the store; when the block shrinks, the worker may not take them from it (the window reads the store beside it): it tells the window they are empty, and
// a thread that has the worker held back takes them (the loader does as it hands the window the batch, and at every hold). Fails when the worker takes them itself (none is counted as taken here).
void CrunchEditTests::cellsOfALoadedSpillThatItsBlockLetsGoOfAreTakenWithTheWorkerHeld()
{
    SpillIndexSwitch on(true);
    const QByteArray bytes = spillingBook(200);
    QVERIFY(!bytes.isEmpty());
    EditWindow e;
    QVERIFY(e.open(bytes, QStringLiteral("spilling.xlsx")));
    QVERIFY(e.settle());
    const Calculation *calc = e.win.w.session()->calculation();
    const CellStore &cells = calc->sheet(0).cells;
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B200"));
    QVERIFY(realAt(cells, 199, 1));   // (the file's value, kept as the cell's own)
    QCOMPARE(calc->straysReleased(), qint64(0));
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("2"));
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B2"));
    QVERIFY(!calc->hasStrays());
    QCOMPARE(calc->straysReleased(), qint64(198));
    for (quint32 row = 2; row < 200; ++row) QVERIFY(!realAt(cells, row, 1));
    QVERIFY(!calc->isSpillMember(0, 100, 1));
    QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:2"));
}

// A file's spill, a column of 5 as saved by the window, grows to 7 and is saved: the file's cell for the formula said B1:B5, and it is written again with B1:B7 (it was kept as it was, the two new cells were
// written as values, and the file opened as #SPILL! over them with the first five gone). The saved bytes say the range: reading them back would heal the old one. Fails when the formula's cell is kept as the
// file had it (B1:B5 over values in B6 and B7), with the index on and off.
void CrunchEditTests::aLoadedSpillThatGrewIsSavedWithTheBlockItHasNow()
{
    for (const bool index : {false, true}) {
        SpillIndexSwitch sw(index);
        const QByteArray bytes = spillingBook(5);
        QVERIFY(!bytes.isEmpty());
        EditWindow e;
        QVERIFY(e.open(bytes, QStringLiteral("spilling.xlsx")));
        QVERIFY(e.settle());
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("7"));
        QVERIFY(e.settle());
        const QByteArray again = savedBytes(e, QStringLiteral("grown.xlsx"));
        QVERIFY(!again.isEmpty());
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(again, parts));
        const QString x = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
        QVERIFY2(x.contains(QStringLiteral("t=\"array\" ref=\"B1:B7\"")) && !x.contains(QStringLiteral("ref=\"B1:B5\"")), qPrintable(x));
    }
}

namespace {

// A book whose B1 is the formula, with A1 = n (saved by the window).
QByteArray spillBookOf(const QString &formula, int n)
{
    EditWindow w;
    if (!w.openBlank()) return QByteArray();
    w.select(QStringLiteral("A1"));
    w.enter(QString::number(n));
    w.select(QStringLiteral("B1"));
    w.enter(formula);
    if (!w.settle()) return QByteArray();
    return savedBytes(w, QStringLiteral("spilling.xlsx"));
}

// The range the file says the array formula of B1 has.
QString savedRef(const QByteArray &bytes)
{
    QMap<QString, QByteArray> parts;
    if (!jp::readZip(bytes, parts)) return QString();
    const QString x = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
    const int at = x.indexOf(QStringLiteral("t=\"array\" ref=\""));
    return at < 0 ? QString() : x.mid(at + 15, x.indexOf(QLatin1Char('"'), at + 15) - at - 15);
}

// The book opened, A1 typed, and saved: the second file.
QByteArray resavedWith(const QByteArray &book, const QString &a1)
{
    EditWindow e;
    if (!e.open(book, QStringLiteral("spilling.xlsx")) || !e.settle()) return QByteArray();
    e.select(QStringLiteral("A1"));
    e.enter(a1);
    if (!e.settle()) return QByteArray();
    return savedBytes(e, QStringLiteral("resized.xlsx"));
}

struct SpillShape {
    const char *formula;
    int from, to;
    const char *was, *now;
};

} // namespace

// A loaded spill that shrank, in a column, a row, and a grid, is saved with the block it has now (the file kept the old range over fewer cells: it was written whole only when a cell of its block was, and the
// cells a block lets go of are not its members). Fails when the formulas that were worked out with another size are not written whole (the old range comes back), with the index on and off.
void CrunchEditTests::aLoadedSpillThatShrankIsSavedWithTheBlockItHasNow()
{
    const SpillShape shapes[] = {{"=SEQUENCE(A1)", 8, 3, "B1:B8", "B1:B3"}, {"=SEQUENCE(1,A1)", 8, 3, "B1:I1", "B1:D1"}, {"=SEQUENCE(A1,A1)", 3, 2, "B1:D3", "B1:C2"}, {"=SEQUENCE(A1)", 5, 1, "B1:B5", "B1"}};
    for (const bool index : {false, true})
        for (const SpillShape &sh : shapes) {
            SpillIndexSwitch sw(index);
            const QByteArray first = spillBookOf(QString::fromLatin1(sh.formula), sh.from);
            QVERIFY(!first.isEmpty());
            QCOMPARE(savedRef(first), QString::fromLatin1(sh.was));
            const QByteArray again = resavedWith(first, QString::number(sh.to));
            QVERIFY(!again.isEmpty());
            QCOMPARE(savedRef(again), QString::fromLatin1(sh.now));
            EditWindow f;
            QVERIFY(f.open(again, QStringLiteral("shrunk.xlsx")));
            QVERIFY(f.settle());
            QCOMPARE(f.valueAt(QStringLiteral("B1")), QStringLiteral("n:1"));
        }
}

// The same for a row and a grid that grew, saved and opened again through the window (the formula's cell had the old range, and the file opened as #SPILL!). Fails when the block is not written again.
void CrunchEditTests::aLoadedRowAndGridSpillThatGrewIsSavedWithTheBlockItHasNow()
{
    const SpillShape shapes[] = {{"=SEQUENCE(A1)", 5, 8, "B1:B5", "B1:B8"}, {"=SEQUENCE(1,A1)", 5, 8, "B1:F1", "B1:I1"}, {"=SEQUENCE(A1,A1)", 2, 3, "B1:C2", "B1:D3"}};
    for (const bool index : {false, true})
        for (const SpillShape &sh : shapes) {
            SpillIndexSwitch sw(index);
            const QByteArray first = spillBookOf(QString::fromLatin1(sh.formula), sh.from);
            QVERIFY(!first.isEmpty());
            QCOMPARE(savedRef(first), QString::fromLatin1(sh.was));
            const QByteArray again = resavedWith(first, QString::number(sh.to));
            QVERIFY(!again.isEmpty());
            QCOMPARE(savedRef(again), QString::fromLatin1(sh.now));
            EditWindow f;
            QVERIFY(f.open(again, QStringLiteral("grown.xlsx")));
            QVERIFY(f.settle());
            QCOMPARE(blockOf(f, QStringLiteral("B1")), QString::fromLatin1(sh.now));
            QCOMPARE(f.valueAt(QStringLiteral("B1")), QStringLiteral("n:1"));
        }
}

// An .ods copy of a loaded spill that was resized says the block it has now (it said the file's old range). Fails when the formula's cell is kept as the file had it.
void CrunchEditTests::anOdsCopyOfAResizedLoadedSpillHasItsBlock()
{
    for (const int to : {8, 3}) {
        const QByteArray first = spillBookOf(QStringLiteral("=SEQUENCE(A1)"), to == 8 ? 5 : 8);
        QVERIFY(!first.isEmpty());
        EditWindow e;
        QVERIFY(e.open(first, QStringLiteral("spilling.xlsx")));
        QVERIFY(e.settle());
        e.select(QStringLiteral("A1"));
        e.enter(QString::number(to));
        QVERIFY(e.settle());
        const QString copy = e.folder.dir.filePath(QStringLiteral("copy%1.ods").arg(to));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return copy; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QFile f(copy);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(f.readAll(), parts));
        const QString content = QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
        QVERIFY2(content.contains(QStringLiteral("number-matrix-rows-spanned=\"%1\"").arg(to)), qPrintable(content.mid(content.indexOf(QStringLiteral("matrix")) - 40, 200)));
    }
}

namespace {

// The file the releases before this one made when a spill grew: the formula's cell says B1:B5, and B1 to B8 are stored (A1 is 8).
QByteArray oldBlockFile(const QString &changeB7 = QString())
{
    const QByteArray good = spillBookOf(QStringLiteral("=SEQUENCE(A1)"), 8);
    QMap<QString, QByteArray> parts;
    if (good.isEmpty() || !jp::readZip(good, parts)) return QByteArray();
    QByteArray &x = parts[QStringLiteral("xl/worksheets/sheet1.xml")];
    if (!x.contains("ref=\"B1:B8\"")) return QByteArray();
    x.replace("ref=\"B1:B8\"", "ref=\"B1:B5\"");
    if (!changeB7.isEmpty()) {
        const QByteArray was = "<c r=\"B7\"><v>7</v></c>";
        if (!x.contains(was)) return QByteArray();
        x.replace(was, changeB7.toUtf8());
    }
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

} // namespace

// A file the releases before this one saved with the old block (B1:B5 over 1 to 8 stored) opens with the spill whole, and a save of it says the block it has: the person is not left with #SPILL! that F9 and
// retyping cannot clear. Fails when the plain numbers the spill fills beyond its range are in its way.
void CrunchEditTests::aFileSavedWithTheOldBlockOpensWithTheSpillWhole()
{
    for (const bool index : {false, true}) {
        SpillIndexSwitch sw(index);
        const QByteArray bad = oldBlockFile();
        QVERIFY(!bad.isEmpty());
        QCOMPARE(savedRef(bad), QStringLiteral("B1:B5"));
        EditWindow e;
        QVERIFY(e.open(bad, QStringLiteral("old.xlsx")));
        QVERIFY(e.settle());
        QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B8"));
        for (int row = 1; row <= 8; ++row) QCOMPARE(e.valueAt(QStringLiteral("B%1").arg(row)), QStringLiteral("n:%1").arg(row));
        e.win.w.act("formulas.calculate")->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:1"));
        const QByteArray saved = savedBytes(e, QStringLiteral("healed.xlsx"));
        QVERIFY(!saved.isEmpty());
        QCOMPARE(savedRef(saved), QStringLiteral("B1:B8"));
        EditWindow f;
        QVERIFY(f.open(saved, QStringLiteral("healed.xlsx")));
        QVERIFY(f.settle());
        QCOMPARE(blockOf(f, QStringLiteral("B1")), QStringLiteral("B1:B8"));
    }
}

// A cell in the way that is not what the spill would put there (a number the person typed, or text) still blocks it: #SPILL!, as before. Fails when any plain number in the way is taken as the spill's own.
void CrunchEditTests::aTypedCellInTheWayOfAFileSpillStillBlocksIt()
{
    for (const QString &other : {QStringLiteral("<c r=\"B7\"><v>77</v></c>"), QStringLiteral("<c r=\"B7\" t=\"inlineStr\"><is><t>typed</t></is></c>")}) {
        const QByteArray bad = oldBlockFile(other);
        QVERIFY(!bad.isEmpty());
        EditWindow e;
        QVERIFY(e.open(bad, QStringLiteral("typed.xlsx")));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("e:#SPILL!"));
        QVERIFY(e.valueAt(QStringLiteral("B7")) != QStringLiteral("n:7"));
    }
}

namespace {

// A file the releases before this one made when a spill grew, of any formula: its cell says `was` over what is stored for `now`.
QByteArray oldFileOf(const QString &formula, int n, const QByteArray &now, const QByteArray &was, const QString &anchor = QStringLiteral("B1"))
{
    EditWindow w;
    if (!w.openBlank()) return QByteArray();
    w.select(QStringLiteral("A1"));
    w.enter(QString::number(n));
    w.select(anchor);
    w.enter(formula);
    if (!w.settle()) return QByteArray();
    const QByteArray good = savedBytes(w, QStringLiteral("spilling.xlsx"));
    QMap<QString, QByteArray> parts;
    if (good.isEmpty() || !jp::readZip(good, parts)) return QByteArray();
    QByteArray &x = parts[QStringLiteral("xl/worksheets/sheet1.xml")];
    if (!x.contains("ref=\"" + now + "\"")) return QByteArray();
    x.replace("ref=\"" + now + "\"", "ref=\"" + was + "\"");
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

// The same book with the workbook set to calculate only when asked.
QByteArray inManualMode(const QByteArray &book)
{
    QMap<QString, QByteArray> parts;
    if (!jp::readZip(book, parts)) return QByteArray();
    QByteArray &w = parts[QStringLiteral("xl/workbook.xml")];
    if (!w.contains("<calcPr")) return QByteArray();
    w.replace("<calcPr", "<calcPr calcMode=\"manual\"");
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

} // namespace

// Healing is only of the file as it was loaded: in a workbook that calculates only when asked, numbers a person types below a spill after the load are theirs, whatever they equal, and the spill is blocked
// when its input grows into them. Fails when a loaded spill still takes equal numbers on its first calculation after an edit (the person's 6, 7, and 8 became its own, with no #SPILL!), with the index on and off.
void CrunchEditTests::numbersTypedBelowALoadedSpillAreNotItsOwnInManualCalculation()
{
    for (const bool index : {false, true})
        for (const bool manual : {true, false}) {
            SpillIndexSwitch sw(index);
            QByteArray book = spillingBook(5);
            QVERIFY(!book.isEmpty());
            if (manual) {
                book = inManualMode(book);
                QVERIFY(!book.isEmpty());
            }
            EditWindow e;
            QVERIFY(e.open(book, QStringLiteral("typed.xlsx")));
            QTRY_VERIFY(!e.win.w.isCalculating());   // (a workbook that calculates when asked is never settled: it has things to work out)
            for (int row = 6; row <= 8; ++row) {
                e.select(QStringLiteral("B%1").arg(row));
                e.enter(QString::number(row));
            }
            e.select(QStringLiteral("A1"));
            e.enter(QStringLiteral("8"));
            if (manual) e.win.w.act("formulas.calculate")->trigger();   // (nothing is worked out until it is asked for)
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("e:#SPILL!"));
            for (int row = 6; row <= 8; ++row) QCOMPARE(e.valueAt(QStringLiteral("B%1").arg(row)), QStringLiteral("n:%1").arg(row));
        }
}

// A file saved wrong by an earlier release has a number typed (77) in the spill's way: the spill is blocked, and when the person clears that number it fills the whole block, with no leftover that still blocks it.
// Fails when the equal numbers stay after the load (B1 stays #SPILL! after the 77 is cleared), with the index on and off.
void CrunchEditTests::clearingTheNumberInTheWayOfAnOldFileSpillLetsItFill()
{
    for (const bool index : {false, true}) {
        SpillIndexSwitch sw(index);
        const QByteArray bad = oldBlockFile(QStringLiteral("<c r=\"B7\"><v>77</v></c>"));
        QVERIFY(!bad.isEmpty());
        EditWindow e;
        QVERIFY(e.open(bad, QStringLiteral("typed.xlsx")));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("e:#SPILL!"));
        QCOMPARE(e.valueAt(QStringLiteral("B7")), QStringLiteral("n:77"));
        e.select(QStringLiteral("B7"));
        e.win.w.act("edit.clear.all")->trigger();
        QVERIFY(e.settle());
        QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B8"));
        for (int row = 1; row <= 8; ++row) QCOMPARE(e.valueAt(QStringLiteral("B%1").arg(row)), QStringLiteral("n:%1").arg(row));
    }
}

// The same file: a spill of text, and one of booleans, saved with the old range, open whole as well; a text that differs in its case is in the way.
// Fails when only numbers are taken as the spill's own.
void CrunchEditTests::anOldFileSpillOfTextOrBooleansOpensWhole()
{
    struct Kind {
        const char *formula;
        const char *first, *sixth;
    };
    const Kind kinds[] = {{"=TEXT(SEQUENCE(A1),\"0\")", "s:1", "s:6"}, {"=SEQUENCE(A1)>2", "b:0", "b:1"}};
    for (const bool index : {false, true})
        for (const Kind &k : kinds) {
            SpillIndexSwitch sw(index);
            const QByteArray bad = oldFileOf(QString::fromLatin1(k.formula), 8, "B1:B8", "B1:B5");
            QVERIFY(!bad.isEmpty());
            EditWindow e;
            QVERIFY(e.open(bad, QStringLiteral("old.xlsx")));
            QVERIFY(e.settle());
            QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B8"));
            QCOMPARE(e.valueAt(QStringLiteral("B1")).left(2), QString::fromLatin1(k.first).left(2));
            QCOMPARE(e.valueAt(QStringLiteral("B6")).left(2), QString::fromLatin1(k.sixth).left(2));
        }
    QByteArray bad = oldFileOf(QStringLiteral("=TEXT(SEQUENCE(A1),\"0\")"), 8, "B1:B8", "B1:B5");
    QVERIFY(!bad.isEmpty());
    EditWindow typed;
    QVERIFY(typed.open(bad, QStringLiteral("old.xlsx")));
    QVERIFY(typed.settle());
    typed.select(QStringLiteral("B7"));
    typed.enter(QStringLiteral("typed"));
    typed.select(QStringLiteral("A1"));
    typed.enter(QStringLiteral("9"));
    QVERIFY(typed.settle());
    QCOMPARE(typed.valueAt(QStringLiteral("B1")), QStringLiteral("e:#SPILL!"));
}

// A formula whose block grew and was saved is written whole once: the next save leaves it as the file has it, and an undo after a save puts the old size back and the next save writes that. Fails when the
// list of resized formulas is never let go of (it is still there after the save), or when it is let go of before the undo's resize is noted (the third save keeps the block of the second).
void CrunchEditTests::aResizedSpillIsRewrittenOnlyUntilASaveHasWrittenIt()
{
    for (const bool index : {false, true}) {
        SpillIndexSwitch sw(index);
        const QByteArray bytes = spillingBook(5);
        QVERIFY(!bytes.isEmpty());
        EditWindow e;
        QVERIFY(e.open(bytes, QStringLiteral("spilling.xlsx")));
        QVERIFY(e.settle());
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("7"));
        QVERIFY(e.settle());
        QCOMPARE(int(e.win.w.session()->calculation()->resizedSpills().size()), 1);
        QCOMPARE(savedRef(savedBytes(e, QStringLiteral("one.xlsx"))), QStringLiteral("B1:B7"));
        QCOMPARE(int(e.win.w.session()->calculation()->resizedSpills().size()), 0);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B5"));
        QCOMPARE(savedRef(savedBytes(e, QStringLiteral("two.xlsx"))), QStringLiteral("B1:B5"));
    }
}

// A spill anchored away from the first cell of its row is opened by the window at its own cell: the fast reader of a row kept the number of the cell's metadata where it kept the cell's address, so the address was
// lost and the cell was put after the one before it (a spill at D1 opened at B1, one at B3 at A3, with nothing at the cell the file says). Fails when the metadata is read into the address's place.
void CrunchEditTests::aSpillAnchoredAwayFromColumnBIsOpenedAtItsOwnCell()
{
    for (const bool index : {false, true})
        for (const char *anchor : {"B1", "B3", "D1", "D3", "C2"}) {
            SpillIndexSwitch sw(index);
            const QString at = QString::fromLatin1(anchor);
            quint32 row = 0, col = 0;
            parseCellRef(at, &row, &col);
            const QString last = QStringLiteral("%1%2").arg(QChar(ushort('A' + col))).arg(row + 5);
            EditWindow w;
            QVERIFY(w.openBlank());
            w.select(QStringLiteral("A1"));
            w.enter(QStringLiteral("5"));
            w.select(at);
            w.enter(QStringLiteral("=SEQUENCE(A1)"));
            QVERIFY(w.settle());
            const QByteArray bytes = savedBytes(w, QStringLiteral("anchored.xlsx"));
            QVERIFY(!bytes.isEmpty());
            EditWindow e;
            QVERIFY(e.open(bytes, QStringLiteral("anchored.xlsx")));
            QVERIFY(e.settle());
            const QString name = QStringLiteral("%1 index %2").arg(at).arg(index);
            QVERIFY2(blockOf(e, at) == QStringLiteral("%1:%2").arg(at, last), qPrintable(name + QStringLiteral(" block ") + blockOf(e, at)));
            QVERIFY2(blockOf(e, QStringLiteral("B1")).isEmpty() || at == QStringLiteral("B1"), qPrintable(name + QStringLiteral(" B1 has a block")));
            QCOMPARE(e.valueAt(at), QStringLiteral("n:1"));
            QCOMPARE(e.valueAt(last), QStringLiteral("n:5"));
        }
}

// A file's spill of 5 cells in a column shrinks to 3 beside a sum over the column: the two cells it no longer fills are empty to what reads them, as they are once let go of (with the index on they stay in the store
// until the worker is held back, and were read as a place past the array: #N/A in the sum, shown for good). Fails when such a cell is read from the array (the sum is #N/A), with the index on.
void CrunchEditTests::aFormulaReadingACellAShrunkLoadedSpillNoLongerFillsGetsNoError()
{
    for (const bool index : {false, true}) {
        SpillIndexSwitch sw(index);
        const QByteArray bytes = spillingBook(5);
        QVERIFY(!bytes.isEmpty());
        EditWindow e;
        QVERIFY(e.open(bytes, QStringLiteral("spilling.xlsx")));
        QVERIFY(e.settle());
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("=SUM(B1:B7)"));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("D1")), QStringLiteral("n:15"));
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("3"));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("D1")), QStringLiteral("n:6"));
        QCOMPARE(e.shownAt(QStringLiteral("D1")), QStringLiteral("6"));
    }
}

// What a window writes of ten books with spills (a column, a block, sorted and filtered results, a spill range read by a sum, one a value blocks, two side by side, a text one, and two loaded from a file that
// grew and that shrank): the same bytes with the index on and off, through every writer the window has: the save (.xlsx), and the copies in the old binary form (.xls) and OpenDocument (.ods).
// (An equality of two runs: it cannot fail by one behavior being switched off, but by any difference between them.)
void CrunchEditTests::theSavesOfTenBooksWithSpillsAreTheSameWithTheIndexOnAndOff()
{
    struct Step {
        const char *ref;
        const char *text;
    };
    const std::vector<std::vector<Step>> books = {
        {{"A1", "=SEQUENCE(5)"}},
        {{"A1", "=SEQUENCE(3,4)"}},
        {{"A1", "5"}, {"A2", "3"}, {"A3", "9"}, {"A4", "1"}, {"A5", "7"}, {"A6", "3"}, {"C1", "=SORT(A1:A6)"}, {"E1", "=UNIQUE(A1:A6)"}},
        {{"A1", "4"}, {"A2", "1"}, {"A3", "8"}, {"A4", "6"}, {"D1", "=FILTER(A1:A4,A1:A4>2)"}},
        {{"A1", "3"}, {"B1", "=SEQUENCE(A1)"}, {"C1", "=SUM(B1#)"}},
        {{"A1", "=SEQUENCE(4)"}, {"A3", "7"}},
        {{"A1", "=SEQUENCE(2,2)"}, {"D1", "=TRANSPOSE(A1:B2)"}},
        {{"A1", "red"}, {"A2", "green"}, {"A3", "blue"}, {"C1", "=UPPER(A1:A3)"}},
        {{"A1", "5"}, {"B1", "=SEQUENCE(A1)"}},   // (saved, opened again, and A1 made 7)
        {{"A1", "5"}, {"B1", "=SEQUENCE(A1)"}},   // (saved, opened again, and A1 made 2)
    };
    auto made = [&](size_t which) {
        QByteArrayList out;
        EditWindow e;
        if (!e.openBlank()) return out;
        for (const Step &st : books[which]) {
            e.select(QString::fromLatin1(st.ref));
            e.enter(QString::fromLatin1(st.text));
        }
        if (!e.settle()) return out;
        QByteArray xlsx = savedBytes(e, QStringLiteral("book.xlsx"));
        if (which >= 8) {
            EditWindow f;
            if (xlsx.isEmpty() || !f.open(xlsx, QStringLiteral("loaded.xlsx"))) return out;
            f.select(QStringLiteral("A1"));
            f.enter(which == 8 ? QStringLiteral("7") : QStringLiteral("2"));
            if (!f.settle()) return out;
            xlsx = savedBytes(f, QStringLiteral("again.xlsx"));
            out << xlsx;
            for (const QString &name : {QStringLiteral("copy.xls"), QStringLiteral("copy.ods")}) {
                QSignalSpy copied(&f.win.w, &CrunchWindow::copyExported);
                f.win.w.setNotifier([](const QString &, const QString &) {});
                const QString target = f.folder.dir.filePath(name);
                if (!f.win.w.exportCopy(target)) return QByteArrayList();
                if (copied.count() < 1) copied.wait(20000);
                QFile file(target);
                out << (copied.count() == 1 && file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
            }
            return out;
        }
        out << xlsx;
        for (const QString &name : {QStringLiteral("copy.xls"), QStringLiteral("copy.ods")}) {
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            e.win.w.setNotifier([](const QString &, const QString &) {});
            const QString target = e.folder.dir.filePath(name);
            if (!e.win.w.exportCopy(target)) return QByteArrayList();
            if (copied.count() < 1) copied.wait(20000);
            QFile file(target);
            out << (copied.count() == 1 && file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
        }
        return out;
    };
    for (size_t which = 0; which < books.size(); ++which) {
        QByteArrayList off, on;
        {
            SpillIndexSwitch sw(false);
            off = made(which);
        }
        {
            SpillIndexSwitch sw(true);
            on = made(which);
        }
        QCOMPARE(off.size(), qsizetype(3));
        QCOMPARE(on.size(), qsizetype(3));
        for (int w = 0; w < 3; ++w) {
            QVERIFY2(!off[w].isEmpty(), qPrintable(QStringLiteral("book %1 writer %2 wrote nothing").arg(which).arg(w)));
            QVERIFY2(on[w] == off[w], qPrintable(QStringLiteral("book %1 writer %2 differs: %3 bytes off, %4 on").arg(which).arg(w).arg(off[w].size()).arg(on[w].size())));
        }
    }
}

// A file's spill of 200 cells in a column turns to an error (its input is made a text) by the worker, which lets go of the cells it filled while the window's thread reads them: the worker may not take them
// from the store itself (strays wait for a hold), and the window reads every one of them throughout. Counted, not timed: the reads go on while the worker's strays wait, to a bound. Fails when the worker takes
// the cells itself (none is counted as taken under a hold), and under the thread checker when it does (a race between the worker's erase and these reads).
void CrunchEditTests::aLoadedSpillThatTurnsToAnErrorIsLetGoOfWhileTheWindowReadsItsCells()
{
    SpillIndexSwitch on(true);
    const QByteArray bytes = spillingBook(200);
    QVERIFY(!bytes.isEmpty());
    EditWindow e;
    QVERIFY(e.open(bytes, QStringLiteral("spilling.xlsx")));
    QVERIFY(e.settle());
    const Calculation *calc = e.win.w.session()->calculation();
    const CellStore &cells = calc->sheet(0).cells;
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("x"));   // (SEQUENCE("x") is an error: the formula's block is let go of by the worker)
    qint64 reads = 0;
    int passes = 0;
    while (passes < 50 || (!calc->hasStrays() && calc->straysReleased() == 0 && passes < 200000)) {
        for (quint32 row = 1; row < 200; ++row) {
            const std::optional<Cell> c = cells.find(row, 1);
            reads += c ? 1 : 0;
        }
        ++passes;
    }
    QVERIFY(reads > 0);
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("e:#VALUE!"));
    QVERIFY(!calc->hasStrays());
    QCOMPARE(calc->straysReleased(), qint64(199));
    for (quint32 row = 1; row < 200; ++row) QVERIFY(!realAt(cells, row, 1));
}

// The window reads the blocks that were published before the values it has: a block the worker grows is the block the window reads once the batch that has the values of the slice is taken (not before,
// and not never). Fails when the batch does not adopt the blocks (the window goes on reading the first), or when the copy of a slice is the one read at once.
void CrunchEditTests::theWindowReadsTheBlocksOfTheBatchItTook()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(A1)"));
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B3"));
    const SpillPublisher *pub = s->calculation()->sheet(0).cells.spills();
    QVERIFY(pub);
    const qint64 published = pub->publications();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("5"));   // (the worker grows the block as it works the formula out again)
    QVERIFY(e.settle());
    QVERIFY(pub->publications() > published);
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B5"));
    QCOMPARE(pub->stagedCount(), qint64(0));
    QVERIFY(pub->published());
    QCOMPARE(pub->published()->size(), pub->mine().size());
    QCOMPARE(e.valueAt(QStringLiteral("B5")), QStringLiteral("n:5"));
    QVERIFY(s->calculation()->isSpillMember(0, 4, 1));
}

// The formula bar is filled by the window's thread while the worker works: what it reads of a cell is the cell and its formula's text, and of a spilled cell the block the window was given; the nodes (their state
// and the lazy graph) are the worker's and are looked at by no other thread. Fails when the bar asks for the whole content of a cell (the count of looks at a node moves), with the index on and off.
void CrunchEditTests::theFormulaBarReadsNoNodeOfTheWorker()
{
    for (const bool index : {true, false}) {
        SpillIndexSwitch sw(index);
        EditWindow e;
        QVERIFY(e.openBlank());
        EditSession *s = e.win.w.session();
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("3"));
        e.select(QStringLiteral("B1"));
        e.enter(QStringLiteral("=SEQUENCE(A1)"));
        e.select(QStringLiteral("C1"));
        e.enter(QStringLiteral("=A1+1"));
        QVERIFY(e.settle());
        const Calculation *calc = s->calculation();
        const qint64 before = calc->contentNodeReads();
        QCOMPARE(s->barText(0, 0, 1, QStringLiteral("=SEQUENCE(A1)")), QStringLiteral("=SEQUENCE(A1)"));
        QCOMPARE(s->barText(0, 2, 1, QStringLiteral("3")), QStringLiteral("=SEQUENCE(A1)"));   // (a cell the block fills shows the formula that fills it)
        QCOMPARE(s->barText(0, 0, 2, QStringLiteral("=A1+1")), QStringLiteral("=A1+1"));
        QCOMPARE(calc->contentNodeReads(), before);
        {
            auto hold = e.win.w.workbookLoader().hold();   // (the nodes are read with the worker held back)
            QVERIFY(hold);
            QVERIFY(calc->content(0, 0, 2).isFormula);   // (the whole content looks at the node: the count moves)
        }
        QVERIFY(calc->contentNodeReads() > before);
    }
}

// What the window's thread asks of a cell to show it or to say if it may be changed (the text to edit, the format, whether it can be edited, whether a selection has data) is the cell and the
// text of its formula: it looks at no node, which is the worker's while it works. Fails when one of them asks for the whole content of a cell (the count of looks at a node moves), on and off.
void CrunchEditTests::theWindowsQuestionsAboutACellReadNoNodeOfTheWorker()
{
    for (const bool index : {true, false}) {
        SpillIndexSwitch sw(index);
        EditWindow e;
        QVERIFY(e.openBlank());
        EditSession *s = e.win.w.session();
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("3"));
        e.select(QStringLiteral("B1"));
        e.enter(QStringLiteral("=SEQUENCE(A1)"));
        e.select(QStringLiteral("C1"));
        e.enter(QStringLiteral("=A1+1"));
        QVERIFY(e.settle());
        const Calculation *calc = s->calculation();
        const qint64 before = calc->contentNodeReads();
        QCOMPARE(s->editText(0, 0, 2), QStringLiteral("=A1+1"));
        QCOMPARE(s->editText(0, 2, 1), QStringLiteral("=SEQUENCE(A1)"));
        QVERIFY(!s->formatCodeOf(0, 0, 2).isEmpty());
        QString why;
        QVERIFY(s->canEditCell(0, 0, 2, &why));
        QVERIFY(s->quickHasData(0, CellRange{0, 0, 0, 2, true}));
        QCOMPARE(calc->contentNodeReads(), before);
    }
}

// The rule for reads (strict mode, as for changes): a thread that is not the worker and has not held it back asks Calculation::content for the nodes of a cell (the stored result and the held formula)
// and is named; with the worker held, or asking without nodes, it is not. Fails when the check in content is taken out (the unheld call is not named).
void CrunchEditTests::aWindowReadOfANodeWithoutTheHoldIsNamedByStrictMode()
{
    using jp::office::sheet::MutationGuard;
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=A1+1"));
    QVERIFY(e.settle());
    auto &loader = e.win.w.workbookLoader();
    const Calculation *calc = e.win.w.session()->calculation();
    auto named = [&](const std::function<void()> &read) {
        {
            const std::lock_guard<std::mutex> lock(g_violationLock);
            g_violations.clear();
        }
        const ViolationHandlerReset resetHandler;
        MutationGuard::setViolationHandler(recordViolation);
        read();
        MutationGuard::setViolationHandler(nullptr);
        const std::lock_guard<std::mutex> lock(g_violationLock);
        return g_violations;
    };
    const std::vector<std::string> unheld = named([&] { calc->content(0, 0, 1); });
    QCOMPARE(unheld.size(), size_t(1));
    QCOMPARE(unheld[0], std::string("Calculation::content(withNodes)"));
    QVERIFY(named([&] { calc->content(0, 0, 1, false); }).empty());
    {
        auto hold = loader.hold();
        QVERIFY(hold);
        QVERIFY(named([&] { calc->content(0, 0, 1); }).empty());
    }
}

// Copying, typing into a cell, pasting (cells and text), clearing, filling, and breaking links read the nodes of the cells they save for Undo with the worker held back (strict mode names a read without
// the hold), and Undo of each puts back the bytes the file had. Fails when one of them reads without the hold (its name is recorded), on and off.
void CrunchEditTests::theCopyAndEditEntryPointsReadNodesOnlyUnderTheHold()
{
    using jp::office::sheet::MutationGuard;
    for (const bool index : {true, false}) {
        SpillIndexSwitch sw(index);
        EditWindow e;
        QVERIFY(e.openBlank());
        EditSession *s = e.win.w.session();
        const struct {
            const char *ref, *text;
        } cells[] = {{"A1", "3"}, {"A2", "4"}, {"B1", "=A1+1"}, {"B2", "=A2*2"}, {"D1", "=SEQUENCE(A1)"}, {"F1", "hello"}};
        for (const auto &c : cells) {
            e.select(QString::fromLatin1(c.ref));
            e.enter(QString::fromLatin1(c.text));
        }
        QVERIFY(e.settle());
        const QByteArray original = savedBytes(e, QStringLiteral("before.xlsx"));
        QVERIFY(!original.isEmpty());
        {
            const std::lock_guard<std::mutex> lock(g_violationLock);
            g_violations.clear();
        }
        const ViolationHandlerReset resetHandler;
        MutationGuard::setViolationHandler(recordViolation);
        auto undoneIsAsItWas = [&](const char *what) {
            e.win.w.undoStack()->undo();
            if (!e.settle()) return false;
            static int saves = 0;
            const QByteArray now = savedBytes(e, QStringLiteral("after%1.xlsx").arg(++saves));
            if (now != original) qWarning("the bytes differ after Undo of %s: %d against %d", what, int(now.size()), int(original.size()));
            return now == original;
        };
        auto range = [](quint32 r1, quint32 c1, quint32 r2, quint32 c2) { return CellRange{r1, c1, r2, c2, true}; };
        bool allUndone = true;
        e.select(QStringLiteral("B1"));
        e.enter(QStringLiteral("9"));   // (typedChange)
        allUndone = undoneIsAsItWas("typing") && allUndone;
        const crunch::ClipData clip = s->copyCells(0, range(0, 0, 1, 1), false);
        const crunch::ClipData cut = s->copyCells(0, range(0, 1, 1, 1), true);
        QVERIFY(clip.valid() && cut.valid());
        QVERIFY(s->paste(0, range(4, 0, 4, 0), clip, crunch::EditSession::PasteOptions()).ok);   // (paste)
        allUndone = undoneIsAsItWas("paste") && allUndone;
        QVERIFY(s->pasteText(0, range(5, 5, 5, 5), {QStringList{QStringLiteral("p"), QStringLiteral("7")}}, {}).ok);   // (pasteText)
        allUndone = undoneIsAsItWas("paste text") && allUndone;
        QVERIFY(s->clear(0, 0, 1, 1, 1).ok);   // (clearSelection)
        allUndone = undoneIsAsItWas("clear") && allUndone;
        QVERIFY(s->fill(0, range(0, 0, 1, 1), crunch::EditSession::FillDirection::Down, 3).ok);   // (fill)
        allUndone = undoneIsAsItWas("fill") && allUndone;
        int cellsBroken = 0, namesBroken = 0;
        QVERIFY(s->breakExternalLinks(&cellsBroken, &namesBroken, 0).ok);   // (none to break: it looks at the formulas)
        MutationGuard::setViolationHandler(nullptr);
        std::vector<std::string> seen;
        {
            const std::lock_guard<std::mutex> lock(g_violationLock);
            seen = g_violations;
        }
        QVERIFY2(seen.empty(), seen.empty() ? "" : seen[0].c_str());
        QVERIFY(allUndone);
    }
}

// The sheet's list of ranges grows when a formula first spills (the worker appends to it) while the window reads the range of a legacy array cell (Calculation::content): the append and that read take one
// lock, and no other read does (a cell that is not a legacy array takes none, so a paint pays nothing). Counted rounds, no waiting. Fails when the lock is taken out of either side: the thread checker
// reports the pair (content, applySpill) and the memory checker the freed list; the counts fail when the read stops taking it or an ordinary cell starts to. That the APPEND takes the lock (and the
// worker's other writes to the list, and a formula's slot) is shown by the thread checker only (pairs content or arrayRangeAt with applySpill or letGoOfSpill); the plain run does not show it, and the gate does not.
void CrunchEditTests::aLegacyArrayCellIsReadBesideTheWorkerThatAppendsRanges()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A5"));
    e.enter(QStringLiteral("4"));
    QVERIFY(s->typeArray(0, 0, 0, 1, 0, QStringLiteral("=A5*{1;2}")).ok);
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    QVERIFY(calc->content(0, 0, 0, false).arrayRange.valid);
    const int formulas = 150, reads = 40;
    qint64 whole = 0, torn = 0, taken = calc->rangesLockTakes();
    for (int f = 0; f < formulas; ++f) {
        e.select(QStringLiteral("%1%2").arg(QChar('C' + f % 20)).arg(1 + 3 * (f / 20)));
        e.enter(QStringLiteral("=SEQUENCE(2)"));   // (each is a first spill: the list of ranges grows)
        for (int r = 0; r < reads; ++r) {
            const Calculation::CellContent c = calc->content(0, 0, 0, false);
            if (c.arrayRange.valid && c.arrayRange.row1 == 0 && c.arrayRange.row2 == 1 && c.arrayRange.col1 == 0 && c.arrayRange.col2 == 0) ++whole;
            else ++torn;
            (void)calc->content(0, 4, 0, false);   // (an ordinary cell, and a formula that is not an array)
            (void)calc->content(0, 2, 2, false);
        }
    }
    QVERIFY(e.settle());
    QCOMPARE(torn, qint64(0));
    QCOMPARE(whole, qint64(formulas) * reads);
    QVERIFY(calc->rangesLockTakes() - taken >= qint64(formulas) * reads);   // (a take for each read of the array cell; the window's own reads of it add a few)
    const qint64 now = calc->rangesLockTakes();
    for (int i = 0; i < 1000; ++i) {
        (void)calc->content(0, 4, 0, false);   // (an ordinary cell, and a formula that is not an array: none takes it)
        (void)calc->content(0, 2, 2, false);
    }
    QCOMPARE(calc->rangesLockTakes(), now);
}

// The edit path asks about a legacy array too (EditSession::arrayAt, editText of a member, canEditCell of a member, which reach Calculation::arrayRangeAt) while the worker appends to the list of ranges
// as formulas first spill: each such read takes the ranges lock (counted), and a cell that is no array takes none. Counted rounds, no waiting. Fails when arrayRangeAt stops taking the lock: the take
// counts fail in the plain run; that the lock also keeps a read from a list being appended to (a freed list) is shown only by the thread checker (pair arrayRangeAt, applySpill) and the memory checker,
// not by the plain run.
void CrunchEditTests::theEditPathsAskAboutALegacyArrayBesideTheWorkerThatAppendsRanges()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A5"));
    e.enter(QStringLiteral("4"));
    QVERIFY(s->typeArray(0, 0, 0, 1, 0, QStringLiteral("=A5*{1;2}")).ok);
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    const int formulas = 100, reads = 30;
    qint64 whole = 0, torn = 0, canEdit = 0;
    const qint64 taken = calc->rangesLockTakes();
    for (int f = 0; f < formulas; ++f) {
        e.select(QStringLiteral("%1%2").arg(QChar('C' + f % 20)).arg(1 + 3 * (f / 20)));
        e.enter(QStringLiteral("=SEQUENCE(2)"));   // (each is a first spill: the list of ranges grows)
        for (int r = 0; r < reads; ++r) {
            const CellRange first = s->arrayAt(0, 0, 0), member = s->arrayAt(0, 1, 0);
            if (first.valid && member.valid && first == member && first.row2 == 1) ++whole;
            else ++torn;
            QString why;
            canEdit += s->canEditCell(0, 1, 0, &why, true) ? 1 : 0;
            (void)s->editText(0, 1, 0);
        }
    }
    QVERIFY(e.settle());
    QCOMPARE(torn, qint64(0));
    QCOMPARE(whole, qint64(formulas) * reads);
    QCOMPARE(canEdit, qint64(formulas) * reads);
    QVERIFY(calc->rangesLockTakes() - taken >= qint64(formulas) * reads * 4);   // (arrayAt twice, canEditCell, and editText of the member each take it)
    const qint64 now = calc->rangesLockTakes();
    for (int i = 0; i < 500; ++i) {
        QString why;
        (void)s->arrayAt(0, 4, 0);   // (a cell that is no array)
        (void)s->editText(0, 4, 0);
        (void)s->canEditCell(0, 4, 0, &why, true);
    }
    QCOMPARE(calc->rangesLockTakes(), now);
}

// With the index off a formula's block and the anchor of a block's cell are read from the sheet's ranges (Calculation::spillBlock, isSpillMember), which the worker writes as the block grows and shrinks:
// those reads take the ranges lock too (counted when the index is off for the run: a run that forces it on reads the published blocks, which take none). Fails when either read stops taking it (plain run).
void CrunchEditTests::aSpillBlockIsAskedForBesideTheWorkerWithTheIndexOff()
{
    SpillIndexSwitch off(false);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(A1)"));
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    const bool counted = !calc->spillIndexOn();
    const qint64 taken = calc->rangesLockTakes();
    qint64 asked = 0, anchored = 0;
    for (int round = 0; round < 30; ++round) {
        e.select(QStringLiteral("A1"));
        e.enter(QString::number(round % 2 ? 300 : 3));
        for (int pass = 0; pass < 5; ++pass) {
            if (calc->content(0, 0, 1, false).arrayRange.valid) ++asked;
            CellRange anchor;
            if (calc->isSpillMember(0, 1, 1, &anchor) && anchor.valid) ++anchored;
            (void)calc->spillBlock(0, 0, 1);
        }
    }
    QVERIFY(e.settle());
    QVERIFY(asked > 0);
    QVERIFY(anchored > 0);
    if (counted) QVERIFY(calc->rangesLockTakes() - taken >= asked + anchored);
}

// A second hold taken by the thread that has the worker held back would wait for the first for ever: it is named (strict mode) and refused, and the first hold is still good. Fails when the guard in
// WorkbookLoader::hold is taken out (the second hold never returns).
void CrunchEditTests::aSecondHoldOnOneThreadIsNamedAndRefused()
{
    using jp::office::sheet::MutationGuard;
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    QVERIFY(e.settle());
    auto &loader = e.win.w.workbookLoader();
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        g_violations.clear();
    }
    const ViolationHandlerReset resetHandler;
    MutationGuard::setViolationHandler(recordViolation);
    auto first = loader.hold();
    QVERIFY(first);
    QVERIFY(loader.holdingHere());
    const qint64 taken = loader.holdsTaken();
    auto second = loader.hold();
    MutationGuard::setViolationHandler(nullptr);
    QVERIFY(!second);
    QCOMPARE(loader.holdsTaken(), taken);
    std::vector<std::string> seen;
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        seen = g_violations;
    }
    QCOMPARE(seen.size(), size_t(1));
    QCOMPARE(seen[0], std::string("WorkbookLoader::hold"));
    QVERIFY(first->calculation());
    first.reset();
    QVERIFY(!loader.holdingHere());
    QVERIFY(loader.hold());   // (and a hold is given again once the first is let go)
}

// What Undo and Redo of a conditional-format step do to the sheet's rules is not dropped when the thread that runs them has the worker held back already (a second hold is refused, and the change was made
// only when one was given): the step is undone under the test's own hold, and the rules are back as they were, with no hold refused. Fails when the step takes a hold of its own again (plain run: the rule
// stays and one refused hold is named).
void CrunchEditTests::theRulesOfAConditionalFormatStepAreKeptWhenItRunsUnderAHold()
{
    using jp::office::sheet::CondRule;
    using jp::office::sheet::CondValue;
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    QVERIFY(e.settle());
    CondRule r;
    r.type = CondRule::Type::ColorScale;
    CellRange rg;
    rg.row1 = 0;
    rg.col1 = 0;
    rg.row2 = 9;
    rg.col2 = 0;
    rg.valid = true;
    r.ranges.append(rg);
    CondValue lo, hi;
    lo.type = CondValue::Type::Min;
    hi.type = CondValue::Type::Max;
    r.values = {lo, hi};
    r.colors = {jp::office::sheet::ColorSpec::fromRgb(0xF8696B), jp::office::sheet::ColorSpec::fromRgb(0x63BE7B)};
    QVERIFY(s->addCondRule(0, r, jp::office::sheet::DifferentialFormat()).ok);
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    QCOMPARE(calc->sheet(0).conditionalFormats.size(), qsizetype(1));
    auto &loader = e.win.w.workbookLoader();
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        g_violations.clear();
    }
    const ViolationHandlerReset resetHandler;
    jp::office::sheet::MutationGuard::setViolationHandler(recordViolation);
    {
        auto hold = loader.hold();
        QVERIFY(hold);
        e.win.w.undoStack()->undo();
    }
    jp::office::sheet::MutationGuard::setViolationHandler(nullptr);
    std::vector<std::string> seen;
    {
        const std::lock_guard<std::mutex> lock(g_violationLock);
        seen = g_violations;
    }
    QVERIFY2(seen.empty(), seen.empty() ? "" : seen[0].c_str());
    QCOMPARE(calc->sheet(0).conditionalFormats.size(), qsizetype(0));
    {
        auto hold = loader.hold();
        QVERIFY(hold);
        e.win.w.undoStack()->redo();
    }
    QCOMPARE(calc->sheet(0).conditionalFormats.size(), qsizetype(1));
}

// The readers of cells the window runs while a calculation may (what the cell shows and its text, the formula bar's text, the statistics, the cells that break a validation rule, and the grid's own reads) are
// run over a block that the worker makes grow and shrink: each is of the safe path (the store's reads and the published blocks, content without nodes). Counted rounds, no waiting. The thread checker and
// the memory checker are what fail it when one of them reads what the worker writes (the nodes, the sheet's ranges, a cell that is being made).
void CrunchEditTests::everyShowOnlyReaderIsSafeBesideTheWorkerThatGrowsAndShrinksABlock()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(A1)"));
    e.select(QStringLiteral("A5"));
    e.enter(QStringLiteral("4"));
    QVERIFY(s->typeArray(0, 0, 3, 1, 3, QStringLiteral("=A5*{1;2}")).ok);   // (a legacy array: the edit path's reads of it are in the sweep too)
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    qint64 reads = 0;
    for (int round = 0; round < 30; ++round) {
        e.select(QStringLiteral("A1"));
        e.enter(QString::number(round % 2 ? 900 : 3));
        for (int pass = 0; pass < 4; ++pass) {
            for (quint32 r = 0; r < 950; r += 11) {
                reads += s->displayText(0, r, 1).size() + s->editText(0, r, 1).size();
                const auto cell = e.view()->sheet().cellAt(r, 1);
                if (cell) reads += e.view()->sheet().textOf(r, 1, *cell).size() + int(e.view()->sheet().valueOf(r, 1, *cell).isEmpty());
                (void)calc->content(0, r, 1, false);
                (void)calc->isSpillMember(0, r, 1);
                QString why;
                reads += s->arrayAt(0, r % 2, 3).valid + s->editText(0, r % 2, 3).size() + int(s->canEditCell(0, r % 2, 3, &why, true));
            }
            reads += jp::crunch::workbookStatistics(*s).cells;
            reads += qint64(jp::crunch::invalidCells(*calc, 0).size());
            quint32 rows = 0, cols = 0;
            e.view()->sheet().usedExtent(&rows, &cols);
            reads += rows + cols;
        }
    }
    QVERIFY(e.settle());
    QVERIFY(reads > 0);
}

// The window reads the cells of a block while the worker makes it grow and shrink (the path of the nightly memory-checker finding of Nov 26: a read of the store in updateFormatState beside the worker's
// insert of member cells). With the index on the worker makes no cell for the block, so the reads see no freed memory; the checked build (asancheck.sh) is what fails with the index off. Counted work: every
// round makes a change and reads the whole block range at once.
namespace {
bool readsABlockWhileItGrowsAndShrinks(bool index)
{
    SpillIndexSwitch sw(index);
    EditWindow e;
    if (!e.openBlank()) return false;
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(A1)"));
    if (!e.settle()) return false;
    const Calculation *calc = s->calculation();
    qint64 reads = 0;
    for (int round = 0; round < 40; ++round) {
        e.select(QStringLiteral("A1"));
        e.enter(QString::number(round % 2 ? 2500 : 3));
        for (int pass = 0; pass < 20; ++pass)
            for (quint32 r = 0; r < 2600; r += 7) {
                const std::optional<jp::office::sheet::Cell> c = calc->sheet(0).cells.find(r, 1);
                reads += c ? 1 : 0;
            }
    }
    return e.settle() && reads > 0;
}
} // namespace

void CrunchEditTests::aWindowReadingABlockWhileTheWorkerGrowsAndShrinksItReadsNoFreedCell()
{
    QVERIFY(readsABlockWhileItGrowsAndShrinks(true));
}

// A window as it comes (no switch set here) keeps a spill as a block of the table: the worker makes no cell of the store for it, which a reader in the window would see change under it. Fails when the index is
// off by default (the store then holds the spill's cells and has no table).
void CrunchEditTests::aSpillOfAWindowAsItComesIsNoCellsOfTheStoreTheWorkerChanges()
{
    if (qEnvironmentVariableIsSet("JO_SPILL_INDEX")) QSKIP("the process sets the index itself");
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
    const Calculation *calc = e.win.w.session()->calculation();
    QVERIFY(calc->spillIndexOn());
    QVERIFY(calc->sheet(0).cells.spills());
    int own = 0;
    calc->sheet(0).cells.forEachReal([&](quint32, quint32, const jp::office::sheet::Cell &) { ++own; });
    QCOMPARE(own, 1);   // (the formula's own cell; A2 and A3 are in the block, not cells of the store)
}

// With the index asked off (the environment setting, or a test's switch), a calculation that a worker serves has it on all the same: with it off the worker would insert and erase member cells of a block
// while the window reads the store (the nightly finding of Nov 26, issue 482). The window asks for the same reads as above and finds a store that holds no member cell. Fails when the worker's calculation
// takes the switch (it then has the member cells, and the check of the store finds them).
void CrunchEditTests::aWindowReadingABlockWhileTheWorkerMakesCellsOfItIsFoundByTheCheckedBuild()
{
    SpillIndexSwitch off(false);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("4"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(A1)"));
    QVERIFY(e.settle());
    const Calculation *calc = s->calculation();
    QVERIFY(calc->spillIndexOn());
    int own = 0;
    calc->sheet(0).cells.forEachReal([&](quint32, quint32, const jp::office::sheet::Cell &) { ++own; });
    QCOMPARE(own, 2);   // (A1 and the formula's own cell: B2 to B4 are in the block, not cells the worker made)
    QVERIFY(readsABlockWhileItGrowsAndShrinks(false));
}

// A slice's blocks are staged by the worker and read by the window only when the batch of values sent after them is taken: between the two the window reads the block it had, with the values it has. Nothing
// here lets the window's event loop run until the checks are made (the batch waits in its queue). Fails when staging makes the copy the one the window reads at once (the window reads B1:B5 with the
// values of B1:B3).
void CrunchEditTests::aBlockOfASliceIsNotReadUntilItsBatchIsTaken()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=SEQUENCE(A1)"));
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B3"));
    const Calculation *calc = s->calculation();
    const SpillPublisher *pub = calc->sheet(0).cells.spills();
    QVERIFY(pub);
    const qint64 seq = calc->spillSeq();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("5"));   // (the worker works the formula out again and the block grows)
    int spins = 0;
    while (calc->spillSeq() == seq && spins < 20000000) {   // (a count, no wait: the worker's slice is staged soon)
        QThread::yieldCurrentThread();
        ++spins;
    }
    QVERIFY2(calc->spillSeq() > seq, "the worker staged no slice");
    QVERIFY(pub->stagedCount() >= 1);
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B3"));
    QVERIFY(calc->isSpillMember(0, 2, 1) && !calc->isSpillMember(0, 4, 1));
    QVERIFY(e.settle());   // (the batch is taken)
    QCOMPARE(blockOf(e, QStringLiteral("B1")), QStringLiteral("B1:B5"));
    QCOMPARE(pub->stagedCount(), qint64(0));
}

// A table made again under a hold (rows put in) is published once, not once for each block: with a hundred spills, a hundred copies of the table would be made. Fails when each block put is published.
void CrunchEditTests::aTableMadeAgainUnderAHoldIsPublishedOnce()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    const int blocks = 100;
    for (int i = 0; i < blocks; ++i) {
        e.select(QStringLiteral("%1%2").arg(QChar('A' + i % 26)).arg(1 + 10 * (i / 26)));
        e.enter(QStringLiteral("=SEQUENCE(2)"));
    }
    QVERIFY(e.settle());
    const SpillPublisher *pub = s->calculation()->sheet(0).cells.spills();
    QVERIFY(pub);
    QCOMPARE(pub->mine().size(), size_t(blocks));
    const qint64 before = pub->publications();
    QVERIFY(s->insertRows(0, 0, 1).ok);   // (every block moves: the table is made again)
    QVERIFY(e.settle());
    const qint64 made = pub->publications() - before;
    QVERIFY2(made >= 1 && made <= 6, qPrintable(QString::number(made)));
    QCOMPARE(pub->mine().size(), size_t(blocks));
    QCOMPARE(blockOf(e, QStringLiteral("A12")), QStringLiteral("A12:A13"));
}

// Reads of the blocks from the window's thread while the worker grows and shrinks them and makes new ones: each read is a whole block of some state, and no read is of freed memory (the sheet's ranges, which
// the worker writes and appends to, are not read from here). Counted rounds, no waiting: the worker works as the rounds go on. Run under the checked build too.
void CrunchEditTests::aBlockIsReadBesideTheWorkerThatChangesIt()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    EditSession *s = e.win.w.session();
    const Calculation *calc = s->calculation();
    const int formulas = 40, rounds = 60, reads = 400;
    qint64 whole = 0, torn = 0;
    for (int f = 0; f < formulas; ++f) {
        e.select(QStringLiteral("%1%2").arg(QChar('A' + f % 20)).arg(1 + 100 * (f / 20)));
        e.enter(QStringLiteral("=SEQUENCE(%1)").arg(2 + f % 5));
        for (int r = 0; r < reads / formulas; ++r)
            for (int g = 0; g <= f; ++g) {
                const quint32 col = quint32(g % 20), row = quint32(100 * (g / 20));
                const CellRange b = calc->spillBlock(0, row, col);
                if (!b.valid) {
                    ++torn;
                    continue;
                }
                if (b.row1 == row && b.col1 == col && b.col2 == col && b.row2 >= row && b.row2 <= row + 6) ++whole;
                else ++torn;
            }
    }
    // (the sizes change under the worker: a cell that its block depends on is changed round by round)
    e.select(QStringLiteral("Z1"));
    e.enter(QStringLiteral("2"));
    e.select(QStringLiteral("Z2"));
    e.enter(QStringLiteral("=SEQUENCE(Z1)"));
    for (int r = 0; r < rounds; ++r) {
        e.select(QStringLiteral("Z1"));
        e.enter(QString::number(2 + r % 9));
        for (int i = 0; i < reads; ++i) {
            const CellRange b = calc->spillBlock(0, 1, 25);
            if (b.valid && b.row1 == 1 && b.col1 == 25 && b.col2 == 25 && b.row2 >= 1 && b.row2 <= 10) ++whole;
            else ++torn;
            (void)calc->isSpillMember(0, 3, 25);
            (void)calc->sheet(0).cells.find(3, 25);
        }
    }
    QVERIFY(e.settle());
    QCOMPARE(torn, qint64(0));
    QVERIFY(whole > 0);
    QCOMPARE(blockOf(e, QStringLiteral("Z2")), QStringLiteral("Z2:Z%1").arg(2 + (rounds - 1) % 9 + 1));
}

// The same for the cells of a loaded spill: the window reads the store's cells of the block, one by one, beside the worker as it lets go of those the block no longer holds; every cell it finds is the one at the
// place asked for (a cell taken from the store by the worker moves the ones after it in its block of rows), or none. Counted, no waiting.
void CrunchEditTests::theCellsOfALoadedBlockAreReadBesideTheWorkerThatLetsGoOfThem()
{
    SpillIndexSwitch on(true);
    const QByteArray bytes = spillingBook(300);
    QVERIFY(!bytes.isEmpty());
    const int books = 6;
    qint64 looked = 0, wrong = 0;
    for (int b = 0; b < books; ++b) {
        EditWindow e;
        QVERIFY(e.open(bytes, QStringLiteral("spilling.xlsx")));
        QVERIFY(e.settle());
        const Calculation *calc = e.win.w.session()->calculation();
        const CellStore &cells = calc->sheet(0).cells;
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("2"));   // (the worker works the formula out again and the block shrinks)
        for (int i = 0; i < 300; ++i)
            for (quint32 row = 0; row < 300; ++row) {
                const std::optional<Cell> c = cells.find(row, 1);
                ++looked;
                if (c && cells.rowIdAt(row) != quint32(c->rowId)) ++wrong;
            }
        QVERIFY(e.settle());
        QVERIFY(!realAt(cells, 150, 1));
    }
    QCOMPARE(wrong, qint64(0));
    QVERIFY(looked == qint64(books) * 300 * 300);
}

// What a save reads (the sheet's ranges, written as the extent of each dynamic array) and what the windows read (the table) are the same blocks while the worker is held back: for each formula that spills, the
// range its slot holds is the block of the table, and so is the copy of the table a copy of the store freezes. Fails when a range and its block differ (the check is on every formula, after a block grew).
void CrunchEditTests::aSnapshotsRangesAgreeWithItsFrozenBlocks()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.openBlank());
    for (int i = 0; i < 12; ++i) {
        e.select(QStringLiteral("%1%2").arg(QChar('A' + i)).arg(1));
        e.enter(QStringLiteral("=SEQUENCE(%1)").arg(2 + i % 4));
    }
    e.select(QStringLiteral("N1"));
    e.enter(QStringLiteral("3"));
    e.select(QStringLiteral("N2"));
    e.enter(QStringLiteral("=SEQUENCE(N1,2)"));
    e.select(QStringLiteral("N1"));
    e.enter(QStringLiteral("5"));   // (a block that grew)
    QVERIFY(e.settle());
    auto hold = e.win.w.workbookLoader().hold();
    QVERIFY(hold);
    const Sheet &sheet = hold->calculation()->sheet(0);
    const std::shared_ptr<const SpillTable> frozen = sheet.cells.frozenSpills();
    QVERIFY(frozen);
    int checked = 0;
    for (int f = 0; f < sheet.formulas.size(); ++f) {
        const qint32 slot = sheet.formulas[f].range;
        if (slot < 0 || slot >= sheet.ranges.size() || !sheet.ranges[slot].valid || sheet.ranges[slot].cellCount() <= 1) continue;
        const SpillRect *r = frozen->ofFormula(f);
        QVERIFY2(r, qPrintable(QString::number(f)));
        QCOMPARE(r->row1, sheet.ranges[slot].row1);
        QCOMPARE(r->col1, sheet.ranges[slot].col1);
        QCOMPARE(r->row2, sheet.ranges[slot].row2);
        QCOMPARE(r->col2, sheet.ranges[slot].col2);
        ++checked;
    }
    QCOMPARE(checked, 13);
    QCOMPARE(frozen->size(), size_t(13));
}

// A formula typed with the mark @ is saved as the call a file has for it (_xlfn.SINGLE) and read back with the mark, still one value of the block; the same formula typed again without the mark is the new kind
// and fills its block; a copy as .ods has the formula by the old rule, with no call.
void CrunchEditTests::aFormulaWithTheMarkIsSavedAsSingleAndReadBack()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("5"));
    e.select(QStringLiteral("E1"));
    e.enter(QStringLiteral("=@A1:A3*2"));
    QVERIFY(e.settle());
    QVERIFY(!e.win.w.session()->calculation()->isSpillAnchor(0, 0, 4));
    QCOMPARE(e.win.w.session()->editText(0, 0, 4), QStringLiteral("=@A1:A3*2"));
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    const QString target = e.folder.dir.filePath(QStringLiteral("single.xlsx"));
    QVERIFY(e.win.w.saveAs(target));
    QVERIFY2(savedOk(saved, 20000), "the save failed");
    QFile f(target);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray bytes = f.readAll();
    f.close();
    QMap<QString, QByteArray> parts;
    QVERIFY(jp::readZip(bytes, parts));
    const QString xml = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
    QVERIFY2(xml.contains(QStringLiteral("_xlfn.SINGLE(A1:A3)*2")) && !xml.contains(QLatin1Char('@')), qPrintable(xml));
    EditWindow again;
    QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")));
    QVERIFY(again.settle());
    const Calculation *calc = again.win.w.session()->calculation();
    QVERIFY(!calc->isSpillAnchor(0, 0, 4));
    QCOMPARE(again.win.w.session()->editText(0, 0, 4), QStringLiteral("=@A1:A3*2"));
    QCOMPARE(again.valueAt(QStringLiteral("E1")), QStringLiteral("n:10"));
    // typed again without the mark (the stored form is the old rule): the new kind, filling its block
    again.select(QStringLiteral("E1"));
    again.enter(QStringLiteral("=A1:A3*2"));
    QVERIFY(again.settle());
    QVERIFY(calc->isSpillAnchor(0, 0, 4));
    QVERIFY(calc->isSpillMember(0, 1, 4) && calc->isSpillMember(0, 2, 4));
    // a copy as .ods
    EditWindow other;
    QVERIFY(other.open(bytes, QStringLiteral("other.xlsx")));
    QVERIFY(other.settle());
    QSignalSpy copied(&other.win.w, &CrunchWindow::copyExported);
    const QString ods = other.folder.dir.filePath(QStringLiteral("copy.ods"));
    QVERIFY(other.win.w.saveAs(ods));
    QVERIFY2(copied.count() > 0 || copied.wait(20000), "the copy failed");
    QFile o(ods);
    QVERIFY(o.open(QIODevice::ReadOnly));
    QMap<QString, QByteArray> odsParts;
    QVERIFY(jp::readZip(o.readAll(), odsParts));
    const QString content = QString::fromUtf8(odsParts.value(QStringLiteral("content.xml")));
    QVERIFY2(content.contains(QStringLiteral("table:formula=")) && !content.contains(QStringLiteral("SINGLE")), qPrintable(content.left(400)));
}

// Cut and paste of the head of a block of 200,000 cells: it is timed (the figure is printed), and the block is where it landed.
void CrunchEditTests::aBigSpillBlockMovesQuickly()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("=SEQUENCE(200000)"));
    QVERIFY(e.settle());
    QCOMPARE(blockOf(e, QStringLiteral("A1")), QStringLiteral("A1:A200000"));
    QElapsedTimer timer;
    timer.start();
    QVERIFY(e.win.w.session()->moveCells(0, rangeOf(QStringLiteral("A1")), 0, 0, 2).ok);
    QVERIFY(e.settle());
    qInfo() << "move of a 200,000-cell block took ms:" << timer.elapsed();
    QCOMPARE(blockOf(e, QStringLiteral("C1")), QStringLiteral("C1:C200000"));
    QVERIFY(timer.elapsed() < 20000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")));
}

namespace {

// A sheet with =SEQUENCE(3) in A1 as a dynamic array; `anchorStyle` and `filledStyle` are the formats of A1 and of A2 (1 hides the formula).
QByteArray spillBook(int anchorStyle, int filledStyle, bool isProtected)
{
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"0\" applyProtection=\"1\"><protection hidden=\"1\"/></xf>"));
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"%1\" cm=\"1\"><f t=\"array\" ref=\"A1:A3\">_xlfn.SEQUENCE(3)</f><v>1</v></c></row><row r=\"2\"><c r=\"A2\" s=\"%2\"><v>2</v></c></row>"
                                        "<row r=\"3\"><c r=\"A3\"><v>3</v></c></row>").arg(anchorStyle).arg(filledStyle);
    const QByteArray book = buildXlsx({worksheet(rows, isProtected ? QStringLiteral("<sheetProtection sheet=\"1\"/>") : QString())}, QByteArray(), QString(), QString(), styles);
    return withParts(book, {{QStringLiteral("xl/metadata.xml"), dynamicArrayMetadataXml(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheetMetadata+xml"), -1, QString(), QString(), QString()}});
}

} // namespace

// On a protected sheet a cell a spill fills shows no formula when the formula of the cell that fills it is hidden, or its own format hides formulas; else it shows that formula.
void CrunchEditTests::aFilledCellOnAProtectedSheetHidesTheFormulaThatFillsIt()
{
    struct Case {
        int anchorStyle, filledStyle;
        bool isProtected, shown;
    };
    for (const Case c : {Case{1, 0, true, false}, Case{0, 1, true, false}, Case{0, 0, true, true}, Case{1, 0, false, true}}) {
        EditWindow e;
        QVERIFY(e.open(spillBook(c.anchorStyle, c.filledStyle, c.isProtected)));
        QVERIFY(e.settle());
        e.select(QStringLiteral("A2"));
        const QString bar = e.win.w.formulaBar()->text();
        if (c.shown) QCOMPARE(bar, QStringLiteral("=SEQUENCE(3)"));
        else QVERIFY2(!bar.contains(QLatin1String("SEQUENCE")), qPrintable(bar));
        QCOMPARE(e.win.w.session()->editText(0, 1, 0).contains(QLatin1String("SEQUENCE")), c.shown);
    }
}

// A window's own edit of the formula of a loaded spill (the worker is held back by it) takes the cells the block filled from the store at once: nothing is left as a stray for a later hold, and no cell is
// counted as let go of for later. Fails when the deferral is made without regard to the hold (the cells wait as strays, counted).
void CrunchEditTests::aWindowEditThatLetsGoOfASpillLeavesNothingForLater()
{
    SpillIndexSwitch on(true);
    EditWindow e;
    QVERIFY(e.open(spillBook(0, 0, false)));
    QVERIFY(e.settle());
    const Calculation *calc = e.win.w.session()->calculation();
    const qint64 before = calc->letGoDeferred();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("7"));
    QVERIFY(e.settle());
    QCOMPARE(calc->letGoDeferred(), before);
    QVERIFY(!calc->hasStrays());
    QVERIFY(!calc->isSpillMember(0, 1, 0));
    QVERIFY(!calc->sheet(0).cells.find(1, 0) || calc->sheet(0).cells.find(1, 0)->type == jp::office::sheet::CellType::Empty);
}

// Entering the formula of a filled cell from the formula bar, as it was shown, changes nothing.
void CrunchEditTests::theFormulaBarCommittingAFilledCellsFormulaUnchangedChangesNothing()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("=SEQUENCE(3)"));
    QVERIFY(e.settle());
    const int steps = e.win.w.undoStack()->count();
    e.select(QStringLiteral("A2"));
    QLineEdit *bar = e.win.w.formulaBar();
    QCOMPARE(bar->text(), QStringLiteral("=SEQUENCE(3)"));
    bar->setFocus();
    QTest::keyClicks(bar, "x");
    QVERIFY(e.win.w.isEditing());
    QTest::keyClick(bar, Qt::Key_Backspace);
    QCOMPARE(bar->text(), QStringLiteral("=SEQUENCE(3)"));
    QTest::keyClick(bar, Qt::Key_Return);
    QVERIFY(e.settle());
    QVERIFY(!e.win.w.isEditing());
    QCOMPARE(e.win.w.undoStack()->count(), steps);
    QVERIFY(e.win.w.session()->calculation()->isSpillMember(0, 1, 0));
    QVERIFY(!e.win.w.session()->calculation()->content(0, 1, 0, false).isFormula);
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
    QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:3"));
}

// A save that fails says why and leaves the file that was there as it was.
void CrunchEditTests::aSaveThatFailsLeavesTheOldFile()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    QFile f(e.path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray before = f.readAll();
    f.close();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("3"));
    QVERIFY(e.settle());
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    QVERIFY(e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("no/such/folder/book.xlsx"))));
    QVERIFY(saved.wait(20000));   // (this save is meant to fail: its ok is false, below)
    QCOMPARE(saved.first().at(1).toBool(), false);
    QCOMPARE(e.win.told.size(), 1);
    QVERIFY2(e.win.told[0].startsWith(QLatin1String("Save: ")) && e.win.told[0].contains(QLatin1String("couldn't save")), qPrintable(e.win.told[0]));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.readAll() == before);
    QVERIFY(e.win.w.isModified());                  // (still to be saved)
    QVERIFY(!e.win.w.isSaving());
    QCOMPARE(e.win.w.filePath(), e.path);
    // a file that is there, and cannot be written (read-only): the save fails with a message and the file is as it was
    const QString locked = e.folder.write(QStringLiteral("locked.xlsx"), QByteArray("not a workbook, and read-only"));
    QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner));
    if (!QFileInfo(locked).isWritable()) {
        e.win.told.clear();
        QVERIFY(e.win.w.saveAs(locked));
        QVERIFY(saved.wait(20000));   // (this save is meant to fail too)
        QCOMPARE(saved.last().at(1).toBool(), false);
        QCOMPARE(e.win.told.size(), 1);
        QVERIFY2(e.win.told[0].contains(QLatin1String("couldn't save")), qPrintable(e.win.told[0]));
        QFile now(locked);
        QVERIFY(now.open(QIODevice::ReadOnly));
        QCOMPARE(now.readAll(), QByteArray("not a workbook, and read-only"));
        QCOMPARE(e.win.w.filePath(), e.path);
        QVERIFY(e.win.w.isModified());
        QCOMPARE(QDir(e.folder.dir.path()).entryList(QDir::Files, QDir::Name), (QStringList{QStringLiteral("book.xlsx"), QStringLiteral("locked.xlsx")}));   // (no stray file)
    }
    QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    // a file that is there and can be written is written over, whole
    const QString existing = e.folder.write(QStringLiteral("existing.xlsx"), QByteArray("an old file that is not a workbook"));
    e.win.told.clear();
    QVERIFY(e.win.w.saveAs(existing));
    QVERIFY2(savedOk(saved), "the save failed");
    QCOMPARE(saved.last().at(1).toBool(), true);
    QCOMPARE(e.win.told.size(), 0);
    QCOMPARE(savedCell(existing, QStringLiteral("A1")), QStringLiteral("n:3"));
    QCOMPARE(e.win.w.filePath(), existing);
    // and it can be edited and saved again
    e.select(QStringLiteral("A2"));
    e.enter(QStringLiteral("4"));
    QVERIFY(e.win.w.save());
    QVERIFY2(savedOk(saved), "the save failed");
    QCOMPARE(saved.last().at(1).toBool(), true);
}


// A window with changes that are not saved asks before it closes: Cancel keeps it, Don't Save closes it, Save saves and then closes. One without changes closes.
void CrunchEditTests::closingAsksAboutChangesThatAreNotSaved()
{
    auto make = [](EditWindow &e, CrunchWindow::Answer answer, int *asked) {
        e.win.w.setAsker([answer, asked](const QString &, const QString &text) {
            ++*asked;
            return text.contains(QLatin1String("book.xlsx")) ? answer : CrunchWindow::Answer::Cancel;
        });
    };
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        int asked = 0;
        make(e, CrunchWindow::Answer::Cancel, &asked);
        QVERIFY(e.win.w.close());          // nothing changed: closes without asking
        QCOMPARE(asked, 0);
    }
    for (const auto answer : {CrunchWindow::Answer::Cancel, CrunchWindow::Answer::Discard, CrunchWindow::Answer::Save}) {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        int asked = 0;
        make(e, answer, &asked);
        e.win.w.setAttribute(Qt::WA_DeleteOnClose, false);
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("8"));
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        e.win.w.close();
        QCOMPARE(asked, 1);
        if (answer == CrunchWindow::Answer::Cancel) {
            QVERIFY(e.win.w.isVisible());
            QVERIFY(e.win.w.isModified());
        } else if (answer == CrunchWindow::Answer::Discard) {
            QVERIFY(!e.win.w.isVisible());
        } else {
            QVERIFY2(savedOk(saved), "the save failed");
            QTRY_VERIFY(!e.win.w.isVisible());
            Package p;
            QVERIFY(p.readLazyFile(e.path));
            Workbook b;
            QVERIFY(b.open(p));
            Sheet s;
            QVERIFY(b.readSheet(0, &s));
            QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("A1")), QStringLiteral("n:8"));
        }
    }
}


// A save asked for while the formulas are still being worked out waits until they are: the file has their results.
void CrunchEditTests::saveWaitsForTheCalculation()
{
    const int n = 20000;
    QString rows;
    rows.reserve(n * 90);
    for (int r = 1; r <= n; ++r)
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2+$D$1</f><v>-1</v></c>%2</row>").arg(r).arg(r == 1 ? QStringLiteral("<c r=\"D1\"><v>0</v></c>") : QString());
    EditWindow e;
    QVERIFY(e.open(buildXlsx({worksheet(rows)})));
    e.select(QStringLiteral("D1"));
    e.win.w.setWorkerPace(-1);
    e.enter(QStringLiteral("1"));
    QVERIFY(e.win.w.isCalculating());
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    QVERIFY(e.win.w.save());
    QVERIFY(e.win.w.isCalculating());
    QCOMPARE(saved.count(), 0);
    QVERIFY(e.win.w.statusText().contains(QLatin1String("calculation")));
    e.win.w.setWorkerPace(0);
    QVERIFY2(savedOk(saved, 60000), "the save failed");
    QCOMPARE(saved.first().at(1).toBool(), true);
    Package p;
    QVERIFY(p.readLazyFile(e.path));
    Workbook b;
    QVERIFY(b.open(p));
    Sheet s;
    QVERIFY(b.readSheet(0, &s));
    QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("B1")), QStringLiteral("n:3"));
    QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("B%1").arg(n)), QStringLiteral("n:%1").arg(2 * n + 1));
}



// Every way of writing the workbook out holds what the formulas are worth: while they are being worked out, a copy, a message, a pack, a version, and a PDF are not
// written (the person is told, or the copy waits for the end), and when the work is done each holds the results (the file's stored -1 is neither).
void CrunchEditTests::everyWayOfWritingWaitsForTheCalculation()
{
    const int n = 300;   // (the worker is held, so the calculation is pending whatever the size: the rows only need to be worked out and written again)
    QString rows;
    rows.reserve(n * 90);
    for (int r = 1; r <= n; ++r)
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2+$D$1</f><v>-1</v></c>%2</row>").arg(r).arg(r == 1 ? QStringLiteral("<c r=\"D1\"><v>0</v></c>") : QString());
    EditWindow e;
    QVERIFY(e.open(buildXlsx({worksheet(rows)})));
    e.select(QStringLiteral("D1"));
    e.win.w.setWorkerPace(-1);   // (the worker is held: the calculation is pending for as long as the test needs)
    e.enter(QStringLiteral("1"));
    QVERIFY(e.win.w.isCalculating());
    auto results = [&](const QByteArray &xlsx) {
        Package pk;
        QString why;
        if (!pk.readLazy(xlsx, &why)) return QStringLiteral("unreadable: ") + why;
        Workbook b;
        if (!b.open(pk)) return QStringLiteral("not opened");
        Sheet sh;
        if (!b.readSheet(0, &sh)) return QStringLiteral("no sheet");
        return show(sh, b.sharedStrings(), QStringLiteral("B1")) + QLatin1Char(' ') + show(sh, b.sharedStrings(), QStringLiteral("B%1").arg(n));
    };
    const QString right = QStringLiteral("n:3 n:%1").arg(2 * n + 1);
    auto fileBytes = [](const QString &f) {
        QFile x(f);
        return x.open(QIODevice::ReadOnly) ? x.readAll() : QByteArray();
    };
    QStringList wrong;
    QTemporaryDir root;
    QVERIFY(root.isValid());
    recovery::setRoot(root.path());
    recovery::setCopySuffix(QStringLiteral(".xlsx"));
    const auto restore = qScopeGuard([] { recovery::setRoot(QString()); });
    const QString emlPath = e.folder.dir.filePath(QStringLiteral("m.eml")), copyPath = e.folder.dir.filePath(QStringLiteral("copy.xlsx")), pdfPath = e.folder.dir.filePath(QStringLiteral("x.pdf"));
    const QString dest = e.folder.dir.filePath(QStringLiteral("dest"));
    QVERIFY(QDir().mkpath(dest));
    jp::write::VersionStore store(e.path, QStringLiteral(".xlsx"));
    store.removeAll();
    // while the calculation is pending
    QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported), kept(&e.win.w, &CrunchWindow::versionKept), written(&e.win.w, &CrunchWindow::recoveryWritten);
    // (the recovery copy is made at once, so as not to hold up typing: it is read only by this program, which works every formula out again when it opens it, and it says so in the file)
    e.win.w.setSavePicker([&](const QString &, const QString &) { return copyPath; });
    if (!e.win.w.saveCopy() || !e.win.w.statusText().contains(QLatin1String("calculation")) || !fileBytes(copyPath).isEmpty()) wrong << QStringLiteral("a copy did not wait");
    e.win.w.setSavePicker([&](const QString &, const QString &) { return emlPath; });
    if (e.win.w.exportEmail(CrunchWindow::EmailWhat::Workbook) || QFileInfo::exists(emlPath)) wrong << QStringLiteral("an email was made");
    if (e.win.w.exportEmail(CrunchWindow::EmailWhat::Pdf) || QFileInfo::exists(emlPath)) wrong << QStringLiteral("a PDF email was made");
    const jp::PackReport pack = e.win.w.packAndGoTo(dest, jp::PackMode::Folder);
    if (pack.ok || !QDir(dest).isEmpty()) wrong << QStringLiteral("a pack was made");
    if (e.win.w.saveVersion(QStringLiteral("v")) || !e.win.w.versions().isEmpty()) wrong << QStringLiteral("a version was kept");
    QString why;
    if (e.win.w.exportPdfTo(pdfPath, crunch::PrintJobOptions(), QString(), &why) || QFileInfo::exists(pdfPath)) wrong << QStringLiteral("a PDF was made");
    if (copied.count() != 0) wrong << QStringLiteral("a copy was written");
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1Char(';'))));
    // when it is over
    e.win.w.setWorkerPace(0);
    QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isCalculating(), 60000);
    QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 60000);
    QCOMPARE(results(fileBytes(copyPath)), right);
    QVERIFY(e.win.w.exportEmail(CrunchWindow::EmailWhat::Workbook));
    const QByteArray message = fileBytes(emlPath);
    const int at = message.indexOf("base64", message.indexOf("spreadsheetml.sheet"));
    const QByteArray after = message.mid(at);
    const int blank = std::min<int>(after.indexOf("\r\n\r\n") < 0 ? INT_MAX : after.indexOf("\r\n\r\n") + 4, after.indexOf("\n\n") < 0 ? INT_MAX : after.indexOf("\n\n") + 2);
    QByteArray body = after.mid(blank);
    body = body.left(body.indexOf("--"));
    QCOMPARE(results(QByteArray::fromBase64(body)), right);
    const jp::PackReport packed = e.win.w.packAndGoTo(dest, jp::PackMode::Folder);
    QVERIFY2(packed.ok, qPrintable(packed.error));
    QCOMPARE(results(fileBytes(packed.path + QStringLiteral("/book.xlsx"))), right);
    QVERIFY(e.win.w.saveVersion(QStringLiteral("v")));
    QTRY_VERIFY_WITH_TIMEOUT(kept.count() > 0, 60000);
    QCOMPARE(results(store.read(e.win.w.versions().first().file)), right);
    store.removeAll();
    e.win.w.autoRecover();
    QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
    QCOMPARE(results(fileBytes(e.win.w.recoveryCopy())), right);
}


// Saving over a file that another program changed since it was opened would put this program's copy of its untouched parts over that work: it is asked about first (Save a Copy,
// Overwrite, or Cancel). A file only touched (the same bytes), and one this program wrote itself, are saved over without a question.
void CrunchEditTests::savingOverAFileThatChangedAsks()
{
    const QByteArray other = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>12345</v></c></row>"))});
    EditWindow e;
    QVERIFY(e.open(editBook()));
    int asked = 0;
    CrunchWindow::ChangedAnswer answer = CrunchWindow::ChangedAnswer::Cancel;
    QString shownName;
    e.win.w.setChangedAsker([&](const QString &name) {
        ++asked;
        shownName = name;
        return answer;
    });
    QString copyPath = e.folder.dir.filePath(QStringLiteral("copy.xlsx"));
    e.win.w.setSavePicker([&](const QString &, const QString &) { return copyPath; });
    auto disk = [&] {
        QFile f(e.path);
        f.open(QIODevice::ReadOnly);
        return f.readAll();
    };
    const QByteArray original = disk();
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("100"));
    QVERIFY(e.settle());
    // another program changes it: the bytes differ
    QVERIFY(e.folder.write(QStringLiteral("book.xlsx"), other) == e.path);
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    // Cancel: nothing is written, the changes stay
    QVERIFY(!e.win.w.save());
    QCOMPARE(asked, 1);
    QCOMPARE(shownName, QStringLiteral("book.xlsx"));
    QCOMPARE(saved.count(), 0);
    QVERIFY(disk() == other);
    QVERIFY(e.win.w.isModified());
    // Save a Copy: the Save As is asked for (here answered with a path), the other program's file stays as it is
    answer = CrunchWindow::ChangedAnswer::SaveCopy;
    QVERIFY(!e.win.w.save());
    QCOMPARE(asked, 2);
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 60000);
    QCOMPARE(saved.first().at(0).toString(), copyPath);
    QVERIFY(disk() == other);
    QVERIFY(QFileInfo::exists(copyPath));
    QCOMPARE(e.win.w.filePath(), copyPath);   // (the window is that file now: saving it again asks nothing)
    e.select(QStringLiteral("A2"));
    e.enter(QStringLiteral("7"));
    QVERIFY(e.settle());
    QVERIFY(e.win.w.save());
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 60000);
    QCOMPARE(asked, 2);
}


// A file that is as this program read it is saved over without a question, and Overwrite saves over what the other program wrote.
void CrunchEditTests::savingOverAFileThatIsAsItWasReadAsksNothingAndOverwriteWrites()
{
    const QByteArray other = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>12345</v></c></row>"))});
    EditWindow e;
    QVERIFY(e.open(editBook()));
    int asked = 0;
    e.win.w.setChangedAsker([&](const QString &) {
        ++asked;
        return CrunchWindow::ChangedAnswer::Overwrite;
    });
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("100"));
    QVERIFY(e.settle());
    QVERIFY(e.win.w.save());
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(asked, 0);
    e.select(QStringLiteral("A2"));
    e.enter(QStringLiteral("200"));
    QVERIFY(e.settle());
    // touched only: the same bytes, a newer time (a backup program, a sync)
    {
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        QVERIFY(e.folder.write(QStringLiteral("book.xlsx"), bytes) == e.path);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(120), QFileDevice::FileModificationTime));
    }
    QVERIFY(e.win.w.save());
    QTRY_COMPARE(saved.count(), 2);
    QCOMPARE(asked, 0);
    e.select(QStringLiteral("A3"));
    e.enter(QStringLiteral("300"));
    QVERIFY(e.settle());
    QVERIFY(e.folder.write(QStringLiteral("book.xlsx"), other) == e.path);
    QVERIFY(e.win.w.save());
    QTRY_COMPARE(saved.count(), 3);
    QCOMPARE(asked, 1);
    QCOMPARE(savedCell(e.path, QStringLiteral("A3")), QStringLiteral("n:300"));
    QCOMPARE(savedCell(e.path, QStringLiteral("A2")), QStringLiteral("n:200"));
    QCOMPARE(savedCell(e.path, QStringLiteral("A1")), QStringLiteral("n:100"));
}


// A file that is open in a window is not opened in another: the window that has it is brought forward.
void CrunchEditTests::aFileThatIsOpenIsBroughtForwardNotOpenedAgain()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    QSignalSpy forward(&e.win.w, &CrunchWindow::broughtForward);
    Window second;
    QVERIFY(second.w.openFile(e.path));
    QCOMPARE(forward.count(), 1);
    QVERIFY(!second.w.hasWorkbook() && !second.w.isLoading());
    // by another spelling of the same path, and from the window that has it
    QVERIFY(second.w.openFile(QFileInfo(e.path).absolutePath() + QStringLiteral("/../") + QFileInfo(QFileInfo(e.path).absolutePath()).fileName() + QLatin1Char('/') + QFileInfo(e.path).fileName()));
    QCOMPARE(forward.count(), 2);
    QVERIFY(e.win.w.openFile(e.path));
    QCOMPARE(forward.count(), 3);
    QVERIFY(e.win.w.hasWorkbook());
    // another file opens in a window of its own (the window that has one)
    const QString other = e.folder.write(QStringLiteral("other.xlsx"), editBook());
    QVERIFY(second.w.openFile(other));
    QCOMPARE(forward.count(), 3);
    QVERIFY(second.w.isLoading() || second.w.hasWorkbook());
}


// ---- a new workbook

// A window with no file holds a real, empty workbook: one sheet named Sheet1, a name like Book1, an editing session; typing and formulas work, the status never says it is being opened.
void CrunchEditTests::aNewWorkbookTakesTypingAndFormulas()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    QVERIFY(e.win.w.hasWorkbook() && !e.win.w.isLoading());
    QVERIFY(e.win.w.session() != nullptr);
    QVERIFY(e.win.w.filePath().isEmpty());
    QVERIFY2(e.win.w.windowTitle().contains(e.win.w.displayName()), qPrintable(e.win.w.windowTitle()));
    QVERIFY(e.win.w.displayName().startsWith(QLatin1String("Book")));
    QCOMPARE(e.win.w.statusText(), QStringLiteral("Ready"));
    QCOMPARE(e.win.w.loadedBook()->book->info().sheets.size(), 1);
    QCOMPARE(e.win.w.loadedBook()->book->info().sheets[0].name, QStringLiteral("Sheet1"));
    QVERIFY(!e.win.w.isModified());
    QVERIFY(e.win.w.act(QStringLiteral("file.save"))->isEnabled());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("21"));
    QVERIFY(e.win.w.isModified());
    QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("21"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=A1*2"));
    QVERIFY(e.settle());
    QCOMPARE(e.shownAt(QStringLiteral("B1")), QStringLiteral("42"));
    QVERIFY(!e.win.w.statusText().contains(QLatin1String("still being opened")));
    QCOMPARE(e.win.told.size(), 0);
}


// Undo takes a typed value back. A key typed before the new workbook is ready is not lost: the status says it is getting ready (not that a file is being opened), and the entry begins with
// the key when the workbook is ready.
void CrunchEditTests::undoWorksOnANewWorkbook()
{
    EditWindow e;
    QSignalSpy loaded(&e.win.w, &CrunchWindow::loadFinished);
    QVERIFY(e.win.w.newBlank());
    QVERIFY(e.win.w.session() == nullptr);
    QTest::keyClick(e.view(), Qt::Key_7);
    QVERIFY(e.win.w.statusText().contains(QLatin1String("getting ready")));
    QVERIFY(!e.win.w.statusText().contains(QLatin1String("still being opened")));
    QVERIFY(!e.win.w.isEditing());
    QVERIFY(loaded.wait(20000));
    QVERIFY(e.win.w.isEditing());
    QCOMPARE(e.win.w.cellEditor()->text(), QStringLiteral("7"));
    e.key(Qt::Key_Return);
    QVERIFY(e.settle());
    QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("7"));
    QVERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
    e.win.w.act(QStringLiteral("edit.undo"))->trigger();
    QCOMPARE(e.shownAt(QStringLiteral("A1")), QString());
    QVERIFY(!e.win.w.isModified());
    QVERIFY(e.win.w.act(QStringLiteral("edit.redo"))->isEnabled());
    QCOMPARE(e.win.told.size(), 0);
    QVERIFY(e.settle());
}


// A new window takes typing at once: the keys go to the grid, not to the File button, so a person who starts typing sees the cell fill (and Enter does not open the File screen).
void CrunchEditTests::aNewWindowTakesTypingWithoutAClick()
{
    Window w;
    w.w.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&w.w));
    QVERIFY(w.openBlank());
    QWidget *focus = QApplication::focusWidget();
    QVERIFY(focus != nullptr);
    QTest::keyClick(focus, Qt::Key_7);
    QVERIFY2(w.w.isEditing(), focus->metaObject()->className());
    QCOMPARE(w.w.cellEditor()->text(), QStringLiteral("7"));
}


// Save on a workbook that was never saved asks for a name (as Save As does) and writes an .xlsx; opening it again gives the same cells, and the window then has that file.
void CrunchEditTests::saveOnANewWorkbookGoesToSaveAs()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("12"));
    e.select(QStringLiteral("A2"));
    e.enter(QStringLiteral("hello"));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("=A1+1"));
    QVERIFY(e.settle());
    const QString name = QStringLiteral("hello");   // (the name offered comes from the first cell that holds words: the numbers before it are passed over)
    const QString target = e.folder.dir.filePath(QStringLiteral("made"));   // (no ending: .xlsx is added)
    QString startName;
    e.win.w.setSavePicker([&](const QString &start, const QString &) {
        startName = start;
        return target;
    });
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    e.win.w.act(QStringLiteral("file.save"))->trigger();
    QVERIFY(savedOk(saved));
    QCOMPARE(startName, name + QStringLiteral(".xlsx"));
    const QString written = target + QStringLiteral(".xlsx");
    QVERIFY(QFileInfo::exists(written));
    QCOMPARE(e.win.w.filePath(), written);
    QVERIFY(!e.win.w.isModified());
    QCOMPARE(savedCell(written, QStringLiteral("A1")), QStringLiteral("n:12"));
    QCOMPARE(savedCell(written, QStringLiteral("A2")).mid(2), QStringLiteral("hello"));
    QVERIFY(savedCell(written, QStringLiteral("B1")).startsWith(QLatin1String("t:")) || savedCell(written, QStringLiteral("B1")).startsWith(QLatin1String("n:")));
    QFile file(written);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString copy = e.folder.write(QStringLiteral("copy.xlsx"), file.readAll());   // (a file that is open in a window is not opened in a second: its copy is)
    file.close();
    Window again;
    QVERIFY(again.open(copy));
    QCOMPARE(again.w.view()->sheet().textOf(0, 0, *again.w.view()->sheet().cellAt(0, 0)), QStringLiteral("12"));
    QCOMPARE(again.w.view()->sheet().textOf(0, 1, *again.w.view()->sheet().cellAt(0, 1)), QStringLiteral("13"));
}


// The defaults of a new workbook: the font, its size, and how many sheets it starts with.
void CrunchEditTests::aNewWorkbookStartsWithTheChosenFontSizeAndSheets()
{
    crunch::BlankDefaults d;
    d.font = QStringLiteral("Georgia");
    d.size = 13;
    d.sheets = 3;
    QMap<QString, QByteArray> parts;
    QVERIFY(jp::readZip(crunch::blankWorkbookBytes(d), parts));
    const QString book = QString::fromUtf8(parts.value(QStringLiteral("xl/workbook.xml")));
    QVERIFY2(book.contains(QLatin1String("name=\"Sheet3\"")) && !book.contains(QLatin1String("Sheet4")), qPrintable(book));
    const QString styles = QString::fromUtf8(parts.value(QStringLiteral("xl/styles.xml")));
    QVERIFY(styles.contains(QLatin1String("<sz val=\"13\"/><name val=\"Georgia\"/>")));
    QVERIFY(parts.contains(QStringLiteral("xl/worksheets/sheet3.xml")));
    // (a name or a count that makes no sense is the usual one)
    crunch::BlankDefaults bad;
    bad.font = QStringLiteral("<x>");
    bad.size = 0;
    bad.sheets = 9000;
    parts.clear();
    QVERIFY(jp::readZip(crunch::blankWorkbookBytes(bad), parts));
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("xl/styles.xml"))).contains(QLatin1String("<sz val=\"11\"/><name val=\"Calibri\"/>")));
    QVERIFY(!QString::fromUtf8(parts.value(QStringLiteral("xl/workbook.xml"))).contains(QLatin1String("Sheet256")));
}


// A new workbook prints on Letter in the United States and Canada and on A4 elsewhere, and the page setup shows centimeters outside the United States; a file with no page setup is Letter as before.
void CrunchEditTests::aNewWorkbooksPaperAndUnitsFollowTheRegion()
{
    struct Case { const char *locale; int paper; bool metric; };
    for (const Case &c : {Case{"en_US", 1, false}, Case{"en_CA", 1, true}, Case{"en_GB", 9, true}, Case{"en_AU", 9, true}, Case{"de_DE", 9, true}}) {
        PinnedLocale pinned{QLocale(QLatin1String(c.locale))};
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY2(e.win.w.session()->pages().sheet(0).paperSize == c.paper, c.locale);
        bool metric = !c.metric;
        e.win.w.setPageSetupAsker([&](PageSetupRequest *r) {
            metric = r->metric;
            return false;
        });
        e.win.w.act(QStringLiteral("pagesetup.dialog"))->trigger();
        QVERIFY2(metric == c.metric, c.locale);
    }
    QMap<QString, QByteArray> parts;
    QVERIFY(jp::readZip(crunch::blankWorkbookBytes(), parts));
    QVERIFY(!QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml"))).contains(QLatin1String("pageSetup")));
    crunch::BlankDefaults a4;
    a4.paperSize = 9;
    QVERIFY(jp::readZip(crunch::blankWorkbookBytes(a4), parts));
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml"))).contains(QLatin1String("<pageSetup paperSize=\"9\"/>")));
}


void CrunchEditTests::theWindowMakesNewWorkbooksFromTheSettings()
{
    Settings::get().setValue(QStringLiteral("crunch/newSheets"), 2);
    Settings::get().setValue(QStringLiteral("crunch/newFont"), QStringLiteral("Georgia"));
    EditWindow e;
    QVERIFY(e.openBlank());
    QCOMPARE(e.win.w.session()->sheetOrder().size(), 2);
    Settings::get().setValue(QStringLiteral("crunch/newSheets"), 1);
    Settings::get().setValue(QStringLiteral("crunch/newFont"), QStringLiteral("Calibri"));
}


// File > New makes a second window with a new workbook of its own, named after the first; closing a new workbook nobody changed asks nothing, and a changed one asks.
void CrunchEditTests::fileNewMakesAnotherWindowWithABlankWorkbook()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    const QString first = e.win.w.displayName();
    QVERIFY(first.startsWith(QLatin1String("Book")));
    const QList<QWidget *> before = QApplication::topLevelWidgets();
    e.win.w.act(QStringLiteral("file.new"))->trigger();
    CrunchWindow *second = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *c = qobject_cast<CrunchWindow *>(top); c && c != &e.win.w && !before.contains(top)) second = c;
    QVERIFY(second);
    QPointer<CrunchWindow> guard(second);
    second->setNotifier([](const QString &, const QString &) {});
    QVERIFY(QTest::qWaitFor([&] { return second->session() != nullptr && !second->isCalculating(); }, 20000));
    QCOMPARE(second->displayName(), QStringLiteral("Book%1").arg(first.mid(4).toInt() + 1));
    QVERIFY(second->windowTitle().startsWith(second->displayName()));
    QCOMPARE(e.win.w.displayName(), first);
    second->view()->selectCell(0, 0);
    QTest::keyClick(second->view(), Qt::Key_9);
    QVERIFY(second->isEditing());
    QTest::keyClick(second->cellEditor(), Qt::Key_Return);
    QVERIFY(second->isModified());
    QVERIFY(!e.win.w.isModified());
    // the changed one asks before it closes; the other one does not
    int asked = 0;
    second->setAsker([&](const QString &, const QString &) {
        ++asked;
        return CrunchWindow::Answer::Cancel;
    });
    QVERIFY(!second->close());
    QCOMPARE(asked, 1);
    second->setAsker([&](const QString &, const QString &) {
        ++asked;
        return CrunchWindow::Answer::Discard;
    });
    QVERIFY(second->close());
    QCOMPARE(asked, 2);
    QTRY_VERIFY(guard.isNull());
    e.win.w.setAsker([&](const QString &, const QString &) {
        ++asked;
        return CrunchWindow::Answer::Cancel;
    });
    e.win.w.setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(e.win.w.close());
    QCOMPARE(asked, 2);
}


// A file opened in a new window nobody has changed takes its place; once the new workbook has been changed, the file opens in a window of its own. A file that can't be read
// leaves the window with a new workbook again.
void CrunchEditTests::aFileOpenedInAnUnchangedNewWorkbookReplacesIt()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    QVERIFY(e.win.w.isUntouchedBlank());
    const QString book = e.folder.write(QStringLiteral("budget.xlsx"), editBook());
    QVERIFY(e.win.open(book));
    QVERIFY(!e.win.w.isUntouchedBlank());
    QCOMPARE(e.win.w.filePath(), book);
    QCOMPARE(e.shownAt(QStringLiteral("A2")), QStringLiteral("10"));
    QCOMPARE(e.win.w.displayName(), QStringLiteral("budget"));
    QVERIFY(e.win.w.windowTitle().startsWith(QStringLiteral("budget.xlsx")));
    // a changed new workbook keeps its window
    Window changed;
    QVERIFY(changed.openBlank());
    changed.w.view()->selectCell(0, 0);
    QTest::keyClick(changed.w.view(), Qt::Key_3);
    QTest::keyClick(changed.w.cellEditor(), Qt::Key_Return);
    QVERIFY(!changed.w.isUntouchedBlank());
    const QList<QWidget *> before = QApplication::topLevelWidgets();
    QVERIFY(changed.w.openFile(book));
    QVERIFY(changed.w.filePath().isEmpty());
    QVERIFY(changed.w.isModified());
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *c = qobject_cast<CrunchWindow *>(top); c && !before.contains(top)) {
            c->setAttribute(Qt::WA_DeleteOnClose, false);
            QVERIFY(c->filePath() == book);
            delete c;
        }
    // a file that is not a workbook: the new workbook comes back
    Window broken;
    QVERIFY(broken.openBlank());
    QSignalSpy bad(&broken.w, &CrunchWindow::loadFinished);
    QVERIFY(broken.w.openFile(e.folder.write(QStringLiteral("broken.xlsx"), QByteArray("not a zip"))));
    QVERIFY(bad.wait(20000));
    QVERIFY(bad.first().first().toBool() == false);
    QTRY_VERIFY(broken.w.session() != nullptr && broken.w.isUntouchedBlank());
}


// ---- what keeps a window from being left with nothing

QList<CrunchWindow *> CrunchEditTests::crunchWindows()
{
    QList<CrunchWindow *> all;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *c = qobject_cast<CrunchWindow *>(top)) all << c;
    return all;
}

CrunchWindow *CrunchEditTests::windowSince(const QList<CrunchWindow *> &before)
{
    for (CrunchWindow *c : crunchWindows())
        if (!before.contains(c)) return c;
    return nullptr;
}

// Closes the windows a test made (a window with changes is let go without asking).
void CrunchEditTests::closeSince(const QList<CrunchWindow *> &before)
{
    for (CrunchWindow *c : crunchWindows())
        if (!before.contains(c)) {
            c->setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Discard; });
            c->close();
        }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

// A window of its own, as File > New and Open make (it is deleted when it is closed), with a new workbook that is ready.
CrunchWindow *CrunchEditTests::readyNewWindow(QStringList *told)
{
    auto *w = new CrunchWindow();
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->setNotifier([told](const QString &title, const QString &text) { *told << title + QStringLiteral(": ") + text; });
    w->resize(1100, 640);
    w->show();
    QSignalSpy loaded(w, &CrunchWindow::loadFinished), done(w, &CrunchWindow::calculationFinished);
    if (!w->newBlank() || !loaded.wait(20000) || (done.isEmpty() && !done.wait(20000))) return nullptr;
    return w;
}

void CrunchEditTests::typeInto(CrunchWindow *w, const QString &ref, char key)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    w->view()->selectCell(r, c);
    QTest::keyClick(w->view(), key);
    QTest::keyClick(w->cellEditor(), Qt::Key_Return);
}


// A file that can't be read, opened from a window that holds a workbook (the second file on the command line, a recent file, File > Open), opens in a window made for it; that window goes
// after the message, and the window that was asked keeps its workbook. A window that had a new workbook, or none, has a new workbook that can be changed.
void CrunchEditTests::aFileThatCannotBeReadLeavesNoDeadWindow()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    const QString bad = e.folder.write(QStringLiteral("bad.xlsx"), QByteArray("this is not a zip file"));
    const QList<CrunchWindow *> before = crunchWindows();
    QVERIFY(e.win.w.openFile(bad));
    CrunchWindow *made = windowSince(before);
    QVERIFY(made);
    QPointer<CrunchWindow> guard(made);
    QTRY_VERIFY(guard.isNull());
    QCOMPARE(e.win.told.size(), 1);
    QVERIFY2(e.win.told.first().contains(QLatin1String("bad.xlsx")), qPrintable(e.win.told.first()));
    QCOMPARE(e.win.w.filePath(), e.path);
    QVERIFY(e.win.w.session() != nullptr);
    QCOMPARE(crunchWindows().size(), before.size());
    // a window that is not made for the file has a new workbook afterwards, in every case
    Window plain;
    QSignalSpy failed(&plain.w, &CrunchWindow::loadFinished);
    QVERIFY(plain.w.openFile(bad));
    QVERIFY(failed.wait(20000));
    QTRY_VERIFY(plain.w.session() != nullptr && plain.w.isUntouchedBlank());
    QVERIFY(plain.w.view()->cellsEnabled());
    Window blank;
    QVERIFY(blank.openBlank());
    QSignalSpy failedAgain(&blank.w, &CrunchWindow::loadFinished);
    QVERIFY(blank.w.openFile(bad));
    QVERIFY(failedAgain.wait(20000));
    QTRY_VERIFY(blank.w.session() != nullptr && blank.w.isUntouchedBlank());
    QCOMPARE(blank.w.filePath(), QString());
    closeSince(before);
}


// The numbers of new workbooks are taken by new workbooks only: a window made for a file does not use one, and a number is not given again.
void CrunchEditTests::bookNumbersAreForNewWorkbooksOnly()
{
    EditWindow e;
    QVERIFY(e.openBlank());
    const int n = e.win.w.displayName().mid(4).toInt();
    QVERIFY(n > 0);
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("1"));
    const QList<CrunchWindow *> before = crunchWindows();
    const QString file = e.folder.write(QStringLiteral("other.xlsx"), editBook());
    QVERIFY(e.win.w.openFile(file));
    CrunchWindow *forFile = windowSince(before);
    QVERIFY(forFile);
    QVERIFY(forFile->displayName() != QStringLiteral("Book%1").arg(n + 1));
    const QList<CrunchWindow *> beforeNew = crunchWindows();
    e.win.w.act(QStringLiteral("file.new"))->trigger();
    CrunchWindow *fresh = windowSince(beforeNew);
    QVERIFY(fresh);
    QCOMPARE(fresh->displayName(), QStringLiteral("Book%1").arg(n + 1));
    // closed, its number is not used again
    QPointer<CrunchWindow> guard(fresh);
    fresh->setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Discard; });
    fresh->close();
    QTRY_VERIFY(guard.isNull());
    const QList<CrunchWindow *> beforeLast = crunchWindows();
    e.win.w.act(QStringLiteral("file.new"))->trigger();
    CrunchWindow *last = windowSince(beforeLast);
    QVERIFY(last);
    QCOMPARE(last->displayName(), QStringLiteral("Book%1").arg(n + 2));
    closeSince(before);
}


// A save that waits for the calculation (the values of the sheet as a .csv) belongs to the workbook that asked: a file that takes the place of the new workbook is not written to it.
void CrunchEditTests::aWaitingSaveIsNotDoneForTheFileThatReplacesTheBlank()
{
    Folder folder;
    Window w;
    const QString csv = folder.dir.filePath(QStringLiteral("out.csv"));
    const QString book = folder.write(QStringLiteral("good.xlsx"), editBook());
    bool fired = false, waiting = false;
    connect(&w.w, &CrunchWindow::loadFinished, &w.w, [&](bool ok) {
        if (!ok || fired) return;
        fired = true;
        w.w.saveAs(csv);
        waiting = w.w.statusText().contains(QLatin1String("Saving when"));
        w.w.openFile(book);
    });
    QVERIFY(w.w.newBlank());
    QTRY_VERIFY(fired);
    QVERIFY(waiting);
    QTRY_VERIFY(w.w.filePath() == book && w.w.session() != nullptr && !w.w.isCalculating());
    QVERIFY2(!w.w.statusText().contains(QLatin1String("Saving")), qPrintable(w.w.statusText()));
    QVERIFY(!QFileInfo::exists(csv));
    QCOMPARE(w.told.size(), 0);
}


// A new workbook that is being saved is not given up for a file: the file opens in a window of its own.
void CrunchEditTests::aNewWorkbookBeingSavedKeepsItsWindow()
{
    Folder folder;
    Window w;
    QVERIFY(w.openBlank());
    QVERIFY(w.w.isUntouchedBlank());
    const QList<CrunchWindow *> before = crunchWindows();
    QVERIFY(w.w.saveAs(folder.dir.filePath(QStringLiteral("values.csv"))));
    QVERIFY(!w.w.isUntouchedBlank());
    QVERIFY(w.w.openFile(folder.write(QStringLiteral("good.xlsx"), editBook())));
    QVERIFY(windowSince(before) != nullptr);
    QVERIFY(w.w.filePath().isEmpty());
    closeSince(before);
}


// A file asked for while the new workbook is still getting ready takes its place.
void CrunchEditTests::aFileOpenedWhileTheNewWorkbookIsLoadingTakesItsPlace()
{
    Folder folder;
    Window w;
    const QList<CrunchWindow *> before = crunchWindows();
    QVERIFY(w.w.newBlank());
    QVERIFY(w.w.isUntouchedBlank());
    QVERIFY(w.open(folder.write(QStringLiteral("good.xlsx"), editBook())));
    QCOMPARE(crunchWindows().size(), before.size());
    QCOMPARE(QFileInfo(w.w.filePath()).fileName(), QStringLiteral("good.xlsx"));
    QVERIFY(w.w.windowTitle().startsWith(QStringLiteral("good.xlsx")));
    QVERIFY(w.w.session() != nullptr);
    QCOMPARE(w.told.size(), 0);
}


// Close asks to save a changed new workbook. Save, with no name given (the dialog is cancelled), keeps the window; and the close that asked is not left waiting: a later Save saves and
// leaves the window open. With a name, the workbook is saved and the window then closes.
void CrunchEditTests::closingAChangedNewWorkbookThroughSave()
{
    Folder folder;
    const QList<CrunchWindow *> before = crunchWindows();
    QStringList told;
    CrunchWindow *w = readyNewWindow(&told);
    QVERIFY(w);
    QPointer<CrunchWindow> guard(w);
    typeInto(w, QStringLiteral("A1"), '4');
    QVERIFY(w->isModified());
    int asked = 0;
    w->setAsker([&](const QString &, const QString &) {
        ++asked;
        return CrunchWindow::Answer::Save;
    });
    QString answer;
    w->setSavePicker([&](const QString &, const QString &) { return answer; });
    QVERIFY(!w->close());
    QCOMPARE(asked, 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(!guard.isNull());
    QVERIFY(w->isModified());
    // (the cancelled close is forgotten: a Save made now does not close the window)
    answer = folder.dir.filePath(QStringLiteral("kept.xlsx"));
    QSignalSpy saved(w, &CrunchWindow::saved);
    w->act(QStringLiteral("file.save"))->trigger();
    QVERIFY(savedOk(saved));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(!guard.isNull());
    QVERIFY(!w->isModified());
    // with a name given at once, the close saves and goes
    QStringList told2;
    CrunchWindow *second = readyNewWindow(&told2);
    QVERIFY(second);
    QPointer<CrunchWindow> guard2(second);
    typeInto(second, QStringLiteral("A1"), '6');
    const QString closing = folder.dir.filePath(QStringLiteral("closing.xlsx"));
    second->setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Save; });
    second->setSavePicker([&](const QString &, const QString &) { return closing; });
    QVERIFY(!second->close());
    QTRY_VERIFY(guard2.isNull());
    QVERIFY(QFileInfo::exists(closing));
    QCOMPARE(savedCell(closing, QStringLiteral("A1")), QStringLiteral("n:6"));
    QCOMPARE(told.size() + told2.size(), 0);
    closeSince(before);
}


// Ctrl+N (the shortcut of this computer) makes a window with a new workbook.
void CrunchEditTests::theNewShortcutMakesAWindow()
{
    Window w;
    QVERIFY(w.openBlank());
    w.w.activateWindow();
    const QList<CrunchWindow *> before = crunchWindows();
    const QKeyCombination k = QKeySequence(QKeySequence::New)[0];
    QTest::keyClick(&w.w, k.key(), k.keyboardModifiers());
    QTRY_VERIFY(windowSince(before) != nullptr);
    CrunchWindow *made = windowSince(before);
    QTRY_VERIFY(made->session() != nullptr);
    closeSince(before);
}


// Picking a file from the Open page closes that page, wherever the file ends up: in a window of its own, or in the window that already shows it.
// A file that can't be opened leaves the page up, to pick another.
void CrunchEditTests::aFileThatOpensElsewhereClosesTheFileScreen()
{
    EditWindow e;
    QVERIFY(e.open(editBook()));
    auto *screen = e.win.w.findChild<CrunchFileScreen *>();
    QVERIFY(screen);
    const QString other = e.folder.write(QStringLiteral("other.xlsx"), editBook());
    // Nothing there: the page stays.
    e.win.w.showFileScreen(QStringLiteral("open"));
    QVERIFY(!e.win.w.openFile(e.folder.dir.filePath(QStringLiteral("missing.xlsx"))));
    QVERIFY(screen->isVisible());
    // A window of its own.
    const QList<QWidget *> before = QApplication::topLevelWidgets();
    const int windows = crunchWindows().size();
    QVERIFY(e.win.w.openFile(other));
    QVERIFY(!screen->isVisible());
    CrunchWindow *second = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *c = qobject_cast<CrunchWindow *>(top); c && c != &e.win.w && !before.contains(top)) second = c;
    QVERIFY(second);
    QPointer<CrunchWindow> guard(second);
    const auto closeSecond = qScopeGuard([&] { if (guard) { guard->setAttribute(Qt::WA_DeleteOnClose, false); delete guard.data(); } });
    second->setNotifier([](const QString &, const QString &) {});
    QVERIFY(QTest::qWaitFor([&] { return second->session() != nullptr && !second->isCalculating(); }, 20000));
    // The window that already shows it comes forward.
    e.win.w.showFileScreen(QStringLiteral("open"));
    QVERIFY(e.win.w.openFile(other));
    QVERIFY(!screen->isVisible());
    QCOMPARE(crunchWindows().size(), windows + 1);
}

// Every card of every page of the File screen, in a wide window and a narrower one (the checks are in tests/cardchecks.h, which each app's tests use).
void CrunchEditTests::aCardsDescriptionFitsInsideItAndStaysClearOfItsChevron()
{
    Window w;
    QVERIFY(w.openBlank());
    jptest::checkFileScreenCards(&w.w, {QStringLiteral("new"), QStringLiteral("open"), QStringLiteral("info"), QStringLiteral("print"), QStringLiteral("export")}, 3);
}

// The same card with long German text, three in a row, at several widths: the row grows to the tallest card's text and each card shows all of its own.
void CrunchEditTests::cardsInARowKeepTheirTextWhateverTheLanguageOrWidth()
{
    for (const int width : {1000, 800, 640, 480, 300}) {
        QWidget host;
        auto *row = new CardRow(12);
        row->setContentsMargins(0, 0, 0, 0);
        host.setLayout(row);
        const QStringList titles = {QStringLiteral("Arbeitsmappe durchsuchen"), QStringLiteral("Eine Textdatei \u00F6ffnen"), QStringLiteral("Nicht gespeicherte Arbeit wiederherstellen")};
        const QStringList texts = {QStringLiteral("Eine Arbeitsmappe von Ihrem Computer \u00F6ffnen."),
                                   QStringLiteral("W\u00E4hlen Sie, wie die Spalten einer .csv- oder .txt-Datei gelesen werden, und \u00F6ffnen Sie sie dann."),
                                   QStringLiteral("Kopien nicht gespeicherter Arbeit \u00F6ffnen, die JeffCrunch aufbewahrt hat, als es unerwartet geschlossen wurde.")};
        QList<ActionCard *> cards;
        for (int i = 0; i < 3; ++i) {
            cards << new ActionCard(QStringLiteral("folder-open"), titles[i], texts[i], &host);
            row->addWidget(cards.last());
        }
        host.resize(width, 400);
        host.show();
        QTRY_VERIFY(host.isVisible() && cards.last()->width() > 0);
        QCoreApplication::processEvents();
        if (width <= 480) QVERIFY2(cards[0]->y() != cards[1]->y() || cards[1]->y() != cards[2]->y(), "three cards in a row of 480 pixels");
        if (width <= 300) QVERIFY2(cards[0]->y() != cards[1]->y() && cards[1]->y() != cards[2]->y(), "cards side by side in 300 pixels");
        for (auto *c : cards) {
            jptest::checkCard(c, QStringLiteral("German"));
            QVERIFY2(c->x() >= 0 && c->geometry().right() < width, "a card leaves its window");
            if (width >= 800) QCOMPARE(c->y(), cards.first()->y());   // (three side by side)
            for (auto *other : cards)
                if (other->y() == c->y()) QCOMPARE(other->height(), c->height());
        }
    }
}

// The New page of the File screen: its card leaves a new workbook nobody changed as it is (and closes the screen), and makes a window of its own when the workbook has been changed.
void CrunchEditTests::theFileScreensNewPageMakesABlankWorkbook()
{
    Window w;
    QVERIFY(w.openBlank());
    auto card = [&]() -> QAbstractButton * {
        w.w.showFileScreen(QStringLiteral("new"));
        auto *screen = w.w.findChild<CrunchFileScreen *>();
        if (!screen) return nullptr;
        for (auto *c : screen->findChildren<QAbstractButton *>())
            if (dynamic_cast<ActionCard *>(c) && c->text() == QLatin1String("Blank Workbook")) return c;
        return nullptr;
    };
    const QList<CrunchWindow *> before = crunchWindows();
    QAbstractButton *c = card();
    QVERIFY(c);
    c->click();
    QCOMPARE(crunchWindows().size(), before.size());
    QVERIFY(!w.w.findChild<CrunchFileScreen *>()->isVisible());
    const int n = w.w.displayName().mid(4).toInt();
    typeInto(&w.w, QStringLiteral("A1"), '1');
    c = card();
    QVERIFY(c);
    c->click();
    CrunchWindow *made = windowSince(before);
    QVERIFY(made);
    QCOMPARE(made->displayName(), QStringLiteral("Book%1").arg(n + 1));
    QTRY_VERIFY(made->session() != nullptr);
    closeSince(before);
}


// Esc while a save waits for the calculation stops the calculation and cancels the save, and says so; the save does not happen later when something finishes a calculation. A close that
// was waiting for that save asks again.
void CrunchEditTests::escCancelsASaveThatWaitsForTheCalculation()
{
    const int n = 2000;
    QString rows;
    for (int r = 1; r <= n; ++r)
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2+$D$1</f><v>-1</v></c>%2</row>").arg(r).arg(r == 1 ? QStringLiteral("<c r=\"D1\"><v>0</v></c>") : QString());
    const QByteArray book = buildXlsx({worksheet(rows)});
    for (const bool closing : {false, true}) {
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("book.xlsx")));
        int asked = 0;
        e.win.w.setAsker([&](const QString &, const QString &) { return ++asked == 1 ? CrunchWindow::Answer::Save : CrunchWindow::Answer::Cancel; });
        e.win.w.setAttribute(Qt::WA_DeleteOnClose, false);
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("1"));
        // The worker is held back from here to the end of what is checked, so that the calculation is going whatever the speed of the machine: it can neither be done before the save is
        // asked for nor finish while Esc is pressed. (The window is told it is calculating when the edit is made, and no batch is looked at while no event is handled.)
        std::unique_ptr<crunch::WorkbookLoader::Hold> held = e.win.w.workbookLoader().hold();
        QVERIFY(held);
        QVERIFY(e.win.w.isCalculating());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        if (closing) {
            e.win.w.close();                                  // (the question is answered with Save: the save waits for the calculation)
            QCOMPARE(asked, 1);
        } else {
            QVERIFY(e.win.w.save());
        }
        QVERIFY(e.win.w.isCalculating());
        QVERIFY(e.win.w.statusText().contains(QLatin1String("calculation")));
        QTest::keyClick(&e.win.w, Qt::Key_Escape);
        QVERIFY(!e.win.w.isCalculating());
        QVERIFY2(e.win.w.statusText().contains(QLatin1String("save"), Qt::CaseInsensitive), qPrintable(e.win.w.statusText()));
        QCOMPARE(asked, closing ? 2 : 0);                    // (the close that was waiting asks again, and the answer to that is Cancel)
        QVERIFY(e.win.w.isVisible());
        held.reset();
        QTRY_VERIFY(e.win.w.loaded()->calcIdle.load());
        // something finishes a calculation: the save that was cancelled does not happen
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("2"));
        QVERIFY(e.settle());
        QCOMPARE(saved.count(), 0);
        QVERIFY(e.win.w.isModified());
        QVERIFY(e.win.w.isVisible());
        QVERIFY(!e.win.w.isSaving());
    }
}


// The first cell of a shared formula typed over, and the workbook saved: the cells that shared its formula keep theirs (each written out), with the results the worker gave them.
void CrunchEditTests::aSharedFormulaSurvivesItsFirstCellBeingTypedOver()
{
    QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f t=\"shared\" ref=\"B1:B4\" si=\"0\">A1*2</f><v>2</v></c></row>");
    for (int r = 2; r <= 4; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f t=\"shared\" si=\"0\"/><v>%2</v></c></row>").arg(r).arg(r * 2);
    EditWindow e;
    QVERIFY(e.open(buildXlsx({worksheet(rows)})));
    e.select(QStringLiteral("B1"));
    e.enter(QStringLiteral("99"));
    e.select(QStringLiteral("A3"));
    e.enter(QStringLiteral("30"));
    QVERIFY(e.settle());
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    QVERIFY(e.win.w.save());
    QVERIFY2(savedOk(saved), "the save failed");
    QCOMPARE(saved.first().at(1).toBool(), true);
    Package p;
    QVERIFY(p.readLazyFile(e.path));
    Workbook b;
    QVERIFY(b.open(p));
    Sheet s;
    QVERIFY(b.readSheet(0, &s));
    QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("B1")), QStringLiteral("n:99"));
    QVERIFY(!at(s, QStringLiteral("B1"))->hasFormula());
    for (const int r : {2, 3, 4}) {
        const std::optional<Cell> c = at(s, QStringLiteral("B%1").arg(r));
        QVERIFY(c && c->hasFormula());
        QCOMPARE(s.formulaText(*c), QStringLiteral("A%1*2").arg(r));
    }
    QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("B3")), QStringLiteral("n:60"));
    QCOMPARE(show(s, b.sharedStrings(), QStringLiteral("B2")), QStringLiteral("n:4"));
}


// Only the results the edit changed are written: a formula that is worked out again with the value the engine gave it before keeps the result the file stored (the engine's differences from
// the program that wrote the file are not made into changes).
void CrunchEditTests::onlyTheResultsTheEditChangedAreWritten()
{
    // A1 is 1; B1 = A1*0 and C1 = A1*2, both stored as 999 (which the engine does not give)
    const QByteArray book = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f>A1*0</f><v>999</v></c><c r=\"C1\"><f>A1*2</f><v>999</v></c></row>"))});
    EditWindow e;
    QVERIFY(e.open(book));
    QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:0"));
    QCOMPARE(e.valueAt(QStringLiteral("C1")), QStringLiteral("n:2"));
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    auto savedValue = [&](const QString &ref) -> QString {
        Package p;
        Workbook b;
        Sheet s;
        if (!p.readLazyFile(e.path) || !b.open(p) || !b.readSheet(0, &s)) return QStringLiteral("the file does not open");
        return show(s, b.sharedStrings(), ref);
    };
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("5"));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("C1")), QStringLiteral("n:10"));
    QVERIFY(e.win.w.save());
    QVERIFY2(savedOk(saved), "the save failed");
    QCOMPARE(savedValue(QStringLiteral("A1")), QStringLiteral("n:5"));
    QCOMPARE(savedValue(QStringLiteral("C1")), QStringLiteral("n:10"));    // the engine changed it
    QCOMPARE(savedValue(QStringLiteral("B1")), QStringLiteral("n:999"));   // worked out again, and the same (0): the file's own stays
    // typed back: C1 is what the engine says again (2), B1 still the file's
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("1"));
    QVERIFY(e.settle());
    QVERIFY(e.win.w.save());
    QVERIFY2((saved.count() == 2 || saved.wait(20000)) && saved.last().value(1).toBool(), "the save failed");
    QCOMPARE(savedValue(QStringLiteral("C1")), QStringLiteral("n:2"));
    QCOMPARE(savedValue(QStringLiteral("B1")), QStringLiteral("n:999"));
}


// A workbook with macros is saved as a .xlsm with its macros as they were, and cannot be given another ending.
// What Undo of an edit of lines holds of the formulas as they were held (the id frame's `goneHeld` and `wasHeld`) is counted in the step's bytes, else the limit that makes a big step ask first
// would not see them.
void CrunchEditTests::theBytesOfAStructuralStepCountTheFormulasHeldInIds()
{
    const QString text(1000, QLatin1Char('x'));
    for (const int which : {0, 1}) {
        jp::crunch::StructChange change;
        const qint64 empty = change.bytes();
        jp::office::sheet::Calculation::EditRecord::HeldText held;
        held.text = text;
        held.has = true;
        std::vector<jp::office::sheet::Calculation::EditRecord::HeldText> &list = which == 0 ? change.record.goneHeld : change.record.wasHeld;
        list.push_back(held);
        list.push_back(held);
        QVERIFY2(change.bytes() - empty >= 2 * (qint64(sizeof(held)) + 2000), qPrintable(QStringLiteral("held %1: %2 bytes more").arg(which).arg(change.bytes() - empty)));
    }
}


// The formula as it is held, which a cell's content carries in the id frame, counts in the bytes of a step that holds it (the limit that makes a big step ask first reads them).
void CrunchEditTests::theBytesOfACellsContentCountTheFormulaAsItIsHeld()
{
    jp::office::sheet::Calculation::CellContent c;
    c.exists = c.isFormula = true;
    c.formula = QStringLiteral("A1+B1");
    const qint64 without = jp::crunch::contentBytes(c);
    c.hasHeld = true;
    c.held = QString(1000, QLatin1Char('x'));
    c.heldEpochs = {1, 2, 3};
    QVERIFY2(jp::crunch::contentBytes(c) - without >= 2000 + 12, qPrintable(QString::number(jp::crunch::contentBytes(c) - without)));
}

// Saves the window's workbook and reads the saved file's parts.
bool CrunchEditTests::saveParts(EditWindow &e, QMap<QString, QByteArray> *parts)
{
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    if (!e.win.w.save() || !savedOk(saved)) return false;
    QFile f(e.path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    parts->clear();
    return readZip(f.readAll(), *parts);
}

QByteArray CrunchEditTests::stopgapBook()
{
    const QString rows = QStringLiteral(
        "<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f t=\"shared\" ref=\"B1:B3\" si=\"0\">A1*2</f><v>2</v></c><c r=\"C1\"><f ca=\"1\">NOW()</f><v>45000</v></c><c r=\"D1\"><f>SUM(A1:A3)</f><v>6</v></c></row>"
        "<row r=\"2\"><c r=\"A2\"><v>2</v></c><c r=\"B2\"><f t=\"shared\" si=\"0\"/><v>4</v></c></row>"
        "<row r=\"3\"><c r=\"A3\"><v>3</v></c><c r=\"B3\"><f t=\"shared\" si=\"0\"/><v>6</v></c></row>"
        "<row r=\"6\"><c r=\"A6\"><v>6</v></c><c r=\"B6\"><f>A6+1</f><v>7</v></c><c r=\"F6\"><f t=\"dataTable\" ref=\"F6:F7\" r1=\"A6\"/><v>5</v></c></row>"
        "<row r=\"7\"><c r=\"F7\"><v>8</v></c></row>");
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

// A row put in below the first rows, and the file saved: a formula that reads only the rows above keeps its volatile mark and its result; the one that moved is written whole, with its result; and a
// data table is still one (read back).
void CrunchEditTests::aSaveAfterARowWasPutInKeepsWhatDidNotMoveAndWritesWhatDid()
{
    EditWindow e;
    QVERIFY(e.open(stopgapBook()));
    QVERIFY(e.settle());
    QVERIFY(e.win.w.session()->insertRows(0, 4, 1).ok);
    QVERIFY(e.settle());
    QMap<QString, QByteArray> parts;
    QVERIFY(saveParts(e, &parts));
    const QByteArray sheet = parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY(!sheet.isEmpty());
    QVERIFY2(sheet.contains("ca=\"1\""), sheet.constData());                      // (the volatile formula)
    QVERIFY2(sheet.contains("<f>SUM(A1:A3)</f><v>6</v>"), sheet.constData());       // (and the result the file had)
    QVERIFY2(sheet.contains("<f>A7+1</f><v>7</v>"), sheet.constData());             // (the one that moved with its row: written whole, with its result)
    QVERIFY2(sheet.contains("t=\"dataTable\"") && !sheet.contains("TABLE("), sheet.constData());   // (a data table stays one)
    Window second;
    QVERIFY(second.open(e.copyOfFile()));
    QCOMPARE(savedFormula(e.path, QStringLiteral("B7")), QStringLiteral("A7+1"));
}

// A formula written whole whose result the window does not have (the worker has not told it) asks for a full calculation when the file is opened, and the saved workbook says so; A formula the saver rewrites (it reads cells that moved) keeps the result the file has for it, and a workbook the worker has worked out does not ask.
void CrunchEditTests::aFormulaWrittenWholeWithNoKnownResultAsksForAFullCalculationOnLoad()
{
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f>A1*2</f><v>2</v></c></row><row r=\"2\"><c r=\"A2\"><v>2</v></c><c r=\"C2\"><f>A2+1</f><v>3</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(sheettest::buildXlsx({sheettest::worksheet(rows)})));
        QVERIFY(e.settle());
        // a formula typed (written whole), the result of which the window's store does not have
        e.select(QStringLiteral("D5"));
        e.enter(QStringLiteral("=A1+A2"));
        QVERIFY(e.settle());
        QVERIFY(const_cast<jp::grid::ValueStore &>(e.win.w.values()).erase(0, 4, 3));
        QVERIFY(e.win.w.session()->insertRows(0, 0, 1).ok);   // (both formulas read cells that moved)
        QVERIFY(e.settle());
        crunch::EditSession::Snapshot snap;
        QString why;
        QVERIFY2(e.win.w.session()->takeSnapshot(&snap, &why), qPrintable(why));
        bool withoutResult = false;
        for (const auto &c : snap.changes.sheets[0].cells) withoutResult = withoutResult || (c.isFormula && !c.hasResult);
        QVERIFY(withoutResult);
        QVERIFY(snap.changes.fullCalcOnLoad);
        QMap<QString, QByteArray> parts;
        QVERIFY(saveParts(e, &parts));
        QVERIFY2(parts.value(QStringLiteral("xl/workbook.xml")).contains("fullCalcOnLoad=\"1\""), parts.value(QStringLiteral("xl/workbook.xml")).constData());
        QVERIFY2(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("<f>A3+1</f>"), parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).constData());
        QVERIFY2(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("<f>A2*2</f><v>2</v>"), parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).constData());   // (the saver's: the file's result)
    }
}

// A name with every line of it deleted and the sheet renamed after is the same text before the save and after the file is read again (`Sheet1!#REF!`: the dead part keeps the title it was written with), in both
// ways of holding the formulas; a name that is alive follows the rename.
void CrunchEditTests::aNameWithDeadLinesIsTheSameTextAfterASaveAndReopeningAsBefore()
{
    {
        QStringList cells;
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c></row><row r=\"4\"><c r=\"A4\"><v>4</v></c></row><row r=\"5\"><c r=\"A5\"><v>5</v></c></row><row r=\"7\"><c r=\"A7\"><v>7</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(),
                                            QStringLiteral("<definedName name=\"Dead\">Sheet1!$A$3:$A$5</definedName><definedName name=\"Live\">Sheet1!$A$7</definedName>"))));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->deleteRows(0, 2, 3).ok);
        QVERIFY(s->renameSheet(0, QStringLiteral("Edited Sheet")).ok);
        QVERIFY(e.settle());
        QString deadBefore, liveBefore;
        QVERIFY(s->calculation()->nameText(-1, QStringLiteral("Dead"), &deadBefore));
        QVERIFY(s->calculation()->nameText(-1, QStringLiteral("Live"), &liveBefore));
        QCOMPARE(deadBefore, QStringLiteral("Sheet1!#REF!"));
        QMap<QString, QByteArray> parts;
        QVERIFY(saveParts(e, &parts));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QVERIFY(second.w.session() && second.w.session()->calculation());
        QString deadAfter, liveAfter;
        QVERIFY(second.w.session()->calculation()->nameText(-1, QStringLiteral("Dead"), &deadAfter));
        QVERIFY(second.w.session()->calculation()->nameText(-1, QStringLiteral("Live"), &liveAfter));
        QCOMPARE(deadAfter, deadBefore);
        QCOMPARE(liveAfter, liveBefore);
        QVERIFY2(liveBefore.contains(QLatin1String("Edited Sheet")), qPrintable(liveBefore));
    }
}

// Which sheets are written: only those whose formulas can have changed (the sheet edited, and those that name it), and not a sheet where the rows were put in and taken out again. The saver
// rewrites the formulas, so none is among the cells the workbook lists as changed, and the sheet that reads nothing that moved is the file's, byte for byte.
void CrunchEditTests::aSaveWritesNoFormulaOfASheetThatTheEditDidNotMoveNorOfOnePutBack()
{
    EditWindow e;
    const QByteArray one = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f>A1+1</f><v>2</v></c></row><row r=\"2\"><c r=\"A2\"><v>5</v></c><c r=\"B2\"><f>A2*2</f><v>10</v></c></row>"));
    const QByteArray reader = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>Sheet1!A2+1</f><v>6</v></c></row>"));
    const QByteArray alone = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>3</v></c><c r=\"B1\"><f>A1+1</f><v>4</v></c></row>"));
    const QByteArray book = sheettest::buildXlsx({one, reader, alone});
    QVERIFY(e.open(book));
    QVERIFY(e.settle());
    crunch::EditSession *s = e.win.w.session();
    QVERIFY(s->insertRows(0, 1, 1).ok);   // between the rows of Sheet1
    QVERIFY(e.settle());
    crunch::EditSession::Snapshot snap;
    QString why;
    QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
    QVERIFY(snap.changes.rewriteFormulas);
    for (int sheet = 0; sheet < 3; ++sheet) QVERIFY2(!snap.changes.sheets.count(sheet) || snap.changes.sheets[sheet].cells.empty(), qPrintable(QString::number(sheet)));   // (no formula is listed)
    // put back: nothing is written, though a row was put in
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    crunch::EditSession::Snapshot after;
    QVERIFY2(s->takeSnapshot(&after, &why), qPrintable(why));
    QVERIFY(after.changes.edits.empty());
    for (int sheet = 0; sheet < 3; ++sheet) QVERIFY2(!after.changes.sheets.count(sheet) || after.changes.sheets[sheet].cells.empty(), qPrintable(QString::number(sheet)));
    // and the file of a window that kept the row in
    EditWindow f;
    QVERIFY(f.open(book));
    QVERIFY(f.settle());
    QVERIFY(f.win.w.session()->insertRows(0, 1, 1).ok);
    QVERIFY(f.settle());
    QMap<QString, QByteArray> parts;
    QVERIFY(saveParts(f, &parts));
    QMap<QString, QByteArray> original;
    QVERIFY(readZip(book, original));
    QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("<f>A3*2</f><v>10</v>"));   // (the sheet edited: the formula that reads the row that moved)
    QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet2.xml")).contains("<f>Sheet1!A3+1</f><v>6</v>"));   // (the sheet that names it)
    QCOMPARE(parts.value(QStringLiteral("xl/worksheets/sheet3.xml")), original.value(QStringLiteral("xl/worksheets/sheet3.xml")));   // (the third reads only itself)
}

CrunchEditTests::Dump CrunchEditTests::dumpOfWindow(EditWindow &e)
{
    Dump d;
    auto hold = e.win.w.workbookLoader().hold();
    const Calculation *calc = hold->calculation();
    for (int i = 0; i < calc->sheetCount(); ++i) dumpSheet(&d, i, calc->sheet(i), calc->sheet(i).cells);
    return d;
}

CrunchEditTests::Dump CrunchEditTests::dumpOfFile(const QString &path)
{
    Dump d;
    Package p;
    QString why;
    if (!p.readLazyFile(path, &why)) return d;
    Workbook b;
    if (!b.open(p, &why)) return d;
    for (int i = 0; i < b.info().sheets.size(); ++i) {
        Sheet s;
        if (b.readSheet(i, &s)) dumpSheet(&d, i, s, s.cells);
    }
    return d;
}

// Two sheets with formulas of every kind of reference, a shared family on each, and the other sheet read.
QByteArray CrunchEditTests::editsBook()
{
    // (built by plain appends: the macOS compiler planted a trap in the earlier form, chained arg() calls inside a conditional appended to the row)
    QString one, two;
    for (int r = 1; r <= 12; ++r) {
        const QString n = QString::number(r);
        one += QLatin1String("<row r=\"") + n + QLatin1String("\"><c r=\"A") + n + QLatin1String("\"><v>") + n + QLatin1String("</v></c><c r=\"B") + n + QLatin1String("\"><v>")
            + QString::number(r * 2) + QLatin1String("</v></c>");
        if (r == 1) one += QLatin1String("<c r=\"C1\"><f t=\"shared\" ref=\"C1:C12\" si=\"0\">A1+B1</f><v>3</v></c>");
        else one += QLatin1String("<c r=\"C") + n + QLatin1String("\"><f t=\"shared\" si=\"0\"/><v>") + QString::number(r * 3) + QLatin1String("</v></c>");
        one += QLatin1String("<c r=\"D") + n + QLatin1String("\"><f>SUM(A$1:A") + n + QLatin1String(")</f><v>1</v></c><c r=\"E") + n + QLatin1String("\"><f>Sheet2!A")
            + QString::number(1 + r % 8) + QLatin1String("*2</f><v>1</v></c></row>");
    }
    one += QStringLiteral("<row r=\"13\"><c r=\"A13\"><f>SUM(Sheet2!A:A)</f><v>1</v></c><c r=\"B13\"><f>SUM(B1:B12)</f><v>1</v></c><c r=\"C13\"><f>$A$1+C$5</f><v>1</v></c><c r=\"D13\"><f ca=\"1\">IF(A1&gt;5,B2,B3)+NOW()</f><v>1</v></c><c r=\"E13\"><f>COUNT(2:4)</f><v>1</v></c></row>");
    for (int r = 1; r <= 8; ++r) {
        const QString n = QString::number(r);
        two += QLatin1String("<row r=\"") + n + QLatin1String("\"><c r=\"A") + n + QLatin1String("\"><v>") + n + QLatin1String("</v></c>");
        if (r == 1) two += QLatin1String("<c r=\"B1\"><f t=\"shared\" ref=\"B1:B8\" si=\"0\">Sheet1!A1+A1</f><v>2</v></c>");
        else two += QLatin1String("<c r=\"B") + n + QLatin1String("\"><f t=\"shared\" si=\"0\"/><v>") + QString::number(r * 2) + QLatin1String("</v></c>");
        two += QLatin1String("<c r=\"C") + n + QLatin1String("\"><f>SUM(Sheet1!B1:B12)+A") + n + QLatin1String("</f><v>1</v></c><c r=\"D") + n + QLatin1String("\"><f>A") + n + QLatin1String("+B") + n
            + QLatin1String("</f><v>1</v></c></row>");
    }
    return sheettest::buildXlsx({sheettest::worksheet(one), sheettest::worksheet(two)});
}

// Makes `count` random edits of rows and columns in the window (Undo and Redo among them), the file saved after every `saveEvery` of them (0: only at the end); returns whether the file read again
// has the formulas and numbers the window has. With the formulas in ids and no save before the end, no formula is among the cells the workbook lists as changed.
void CrunchEditTests::randomEditsThenSave(quint32 seed, int count, int saveEvery)
{
    EditWindow e;
    QVERIFY(e.open(editsBook()));
    QVERIFY(e.settle());
    crunch::EditSession *s = e.win.w.session();
    quint32 state = seed * 2654435761u + 12345u;
    auto next = [&](quint32 below) {
        state = state * 1664525u + 1013904223u;
        return (state >> 8) % below;
    };
    int made = 0;
    for (int i = 0; i < count; ++i) {
        const int sheet = int(next(2));
        const quint32 count1 = 1 + next(2);
        const quint32 pick = next(16);
        if (pick < 6) made += s->insertRows(sheet, next(16), count1).ok ? 1 : 0;
        else if (pick < 8) made += s->deleteRows(sheet, next(40), count1).ok ? 1 : 0;
        else if (pick < 11) made += s->insertColumns(sheet, next(7), count1).ok ? 1 : 0;
        else if (pick < 12) made += s->deleteColumns(sheet, next(30), count1).ok ? 1 : 0;
        else if (pick < 14) e.win.w.undoStack()->undo();
        else e.win.w.undoStack()->redo();
        if (saveEvery > 0 && i % saveEvery == saveEvery - 1 && i + 1 < count) {
            QVERIFY2(e.settle(), qPrintable(QStringLiteral("seed %1, after edit %2: calculating %3").arg(seed).arg(i).arg(e.win.w.isCalculating())));
            QMap<QString, QByteArray> parts;
            QVERIFY(saveParts(e, &parts));
        }
    }
    QVERIFY(made > count / 4);
    QVERIFY(e.settle());
    if (saveEvery == 0) {
        crunch::EditSession::Snapshot snap;
        QString why;
        QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
        QVERIFY(snap.changes.rewriteFormulas);
        for (const auto &entry : snap.changes.sheets)
            for (const auto &c : entry.second.cells) QVERIFY2(!c.isFormula, qPrintable(QStringLiteral("sheet %1 row %2 col %3").arg(entry.first).arg(c.row).arg(c.col)));
    }
    QMap<QString, QByteArray> parts;
    QVERIFY(saveParts(e, &parts));
    const Dump live = dumpOfWindow(e), file = dumpOfFile(e.path);
    QVERIFY2(live.formulas.size() > 10, qPrintable(QString::number(live.formulas.size())));
    for (auto it = live.formulas.begin(); it != live.formulas.end(); ++it)
        QVERIFY2(file.formulas.value(it.key(), QStringLiteral("-")) == it.value(), qPrintable(QStringLiteral("seed %1, cell %2: the window has '%3', the file '%4'").arg(seed).arg(it.key(), it.value(), file.formulas.value(it.key(), QStringLiteral("-")))));
    QCOMPARE(file.formulas.size(), live.formulas.size());
    QCOMPARE(file.numbers, live.numbers);
}

// Five hundred random edits of rows and columns on a small workbook, saved once and read again, every formula and every number of the file is the window's. The workbook lists no formula among the cells it changed (the saver writes them).
void CrunchEditTests::fiveHundredRandomEditsSavedAndReadAgainAreTheWindowsState()
{
    for (const quint32 seed : {1u, 2u}) randomEditsThenSave(seed, 500, 0);
}

// The same with the file saved every thirty edits: each save is of the edits since the one before, from the file as that left it, and Undo made after a save is of the rows the file lost.
void CrunchEditTests::editsSavedInStagesGiveTheWindowsStateEachTime()
{
    for (const quint32 seed : {3u, 4u}) randomEditsThenSave(seed, 300, 30);
}

// A row put in and the file saved, and the row taken out again by Undo: the next save has the formulas as they were before it (a delete that a save has seen cannot be undone, so only a put-in row comes
// out this way).
void CrunchEditTests::aRowPutInAndSavedThenUndoneWritesTheFormulasAsTheyWere()
{
    {
        EditWindow e;
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f>SUM(A1:A5)</f><v>15</v></c><c r=\"C1\"><f>A3*2</f><v>6</v></c></row>"
                                            "<row r=\"2\"><c r=\"A2\"><v>2</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c></row><row r=\"4\"><c r=\"A4\"><v>4</v></c></row><row r=\"5\"><c r=\"A5\"><v>5</v></c></row>");
        QVERIFY(e.open(sheettest::buildXlsx({sheettest::worksheet(rows)})));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->insertRows(0, 2, 1).ok);
        QVERIFY(e.settle());
        QMap<QString, QByteArray> parts;
        QVERIFY(saveParts(e, &parts));
        QCOMPARE(savedFormula(e.path, QStringLiteral("C1")), QStringLiteral("A4*2"));
        QCOMPARE(savedFormula(e.path, QStringLiteral("B1")), QStringLiteral("SUM(A1:A6)"));
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(saveParts(e, &parts));
        QVERIFY2(savedFormula(e.path, QStringLiteral("C1")) == QStringLiteral("A3*2"), qPrintable(savedFormula(e.path, QStringLiteral("C1"))));
        QCOMPARE(savedFormula(e.path, QStringLiteral("B1")), QStringLiteral("SUM(A1:A5)"));
    }
}

// After a save the next edits are made against the file as it is: a row put in, saved, and another put in, saved, is what one save of both would give.
void CrunchEditTests::twoSavesOfRowsPutInGiveWhatOneSaveGives()
{
    QString last;
    {
        for (const int stages : {1, 2}) {
            EditWindow e;
            QVERIFY(e.open(stopgapBook()));
            QVERIFY(e.settle());
            QVERIFY(e.win.w.session()->insertRows(0, 4, 1).ok);
            QMap<QString, QByteArray> parts;
            if (stages == 2) {
                QVERIFY(e.settle());
                QVERIFY(saveParts(e, &parts));
            }
            QVERIFY(e.win.w.session()->insertRows(0, 0, 2).ok);
            QVERIFY(e.settle());
            QVERIFY(saveParts(e, &parts));
            const QByteArray sheet = parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
            QVERIFY2(sheet.contains("<f>A9+1</f><v>7</v>") && sheet.contains("<f>SUM(A3:A5)</f><v>6</v>") && sheet.contains("ca=\"1\""), sheet.constData());
            // (the answer NOW gives is the one of the moment of each save, so it is left out of the comparison)
            QString same = QString::fromUtf8(sheet);
            same.replace(QRegularExpression(QStringLiteral("(NOW\\(\\)</f><v>)[^<]*")), QStringLiteral("\\1-"));
            if (stages == 1) last = same;
            else QCOMPARE(same, last);
        }
    }
}


// ---- round 7 review: reference through several sheets, cached values, and the families a sheet keeps
// The cached value of a cell as the saved sheet's XML has it (the bytes, not what the program reads from them); "" for none.
QString CrunchEditTests::rawValue(const QMap<QString, QByteArray> &parts, const QString &ref, int sheet)
{
    const QString xml = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet%1.xml").arg(sheet)));
    const QRegularExpression re(QStringLiteral("<c r=\"%1\"[^>]*>(?:(?!</c>).)*?<v>([^<]*)</v>").arg(ref), QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = re.match(xml);
    return m.hasMatch() ? m.captured(1) : QString();
}

QByteArray CrunchEditTests::sumBook()
{
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row><row r=\"2\"><c r=\"A2\"><v>2</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c></row>"
                                        "<row r=\"4\"><c r=\"A4\"><f>SUM(A1:A3)</f><v>6</v></c><c r=\"B4\"><f>A4*2</f><v>12</v></c></row>");
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

// A reference through several sheets ("Sheet1:Sheet3!A1:A3") follows the rows put in and taken out of the sheets it spans, in the file as it does in the window (the saver follows it edit by edit, as the
// window does, since the sheets have each an order of their own).
void CrunchEditTests::aReferenceThroughSeveralSheetsFollowsTheEditsInTheSavedFile()
{
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row><row r=\"2\"><c r=\"A2\"><v>2</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c></row>");
        const QString third = rows + QStringLiteral("<row r=\"4\"><c r=\"B4\"><f>SUM(Sheet1:Sheet3!A1:A3)</f><v>18</v></c><c r=\"C4\"><f>Sheet1:Sheet3!A2+A1</f><v>5</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(sheettest::buildXlsx({sheettest::worksheet(rows), sheettest::worksheet(rows), sheettest::worksheet(third)})));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(1, 1, 1).ok);   // inside the range, on the sheet between
        QVERIFY(s->deleteRows(0, 0, 1).ok);   // the first row of the first sheet
        QVERIFY(s->insertColumns(2, 0, 1).ok);
        QVERIFY(e.settle());
        QMap<QString, QByteArray> parts;
        QVERIFY(saveParts(e, &parts));
        const Dump live = dumpOfWindow(e), file = dumpOfFile(e.path);
        QVERIFY(live.formulas.size() >= 2);
        QCOMPARE(live.formulas.value(QStringLiteral("2 3 3")), QStringLiteral("Sheet1:Sheet3!A2+B1"));   // (the reference through the sheets stays; the plain one follows the column put in)
        for (auto it = live.formulas.begin(); it != live.formulas.end(); ++it)
            QVERIFY2(file.formulas.value(it.key(), QStringLiteral("-")) == it.value(), qPrintable(QStringLiteral("cell %1: the window has '%2', the file '%3'").arg(it.key(), it.value(), file.formulas.value(it.key(), QStringLiteral("-")))));
    }
}

// The cached value of a formula in the file is the window's: a number typed into a row put in inside a sum, and a summed row deleted (read from the bytes of the saved sheet).
void CrunchEditTests::theCachedValueOfAMovedFormulaIsTheWindowsAfterATypedRowAndADeletedRow()
{
    {
        {
            EditWindow e;
            QVERIFY(e.open(sumBook()));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->insertRows(0, 1, 1).ok);
            QVERIFY(s->type(0, 1, 0, QStringLiteral("10")).ok);
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("A5")), QStringLiteral("n:16"));
            QMap<QString, QByteArray> parts;
            QVERIFY(saveParts(e, &parts));
            QVERIFY2(rawValue(parts, QStringLiteral("A5"), 1) == QStringLiteral("16") && rawValue(parts, QStringLiteral("B5"), 1) == QStringLiteral("32"), qPrintable(QStringLiteral("%1 %2").arg(rawValue(parts, QStringLiteral("A5"), 1), rawValue(parts, QStringLiteral("B5"), 1))));
        }
        {
            EditWindow e;
            QVERIFY(e.open(sumBook()));
            QVERIFY(e.settle());
            QVERIFY(e.win.w.session()->deleteRows(0, 1, 1).ok);
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:4"));
            QMap<QString, QByteArray> parts;
            QVERIFY(saveParts(e, &parts));
            QVERIFY2(rawValue(parts, QStringLiteral("A3"), 1) == QStringLiteral("4") && rawValue(parts, QStringLiteral("B3"), 1) == QStringLiteral("8"), qPrintable(QStringLiteral("%1 %2").arg(rawValue(parts, QStringLiteral("A3"), 1), rawValue(parts, QStringLiteral("B3"), 1))));
        }
    }
}

// With the calculation by hand the worker does not work a moved formula out again: the file either holds the window's value or asks to be worked out when it is opened.
void CrunchEditTests::aFormulaNotWorkedOutAfterAMoveHasTheRightValueOrAsksForACalculation()
{
    {
        EditWindow e;
        QVERIFY(e.open(sumBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        crunch::CalcSettings now = s->calcSettings();
        now.mode = jp::office::sheet::CalcMode::Manual;
        QVERIFY(s->setCalcSettings(now).ok);
        QVERIFY(s->insertRows(0, 1, 1).ok);
        QVERIFY(s->type(0, 1, 0, QStringLiteral("10")).ok);
        QVERIFY(s->deleteRows(0, 0, 1).ok);
        QCoreApplication::processEvents();   // (the worker does not work in manual mode: there is nothing to wait for)
        QMap<QString, QByteArray> parts;
        QVERIFY(saveParts(e, &parts));
        const bool asks = parts.value(QStringLiteral("xl/workbook.xml")).contains("fullCalcOnLoad=\"1\"");
        const QString window = e.valueAt(QStringLiteral("A4")).mid(2);   // (the sum, now in row 4)
        const QString file = rawValue(parts, QStringLiteral("A4"), 1);
        QVERIFY2(asks || file == window, qPrintable(QStringLiteral("the file has %1, the window %2, and does not ask for a calculation").arg(file, window)));
    }
}

// ---- the results the session keeps for the saver
// A text that is overwritten, or taken out, gives its place back: texts that come and go (a formula that gives a new text at every calculation) do not pile up.
void CrunchEditTests::theResultTableReusesThePlaceOfATextThatIsOverwrittenOrTakenOut()
{
    using jp::calc::Value;
    jp::crunch::ResultMap m;
    for (int i = 0; i < 100000; ++i) m.set(42, Value::text(QStringLiteral("text number %1").arg(i)));
    QCOMPARE(m.size(), size_t(1));
    QCOMPARE(m.value(42).text(), QStringLiteral("text number 99999"));
    QVERIFY2(m.textPlaces() <= 2, qPrintable(QString::number(m.textPlaces())));
    for (int i = 0; i < 100000; ++i) {
        m.set(quint64(1000 + i % 50), Value::text(QStringLiteral("t%1").arg(i)));
        if (i % 3 == 0) m.erase(quint64(1000 + (i + 7) % 50));
    }
    QVERIFY2(m.textPlaces() <= 60, qPrintable(QString::number(m.textPlaces())));
    for (int i = 0; i < 100000; ++i) m.set(5, Value::number(i));   // (a number over a text frees the text)
    QVERIFY(m.textPlaces() <= 60);
    QCOMPARE(m.value(5).number(), 99999.0);
}

// The values it keeps come back as they were, an entry taken out while walking the table does not hide the next, and the two keys it uses for itself are refused, not found, and not erased.
void CrunchEditTests::theResultTableKeepsValuesAndRefusesItsOwnKeys()
{
    using jp::calc::Value;
    using jp::calc::ErrorKind;
    jp::crunch::ResultMap m;
    QVERIFY(m.set(1, Value::number(2.5)));
    QVERIFY(m.set(2, Value::boolean(true)));
    QVERIFY(m.set(3, Value::error(ErrorKind::Ref)));
    QVERIFY(m.set(4, Value::text(QStringLiteral("x"))));
    QVERIFY(m.set(5, Value()));
    QVERIFY(m.find(1)->second == Value::number(2.5) && m.find(2)->second == Value::boolean(true) && m.find(3)->second == Value::error(ErrorKind::Ref) && m.find(4)->second == Value::text(QStringLiteral("x")) && m.find(5)->second.isEmpty());
    QVERIFY(!m.set(jp::crunch::ResultMap::kEmptyKey, Value::number(1)));
    QVERIFY(!m.set(jp::crunch::ResultMap::kDeadKey, Value::number(1)));
    for (const quint64 k : {jp::crunch::ResultMap::kEmptyKey, jp::crunch::ResultMap::kDeadKey}) {
        QVERIFY(m.find(k) == m.end());
        QCOMPARE(m.count(k), size_t(0));
        QCOMPARE(m.erase(k), size_t(0));
    }
    QCOMPARE(m.size(), size_t(5));
    for (quint64 k = 100; k < 5000; ++k) m.set(k, Value::number(double(k)));
    size_t seen = 0;
    for (auto it = m.begin(); it != m.end();) {
        ++seen;
        it = it->first % 2 == 0 ? m.erase(it) : std::next(it);
    }
    QCOMPARE(seen, size_t(4905));
    QCOMPARE(m.size(), size_t(4905 - 2450 - 2));   // (the even keys of 100 to 4999, and the keys 2 and 4)
    for (quint64 k = 100; k < 5000; ++k) QCOMPARE(m.count(k), size_t(k % 2));
}

// What a million entries cost: at most 45 bytes an entry (a node of a tree holding a whole value is about 106).
void CrunchEditTests::theResultTableCostsUnderHalfWhatATreeOfValuesDoes()
{
    jp::crunch::ResultMap m;
    for (quint64 k = 0; k < 1000000; ++k) m.set((quint64(1) << 40) | k, jp::calc::Value::number(double(k)));
    const double perEntry = double(m.slotCount()) * 17.0 / double(m.size());
    QVERIFY2(perEntry <= 45.0, qPrintable(QString::number(perEntry)));
}


// A circle of a workbook with iteration on, an edit of what it reads, and the edit undone and done again through the session: the circle is gone round from the values it had each time (A1 = IF(B1=0,0,1/C1)+1
// and B1 = A1*0+3 are the circle, C1 = F1*2 is read by it), never given an error that it would feed itself.
void CrunchEditTests::anEditOfWhatACircleReadsAndItsUndoAndRedoGoRoundFromTheValuesItHad()
{
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>IF(B1=0,0,1/C1)+1</f><v>1.2</v></c><c r=\"B1\"><f>A1*0+3+F1*0</f><v>3</v></c><c r=\"C1\"><f>F1*2</f><v>5</v></c><c r=\"E1\"><f>A1+B1</f><v>4.2</v></c><c r=\"F1\"><v>2.5</v></c></row>");
    EditWindow e;
    QVERIFY(e.open(sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), QStringLiteral("iterate=\"1\" iterateCount=\"100\" iterateDelta=\"0.00001\""))));
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1.2"));
    const qint64 before = e.win.w.session()->calculation()->staleReadCorrections();
    QVERIFY(e.win.w.session()->type(0, 0, 5, QStringLiteral("5")).ok);   // F1 = 5: C1 = 10, A1 = 1.1 (the circle reads F1 as well as C1, and is worked out first)
    QVERIFY(e.settle());
    QVERIFY2(e.win.w.session()->calculation()->staleReadCorrections() > before, "the circle read C1 before it was worked out");
    QCOMPARE(e.valueAt(QStringLiteral("C1")), QStringLiteral("n:10"));
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1.1"));
    QCOMPARE(e.valueAt(QStringLiteral("E1")), QStringLiteral("n:4.1"));
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1.2"));
    QCOMPARE(e.valueAt(QStringLiteral("E1")), QStringLiteral("n:4.2"));
    e.win.w.undoStack()->redo();
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1.1"));
    e.win.w.undoStack()->undo();
    QVERIFY(e.settle());
    QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1.2"));
}


void CrunchEditTests::aWorkbookWithMacrosKeepsThem()
{
    QByteArray macroBook;
    {
        // the editBook, with a macro-enabled main part and a VBA project
        const QByteArray plain = editBook();
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(plain, parts));
        ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) {
            QByteArray data = it.value();
            if (it.key() == QLatin1String("[Content_Types].xml"))
                data.replace("spreadsheetml.sheet.main+xml", "ms-excel.sheet.macroEnabled.main+xml").replace("</Types>", "<Override PartName=\"/xl/vbaProject.bin\" ContentType=\"application/vnd.ms-office.vbaProject\"/></Types>");
            z.add(it.key(), data, true);
        }
        z.add(QStringLiteral("xl/vbaProject.bin"), QByteArray("VBA project bytes \x01\x02\x03 that must not change", 40), true);
        macroBook = z.finish();
    }
    EditWindow e;
    QVERIFY(e.open(macroBook, QStringLiteral("macros.xlsm")));
    e.select(QStringLiteral("A1"));
    e.enter(QStringLiteral("2"));
    QVERIFY(e.settle());
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    QVERIFY(!e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("macros.xlsb"))));
    QVERIFY(e.win.told.last().contains(QLatin1String(".xlsm")));
    QVERIFY(e.win.w.save());
    QVERIFY2(savedOk(saved), "the save failed");
    QFile f(e.path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray now = f.readAll();
    QCOMPARE(rawParts(now).value(QStringLiteral("xl/vbaProject.bin")), rawParts(macroBook).value(QStringLiteral("xl/vbaProject.bin")));
    QVERIFY(entriesOf(now).value(QStringLiteral("[Content_Types].xml")).contains("macroEnabled"));
}

// A workbook like a real one's package: the editBook, a calculation chain, a theme, and a part nothing reads.
QByteArray CrunchEditTests::editBookWithParts()
{
    const QByteArray plain = editBook();
    QMap<QString, QByteArray> parts;
    readZip(plain, parts);
    ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) {
        QByteArray data = it.value();
        if (it.key() == QLatin1String("[Content_Types].xml"))
            data.replace("</Types>", "<Override PartName=\"/xl/calcChain.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.calcChain+xml\"/></Types>");
        if (it.key() == QLatin1String("xl/_rels/workbook.xml.rels"))
            data.replace("</Relationships>", "<Relationship Id=\"rId90\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/calcChain\" Target=\"calcChain.xml\"/></Relationships>");
        z.add(it.key(), data, true);
    }
    z.add(QStringLiteral("xl/calcChain.xml"), QByteArray("<calcChain xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><c r=\"B1\" i=\"1\"/></calcChain>"), true);
    z.add(QStringLiteral("xl/theme/theme1.xml"), QByteArray("<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"/>"), true);
    z.add(QStringLiteral("customXml/item1.xml"), QByteArray("<x>not read here</x>"), true);
    return z.finish();
}

QMap<QString, QByteArray> CrunchEditTests::entriesOf(const QByteArray &zip)
{
    QMap<QString, QByteArray> out;
    readZip(zip, out);
    return out;
}

QMap<QString, QByteArray> CrunchEditTests::rawParts(const QByteArray &zip)
{
    QMap<QString, QByteArray> out;
    QVector<ZipEntry> dir;
    if (readZipDirectory(zip, &dir))
        for (const ZipEntry &e : dir) out.insert(e.name, zip.mid(int(e.dataAt), int(e.csize)));
    return out;
}
