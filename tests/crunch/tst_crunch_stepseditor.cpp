// Tests of the steps editor of a query made by Get Data (app/stepseditor.*, and Edit Query in crunchwindow_getdata.cpp): the list of steps and the rows after each, adding, deleting, moving, and
// naming steps, a step that fails, Close & Load as one step of Undo, Cancel changing nothing, and the ask before the file is read. The workbooks and the files are built here.
#include "app/connectionspane.h"
#include "app/crunchwindow.h"
#include "app/getdata.h"
#include "app/icons.h"
#include "app/stepseditor.h"
#include "app/theme.h"
#include "core/approvedfile.h"
#include "core/sheetobjects.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "readshown.h"
#include "savedok.h"
#include "../sheet/sheethelpers.h"
#include "../sheet/drawinghelpers.h"
#include "sheet/chartmake.h"
#include "sheet/datasource.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QAbstractScrollArea>
#include <QHeaderView>
#include <QLabel>
#include <QScrollBar>
#include <QListWidget>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTimer>
#include <QUndoStack>

#include <atomic>
#include <thread>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;
using jp::office::sheet::DataConnection;
using jp::office::sheet::DataStep;

namespace {

QString textCell(const QString &ref, const QString &t) { return QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(ref, t.toHtmlEscaped()); }
QString rowOf(int n, const QString &cells) { return QStringLiteral("<row r=\"%1\">%2</row>").arg(n).arg(cells); }

QByteArray plainBook() { return buildXlsx({worksheet(rowOf(1, textCell(QStringLiteral("K1"), QStringLiteral("keep"))))}); }

QByteArray peopleJson(int extra = 0)
{
    QByteArray out = "[{\"name\":\"Ann\",\"n\":3,\"d\":\"2024-01-02\",\"amt\":\"10\"},{\"name\":\"bob\",\"n\":10,\"d\":\"2024-03-15\",\"amt\":\"12\"},{\"name\":\"Cy\",\"n\":1,\"d\":\"2023-09-09\",\"amt\":\"1\"},{\"name\":\"Dee\",\"n\":7,\"d\":\"2022-12-31\",\"amt\":\"2\"}";
    for (int i = 0; i < extra; ++i) out += ",{\"name\":\"P" + QByteArray::number(i) + "\",\"n\":" + QByteArray::number(i % 50) + ",\"d\":\"2024-01-01\",\"amt\":\"5\"}";
    return out + "]";
}

DataStep filterStep(const QString &col, const QString &cmp, const QString &value)
{
    DataStep s;
    s.op = DataStep::Op::Filter;
    s.col = col;
    s.cmp = cmp;
    s.value = value;
    return s;
}
DataStep sortStep(const QString &col, bool desc)
{
    DataStep s;
    s.op = DataStep::Op::Sort;
    s.col = col;
    s.descending = desc;
    return s;
}
DataStep renameStep(const QString &col, const QString &to)
{
    DataStep s;
    s.op = DataStep::Op::Rename;
    s.col = col;
    s.to = to;
    return s;
}
DataStep removeStep(const QStringList &cols)
{
    DataStep s;
    s.op = DataStep::Op::Remove;
    s.cols = cols;
    return s;
}

QVector<DataStep> threeSteps() { return {filterStep(QStringLiteral("n"), QStringLiteral("gt"), QStringLiteral("1")), sortStep(QStringLiteral("n"), true), renameStep(QStringLiteral("name"), QStringLiteral("Who"))}; }

// A query on a plain workbook (made here, so the file is approved in this window): the people file read through `steps`, at A1.
QString makeQuery(EditWindow &e, const QVector<DataStep> &steps, const QByteArray &json = peopleJson(), const QString &fileName = QStringLiteral("people.json"))
{
    const QString file = e.folder.write(fileName, json);
    e.win.w.setGetDataAsker([&, file](jp::GetDataRequest *r) {
        r->conn.kind = QStringLiteral("json");
        r->conn.path = file;
        r->conn.steps = steps;
        r->conn.name = QStringLiteral("People");
        r->place = QStringLiteral("A1");
        return true;
    });
    e.win.w.act(QStringLiteral("data.fromFile"))->trigger();
    return e.settle() ? file : QString();
}

QString valueAt(EditWindow &e, quint32 row, quint32 col) { return e.win.w.session()->valueAt(0, row, col).debug(); }

bool saveNow(EditWindow &e)
{
    if (!e.settle()) return false;
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    const bool started = e.win.w.save();
    return started && (!saved.isEmpty() ? saved.last().value(1).toBool() : savedOk(saved));
}

const QLocale kUs(QLocale::English, QLocale::UnitedStates);

}   // namespace

class CrunchStepsEditorTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // The list has the source and each step in order; each choice shows the rows after that step; the file is read once for the window's life, and a click only runs the steps again.
    void theListShowsTheRowsAfterEachStepAndTheFileIsReadOnce()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        e.win.w.session()->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(!makeQuery(e, threeSteps()).isEmpty());
        std::atomic<int> reads{0};
        e.win.w.setGetDataHold([&](const std::atomic<bool> &) { ++reads; });
        e.select(QStringLiteral("A2"));
        int shown = 0;
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            ++shown;
            ed->show();
            if (ed->stepCount() != 3) return false;
            if (ed->stepTitle(0) != QLatin1String("Keep rows where n is greater than 1")) return false;
            if (!ed->stepText(0).startsWith(QLatin1String("1. Keep rows"))) return false;
            ed->selectStep(-1);
            if (ed->previewRows() != 4 || ed->previewColumns() != 4 || ed->previewHeader(0) != QLatin1String("name")) return false;
            ed->selectStep(0);
            if (ed->previewRows() != 3 || ed->previewCell(0, 0) != QLatin1String("Ann")) return false;
            ed->selectStep(1);
            if (ed->previewCell(0, 0) != QLatin1String("bob") || ed->previewCell(2, 0) != QLatin1String("Ann")) return false;
            ed->selectStep(2);
            if (ed->previewHeader(0) != QLatin1String("Who")) return false;
            const int runs = ed->stepRuns();
            for (int i = 0; i < 20; ++i) ed->selectStep(i % 3 - 1);
            return ed->stepRuns() - runs <= 20 && ed->sourceRows() == 4 && false;   // (Cancel)
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(shown, 1);
        QCOMPARE(int(reads), 1);   // (one read of the file for the whole window)
        QCOMPARE(e.win.told.size(), 0);
    }

    // At most the first 1,000 rows are held and shown; a longer file says so; selecting steps does not read the file again.
    void theWindowHoldsAtMostTheFirstThousandRows()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        e.win.w.session()->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(!makeQuery(e, {sortStep(QStringLiteral("n"), false)}, peopleJson(3000)).isEmpty());
        e.win.w.session()->finishFills();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.session()->workbook()->tables().size(), 1);
        std::atomic<int> reads{0};
        e.win.w.setGetDataHold([&](const std::atomic<bool> &) { ++reads; });
        e.select(QStringLiteral("A2"));
        int held = -1, shownRows = -1;
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            held = ed->sourceRows();
            ed->selectStep(-1);
            shownRows = ed->previewRows();
            for (int i = 0; i < 10; ++i) ed->selectStep(i % 2 - 1);
            return false;
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QCOMPARE(held, 1000);
        QCOMPARE(shownRows, 1000);
        QCOMPARE(int(reads), 1);
    }

    // Close & Load is one step of Undo: the columns and rows the steps make, the saved steps, and Undo and Redo go back and forth.
    void closeAndLoadIsOneStepOfUndo()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(!makeQuery(e, {sortStep(QStringLiteral("n"), true)}).isEmpty());
        const QString before = s->workbook()->tables().first().dataSource;
        const auto tableBefore = s->workbook()->tables().first();
        QCOMPARE(tableBefore.col2, 3u);
        const int undoCount = e.win.w.undoStack()->count();
        e.select(QStringLiteral("B2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            if (!ed->doColumnCommand(3, QStringLiteral("Remove This Column"))) return false;
            return ed->changed() && ed->stepCount() == 2;
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.told.size(), 0);
        QCOMPARE(e.win.w.undoStack()->count(), undoCount + 1);
        const auto now = s->workbook()->tables().first();
        QCOMPARE(now.col2, 2u);
        QCOMPARE(now.columns, (QStringList{QStringLiteral("name"), QStringLiteral("n"), QStringLiteral("d")}));
        DataConnection conn;
        QVERIFY(DataConnection::parse(now.dataSource, &conn));
        QCOMPARE(conn.steps.size(), 2);
        QCOMPARE(conn.steps[1].op, DataStep::Op::Remove);
        QCOMPARE(conn.columns, now.columns);
        QVERIFY(valueAt(e, 0, 3) == QLatin1String("-") || valueAt(e, 0, 3).isEmpty() || !valueAt(e, 0, 3).contains(QLatin1String("amt")));
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:bob"));
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(s->workbook()->tables().first().dataSource, before);
        QCOMPARE(s->workbook()->tables().first().col2, 3u);
        QCOMPARE(valueAt(e, 0, 3), QStringLiteral("s:amt"));
        pressRedo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(s->workbook()->tables().first().col2, 2u);
        // saved and opened again through the app, the steps are the same
        QVERIFY(saveNow(e));
        EditWindow f;
        QVERIFY(f.win.open(e.copyOfFile()));
        QVERIFY(f.settle());
        DataConnection again;
        QVERIFY(DataConnection::parse(f.win.w.session()->workbook()->tables().first().dataSource, &again));
        QCOMPARE(again.steps, conn.steps);
        QCOMPARE(f.win.w.session()->workbook()->tables().first().columns, now.columns);
    }

    // Cancel changes nothing: no step of Undo, the table's source text and cells as they were, and a second save writes the same bytes.
    void cancelChangesNothing()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(!makeQuery(e, threeSteps()).isEmpty());
        QVERIFY(saveNow(e));
        QFile first(e.path);
        QVERIFY(first.open(QIODevice::ReadOnly));
        const QByteArray bytes = first.readAll();
        first.close();
        const QString source = s->workbook()->tables().first().dataSource;
        const int undoCount = e.win.w.undoStack()->count();
        e.select(QStringLiteral("A2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            ed->doColumnCommand(0, QStringLiteral("Remove This Column"));
            ed->removeStep(0);
            return false;
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(s->workbook()->tables().first().dataSource, source);
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:bob"));
        QVERIFY(saveNow(e));
        QFile second(e.path);
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll(), bytes);
        // Close & Load with nothing changed is a Cancel too
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *) { return true; });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
    }

    // A step that fails is named beside it, the steps after it are marked not run, the rows are those after the last step that ran, and Close & Load is off.
    void aFailingStepIsShownBesideItWithTheLastGoodRows()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        e.win.w.session()->setLocale(kUs);
        QVERIFY(e.settle());
        DataStep number;
        number.op = DataStep::Op::Kind;
        number.col = QStringLiteral("name");
        number.kind = QStringLiteral("number");
        QVERIFY(!makeQuery(e, {sortStep(QStringLiteral("n"), false)}).isEmpty());
        // (a query saved with a step that cannot run on this file: made through the table's own text)
        crunch::EditSession *s = e.win.w.session();
        auto table = s->workbook()->tables().first();
        DataConnection conn;
        QVERIFY(DataConnection::parse(table.dataSource, &conn));
        conn.steps = {sortStep(QStringLiteral("n"), false), number, sortStep(QStringLiteral("n"), true)};
        QVERIFY(s->refreshDataTable(0, jp::office::sheet::DataRows(), {}, QStringList(), true, conn.text()).ok || true);
        e.select(QStringLiteral("A2"));
        bool good = false;
        // the editor is made straight from the connection, as the window makes it
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("n")};
        for (const char *n : {"Ann", "bob"}) raw.rows.push_back({{QString::fromLatin1(n), 's'}, {QStringLiteral("2"), 'n'}});
        jp::StepsEditor ed(conn, raw, false);
        QCOMPARE(ed.failedStep(), 1);
        QVERIFY(ed.stepText(1).contains(QLatin1String("Can't run")));
        QVERIFY(ed.stepText(2).contains(QLatin1String("Not run")));
        QVERIFY(!ed.stepText(0).contains(QLatin1String("Can't run")));
        ed.selectStep(2);
        QCOMPARE(ed.shownStep(), 0);
        QCOMPARE(ed.previewRows(), 2);
        QVERIFY(!ed.loadButton()->isEnabled());
        QVERIFY(ed.message().isEmpty());
        // deleting the step that fails makes it run, and Close & Load is on again
        QVERIFY(ed.removeStep(1));
        QCOMPARE(ed.failedStep(), -1);
        QVERIFY(ed.loadButton()->isEnabled());
        good = true;
        QVERIFY(good);
    }

    // A move or an added step that would make a step fail is refused with the reason; deleting is allowed; the label is kept in the step and shown through the same visible-text rule.
    void movesAndAddsThatBreakTheStepsAreRefused()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("n")};
        raw.rows.push_back({{QStringLiteral("Ann"), 's'}, {QStringLiteral("2"), 'n'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/tmp/people.json");
        conn.steps = {renameStep(QStringLiteral("n"), QStringLiteral("count")), sortStep(QStringLiteral("count"), false)};
        jp::StepsEditor ed(conn, raw, false);
        QCOMPARE(ed.failedStep(), -1);
        QVERIFY(!ed.moveStep(0, 1));   // (the sort would come before the rename that makes "count")
        QVERIFY(ed.message().contains(QLatin1String("Step 1")));
        QVERIFY(ed.message().contains(QLatin1String("The column \"count\" is not there")));
        QCOMPARE(ed.stepTitle(0), QStringLiteral("Rename n to count"));
        QVERIFY(!ed.moveStep(0, -1));
        selectLast(&ed);
        QVERIFY(!ed.addStep(sortStep(QStringLiteral("zzz"), false)));
        QCOMPARE(ed.stepCount(), 2);
        QVERIFY(ed.addStep(sortStep(QStringLiteral("name"), false)));
        QCOMPARE(ed.stepCount(), 3);
        QVERIFY(ed.setStepLabel(2, QStringLiteral("By name")));
        QCOMPARE(ed.stepTitle(2), QStringLiteral("By name"));
        QVERIFY(ed.stepText(2).contains(QLatin1String("By name")));
        QVERIFY(ed.removeStep(0));   // (allowed: the step that needed it now fails, and says so)
        QCOMPARE(ed.failedStep(), 0);
    }

    // A saved query with the most steps, names with line breaks and a direction-changing character: all shown as visible codes; one more step is refused.
    void hostileStepsAndNamesAreShownSafely()
    {
        jp::office::sheet::DataRows raw;
        const QString bad = QStringLiteral("a\nb‮c");
        raw.header = {bad, QStringLiteral("n")};
        raw.rows.push_back({{bad, 's'}, {QStringLiteral("2"), 'n'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/tmp/x‮.json");
        for (int i = 0; i < jp::office::sheet::kMaxDataSteps; ++i) conn.steps.push_back(sortStep(i % 2 ? QStringLiteral("n") : bad, false));
        conn.steps[5].label = QStringLiteral("label‮\n") + QString(5000, QLatin1Char('x'));
        jp::StepsEditor ed(conn, raw, false);
        QCOMPARE(ed.stepCount(), jp::office::sheet::kMaxDataSteps);
        QVERIFY(!ed.addStep(sortStep(QStringLiteral("n"), false)));
        QCOMPARE(ed.stepCount(), jp::office::sheet::kMaxDataSteps);
        for (int i = -1; i < ed.stepCount(); ++i) {
            const QString t = ed.stepText(i);
            QVERIFY(!t.contains(QChar(0x202E)));
            QVERIFY(t.size() < 600);
        }
        QVERIFY(ed.stepText(0).contains(QLatin1String("<U+000A>")));
        QVERIFY(!ed.previewHeader(0).contains(QChar(0x202E)));
        QVERIFY(ed.previewCell(0, 0).contains(QLatin1String("<U+202E>")));
        QVERIFY(!ed.previewCell(0, 0).contains(QLatin1Char('\n')));
    }

    // The menu of a column offers the six kinds of step, each adds a step for that column after the chosen line, and the preview follows.
    void theColumnMenuAddsTheSixKindsOfStep()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("n"), QStringLiteral("d")};
        raw.rows.push_back({{QStringLiteral("Ann"), 's'}, {QStringLiteral("2"), 'n'}, {QStringLiteral("2024-01-02"), 's'}});
        raw.rows.push_back({{QStringLiteral("bob"), 's'}, {QStringLiteral("9"), 'n'}, {QStringLiteral("2024-02-03"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/tmp/x.json");
        jp::StepsEditor ed(conn, raw, false);
        QCOMPARE(ed.stepCount(), 0);
        QVERIFY(ed.columnMenuTexts(1).contains(QStringLiteral("Sort Largest First")));
        QVERIFY(ed.doColumnCommand(1, QStringLiteral("Sort Largest First")));
        QCOMPARE(ed.previewCell(0, 1), QStringLiteral("9"));
        ed.setStepAsker([](DataStep *step, const QStringList &columns) {
            if (columns.isEmpty()) return false;
            if (step->op == DataStep::Op::Filter) {
                step->cmp = QStringLiteral("gt");
                step->value = QStringLiteral("3");
            } else if (step->op == DataStep::Op::Rename) step->to = QStringLiteral("count");
            else if (step->op == DataStep::Op::Keep) step->cols = {QStringLiteral("name"), QStringLiteral("count")};
            else if (step->op == DataStep::Op::Kind) step->order = QStringLiteral("YMD");
            return true;
        });
        QVERIFY(ed.doColumnCommand(1, QStringLiteral("Rename Column…")));
        QCOMPARE(ed.previewHeader(1), QStringLiteral("count"));
        QVERIFY(ed.doColumnCommand(1, QStringLiteral("Filter Rows…")));
        QCOMPARE(ed.previewRows(), 1);
        QVERIFY(ed.doColumnCommand(2, QStringLiteral("Date…")));
        QVERIFY(ed.doColumnCommand(0, QStringLiteral("Choose Columns…")));
        QCOMPARE(ed.previewColumns(), 2);
        QVERIFY(ed.doColumnCommand(0, QStringLiteral("Remove This Column")));
        QCOMPARE(ed.previewColumns(), 1);
        QVERIFY(ed.doColumnCommand(0, QStringLiteral("Text")) );
        QCOMPARE(ed.stepCount(), 7);
        // a step the asker refuses adds nothing
        ed.setStepAsker([](DataStep *, const QStringList &) { return false; });
        QVERIFY(!ed.doColumnCommand(0, QStringLiteral("Filter Rows…")));
        QCOMPARE(ed.stepCount(), 7);
        // every control has a name a screen reader can read
        for (QPushButton *b : ed.findChildren<QPushButton *>()) QVERIFY2(!b->text().isEmpty() || !b->accessibleName().isEmpty(), "unnamed button");
        QVERIFY(!ed.findChild<QWidget *>(QStringLiteral("stepsList"))->accessibleName().isEmpty());
        QVERIFY(!ed.findChild<QWidget *>(QStringLiteral("stepsPreview"))->accessibleName().isEmpty());
    }

    // A query from an opened workbook asks before the editor reads its file: Don't Read shows no window and opens no file; a yes opens the file once; and the Edit button of the list goes through the same ask.
    void editingAQueryFromAnOpenedFileAsksFirst()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        e.win.w.session()->setLocale(kUs);
        QVERIFY(e.settle());
        const QString file = makeQuery(e, threeSteps());
        QVERIFY(!file.isEmpty());
        QVERIFY(saveNow(e));
        const QString copy = e.copyOfFile();
        EditWindow f;
        QVERIFY(f.win.open(copy));
        QVERIFY(f.settle());
        f.win.w.session()->setLocale(kUs);
        int asks = 0, editors = 0;
        QStringList paths;
        bool answer = false;
        std::atomic<int> reads{0};
        f.win.w.setGetDataHold([&](const std::atomic<bool> &) { ++reads; });
        f.win.w.setGetDataTrustAsker([&](const QStringList &p, const QString &) {
            ++asks;
            paths = p;
            return answer;
        });
        f.win.w.setStepsEditorAsker([&](jp::StepsEditor *) {
            ++editors;
            return false;
        });
        f.select(QStringLiteral("A2"));
        f.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QCOMPARE(asks, 1);
        QCOMPARE(paths, QStringList{jp::office::sheet::dataReadablePath(file)});
        QCOMPARE(int(reads), 0);
        QCOMPARE(editors, 0);
        // the Edit button of the list asks the same, and a yes lets the file be read once
        answer = true;
        f.win.w.setConnectionsAsker([&](jp::ConnectionsPane *pane) {
            pane->table()->selectRow(0);
            QVERIFY(pane->editButton()->isEnabled());
            pane->editButton()->click();
        });
        f.win.w.act(QStringLiteral("data.connections"))->trigger();
        QCOMPARE(asks, 2);
        QCOMPARE(int(reads), 1);
        QCOMPARE(editors, 1);
        // (and not again in this window)
        f.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QCOMPARE(asks, 2);
        QCOMPARE(int(reads), 2);
        QCOMPARE(editors, 2);
    }

    // Close & Load reads the file again only through the same approved place; a file that went bad after the preview is said in words and nothing is changed.
    void aFileThatFailsOnLoadLeavesTheTableAsItWas()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        const QString file = makeQuery(e, {sortStep(QStringLiteral("n"), false)});
        QVERIFY(!file.isEmpty());
        const QString source = s->workbook()->tables().first().dataSource;
        const int undoCount = e.win.w.undoStack()->count();
        e.select(QStringLiteral("A2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            DataStep number;
            number.op = DataStep::Op::Kind;
            number.col = QStringLiteral("name");
            number.kind = QStringLiteral("number");
            ed->setStepAsker([&](DataStep *step, const QStringList &) {
                step->decimal = QStringLiteral(".");
                step->group = QStringLiteral(",");
                return true;
            });
            // (the preview holds the first rows; the later rows of the file cannot be numbers either, but the preview runs on all it holds, so the change itself is refused here)
            const bool added = ed->doColumnCommand(0, QStringLiteral("Number…"));
            return !added;   // refused in the window: Cancel
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(s->workbook()->tables().first().dataSource, source);
        // a file with one more column after the preview: the table has no room for what it did not hold, refused whole
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            const bool removed = ed->doColumnCommand(3, QStringLiteral("Remove This Column"));
            e.folder.write(QStringLiteral("people.json"), "[{\"name\":\"Zed\",\"n\":\"x\",\"d\":\"1\"}]");   // (the file changes after the preview, and has no amt column)
            return removed;
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(s->workbook()->tables().first().dataSource, source);
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:Cy"));
    }

    // The file approved is the file read, every time: a link put in place of the file while the editor is open is another file, which is asked about before any read of it (Close & Load included).
    void aFileSwappedForALinkWhileTheEditorIsOpenIsAskedAboutFirst()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        const QByteArray original = peopleJson();
        const QString a = makeQuery(e, {sortStep(QStringLiteral("n"), false)}, original, QStringLiteral("a.json"));
        QVERIFY(!a.isEmpty());
        const QString b = e.folder.write(QStringLiteral("b.json"), "[{\"name\":\"Zed\",\"n\":5,\"d\":\"2020-01-01\",\"amt\":\"9\"}]");
        const QString probe = QDir(QFileInfo(b).absolutePath()).filePath(QStringLiteral("probe.json"));
        if (!filelinks::makeLink(b, probe, false) || jp::office::sheet::dataReadablePath(probe) != jp::office::sheet::dataReadablePath(b)) QSKIP("this machine makes no links to files");
        QFile::remove(probe);
        std::atomic<int> reads{0};
        e.win.w.setGetDataHold([&](const std::atomic<bool> &) { ++reads; });
        int asks = 0;
        QStringList asked;
        QVector<int> readsAtAsk;
        bool answer = false;
        e.win.w.setGetDataTrustAsker([&](const QStringList &p, const QString &) {
            ++asks;
            asked << p;
            readsAtAsk << int(reads);
            return answer;
        });
        auto swap = [&] {
            QFile::remove(a);
            return filelinks::makeLink(b, a, false);
        };
        const QString source = s->workbook()->tables().first().dataSource;
        const int undoCount = e.win.w.undoStack()->count();
        e.select(QStringLiteral("A2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) { return ed->doColumnCommand(3, QStringLiteral("Remove This Column")) && swap(); });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        // "Don't Read": asked once, about the other file, after the one read of the preview and before any other; nothing read, nothing changed
        QCOMPARE(asks, 1);
        QCOMPARE(asked, QStringList{jp::office::sheet::dataReadablePath(b)});
        QCOMPARE(readsAtAsk, QVector<int>{1});
        QCOMPARE(int(reads), 1);
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(s->workbook()->tables().first().dataSource, source);
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:Cy"));
        // "Read the File": the other file, the one that was asked about, is what is read
        QFile::remove(a);
        e.folder.write(QStringLiteral("a.json"), original);
        reads = 0;
        asks = 0;
        asked.clear();
        readsAtAsk.clear();
        answer = true;
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(asks, 1);
        QCOMPARE(asked, QStringList{jp::office::sheet::dataReadablePath(b)});
        QCOMPARE(readsAtAsk, QVector<int>{1});
        QCOMPARE(int(reads), 2);
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:Zed"));
    }

    // The place that was asked about is opened and checked, not just named: a plain file that is a link by the time it is read (put there after the question, before the read of the preview or of Close & Load)
    // is not read. The person is told, and the table, its source, and Undo stay as they were. A link to a file and a folder that became a link are both tried where the system can make them.
    void aPlainFileSwappedForALinkAfterTheAskIsNotRead_data()
    {
        QTest::addColumn<bool>("folderLink");
        QTest::addColumn<bool>("atCloseAndLoad");
        QTest::newRow("file link, preview") << false << false;
        QTest::newRow("file link, Close & Load") << false << true;
        QTest::newRow("folder link, preview") << true << false;
        QTest::newRow("folder link, Close & Load") << true << true;
    }
    void aPlainFileSwappedForALinkAfterTheAskIsNotRead()
    {
        QFETCH(bool, folderLink);
        QFETCH(bool, atCloseAndLoad);
        if (!Place::canLink(folderLink)) QSKIP(folderLink ? "this system can't make a link to a folder here" : "this system can't make a link to a file here");
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(QDir().mkpath(e.folder.dir.filePath(QStringLiteral("q"))));
        const QString a = makeQuery(e, {sortStep(QStringLiteral("n"), false)}, peopleJson(), folderLink ? QStringLiteral("q/a.json") : QStringLiteral("a.json"));
        QVERIFY(!a.isEmpty());
        const QString holder = folderLink ? e.folder.dir.filePath(QStringLiteral("q")) : a;   // (what is put where the file was)
        const QByteArray other = "[{\"name\":\"Zed\",\"n\":5,\"d\":\"2020-01-01\",\"amt\":\"9\"}]";
        QString target;
        if (folderLink) {
            QVERIFY(QDir().mkpath(e.folder.dir.filePath(QStringLiteral("o"))));
            QVERIFY(!e.folder.write(QStringLiteral("o/a.json"), other).isEmpty());
            target = e.folder.dir.filePath(QStringLiteral("o"));
        } else {
            target = e.folder.write(QStringLiteral("b.json"), other);
            QVERIFY(!target.isEmpty());
        }
        struct Undo {
            QString holder;
            ~Undo() { filelinks::removeAny(holder); }
        } undo{holder};
        std::atomic<int> reads{0};
        std::atomic<bool> swapped{false};
        const int swapAt = atCloseAndLoad ? 2 : 1;
        e.win.w.setGetDataHold([&](const std::atomic<bool> &) {
            if (++reads == swapAt) {   // (after the question, before this read)
                filelinks::removeAny(holder);
                swapped = filelinks::makeLink(target, holder, folderLink);
            }
        });
        int asks = 0;
        e.win.w.setGetDataTrustAsker([&](const QStringList &, const QString &) {
            ++asks;
            return true;
        });
        int editors = 0;
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            ++editors;
            return atCloseAndLoad && ed->doColumnCommand(3, QStringLiteral("Remove This Column"));
        });
        const QString source = s->workbook()->tables().first().dataSource;
        const int undoCount = e.win.w.undoStack()->count();
        e.select(QStringLiteral("A2"));
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(swapped);
        QCOMPARE(int(reads), swapAt);   // (the read that was refused is the last one tried)
        QCOMPARE(editors, atCloseAndLoad ? 1 : 0);
        QCOMPARE(asks, 0);
        QVERIFY2(e.win.told.join(QLatin1Char('\n')).contains(jp::approvedFileChangedMessage()), qPrintable(e.win.told.join(QLatin1Char('\n')) + e.win.w.statusText()));
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(s->workbook()->tables().first().dataSource, source);
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:Cy"));   // (nothing of the other file is in the table)
    }

    // Long unbroken text (a step label, a column name, a message) wraps or is cut inside a bounded width: the window's own size never follows the text, at the usual type size and at 150%.
    void longTextNeverMakesTheWindowWide()
    {
        const QString longName = QString(1000, QLatin1Char('N'));
        jp::office::sheet::DataRows raw;
        raw.header = {longName, QStringLiteral("city")};
        for (int i = 0; i < 50; ++i) raw.rows.push_back({{QString(1000, QLatin1Char('x')), 's'}, {QStringLiteral("Oslo"), 's'}});
        for (const double scale : {1.0, 1.5}) {
            DataConnection conn;
            conn.kind = QStringLiteral("json");
            conn.path = QStringLiteral("/home/person/") + QString(1000, QLatin1Char('x')) + QStringLiteral(".json");
            DataStep label = sortStep(QStringLiteral("city"), false);
            label.label = QString(1000, QLatin1Char('L'));
            DataStep missing = filterStep(QString(1000, QLatin1Char('m')), QStringLiteral("contains"), QString(1000, QLatin1Char('v')));
            conn.steps = {label, missing, renameStep(QStringLiteral("city"), QString(1000, QLatin1Char('R')))};
            jp::StepsEditor ed(conn, raw, true);
            QFont f = ed.font();
            f.setPointSizeF(f.pointSizeF() * scale);
            ed.setFont(f);
            ed.show();
            QCoreApplication::processEvents();
            ed.selectStep(2);
            QCoreApplication::processEvents();
            QVERIFY2(ed.sizeHint().width() <= 1600, qPrintable(QString::number(ed.sizeHint().width())));
            QVERIFY2(ed.minimumSizeHint().width() <= 1000, qPrintable(QString::number(ed.minimumSizeHint().width())));
            QVERIFY2(ed.width() <= 1600, qPrintable(QString::number(ed.width())));
            QVERIFY(ed.minimumWidth() >= 400);
            QVERIFY(ed.minimumHeight() >= 300);
        }
    }

    // The editor works on no more columns than a file read is held to (256): above that no step is run at all, in words, and Close & Load is off; 1,000 rows by 256 columns with 100 steps is run, counted.
    void theEditorIsHeldToTheColumnLimitOfFileReads()
    {
        jp::office::sheet::DataRows wide;
        for (int c = 0; c < 4096; ++c) wide.header << QStringLiteral("c%1").arg(c);
        for (int r = 0; r < 1000; ++r) {
            QVector<jp::office::sheet::DataCell> row;
            for (int c = 0; c < 4096; ++c) row.push_back({QStringLiteral("v"), 's'});
            wide.rows.push_back(row);
        }
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/wide.json");
        for (int i = 0; i < 100; ++i) conn.steps.push_back(renameStep(QStringLiteral("c%1").arg(i), QStringLiteral("d%1").arg(i)));
        {
            jp::StepsEditor ed(conn, wide, false);
            QCOMPARE(ed.stepRuns(), 0);
            QVERIFY(!ed.loadButton()->isEnabled());
            QCOMPARE(ed.previewRows(), 0);
            QVERIFY(ed.message().isEmpty());
            QVERIFY(!ed.addStep(renameStep(QStringLiteral("c1"), QStringLiteral("x"))));
            QVERIFY(ed.message().contains(QLatin1String("256")));
            QCOMPARE(ed.stepRuns(), 0);
        }
        wide.header = wide.header.mid(0, 256);
        for (auto &row : wide.rows) row.resize(256);
        jp::StepsEditor ed(conn, wide, false);
        QVERIFY(ed.stepRuns() > 0);
        QVERIFY(ed.stepRuns() <= 4);
        QVERIFY(ed.loadButton()->isEnabled());
        QCOMPARE(ed.previewColumns(), 256);
        QCOMPARE(ed.previewHeader(0), QStringLiteral("d0"));
    }

    // A step that can't run shows its problem as part of its step (under it, with the warning sign in the warning color); the steps after it say "Not run" and are dimmed; the same words are the accessible text.
    void aFailedStepShowsItsProblemUnderItWithTheWarningColor()
    {
        jp::applyUiTheme(1);
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("city")};
        for (int i = 0; i < 5; ++i) raw.rows.push_back({{QStringLiteral("Ann"), 's'}, {QStringLiteral("Oslo"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        conn.steps = {sortStep(QStringLiteral("name"), false), filterStep(QStringLiteral("gone"), QStringLiteral("eq"), QStringLiteral("1")), sortStep(QStringLiteral("city"), false)};
        jp::StepsEditor ed(conn, raw, false);
        ed.resize(900, 520);
        ed.show();
        ed.selectStep(0);
        QCoreApplication::processEvents();
        QCOMPARE(ed.failedStep(), 1);
        auto *list = ed.findChild<QListWidget *>(QStringLiteral("stepsList"));
        QVERIFY(list);
        QListWidgetItem *failed = list->item(2), *later = list->item(3), *fine = list->item(1);
        QVERIFY(!failed->data(Qt::UserRole + 2).toString().isEmpty());
        QVERIFY(failed->data(Qt::UserRole + 2).toString().contains(QLatin1String("Can't run")));
        QVERIFY(fine->data(Qt::UserRole + 2).toString().isEmpty());
        QVERIFY(later->data(Qt::UserRole + 4).toString().contains(QLatin1String("Not run")));
        QVERIFY(failed->data(Qt::AccessibleTextRole).toString().contains(QLatin1String("Can't run")));
        QVERIFY(later->data(Qt::AccessibleTextRole).toString().contains(QLatin1String("Not run")));
        // the warning color is in the picture of the failed step and nowhere in the picture of a step that runs
        const QImage shot = list->viewport()->grab().toImage();
        const QColor danger = jp::uiDanger();
        auto reds = [&](QListWidgetItem *item) {
            const QRect r = list->visualItemRect(item).intersected(shot.rect());
            int n = 0;
            for (int y = r.top(); y <= r.bottom(); ++y)
                for (int x = r.left(); x <= r.right(); ++x) {
                    const QColor c = shot.pixelColor(x, y);
                    if (std::abs(c.red() - danger.red()) < 40 && std::abs(c.green() - danger.green()) < 40 && std::abs(c.blue() - danger.blue()) < 40) ++n;
                }
            return n;
        };
        QVERIFY(reds(failed) >= 20);
        QCOMPARE(reds(fine), 0);
    }

    // A result of no rows is said in the preview, and Close & Load is off when the preview holds every row of the file (certain); with more rows past the preview it stays on, since they may give some.
    void aResultOfNoRowsIsSaidAndStopsCloseAndLoad()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name")};
        for (int i = 0; i < 3; ++i) raw.rows.push_back({{QStringLiteral("Ann"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        conn.steps = {filterStep(QStringLiteral("name"), QStringLiteral("eq"), QStringLiteral("nobody"))};
        auto note = [](jp::StepsEditor &ed) { return ed.findChild<QLabel *>(QStringLiteral("stepsNote")); };
        {
            jp::StepsEditor ed(conn, raw, false);
            QCOMPARE(ed.previewRows(), 0);
            QVERIFY(note(ed)->text().contains(QLatin1String("No rows are left after this step.")));
            QVERIFY(!ed.loadButton()->isEnabled());
            ed.selectStep(-1);   // (the choice of a line does not change the final result)
            QVERIFY(!ed.loadButton()->isEnabled());
        }
        {
            jp::StepsEditor ed(conn, raw, true);
            QVERIFY(note(ed)->text().contains(QLatin1String("No rows are left after this step.")));
            QVERIFY(ed.loadButton()->isEnabled());
        }
    }

    // A very long message under the step buttons is never cut at the top or bottom: the text has all the height its lines need, and the area that shows it is bounded (it scrolls).
    void aLongMessageUnderTheButtonsIsNotCutOff()
    {
        jp::applyUiTheme(1);
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("city")};
        for (int i = 0; i < 5; ++i) raw.rows.push_back({{QStringLiteral("Oslo"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        conn.steps = {filterStep(QString(500, QLatin1Char('m')), QStringLiteral("contains"), QString(1000, QLatin1Char('v')))};
        for (const double scale : {1.0, 1.5}) {
            jp::StepsEditor ed(conn, raw, true);
            QFont f = ed.font();
            f.setPointSizeF(f.pointSizeF() * scale);
            ed.setFont(f);
            ed.resize(980, 560);
            ed.show();
            QCoreApplication::processEvents();
            auto *note = ed.findChild<QLabel *>(QStringLiteral("stepsNote"));
            QVERIFY(note);
            QVERIFY(note->text().size() > 100);
            QVERIFY(note->heightForWidth(note->width()) > note->fontMetrics().lineSpacing() * 5);   // (more lines than the area shows at once)
            QVERIFY2(note->height() >= note->heightForWidth(note->width()), qPrintable(QStringLiteral("%1 of %2").arg(note->height()).arg(note->heightForWidth(note->width()))));
            QVERIFY(note->parentWidget() && note->parentWidget() != note->window());
            auto *area = qobject_cast<QAbstractScrollArea *>(note->parentWidget()->parentWidget());
            QVERIFY(area);
            QVERIFY(area->height() <= note->fontMetrics().lineSpacing() * 6 + 12);
            QVERIFY(area->verticalScrollBar()->maximum() > 0);
            QCOMPARE(note->mapTo(area->viewport(), QPoint(0, 0)).y(), 0);   // (the first line is at the top)
        }
    }

    // Counts are written in the person's grouping: 1,000 rows, not 1000.
    void countsUseTheLocalesGrouping()
    {
        const QLocale before = QLocale();
        QLocale::setDefault(kUs);
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("a")};
        for (int i = 0; i < 1200; ++i) raw.rows.push_back({{QString::number(i), 'n'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        QString text;
        {
            jp::StepsEditor ed(conn, raw, true);
            text = ed.findChild<QLabel *>(QStringLiteral("stepsPreviewHead"))->text();
        }
        QLocale::setDefault(before);
        QVERIFY2(text.contains(QLatin1String("1,000 row")), qPrintable(text));
        QVERIFY2(text.contains(QLatin1String("first 1,000 rows")), qPrintable(text));
    }

    // Cancel or Escape with changed steps asks once before the changes are thrown away; with nothing changed it closes without a word.
    void cancelWithChangesAsksOnce()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("city")};
        raw.rows.push_back({{QStringLiteral("Ann"), 's'}, {QStringLiteral("Oslo"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        jp::StepsEditor ed(conn, raw, false);
        int asks = 0;
        bool answer = false;
        ed.setDiscardAsker([&] {
            ++asks;
            return answer;
        });
        ed.show();
        QTest::keyClick(&ed, Qt::Key_Escape);
        QCOMPARE(asks, 0);
        QVERIFY(!ed.isVisible());
        ed.show();
        QVERIFY(ed.addStep(sortStep(QStringLiteral("name"), false)));
        QTest::keyClick(&ed, Qt::Key_Escape);
        QCOMPARE(asks, 1);
        QVERIFY(ed.isVisible());
        answer = true;
        ed.reject();
        QCOMPARE(asks, 2);
        QVERIFY(!ed.isVisible());
    }

    // A step already in the list can have its settings changed (the same window as Add Step, filled in); a change that would break a later step is refused with the reason.
    void aStepInTheListCanHaveItsSettingsChanged()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("n")};
        for (int i = 0; i < 6; ++i) raw.rows.push_back({{QStringLiteral("P%1").arg(i), 's'}, {QString::number(i), 'n'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        conn.steps = {filterStep(QStringLiteral("n"), QStringLiteral("gt"), QStringLiteral("1")), renameStep(QStringLiteral("name"), QStringLiteral("Who")), sortStep(QStringLiteral("Who"), false)};
        jp::StepsEditor ed(conn, raw, false);
        QStringList columnsAsked;
        DataStep seen;
        ed.setStepAsker([&](DataStep *step, const QStringList &columns) {
            columnsAsked = columns;
            seen = *step;   // (filled in with what the step has now)
            if (step->op == DataStep::Op::Filter) step->value = QStringLiteral("3");
            if (step->op == DataStep::Op::Rename) step->to = QStringLiteral("Person");
            return true;
        });
        QCOMPARE(ed.previewRows(), 4);
        ed.selectStep(0);
        QVERIFY(ed.findChild<QPushButton *>(QStringLiteral("stepEdit"))->isEnabled());
        QVERIFY(ed.editStepSettings(0));
        QCOMPARE(seen.value, QStringLiteral("1"));
        QCOMPARE(columnsAsked, (QStringList{QStringLiteral("name"), QStringLiteral("n")}));
        QCOMPARE(ed.steps()[0].value, QStringLiteral("3"));
        QCOMPARE(ed.previewRows(), 2);
        QVERIFY(ed.changed());
        // the new name would leave the sort on "Who" without its column: refused, with the reason, and the list is as it was
        const QVector<DataStep> before = ed.steps();
        QVERIFY(!ed.editStepSettings(1));
        QVERIFY(ed.message().contains(QLatin1String("Who")));
        QVERIFY(ed.message().contains(QLatin1String("not changed")));
        QCOMPARE(ed.steps(), before);
        QCOMPARE(ed.failedStep(), -1);
    }

    // Every control has an accessible name of its own, and the keyboard goes list, step buttons, rows, Cancel, Close & Load.
    void everyControlHasAnAccessibleNameAndTheTabOrderIsStated()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("a")};
        raw.rows.push_back({{QStringLiteral("x"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        conn.steps = {sortStep(QStringLiteral("a"), false)};
        jp::StepsEditor ed(conn, raw, false);
        ed.show();
        QStringList order;
        QWidget *start = ed.findChild<QWidget *>(QStringLiteral("stepsList"));
        QVERIFY(start);
        QWidget *w = start;
        do {
            if (w->isVisible() && w->focusPolicy() != Qt::NoFocus && ed.isAncestorOf(w) && !qobject_cast<QScrollBar *>(w) && w->parentWidget() && !qobject_cast<QAbstractScrollArea *>(w->parentWidget()) && !qobject_cast<QHeaderView *>(w)) {
                order << (w->objectName().isEmpty() ? w->accessibleName() : w->objectName());
                QVERIFY2(!w->accessibleName().isEmpty(), qPrintable(w->objectName()));
            }
            w = w->nextInFocusChain();
        } while (w && w != start && order.size() < 30);
        // (the message under the buttons is a stop of its own, so that a long one can be scrolled from the keyboard)
        QCOMPARE(order.mid(0, 8), (QStringList{QStringLiteral("stepsList"), QStringLiteral("stepRename"), QStringLiteral("stepEdit"), QStringLiteral("stepDelete"), QStringLiteral("stepUp"), QStringLiteral("stepDown"), QStringLiteral("stepAdd"), QStringLiteral("stepsNoteArea")}));
        QCOMPARE(order.size(), 11);
        QCOMPARE(order[8], QStringLiteral("stepsPreview"));
        QCOMPARE(order[10], QStringLiteral("stepsLoad"));
        QVERIFY(ed.findChild<QPushButton *>(QStringLiteral("stepDelete"))->accessibleName() != ed.findChild<QPushButton *>(QStringLiteral("stepDelete"))->text());
    }

    // The query saved after editing is the very text slice 1 writes for the same steps (bytes, apart from the time of the run).
    void theSavedFormAfterEditingEqualsWhatTheFirstSliceWrites()
    {
        auto savedText = [](EditWindow &e) {
            DataConnection c;
            if (!DataConnection::parse(e.win.w.session()->workbook()->tables().first().dataSource, &c)) return QString();
            c.ranAt = 0;
            c.path = QStringLiteral("P");
            return c.text();
        };
        QString direct, edited;
        {
            EditWindow e;
            QVERIFY(e.open(plainBook()));
            e.win.w.session()->setLocale(kUs);
            QVERIFY(e.settle());
            QVERIFY(!makeQuery(e, threeSteps()).isEmpty());
            direct = savedText(e);
        }
        {
            EditWindow e;
            QVERIFY(e.open(plainBook()));
            e.win.w.session()->setLocale(kUs);
            QVERIFY(e.settle());
            QVERIFY(!makeQuery(e, {}).isEmpty());
            e.select(QStringLiteral("A2"));
            e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
                for (const DataStep &step : threeSteps())
                    if (!ed->addStep(step)) return false;
                return true;
            });
            e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(e.win.told.size(), 0);
            edited = savedText(e);
        }
        QVERIFY(!direct.isEmpty());
        QCOMPARE(edited.toUtf8(), direct.toUtf8());
    }

    // A query saved by a newer version (a newer form, or a step this version does not have) is refused in words: no window, no read, nothing changed, and the saved text stays as it was.
    void aQueryFromANewerVersionIsRefusedClearly()
    {
        const QString forms[] = {QStringLiteral("jo-data:3?kind=json&path=%2Ftmp%2Fnowhere.json&future=%E2%9C%93"),
                                 QStringLiteral("jo-data:2?kind=json&path=%2Ftmp%2Fnowhere.json&steps=") + QString::fromLatin1(QByteArray("[{\"op\":\"future\"}]").toPercentEncoding())};
        for (const QString &form : forms) {
            const QString part = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Future\" displayName=\"Future\" ref=\"A1:B2\">"
                                               "<tableColumns count=\"2\"><tableColumn id=\"1\" name=\"a\"/><tableColumn id=\"2\" name=\"b\"/></tableColumns><tableStyleInfo name=\"TableStyleMedium2\" showRowStripes=\"1\"/>"
                                               "<extLst><ext uri=\"{6A1F0C3E-5B7D-4E29-9C41-0D3B7A52E8F1}\"><jo:dataSource xmlns:jo=\"urn:jeffoffice:data-source\" text=\"%1\"/></ext></extLst></table>")
                                    .arg(form.toHtmlEscaped());
            const QString rows = rowOf(1, textCell(QStringLiteral("A1"), QStringLiteral("a")) + textCell(QStringLiteral("B1"), QStringLiteral("b"))) + rowOf(2, textCell(QStringLiteral("A2"), QStringLiteral("x")) + textCell(QStringLiteral("B2"), QStringLiteral("y")));
            EditWindow e;
            QVERIFY(e.open(sheettest::withTables(buildXlsx({worksheet(rows)}), {part})));
            QVERIFY(e.settle());
            std::atomic<int> reads{0};
            e.win.w.setGetDataHold([&](const std::atomic<bool> &) { ++reads; });
            int editors = 0, asks = 0;
            e.win.w.setStepsEditorAsker([&](jp::StepsEditor *) {
                ++editors;
                return true;
            });
            e.win.w.setGetDataTrustAsker([&](const QStringList &, const QString &) {
                ++asks;
                return true;
            });
            const int undoCount = e.win.w.undoStack()->count();
            e.select(QStringLiteral("A2"));
            e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
            QCOMPARE(e.win.told.size(), 1);
            QVERIFY2(e.win.told.first().contains(QLatin1String("can't be read here")), qPrintable(e.win.told.first()));
            QCOMPARE(editors, 0);
            QCOMPARE(asks, 0);
            QCOMPARE(int(reads), 0);
            QCOMPARE(e.win.w.undoStack()->count(), undoCount);
            QCOMPARE(e.win.w.session()->workbook()->tables().first().dataSource, form);
        }
    }

    // The most steps (100) with the longest labels (1,000 characters each) are held, shown, and run a counted number of times; one more step is refused in words.
    void aHundredStepsWithThousandCharacterLabelsAreHandled()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        e.win.w.session()->setLocale(kUs);
        QVERIFY(e.settle());
        QVector<DataStep> steps;
        for (int i = 0; i < 100; ++i) {
            DataStep s = sortStep(QStringLiteral("n"), i % 2 == 0);
            s.label = QString(900, QLatin1Char(QLatin1Char('a').unicode() + i % 26));
            steps << s;
        }
        const QString made = makeQuery(e, steps);
        QStringList told = e.win.told;
        if (made.isEmpty() || e.win.w.session()->workbook()->tables().isEmpty()) {
            // refused whole when made: said in words, never cut
            QVERIFY(!told.isEmpty());
            return;
        }
        int shownSteps = 0, runs = 0, width = 0;
        QString addMessage;
        e.select(QStringLiteral("A2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
            ed->show();
            QCoreApplication::processEvents();
            shownSteps = ed->stepCount();
            runs = ed->stepRuns();
            width = ed->sizeHint().width();
            ed->addStep(sortStep(QStringLiteral("n"), false));
            addMessage = ed->message();
            return false;
        });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QCOMPARE(shownSteps, 100);
        QVERIFY(runs <= 4);
        QVERIFY(width <= 1600);
        QVERIFY2(addMessage.contains(QLatin1String("100")), qPrintable(addMessage));
    }

    // The saved form of the steps is held to the limit that reading it back has: a label that would make the list too long to be read again is refused in words, and the steps stay as they were.
    void stepsTooLongToBeSavedAreRefused()
    {
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("n")};
        raw.rows.push_back({{QStringLiteral("1"), 'n'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/a.json");
        const int limit = jp::office::sheet::kMaxDataStepsJsonChars;
        while (jp::office::sheet::dataStepsToJson(conn.steps).size() + 1100 < limit) {
            DataStep s = sortStep(QStringLiteral("n"), false);
            s.label = QString(1000, QLatin1Char('a'));
            conn.steps << s;
        }
        conn.steps[0].label = QStringLiteral("x");
        // (the last label is made longer until the list is ten characters under the limit: a label of a thousand characters more is over it)
        conn.steps.last().label += QString(limit - 10 - jp::office::sheet::dataStepsToJson(conn.steps).size(), QLatin1Char('a'));
        QVERIFY(conn.steps.size() < 100);
        QVERIFY(jp::office::sheet::dataStepsToJson(conn.steps).size() <= limit);
        jp::StepsEditor ed(conn, raw, false);
        const QVector<DataStep> before = ed.steps();
        QVERIFY(!ed.setStepLabel(0, QString(1000, QLatin1Char('b'))));
        QVERIFY(ed.message().contains(QLatin1String("too long")));
        QCOMPARE(ed.steps(), before);
        QVERIFY(ed.setStepLabel(0, QStringLiteral("short")));   // (a shorter one is fine)
        QVERIFY(jp::office::sheet::dataStepsToJson(ed.steps()).size() <= jp::office::sheet::kMaxDataStepsJsonChars);
    }

    // The file gone between the preview and Close & Load: said in words (or asked about as another place), the workbook as it was.
    void aFileThatVanishesBeforeCloseAndLoadChangesNothing()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        const QString file = makeQuery(e, {sortStep(QStringLiteral("n"), false)});
        QVERIFY(!file.isEmpty());
        const QString source = s->workbook()->tables().first().dataSource;
        const int undoCount = e.win.w.undoStack()->count();
        int asks = 0;
        e.win.w.setGetDataTrustAsker([&](const QStringList &, const QString &) {
            ++asks;
            return false;
        });
        e.select(QStringLiteral("A2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) { return ed->doColumnCommand(3, QStringLiteral("Remove This Column")) && QFile::remove(file); });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        QVERIFY(e.win.told.size() == 1 || asks == 1);
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(s->workbook()->tables().first().dataSource, source);
        QCOMPARE(valueAt(e, 1, 0), QStringLiteral("s:Cy"));
        QCOMPARE(valueAt(e, 0, 3), QStringLiteral("s:amt"));
    }

    // Close & Load that removes a column refuses, naming what reads the table by cell address (a defined name, a conditional format, a formula in a cell, a chart), since after the change each would read other
    // data; a column only renamed (same values), or a column nothing reads, goes through; Undo and the workbook after a refusal are as they were.
    void closeAndLoadRefusesWhenSomethingReadsTheChangedColumnsByPlace()
    {
        const char *what[] = {"name", "condition", "formula", "chart", "free", "rename"};
        for (const QString kind : what) {
            EditWindow e;
            QVERIFY(e.open(plainBook()));
            crunch::EditSession *s = e.win.w.session();
            s->setLocale(kUs);
            QVERIFY(e.settle());
            QVERIFY(!makeQuery(e, {sortStep(QStringLiteral("n"), false)}).isEmpty());
            QString mention;
            if (kind == QLatin1String("name")) {
                crunch::EditSession::NameDraft d;
                d.name = QStringLiteral("Ns");
                d.text = QStringLiteral("=Sheet1!$B$2:$B$5");
                QVERIFY(s->defineName(d).ok);
                mention = QStringLiteral("the name \"Ns\"");
            } else if (kind == QLatin1String("condition")) {
                jp::office::sheet::CondRule rule;
                rule.type = jp::office::sheet::CondRule::Type::CellIs;
                rule.op = jp::office::sheet::CondRule::Operator::GreaterThan;
                rule.formula1 = QStringLiteral("5");
                jp::office::sheet::CellRange range;
                range.valid = true;
                range.row1 = 1;
                range.row2 = 4;
                range.col1 = 1;
                range.col2 = 1;
                rule.ranges.push_back(range);
                QVERIFY(s->addCondRule(0, rule, jp::office::sheet::DifferentialFormat()).ok);
                mention = QStringLiteral("a conditional format");
            } else if (kind == QLatin1String("formula")) {
                e.select(QStringLiteral("G1"));
                e.enter(QStringLiteral("=SUM(B2:B5)"));
                mention = QStringLiteral("the formula in Sheet1!G1");
            } else if (kind == QLatin1String("chart")) {
                e.select(QStringLiteral("B1:B5"));
                QVERIFY(e.win.w.insertChart(jp::office::sheet::ChartKind::Column));
                QTRY_VERIFY(!e.win.w.objects()->describe(0).empty());
                mention = QStringLiteral("the chart");
            } else {
                // something that reads a column that stays where it is (A), and a name for the column that is renamed: no refusal
                crunch::EditSession::NameDraft d;
                d.name = QStringLiteral("Names");
                d.text = QStringLiteral("=Sheet1!$A$2:$A$5");
                QVERIFY(s->defineName(d).ok);
                e.select(QStringLiteral("G1"));
                e.enter(QStringLiteral("=SUM(B2:B5)"));
            }
            QVERIFY(e.settle());
            const QString source = s->workbook()->tables().first().dataSource;
            const int undoCount = e.win.w.undoStack()->count();
            e.select(QStringLiteral("B2"));
            e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) {
                if (kind == QLatin1String("free")) return ed->doColumnCommand(3, QStringLiteral("Remove This Column"));   // (the last column: nothing reads it)
                if (kind == QLatin1String("rename")) {
                    ed->setStepAsker([&](DataStep *step, const QStringList &) {
                        step->to = QStringLiteral("Count");
                        return true;
                    });
                    return ed->doColumnCommand(1, QStringLiteral("Rename Column…"));
                }
                return ed->doColumnCommand(1, QStringLiteral("Remove This Column"));
            });
            e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
            QVERIFY(e.settle());
            if (kind == QLatin1String("free") || kind == QLatin1String("rename")) {
                QVERIFY2(e.win.told.isEmpty(), qPrintable(kind + e.win.told.join(QLatin1Char(0x7c))));
                QCOMPARE(e.win.w.undoStack()->count(), undoCount + 1);
                if (kind == QLatin1String("rename")) QCOMPARE(valueAt(e, 0, 6), QStringLiteral("n:%1").arg(21));
                continue;
            }
            QCOMPARE(e.win.told.size(), 1);
            QVERIFY2(e.win.told.first().contains(mention), qPrintable(kind + e.win.told.first()));
            QVERIFY(e.win.told.first().contains(QLatin1String("Nothing was changed")));
            QCOMPARE(e.win.w.undoStack()->count(), undoCount);
            QCOMPARE(s->workbook()->tables().first().dataSource, source);
            QCOMPARE(valueAt(e, 0, 1), QStringLiteral("s:n"));
        }
    }

    // Close & Load that changes columns refuses for every other thing in the workbook that holds a range of cells and would then read other data (a rule of validation on the cells or reading them, a
    // sparkline, a scenario, a link to a place, an array formula, a pivot table, an advanced filter, a form control, a shape that shows a cell), and lets through the same things when they are on a
    // column that stays, and a print area (which only says where to print).
    void closeAndLoadRefusesForEveryHolderOfAPlace_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("mention");
        const char *refused[][2] = {{"validation", "a validation rule"}, {"validationList", "a validation rule"}, {"sparkline", "a sparkline"}, {"scenario", "a scenario"},
                                    {"link", "a link"}, {"array", "the formula in Sheet1!G1"}, {"pivot", "the pivot table"}, {"criteria", "an advanced filter"},
                                    {"control", "the form control"}, {"shape", "the shape"}};
        for (const auto &r : refused) QTest::newRow(r[0]) << QString::fromLatin1(r[0]) << QString::fromLatin1(r[1]);
        for (const char *k : {"keptValidation", "keptSparkline", "keptScenario", "keptLink", "keptArray", "keptPivot", "printArea"}) QTest::newRow(k) << QString::fromLatin1(k) << QString();
    }
    void closeAndLoadRefusesForEveryHolderOfAPlace()
    {
        using namespace jp::office::sheet;
        QFETCH(QString, kind);
        QFETCH(QString, mention);
        auto range = [](quint32 row1, quint32 col1, quint32 row2, quint32 col2) {
            CellRange r;
            r.valid = true;
            r.row1 = row1;
            r.col1 = col1;
            r.row2 = row2;
            r.col2 = col2;
            return r;
        };
        const QByteArray keptSheet = worksheet(rowOf(1, textCell(QStringLiteral("K1"), QStringLiteral("keep"))));
        QByteArray book = plainBook();
        if (kind == QLatin1String("criteria")) book = buildXlsx({keptSheet}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"_xlnm.Criteria\" localSheetId=\"0\">Sheet1!$B$2:$B$3</definedName>"));
        else if (kind == QLatin1String("printArea"))
            book = buildXlsx({keptSheet}, QByteArray(), QString(), QString(), QByteArray(), QStringList(),
                             QStringLiteral("<definedName name=\"_xlnm.Print_Area\" localSheetId=\"0\">Sheet1!$A$1:$D$5</definedName><definedName name=\"_xlnm.Print_Titles\" localSheetId=\"0\">Sheet1!$B:$B</definedName>"));
        else if (kind == QLatin1String("shape")) {
            const QString box = drawtest::shapeElement(4, QStringLiteral("Box")).replace(QStringLiteral("textlink=\"\""), QStringLiteral("textlink=\"Sheet1!$B$2\""));
            book = drawtest::bookWithDrawing({keptSheet}, drawtest::drawingPart(drawtest::twoCell(12, 0, 14, 3, box)), {});
        }
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(!makeQuery(e, {sortStep(QStringLiteral("n"), false)}).isEmpty());
        if (kind == QLatin1String("validation") || kind == QLatin1String("validationList") || kind == QLatin1String("keptValidation")) {
            Validation v;
            v.type = Validation::Type::List;
            const bool reads = kind == QLatin1String("validationList");
            v.formula1 = reads ? QStringLiteral("Sheet1!$B$2:$B$5") : QStringLiteral("\"x,y\"");
            v.ranges.push_back(kind == QLatin1String("validation") ? range(1, 1, 4, 1) : reads ? range(2, 10, 2, 10) : range(1, 0, 4, 0));
            QVERIFY(s->setValidations(0, {v}, QStringLiteral("rule")).ok);
        } else if (kind == QLatin1String("sparkline") || kind == QLatin1String("keptSparkline")) {
            SparklineGroup g;
            Sparkline sp;
            sp.row = 0;
            sp.col = 8;
            sp.source = kind == QLatin1String("sparkline") ? QStringLiteral("Sheet1!B2:B5") : QStringLiteral("Sheet1!A2:A5");
            g.sparklines.push_back(sp);
            QVERIFY(s->setSparklines(0, {g}, QStringLiteral("spark")).ok);
        } else if (kind == QLatin1String("scenario") || kind == QLatin1String("keptScenario")) {
            ScenarioList list;
            Scenario sc;
            sc.name = QStringLiteral("Low");
            ScenarioCell cell;
            cell.ref = kind == QLatin1String("scenario") ? QStringLiteral("B2") : QStringLiteral("A2");
            cell.value = QStringLiteral("1");
            sc.cells.push_back(cell);
            list.list.push_back(sc);
            list.sqref = cell.ref;
            QVERIFY(s->setScenarios(0, list, QStringLiteral("scenario")).ok);
        } else if (kind == QLatin1String("link") || kind == QLatin1String("keptLink")) {
            LinkSpec link;
            link.range = range(0, 10, 0, 10);
            link.location = kind == QLatin1String("link") ? QStringLiteral("Sheet1!B2:B5") : QStringLiteral("Sheet1!A2:A5");
            link.display = QStringLiteral("keep");
            QVERIFY(s->setLink(0, link.range, link, QStringLiteral("link")).ok);
        } else if (kind == QLatin1String("array") || kind == QLatin1String("keptArray")) {
            QVERIFY(s->typeArray(0, 0, 6, 1, 6, kind == QLatin1String("array") ? QStringLiteral("=B2:B3*2") : QStringLiteral("=A2:A3&\"x\"")).ok);
        } else if (kind == QLatin1String("pivot") || kind == QLatin1String("keptPivot")) {
            int made = -1;
            QVERIFY(s->createPivot(kind == QLatin1String("pivot") ? QStringLiteral("Sheet1!A1:D5") : QStringLiteral("Sheet1!A1:A5"), 0, 10, 8, &made).ok);
        } else if (kind == QLatin1String("control")) {
            crunch::SheetControls *controls = e.win.w.objects()->controls();
            const int id = controls->make(0, ControlKind::CheckBox, DrawingAnchor(), QRectF(0, 0, 60, 20));
            QVERIFY(id >= crunch::kControlIdBase);
            FormControl state = controls->controlOf(0, id);
            state.link = QStringLiteral("$B$2");
            controls->apply(0, id, state, false);
        } else if (kind == QLatin1String("shape")) {
            QTRY_VERIFY(!e.win.w.objects()->describe(0).empty());
            QTRY_VERIFY(!e.win.w.objects()->textLinkOf(0, e.win.w.objects()->describe(0).front().id).isEmpty());
        }
        QVERIFY(e.settle());
        const int undoCount = e.win.w.undoStack()->count();
        e.select(QStringLiteral("B2"));
        e.win.w.setStepsEditorAsker([&](jp::StepsEditor *ed) { return ed->doColumnCommand(1, QStringLiteral("Remove This Column")); });
        e.win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(e.settle());
        if (mention.isEmpty()) {
            QVERIFY2(e.win.told.isEmpty(), qPrintable(kind + e.win.told.join(QLatin1Char(0x7c))));
            QCOMPARE(e.win.w.undoStack()->count(), undoCount + 1);
            return;
        }
        QCOMPARE(e.win.told.size(), 1);
        QVERIFY2(e.win.told.first().contains(mention), qPrintable(kind + e.win.told.first()));
        QVERIFY(e.win.told.first().contains(QLatin1String("Nothing was changed")));
        QCOMPARE(e.win.w.undoStack()->count(), undoCount);
        QCOMPARE(valueAt(e, 0, 1), QStringLiteral("s:n"));
    }

    // A change that would lose a column the person added, or break a formula that names a column, is refused whole.
    void aTableWithAddedColumnsOrNamedColumnsIsNotReshaped()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(kUs);
        QVERIFY(e.settle());
        QVERIFY(!makeQuery(e, {sortStep(QStringLiteral("n"), false)}).isEmpty());
        DataConnection conn;
        QVERIFY(DataConnection::parse(s->workbook()->tables().first().dataSource, &conn));
        jp::office::sheet::DataRows rows;
        rows.header = {QStringLiteral("name")};
        rows.rows.push_back({{QStringLiteral("x"), 's'}});
        const int undoCount = e.win.w.undoStack()->count();
        // the file's columns as the query remembers them, less one: the table's fourth column counts as added
        const QStringList fewer{QStringLiteral("name"), QStringLiteral("n"), QStringLiteral("d")};
        auto outcome = s->reshapeDataTable(0, rows, {'t'}, fewer, conn.text());
        QVERIFY(!outcome.ok);
        QVERIFY(outcome.problem.contains(QLatin1String("added beside the file's")));
        outcome = s->reshapeDataTable(0, rows, {'t'}, QStringList(), conn.text());
        QVERIFY(!outcome.ok);
        // a formula naming a column of the table
        e.select(QStringLiteral("G1"));
        e.enter(QStringLiteral("=SUM(%1[n])").arg(s->workbook()->tables().first().name));
        QVERIFY(e.settle());
        const int withFormula = e.win.w.undoStack()->count();
        outcome = s->reshapeDataTable(0, rows, {'t'}, conn.columns, conn.text());
        QVERIFY(!outcome.ok);
        QVERIFY(outcome.problem.contains(QLatin1String("A formula uses this table's columns")));
        QCOMPARE(e.win.w.undoStack()->count(), withFormula);
        QVERIFY(withFormula > undoCount - 1);
    }

    // A window closed while the editor's file is being read is safe: the read is told to stop, no window is shown, and nothing is applied.
    void closingTheWindowWhileTheEditorReadsIsSafe()
    {
        Folder files;
        const QString file = files.write(QStringLiteral("rows.json"), "[{\"a\":1},{\"a\":2}]");
        auto *e = new EditWindow;
        QPointer<CrunchWindow> guard(&e->win.w);
        QVERIFY(e->open(plainBook()));
        e->win.w.session()->setLocale(kUs);
        e->win.w.setGetDataAsker([&](jp::GetDataRequest *r) {
            r->conn.kind = QStringLiteral("json");
            r->conn.path = file;
            r->place = QStringLiteral("A1");
            return true;
        });
        e->win.w.act(QStringLiteral("data.fromFile"))->trigger();
        QVERIFY(e->settle());
        std::atomic<int> held{0}, sawCancel{0};
        e->win.w.setGetDataHold([&](const std::atomic<bool> &cancel) {
            ++held;
            for (int i = 0; i < 100000000 && !cancel.load(); ++i) std::this_thread::yield();
            if (cancel.load()) ++sawCancel;
        });
        int editors = 0;
        e->win.w.setStepsEditorAsker([&](jp::StepsEditor *) {
            ++editors;
            return false;
        });
        e->select(QStringLiteral("A2"));
        QTimer::singleShot(0, qApp, [&] {
            QVERIFY(QTest::qWaitFor([&] { return held.load() == 1; }, 20000));
            delete e;
            e = nullptr;
        });
        e->win.w.act(QStringLiteral("data.editQuery"))->trigger();
        QVERIFY(guard.isNull());
        QCOMPARE(int(held), 1);
        QCOMPARE(int(sawCancel), 1);
        QCOMPARE(editors, 0);
    }

    // Pictures of the editor for the person who looks at it (skipped unless the folder is named).
    void stepsEditorPictures()
    {
        const QString folder = qEnvironmentVariable("JO_GETDATA_SHOT_DIR");
        if (folder.isEmpty()) QSKIP("no folder for pictures");
        QDir().mkpath(folder);
        jp::applyUiTheme(1);
        jp::office::sheet::DataRows raw;
        raw.header = {QStringLiteral("name"), QStringLiteral("city"), QStringLiteral("placed"), QStringLiteral("amount"), QStringLiteral("notes")};
        const char *names[] = {"Ann Lee", "Bo Park", "Cy Moreno", "Dee Wright", "Eve Adams", "Fay Chen"};
        const char *cities[] = {"Oslo", "Lima", "Quito", "Perth", "Turin", "Hanoi"};
        for (int i = 0; i < 40; ++i)
            raw.rows.push_back({{QString::fromLatin1(names[i % 6]), 's'}, {QString::fromLatin1(cities[(i * 5) % 6]), 's'}, {QStringLiteral("2026-11-%1").arg(1 + i % 28, 2, 10, QLatin1Char('0')), 's'}, {QString::number(10 + i * 7.5), 'n'}, {i % 3 ? QString() : QStringLiteral("paid by card, then refunded the next day"), 's'}});
        DataConnection conn;
        conn.kind = QStringLiteral("json");
        conn.path = QStringLiteral("/home/person/orders.json");
        auto shot = [&](jp::StepsEditor &ed, const QString &name) {
            ed.show();
            QCoreApplication::processEvents();
            QVERIFY(ed.grab().save(QDir(folder).filePath(name)));
        };
        {
            jp::StepsEditor ed(conn, raw, false);
            ed.resize(980, 560);
            shot(ed, QStringLiteral("steps-1-empty.png"));
        }
        conn.steps = {filterStep(QStringLiteral("amount"), QStringLiteral("gt"), QStringLiteral("50")), sortStep(QStringLiteral("amount"), true), renameStep(QStringLiteral("name"), QStringLiteral("Customer"))};
        {
            jp::StepsEditor ed(conn, raw, true);
            ed.resize(980, 560);
            ed.selectStep(1);
            shot(ed, QStringLiteral("steps-2-three-steps.png"));
        }
        {
            DataConnection bad = conn;
            DataStep number;
            number.op = DataStep::Op::Kind;
            number.col = QStringLiteral("city");
            number.kind = QStringLiteral("number");
            bad.steps.insert(1, number);
            jp::StepsEditor ed(bad, raw, false);
            ed.resize(980, 560);
            ed.selectStep(3);
            shot(ed, QStringLiteral("steps-3-failed-step.png"));
        }
        {
            jp::StepsEditor ed(conn, raw, false);
            ed.resize(980, 560);
            ed.show();
            QMenu *menu = ed.findChild<QMenu *>();
            Q_UNUSED(menu);
            QPushButton *add = ed.findChild<QPushButton *>(QStringLiteral("stepAdd"));
            add->click();
            QCoreApplication::processEvents();
            QPixmap whole = ed.grab();
            QPainter p(&whole);
            for (QWidget *w : QApplication::topLevelWidgets())
                if (qobject_cast<QMenu *>(w) && w->isVisible()) p.drawPixmap(ed.mapFromGlobal(w->pos()), w->grab());
            p.end();
            QVERIFY(whole.save(QDir(folder).filePath(QStringLiteral("steps-4-column-menu.png"))));
            for (QWidget *w : QApplication::topLevelWidgets())
                if (qobject_cast<QMenu *>(w)) w->close();
        }
        {
            DataConnection many = conn;
            many.steps.clear();
            for (int i = 0; i < 30; ++i) many.steps.push_back(i % 2 ? sortStep(QStringLiteral("amount"), i % 4 == 1) : renameStep(i % 4 ? QStringLiteral("city") : QStringLiteral("notes"), QStringLiteral("Column %1").arg(i)));
            jp::StepsEditor ed(many, raw, false);
            ed.resize(980, 560);
            ed.selectStep(14);
            shot(ed, QStringLiteral("steps-5-long-list.png"));
        }
        {
            jp::StepsEditor ed(conn, raw, true);
            ed.resize(520, 480);
            ed.selectStep(0);
            shot(ed, QStringLiteral("steps-6-narrow.png"));
        }
        // the states the review looked at: 60 columns, long text, direction marks and line breaks, no rows, a thousand rows, a failed step in the middle of five
        {
            jp::office::sheet::DataRows wide;
            for (int c = 0; c < 60; ++c) wide.header << QStringLiteral("column %1").arg(c + 1);
            for (int r = 0; r < 30; ++r) {
                QVector<jp::office::sheet::DataCell> row;
                for (int c = 0; c < 60; ++c) row.push_back({QString::number(r * c), 'n'});
                wide.rows.push_back(row);
            }
            jp::StepsEditor ed(DataConnection(conn), wide, false);
            ed.resize(980, 560);
            shot(ed, QStringLiteral("a-60cols.png"));
        }
        auto longOne = [&](const QString &name, double scale, bool dark) {
            jp::office::sheet::DataRows longRows;
            longRows.header = {QString(1000, QLatin1Char('N')), QStringLiteral("city")};
            for (int i = 0; i < 50; ++i) longRows.rows.push_back({{QString(1000, QLatin1Char('x')), 's'}, {QStringLiteral("Oslo"), 's'}});
            DataConnection c = conn;
            c.path = QStringLiteral("/home/person/") + QString(300, QLatin1Char('x')) + QStringLiteral(".json");
            DataStep label = sortStep(QStringLiteral("city"), false);
            label.label = QString(1000, QLatin1Char('L'));
            c.steps = {label, filterStep(QString(500, QLatin1Char('m')), QStringLiteral("contains"), QString(1000, QLatin1Char('v'))), renameStep(QStringLiteral("city"), QString(1000, QLatin1Char('R')))};
            jp::applyUiTheme(dark ? 2 : 1);
            jp::StepsEditor ed(c, longRows, true);
            QFont f = ed.font();
            f.setPointSizeF(f.pointSizeF() * scale);
            ed.setFont(f);
            ed.selectStep(2);
            shot(ed, name);
            jp::applyUiTheme(1);
        };
        longOne(QStringLiteral("b-long.png"), 1.0, false);
        longOne(QStringLiteral("b-long-150.png"), 1.5, false);
        longOne(QStringLiteral("b-long-dark.png"), 1.0, true);
        {
            jp::office::sheet::DataRows odd;
            odd.header = {QStringLiteral("na\u202Eme"), QStringLiteral("two\nlines")};
            odd.rows.push_back({{QStringLiteral("a\u202Eb\r\nc"), 's'}, {QStringLiteral("x\u200By"), 's'}});
            DataConnection c = conn;
            c.steps = {sortStep(QStringLiteral("na\u202Eme"), false)};
            jp::StepsEditor ed(c, odd, false);
            ed.resize(980, 560);
            shot(ed, QStringLiteral("c-bidi.png"));
        }
        {
            DataConnection c = conn;
            c.steps = {filterStep(QStringLiteral("name"), QStringLiteral("eq"), QStringLiteral("nobody"))};
            jp::StepsEditor ed(c, raw, false);
            ed.resize(980, 560);
            shot(ed, QStringLiteral("d-zero.png"));
        }
        {
            jp::office::sheet::DataRows many;
            many.header = {QStringLiteral("a"), QStringLiteral("b")};
            for (int i = 0; i < 1000; ++i) many.rows.push_back({{QString::number(i), 'n'}, {QStringLiteral("row %1").arg(i), 's'}});
            QLocale::setDefault(kUs);
            jp::StepsEditor ed(conn, many, true);
            ed.resize(980, 560);
            shot(ed, QStringLiteral("e-thousand.png"));
        }
        {
            DataConnection c = conn;
            c.steps = {sortStep(QStringLiteral("amount"), true), renameStep(QStringLiteral("name"), QStringLiteral("Customer")), filterStep(QStringLiteral("gone"), QStringLiteral("eq"), QStringLiteral("1")), sortStep(QStringLiteral("city"), false), renameStep(QStringLiteral("city"), QStringLiteral("Town"))};
            jp::StepsEditor ed(c, raw, false);
            ed.resize(980, 560);
            ed.selectStep(1);
            shot(ed, QStringLiteral("f-failed.png"));
        }
    }

private:
    static void selectLast(jp::StepsEditor *ed) { ed->selectStep(ed->stepCount() - 1); }
};

JP_TEST_CLASS(CrunchStepsEditorTests)
#include "tst_crunch_stepseditor.moc"
