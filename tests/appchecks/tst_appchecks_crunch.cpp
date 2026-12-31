// The checks every app's window must pass, for JeffCrunch (see appchecks.h): its first five minutes, its standard commands, and every command it has.
//
// A new window with no file must hold a blank workbook that takes typing and a name like Book1 (JeffCrunch 0.10.0 shipped without one: its window was an empty grid that said the workbook "is still
// being opened", and nothing tested a window that was not opening a file).
#include "appchecks.h"
#include "../ownequationfolder.h"

#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/sortdialog.h"
#include "app/subtotaldialog.h"
#include "app/filterdialogs.h"
#include "app/pivotpane.h"
#include "app/filldialogs.h"
#include "app/errorcheckdialog.h"
#include "app/objectpicker.h"
#include "app/filescreen.h"
#include "app/getdata.h"
#include "app/ribbon.h"
#include "app/settings.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "sheetedit/editsession.h"
#include "office/package.h"
#include "sheet/notes.h"
#include "sheet/pivot.h"
#include "sheet/pivotbook.h"
#include "sheet/sheetreader.h"
#include "crunch/editwindow.h"
#include "grid/gridview.h"
#include "grid/pagelayoutview.h"
#include "sheetedit/objectstate.h"
#include "core/sheetobjects.h"
#include "testrunner.h"

#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QTimer>
#include <QLabel>
#include <QToolButton>
#include <QStatusBar>
#include <memory>
#include <new>

using namespace jp;
using namespace appchecks;

namespace {

CrunchWindow *asCrunch(AppWindow *w) { return static_cast<CrunchWindow *>(w); }

// Whether the window is ready for a person: nothing opening, nothing being worked out.
bool quiet(CrunchWindow *w) { return !w->isLoading() && !w->isCalculating() && !w->isSaving() && !w->busyForTest(); }

// The object that is picked, moved to a place of the sheet (the grid's units): a new shape goes to the middle of the cells in view, so several are put apart.
void placePickedObject(CrunchWindow *w, double x, double y)
{
    const int id = w->pickedObject();
    if (id < 0) return;
    jp::grid::ObjectBox box = w->objects()->layer()->boxNow(id);
    box.x = x;
    box.y = y;
    jp::office::sheet::DrawingAnchor anchor;
    w->objects()->layer()->attach(&w->view()->sheet().layout());
    if (!w->objects()->layer()->anchorAtBox(box, jp::office::sheet::AnchorKind::TwoCell, &anchor)) return;
    jp::crunch::ObjectEdit edit;
    edit.sheet = w->activeSheet();
    edit.id = id;
    edit.before = w->objects()->stateOf(edit.sheet, id);
    edit.after = w->objects()->stateMoved(edit.sheet, id, anchor);
    w->session()->changeObjects({edit}, QStringLiteral("Move"));
    waitFor([&] { return quiet(w); });
}

CrunchWindow *launchBlank()
{
    auto *w = new CrunchWindow();
    w->resize(1100, 640);
    w->show();
    w->newBlank();   // (what the program does when it is started with no file)
    waitFor([&] { return quiet(w); });
    return w;
}

// Types into a cell as a person does: the first character at the grid (which starts the entry), the rest into the cell's line, then Return.
void enter(CrunchWindow *w, qint64 row, qint64 col, const QString &text)
{
    w->view()->selectCell(row, col);
    QTest::keyClick(w->view(), text.at(0).toLatin1());
    if (w->cellEditor() && text.size() > 1) QTest::keyClicks(w->cellEditor(), text.mid(1));
    if (w->cellEditor()) QTest::keyClick(w->cellEditor(), Qt::Key_Return);
}

// What the grid shows in a cell.
QString shown(CrunchWindow *w, quint32 row, quint32 col)
{
    const std::optional<grid::Cell> cell = w->view()->sheet().cellAt(row, col);
    return cell ? w->view()->sheet().textOf(row, col, *cell) : QString();
}

}


class CrunchAppChecks : public QObject {
    Q_OBJECT

    Adapter m_app;

private Q_SLOTS:
    void initTestCase()
    {
        isolateSettings();
        (void)OwnGalleryFolder::redirected();   // (the saved equations of a test go to a folder of its own, never the person's)
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
        m_app.name = QStringLiteral("JeffCrunch");
        m_app.launch = [] { return static_cast<AppWindow *>(launchBlank()); };
        m_app.launchWith = [](const QString &path) -> AppWindow * {
            // (a file that is open in a window is not opened in a second: each window has a copy of its own)
            static int copies = 0;
            const QString copy = tempFile(QStringLiteral("copy-%1.%2").arg(++copies).arg(QFileInfo(path).suffix()));
            QFile::remove(copy);
            if (!QFile::copy(path, copy)) return nullptr;
            auto *w = new CrunchWindow();
            w->resize(1100, 640);
            w->show();
            if (!w->openFile(copy)) {
                delete w;
                return nullptr;
            }
            waitFor([&] { return w->hasWorkbook() && quiet(w); });
            return w;
        };
        m_app.type = [](AppWindow *w) { enter(asCrunch(w), 0, 0, QStringLiteral("12")); };
        // (AutoCorrect makes the first letter of the entry a capital when a word ends: the letters are what is asked)
        m_app.typedText = [](AppWindow *w) { return asCrunch(w)->isEditing() ? asCrunch(w)->cellEditor()->text().toLower() : QString(); };
        m_app.showPrint = [](AppWindow *w) -> QWidget * {
            w->act(QStringLiteral("file.print"))->trigger();
            return w->findChild<FileScreen *>();
        };
        m_app.reopen = [](const QString &path) -> QString {
            const QString ending = QFileInfo(path).suffix().toLower();
            if (ending != QLatin1String("xlsx") && ending != QLatin1String("xlsm")) return {};
            jp::office::Package p;
            QString why;
            if (!p.readLazyFile(path, &why)) return why.isEmpty() ? QStringLiteral("it is not read") : why;
            jp::office::sheet::Workbook b;
            return b.open(p, &why) ? QString() : why.isEmpty() ? QStringLiteral("it is not a workbook") : why;
        };
        m_app.settle = [](AppWindow *w) {
            waitFor([&] { return quiet(asCrunch(w)); });
            drain();
            waitFor([&] { return quiet(asCrunch(w)); });   // (what the events just run began: the page lines, the scan, the worker)
        };
        m_app.listen = [](AppWindow *aw, Watch *watch) {
            auto *w = asCrunch(aw);
            w->setNotifier([watch](const QString &title, const QString &text) { watch->told << title + QLatin1String(": ") + text; });
            w->setPicturePicker([] { return QString(); });
            w->setShapeTextAsker([](CrunchWindow::ShapeTextChoices *c) {
                c->text = QStringLiteral("Words");
                return true;
            });
            w->setLossAsker([watch](const QString &title, const QString &text) {
                watch->told << title + QLatin1String(": ") + text;
                return CrunchWindow::LossAnswer::Continue;
            });
            w->setSavePicker([](const QString &start, const QString &filter) {
                static int n = 0;
                const QString ending = filter.contains(QLatin1String("*.csv")) && !filter.contains(QLatin1String("*.xlsx")) ? QStringLiteral(".csv") : QStringLiteral(".xlsx");
                Q_UNUSED(start);
                return tempFile(QStringLiteral("every-%1%2").arg(++n).arg(ending));
            });
        };
        m_app.docState = [](AppWindow *aw) {
            auto *w = asCrunch(aw);
            QString s = QStringLiteral("%1%2%3|%4|%5|%6").arg(w->hasWorkbook()).arg(w->isLoading()).arg(w->isModified()).arg(w->filePath(), w->view()->selectionName()).arg(w->isEditing());
            if (w->session()) {
                QByteArray bytes;
                QString why;
                s += w->snapshotBytesForTest(&bytes, &why) ? QLatin1Char('|') + zipDigest(bytes) : QLatin1Char('|') + why;
            }
            s += w->view()->inNoteKeys() ? QStringLiteral("|notekeys%1,%2").arg(w->view()->noteKeysBox().x()).arg(w->view()->noteKeysBox().y()) : QStringLiteral("|notekeys-");   // (a note's box taken by the keys)
            const grid::GridView::ViewState v = w->view()->viewState();
            s += QStringLiteral("|crop%1").arg(w->objectPicker() ? w->objectPicker()->cropId() : -1);   // (Crop shows handles: what the window shows, not the sheet)
            s += QStringLiteral("|arrows%1|formulas%2|breaks%3,%4|painter%5").arg(w->arrowCount()).arg(w->view()->sheet().showFormulas()).arg(w->view()->pageBreakRows().size()).arg(w->view()->pageBreakCols().size()).arg(w->formatPainterActive());
            return s + QStringLiteral("|%1|%2,%3|%4,%5|%6,%7|%8").arg(w->view()->zoom()).arg(v.frozenRows).arg(v.frozenCols).arg(v.scrollX).arg(v.scrollY).arg(v.gridlines).arg(v.headings).arg(w->view()->rangeName());
        };
        // The sample: a small workbook built here (numbers, text, formulas), written to a file.
        {
            QFile f(tempFile(QStringLiteral("sample.xlsx")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(crunchtest::editBook());
        }
        m_app.sampleFile = tempFile(QStringLiteral("sample.xlsx"));
        // The places a person is in when a command is there to use. A blank workbook has nothing in it, so a few cells are typed first (the sample has its own).
        auto fill = [](CrunchWindow *w) {
            if (w->view()->sheet().cellAt(0, 0).has_value()) return;
            enter(w, 0, 0, QStringLiteral("3"));
            enter(w, 0, 1, QStringLiteral("5"));
            enter(w, 0, 2, QStringLiteral("=A1+B1"));
            enter(w, 1, 0, QStringLiteral("1"));
            enter(w, 1, 1, QStringLiteral("2"));
            enter(w, 1, 2, QStringLiteral("=A2+B2"));
            enter(w, 2, 0, QStringLiteral("text"));
            waitFor([&] { return quiet(w); });
        };
        using Ctx = Adapter::Context;
        auto in = [fill](const QString &name, std::function<void(CrunchWindow *)> enterIt, bool fileOnly = false) {
            return Ctx{name, [fill, enterIt](AppWindow *aw, bool) {
                           auto *w = asCrunch(aw);
                           fill(w);
                           enterIt(w);
                       }, fileOnly};
        };
        m_app.contexts = {
            in(QStringLiteral("a block of cells selected"), [](CrunchWindow *w) { w->view()->selectRange(0, 0, 2, 2); }),
            in(QStringLiteral("two examples typed beside a column of data"), [](CrunchWindow *w) {
                const char *names[] = {"Smith, Ann", "Jones, Bob", "Lee, Cy", "Park, Di"};
                for (int r = 0; r < 4; ++r) enter(w, r, 0, QString::fromLatin1(names[r]));
                enter(w, 0, 1, QStringLiteral("Ann Smith"));
                enter(w, 1, 1, QStringLiteral("Bob Jones"));
                w->view()->selectCell(2, 1);
            }),
            in(QStringLiteral("whole rows selected"), [](CrunchWindow *w) { w->view()->selectRows(0, 1); }),
            in(QStringLiteral("whole columns selected"), [](CrunchWindow *w) { w->view()->selectColumns(0, 1); }),
            in(QStringLiteral("a formula's cell selected"), [](CrunchWindow *w) { w->view()->selectCell(0, 1); }),
            in(QStringLiteral("cells copied"), [](CrunchWindow *w) {
                w->view()->selectRange(0, 0, 1, 1);
                w->act(QStringLiteral("edit.copy"))->trigger();
                waitFor([&] { return !w->isCopying(); });
                w->view()->selectCell(5, 5);
            }),
            in(QStringLiteral("a cell below and right of the first"), [](CrunchWindow *w) { w->view()->selectCell(3, 2); }),
            in(QStringLiteral("a long text in a cell"), [](CrunchWindow *w) {
                enter(w, 6, 6, QStringLiteral("alpha beta gamma delta epsilon zeta eta theta iota kappa lambda"));
                waitFor([&] { return quiet(w); });
                w->view()->selectCell(6, 6);
            }),
            in(QStringLiteral("rows and columns in a group"), [](CrunchWindow *w) {
                w->view()->selectRows(0, 1);
                w->act(QStringLiteral("outline.groupRows"))->trigger();
                w->view()->selectColumns(0, 1);
                w->act(QStringLiteral("outline.groupColumns"))->trigger();
                waitFor([&] { return quiet(w); });
                w->view()->selectRange(0, 0, 1, 1);
            }),
            in(QStringLiteral("a cell with a sparkline selected"), [](CrunchWindow *w) {
                // two groups, the first of two sparklines, and the cells of all of them selected (so that Group and Ungroup have something to do)
                auto group = [](const QVector<quint32> &rows) {
                    jp::office::sheet::SparklineGroup g;
                    g.series = jp::office::sheet::ColorSpec::fromRgb(0x376092);
                    for (const quint32 r : rows) {
                        jp::office::sheet::Sparkline sp;
                        sp.row = r;
                        sp.col = 6;
                        sp.source = QStringLiteral("Sheet1!$A$1:$C$1");
                        g.sparklines.append(sp);
                    }
                    return g;
                };
                w->session()->setSparklines(0, {group({4, 5}), group({6})}, QStringLiteral("Create Sparklines"));
                waitFor([&] { return quiet(w); });
                w->view()->selectRange(4, 6, 6, 6);
            }),
            in(QStringLiteral("a change to undo"), [](CrunchWindow *w) { enter(w, 4, 4, QStringLiteral("9")); }),
            in(QStringLiteral("a change undone"), [](CrunchWindow *w) {
                enter(w, 4, 4, QStringLiteral("9"));
                waitFor([&] { return quiet(w); });
                w->act(QStringLiteral("edit.undo"))->trigger();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("the cursor in a table"), [](CrunchWindow *w) {
                w->setTableMakeAsker([](QString *, bool *headers) {
                    *headers = true;
                    return true;
                });
                w->view()->selectCell(1, 1);
                w->act(QStringLiteral("insert.table"))->trigger();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a chart selected"), [](CrunchWindow *w) {
                w->view()->selectRange(0, 0, 1, 1);
                w->insertChart(jp::office::sheet::ChartKind::Column);
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a chart selected, and a second sheet"), [](CrunchWindow *w) {
                w->act(QStringLiteral("sheet.insertEnd"))->trigger();
                waitFor([&] { return quiet(w); });
                w->setActiveSheet(0);
                drain();   // (the first sheet's objects are put in the layer between events: a chart made before that is not picked)
                w->view()->selectRange(0, 0, 1, 1);
                w->insertChart(jp::office::sheet::ChartKind::Column);
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("two charts, the later one selected"), [](CrunchWindow *w) {
                w->view()->selectRange(0, 0, 1, 1);
                w->insertChart(jp::office::sheet::ChartKind::Column);
                waitFor([&] { return quiet(w); });
                w->insertChart(jp::office::sheet::ChartKind::Line);
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("an equation selected"), [](CrunchWindow *w) {
                w->act(QStringLiteral("insert.equationDesign3"))->trigger();
                waitFor([&] { return quiet(w); });
                for (const int id : w->objects()->idsOf(0))
                    if (!w->objects()->isDeleted(0, id)) w->objects()->layer()->select(id);
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a picture selected"), [](CrunchWindow *w) {
                QImage image(60, 30, QImage::Format_ARGB32);
                image.fill(Qt::darkCyan);
                const QString file = tempFile(QStringLiteral("picture.png"));
                image.save(file);
                w->insertPictureFile(file);
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a shape selected"), [](CrunchWindow *w) {
                w->insertShape(QStringLiteral("rect"));
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a text box selected"), [](CrunchWindow *w) {
                w->insertTextBox();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a Text Art selected"), [](CrunchWindow *w) {
                w->insertTextArt(QStringLiteral("plain"));
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("three shapes picked together"), [](CrunchWindow *w) {
                for (const auto &at : {std::pair<int, int>{20, 20}, {300, 60}, {560, 260}}) {
                    w->insertShape(QStringLiteral("rect"));
                    waitFor([&] { return quiet(w); });
                    placePickedObject(w, at.first, at.second);
                }
                w->pickObjects(w->objects()->idsOf(w->activeSheet()));
            }),
            in(QStringLiteral("a group selected"), [](CrunchWindow *w) {
                for (const auto &at : {std::pair<int, int>{20, 20}, {300, 140}}) {
                    w->insertShape(QStringLiteral("rect"));
                    waitFor([&] { return quiet(w); });
                    placePickedObject(w, at.first, at.second);
                }
                w->pickObjects(w->objects()->idsOf(w->activeSheet()));
                w->groupObjects();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a note in two cells, the later one selected"), [](CrunchWindow *w) {
                w->session()->setNote(0, 0, 0, QStringLiteral("A note"), QStringLiteral("me"), false, QStringLiteral("Add Note"));
                w->session()->setNote(0, 1, 1, QStringLiteral("Another"), QStringLiteral("me"), false, QStringLiteral("Add Note"));
                w->view()->selectCell(1, 1);
            }),
            in(QStringLiteral("a note in two cells, the earlier one selected"), [](CrunchWindow *w) {
                w->session()->setNote(0, 0, 0, QStringLiteral("A note"), QStringLiteral("me"), false, QStringLiteral("Add Note"));
                w->session()->setNote(0, 1, 1, QStringLiteral("Another"), QStringLiteral("me"), false, QStringLiteral("Add Note"));
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("a filter on"), [](CrunchWindow *w) {
                jp::office::sheet::AutoFilter f;
                jp::office::sheet::parseRangeRef(QStringLiteral("A1:C3"), &f.ref);
                jp::office::sheet::FilterColumn c;
                c.column = 0;
                c.kind = jp::office::sheet::FilterColumn::Kind::Values;
                c.values = {QStringLiteral("1"), QStringLiteral("3")};
                f.columns.append(c);
                w->applyFilter(f, QStringLiteral("Filtering"));
                waitFor([&] { return !w->isFiltering() && quiet(w); });
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("a filter on, and a value changed after"), [](CrunchWindow *w) {
                jp::office::sheet::AutoFilter f;
                jp::office::sheet::parseRangeRef(QStringLiteral("A1:C3"), &f.ref);
                jp::office::sheet::FilterColumn c;
                c.column = 0;
                c.kind = jp::office::sheet::FilterColumn::Kind::Values;
                c.values = {QStringLiteral("1"), QStringLiteral("3")};
                f.columns.append(c);
                w->applyFilter(f, QStringLiteral("Filtering"));
                waitFor([&] { return !w->isFiltering() && quiet(w); });
                enter(w, 1, 0, shown(w, 1, 0) == QLatin1String("1") ? QStringLiteral("9") : QStringLiteral("1"));   // (what the filter lets through, or does not: the other)
                waitFor([&] { return quiet(w); });
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("arrows drawn to a formula's cells"), [](CrunchWindow *w) {
                w->view()->selectCell(0, 2);
                w->act(QStringLiteral("formulas.tracePrecedents"))->trigger();
            }),
            in(QStringLiteral("a print area set"), [](CrunchWindow *w) {
                w->view()->selectRange(0, 0, 1, 1);
                w->act(QStringLiteral("printarea.set"))->trigger();
            }),
            in(QStringLiteral("a picture behind the cells"), [](CrunchWindow *w) {
                static QTemporaryDir folder;
                const QString path = folder.filePath(QStringLiteral("tile.png"));
                QImage tile(4, 4, QImage::Format_RGB32);
                tile.fill(Qt::darkGreen);
                tile.save(path);
                w->setPictureAsker([path] { return path; });
                w->act(QStringLiteral("page.background"))->trigger();
            }),
            in(QStringLiteral("a sheet that runs over a page"), [](CrunchWindow *w) {
                w->setSizeAsker([](CrunchWindow::SizeRequest *r) {
                    r->value = 400;
                    return true;
                });
                w->view()->selectRows(0, 5);
                w->act(QStringLiteral("format.rowHeight"))->trigger();
                waitFor([&] { return quiet(w); });
                // (the page layout, seen once, has the page lines worked out)
                w->act(QStringLiteral("view.pageLayout"))->trigger();
                w->act(QStringLiteral("view.normal"))->trigger();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a cell with a note"), [](CrunchWindow *w) {
                w->session()->setNote(0, 0, 0, QStringLiteral("A note"), QStringLiteral("me"), false, QStringLiteral("Add Note"));
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("a shown note with a box of its own"), [](CrunchWindow *w) {
                w->session()->setNote(0, 0, 0, QStringLiteral("A note"), QStringLiteral("me"), true, QStringLiteral("Add Note"));
                jp::office::sheet::NoteBox box;
                box.set = true;
                box.col1 = 1;
                box.col2 = 3;
                box.row1 = 0;
                box.row2 = 3;
                w->session()->setNoteBox(0, 0, 0, box, QStringLiteral("Move or Size Note"));
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("a comment on a cell"), [](CrunchWindow *w) {
                w->session()->newComment(0, 0, 0, QStringLiteral("A comment"), QStringLiteral("me"), QStringLiteral("New Comment"));
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("a note and a comment, the note selected"), [](CrunchWindow *w) {
                w->session()->setNote(0, 0, 0, QStringLiteral("A note"), QStringLiteral("me"), false, QStringLiteral("Add Note"));
                w->session()->newComment(0, 1, 1, QStringLiteral("A comment"), QStringLiteral("me"), QStringLiteral("New Comment"));
                w->view()->selectCell(0, 0);
            }),
            in(QStringLiteral("a cell with a link"), [](CrunchWindow *w) {
                jp::office::sheet::CellRange cell;
                jp::office::sheet::parseRangeRef(QStringLiteral("B2"), &cell);
                jp::office::sheet::LinkSpec link;
                link.target = QStringLiteral("https://example.org/");
                w->session()->setLink(0, cell, link, QStringLiteral("Link"));
                w->view()->selectCell(1, 1);
            }),
            in(QStringLiteral("a formula that refers to itself"), [](CrunchWindow *w) {
                enter(w, 4, 0, QStringLiteral("=A5+1"));
                waitFor([&] { return quiet(w); });
                w->view()->selectCell(4, 0);
            }),
            in(QStringLiteral("a workbook worked out by hand with a change waiting"), [](CrunchWindow *w) {
                // (the formulas are worked out on a key only: the cell typed now leaves C1 as it was, and the commands that work everything out have something to show)
                w->act(QStringLiteral("formulas.calcManual"))->trigger();
                waitFor([&] { return quiet(w); });
                enter(w, 0, 0, QStringLiteral("40"));
                waitFor([&] { return quiet(w) && w->calculationDue(); });
                w->view()->selectCell(5, 5);
            }),
            in(QStringLiteral("an error that comes from a cell it reads"), [](CrunchWindow *w) {
                enter(w, 6, 0, QStringLiteral("=1/0"));
                enter(w, 6, 1, QStringLiteral("=A7+1"));
                waitFor([&] { return quiet(w); });
                w->view()->selectCell(6, 1);
            }),
            in(QStringLiteral("a cell circled by Circle Invalid Data"), [](CrunchWindow *w) {
                enter(w, 1, 1, QStringLiteral("50"));
                waitFor([&] { return quiet(w); });
                jp::office::sheet::CellRange cell;
                jp::office::sheet::parseRangeRef(QStringLiteral("B2"), &cell);
                jp::office::sheet::Validation rule;
                rule.type = jp::office::sheet::Validation::Type::Whole;
                rule.compare = jp::office::sheet::Validation::Compare::Between;
                rule.formula1 = "1";
                rule.formula2 = "9";
                w->setValidationOn(cell, rule);
                w->circleInvalidData();
            }),
            in(QStringLiteral("a hidden row and column, around them selected"), [](CrunchWindow *w) {
                w->view()->selectRows(1, 1);
                w->act(QStringLiteral("format.hideRows"))->trigger();
                w->view()->selectColumns(1, 1);
                w->act(QStringLiteral("format.hideColumns"))->trigger();
                w->view()->selectRange(0, 0, 3, 3);
            }),
            in(QStringLiteral("a merged block"), [](CrunchWindow *w) {
                w->setConfirmAsker([](const QString &, const QString &) { return true; });
                w->view()->selectRange(0, 0, 0, 1);
                w->act(QStringLiteral("fmt.merge.cells"))->trigger();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a second sheet"), [](CrunchWindow *w) {
                w->act(QStringLiteral("sheet.insertEnd"))->trigger();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("a hidden sheet"), [](CrunchWindow *w) {
                w->act(QStringLiteral("sheet.insertEnd"))->trigger();
                waitFor([&] { return quiet(w); });
                w->act(QStringLiteral("sheet.hide"))->trigger();
                waitFor([&] { return quiet(w); });
            }),
            in(QStringLiteral("the header of a page being typed in"), [](CrunchWindow *w) {
                w->act(QStringLiteral("view.pageLayout"))->trigger();
                auto *pages = w->findChild<grid::PageLayoutView *>();
                if (!pages) return;
                waitFor([&] { return !pages->zoneRect(0, true, 1).isEmpty(); });
                Q_EMIT pages->zoneClicked(0, true, 1);
            }),
            in(QStringLiteral("the header of a page being typed in, with a picture put in"), [](CrunchWindow *w) {
                static QTemporaryDir folder;
                const QString path = folder.filePath(QStringLiteral("logo.png"));
                QImage logo(40, 20, QImage::Format_RGB32);
                logo.fill(Qt::darkBlue);
                logo.save(path);
                w->setPictureAsker([path] { return path; });
                w->act(QStringLiteral("view.pageLayout"))->trigger();
                auto *pages = w->findChild<grid::PageLayoutView *>();
                if (!pages) return;
                waitFor([&] { return !pages->zoneRect(0, true, 1).isEmpty(); });
                Q_EMIT pages->zoneClicked(0, true, 1);
                w->act(QStringLiteral("hf.picture"))->trigger();
            }),
            in(QStringLiteral("a cell being typed in"), [](CrunchWindow *w) {
                w->view()->selectCell(5, 5);
                QTest::keyClick(w->view(), Qt::Key_Equal);
            }),
            // (last: it takes the longest to set up, and only the pivot table's own commands need it)
            in(QStringLiteral("the cursor in a pivot table"), [](CrunchWindow *w) {
                for (quint32 r = 0; r < 5; ++r) {
                    enter(w, r, 0, r == 0 ? QStringLiteral("Region") : (r % 2 ? QStringLiteral("East") : QStringLiteral("West")));
                    enter(w, r, 1, r == 0 ? QStringLiteral("Month") : (r < 3 ? QStringLiteral("Jan") : QStringLiteral("Feb")));
                    enter(w, r, 2, r == 0 ? QStringLiteral("Amount") : QString::number(r * 10));
                }
                w->setPivotCreateAsker([](QString *source, bool *newSheet, QString *where) {
                    *source = QStringLiteral("A1:C5");
                    *newSheet = false;
                    *where = QStringLiteral("E3");
                    return true;
                });
                w->view()->selectCell(0, 0);
                w->act(QStringLiteral("insert.pivot"))->trigger();
                waitFor([&] { return quiet(w); });
                jp::office::sheet::PivotTable table = *w->session()->workbook()->pivots().table(0).table;
                table.rowFields = {0};
                jp::office::sheet::PivotDataField d;
                d.fld = 2;
                d.name = QStringLiteral("Sum of Amount");
                table.dataFields.append(d);
                w->session()->setPivot(0, table, true, QStringLiteral("Add Field to Pivot Table"));
                waitFor([&] { return quiet(w); });
                w->view()->selectCell(3, 4);
            }),
            // (a table read from a file, and the file then has another row: Refresh and Refresh All have something to read again)
            in(QStringLiteral("the cursor in a table made by Get Data"), [](CrunchWindow *w) {
                static QTemporaryDir folder;
                const QString file = folder.filePath(QStringLiteral("rows.json"));
                auto write = [&](const QByteArray &bytes) {
                    QFile f(file);
                    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(bytes);
                };
                write("[{\"name\":\"Ann\",\"n\":1},{\"name\":\"Bob\",\"n\":2}]");
                w->setGetDataAsker([file](jp::GetDataRequest *r) {
                    r->conn.kind = QStringLiteral("json");
                    r->conn.path = file;
                    r->place = QStringLiteral("H20");
                    return true;
                });
                waitFor([&] { return quiet(w) && w->act(QStringLiteral("data.fromFile"))->isEnabled(); });
                w->act(QStringLiteral("data.fromFile"))->trigger();
                waitFor([&] { return quiet(w) && !w->session()->workbook()->tables().isEmpty(); }, 3000);
                write("[{\"name\":\"Ann\",\"n\":1},{\"name\":\"Bob\",\"n\":2},{\"name\":\"Cy\",\"n\":3}]");
                w->view()->selectCell(20, 8);
            }),
            in(QStringLiteral("the cursor in a pivot table that has a filter"), [](CrunchWindow *w) {
                for (quint32 r = 0; r < 5; ++r) {
                    enter(w, r, 0, r == 0 ? QStringLiteral("Region") : (r % 2 ? QStringLiteral("East") : QStringLiteral("West")));
                    enter(w, r, 1, r == 0 ? QStringLiteral("Month") : (r < 3 ? QStringLiteral("Jan") : QStringLiteral("Feb")));
                    enter(w, r, 2, r == 0 ? QStringLiteral("Amount") : QString::number(r * 10));
                }
                w->setPivotCreateAsker([](QString *source, bool *newSheet, QString *where) {
                    *source = QStringLiteral("A1:C5");
                    *newSheet = false;
                    *where = QStringLiteral("E8");
                    return true;
                });
                w->view()->selectCell(0, 0);
                w->act(QStringLiteral("insert.pivot"))->trigger();
                waitFor([&] { return quiet(w); });
                jp::office::sheet::PivotTable table = *w->session()->workbook()->pivots().table(0).table;
                table.rowFields = {0};
                jp::office::sheet::PivotDataField d;
                d.fld = 2;
                d.name = QStringLiteral("Sum of Amount");
                table.dataFields.append(d);
                jp::office::sheet::PivotPageField page;
                page.fld = 1;
                table.pageFields.append(page);
                w->session()->setPivot(0, table, true, QStringLiteral("Add Field to Pivot Table"));
                waitFor([&] { return quiet(w); });
                const jp::office::sheet::CellRange where = w->session()->workbook()->pivots().locationOf(0);
                w->view()->selectCell(where.row1 + 1, where.col1);
            }),
        };
        // (where a command is best tried first: the others come after, so the hints only make the run quicker)
        m_app.hints = {
            {QStringLiteral("pivot."), {QStringLiteral("the cursor in a pivot table")}},
            {QStringLiteral("data.refresh"), {QStringLiteral("the cursor in a table made by Get Data")}},
            {QStringLiteral("fill.flash"), {QStringLiteral("two examples typed beside a column of data")}},
            {QStringLiteral("pivot.reportPages"), {QStringLiteral("the cursor in a pivot table that has a filter")}},
            {QStringLiteral("hf."), {QStringLiteral("the header of a page being typed in")}},
            {QStringLiteral("hf.formatPicture"), {QStringLiteral("the header of a page being typed in, with a picture put in")}},
            {QStringLiteral("notes."), {QStringLiteral("a note in two cells, the later one selected"), QStringLiteral("a note in two cells, the earlier one selected"), QStringLiteral("a cell with a note"), QStringLiteral("a shown note with a box of its own")}},
            {QStringLiteral("object."), {QStringLiteral("two charts, the later one selected"), QStringLiteral("a shape selected"), QStringLiteral("a picture selected")}},
            {QStringLiteral("object.dir"), {QStringLiteral("a text box selected")}},
            {QStringLiteral("object.crop"), {QStringLiteral("a picture selected")}},
            {QStringLiteral("object.compress"), {QStringLiteral("a picture selected")}},
            {QStringLiteral("object.textArt"), {QStringLiteral("a Text Art selected")}},
            {QStringLiteral("object.align"), {QStringLiteral("three shapes picked together")}},
            {QStringLiteral("object.distribute"), {QStringLiteral("three shapes picked together")}},
            {QStringLiteral("object.group"), {QStringLiteral("three shapes picked together")}},
            {QStringLiteral("object.ungroup"), {QStringLiteral("a group selected")}},
            {QStringLiteral("chartdesign."), {QStringLiteral("a chart selected")}},
            {QStringLiteral("chartdesign.moveChart"), {QStringLiteral("a chart selected, and a second sheet")}},
            {QStringLiteral("comments."), {QStringLiteral("a comment on a cell"), QStringLiteral("a note and a comment, the note selected")}},
            {QStringLiteral("link."), {QStringLiteral("a cell with a link")}},
            {QStringLiteral("filter."), {QStringLiteral("a filter on"), QStringLiteral("a filter on, and a value changed after")}},
            {QStringLiteral("printarea."), {QStringLiteral("a print area set")}},
            {QStringLiteral("page.deleteBackground"), {QStringLiteral("a picture behind the cells")}},
            {QStringLiteral("sheet."), {QStringLiteral("a second sheet"), QStringLiteral("a hidden sheet")}},
            {QStringLiteral("formulas.trace"), {QStringLiteral("a formula's cell selected")}},
            {QStringLiteral("formulas.traceError"), {QStringLiteral("an error that comes from a cell it reads")}},
            {QStringLiteral("formulas.nextError"), {QStringLiteral("an error that comes from a cell it reads")}},
            {QStringLiteral("formulas.previousError"), {QStringLiteral("an error that comes from a cell it reads")}},
            {QStringLiteral("formulas.removeArrows"), {QStringLiteral("arrows drawn to a formula's cells")}},
            {QStringLiteral("formulas.circular"), {QStringLiteral("a formula that refers to itself")}},
            {QStringLiteral("formulas.calculate"), {QStringLiteral("a workbook worked out by hand with a change waiting")}},
            {QStringLiteral("formulas.rebuild"), {QStringLiteral("a workbook worked out by hand with a change waiting")}},
            {QStringLiteral("format.unhide"), {QStringLiteral("a hidden row and column, around them selected")}},
            {QStringLiteral("fmt.merge"), {QStringLiteral("a merged block"), QStringLiteral("a block of cells selected")}},
            {QStringLiteral("table."), {QStringLiteral("the cursor in a table")}},
            {QStringLiteral("spark."), {QStringLiteral("a cell with a sparkline selected")}},
            {QStringLiteral("view.pageBreaks"), {QStringLiteral("a sheet that runs over a page")}},
            {QStringLiteral("data.clearCircles"), {QStringLiteral("a cell circled by Circle Invalid Data")}},
        };
        // The dialogs that no command opens by itself: a person reaches them from a filter button, a pivot table's pane, or a sorted block (see Adapter::documentDialogs).
        m_app.documentDialogs = {
            {QStringLiteral("Sort"), QStringLiteral("a block of cells selected"), [](AppWindow *aw) {
                 SortDialog::Provider provider;
                 provider.names = [](bool, bool) { return QStringList{QStringLiteral("Item"), QStringLiteral("Amount"), QStringLiteral("Total")}; };
                 provider.colors = [](int, bool, bool) { return SortDialog::Colors(); };
                 provider.icons = [](int, bool) { return SortDialog::Icons(); };
                 crunch::SortSpec spec;
                 crunch::SortLevel level;
                 level.key = 1;
                 spec.levels.append(level);
                 spec.hasHeader = true;
                 SortDialog dialog(provider, spec, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Subtotal"), QStringLiteral("a block of cells selected"), [](AppWindow *aw) {
                 SubtotalDialog dialog({QStringLiteral("Item"), QStringLiteral("Amount"), QStringLiteral("Total")}, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Your Own Condition"), QString(), [](AppWindow *aw) {
                 CustomFilterDialog dialog(QStringLiteral("Amount"), false, calc::DateSystem::Date1900, FilterAsk::Custom, nullptr, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Largest or Smallest"), QString(), [](AppWindow *aw) {
                 TopFilterDialog dialog(QStringLiteral("Amount"), nullptr, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Field Settings"), QString(), [](AppWindow *aw) {
                 FieldSettings settings;
                 settings.sourceName = QStringLiteral("Region");
                 settings.name = QStringLiteral("Region");
                 settings.dataNames = {QStringLiteral("Sum of Amount")};
                 settings.items = {{QStringLiteral("East"), 0, true}, {QStringLiteral("West"), 1, true}};
                 FieldSettingsDialog dialog(settings, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Value Field Settings"), QString(), [](AppWindow *aw) {
                 ValueFieldSettings settings;
                 settings.sourceName = QStringLiteral("Amount");
                 settings.name = QStringLiteral("Sum of Amount");
                 settings.bases = {{0, QStringLiteral("Region"), {QStringLiteral("East"), QStringLiteral("West")}}};
                 ValueFieldDialog dialog(settings, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Grouping"), QString(), [](AppWindow *aw) {
                 GroupChoice choice;
                 choice.startText = QStringLiteral("0");
                 choice.endText = QStringLiteral("100");
                 choice.stepText = QStringLiteral("10");
                 GroupDialog dialog(choice, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Grouping dates"), QString(), [](AppWindow *aw) {
                 GroupChoice choice;
                 choice.isDate = true;
                 choice.levels = {QStringLiteral("Months")};
                 GroupDialog dialog(choice, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Fill Across Worksheets"), QString(), [](AppWindow *aw) {
                 FillAcrossDialog dialog({QStringLiteral("Sheet1"), QStringLiteral("Sheet2")}, 0, aw);
                 dialog.exec();
             }},
            {QStringLiteral("Error Checking"), QString(), [](AppWindow *aw) {
                 ErrorCheckDialog dialog({QStringLiteral("B3"), QStringLiteral("C4")}, {QStringLiteral("The formula divides by zero."), QStringLiteral("The number is stored as text.")}, 0, aw, {QString(), QStringLiteral("Convert to Number")});
                 dialog.exec();
             }},
        };
        m_app.skipped = {};
        // What a command may leave as it is, where what it does has nothing to do.
        const QString menu = QStringLiteral("the name of a menu: its choices are the commands, and it has none of its own");
        m_app.quiet = {
            {QStringLiteral("cells.format"), menu},
            {QStringLiteral("formulas.options"), menu},
            {QStringLiteral("sheet.tabColor"), menu},
            {QStringLiteral("sheet.unhide"), menu},
            {QStringLiteral("insert.textBox.draw"), QStringLiteral("it arms the draw tool and changes nothing before the drag; aDragDrawsATextBoxOfTheDraggedSizeInOneStep drags it")},
            {QStringLiteral("object.dir.horz"), QStringLiteral("a text box starts across, so choosing across changes nothing; textDirectionHasThreeChoicesAndEachIsOneStepThatUndoesAndIsSaved turns one and back")},
            {QStringLiteral("fmt.border.draw"), QStringLiteral("it picks up the pen: the pointer and a line in the status bar change, and the borders are made by a mouse drag over the grid")},
            {QStringLiteral("fmt.border.drawGrid"), QStringLiteral("it picks up the pen for a grid: the pointer and a line in the status bar change, and the borders are made by a mouse drag over the grid")},
            {QStringLiteral("fmt.border.erase"), QStringLiteral("it picks up the eraser: the pointer and a line in the status bar change, and the borders are taken off by a mouse drag over the grid")},
            {QStringLiteral("design.themes.save@file"), QStringLiteral("it tells in a message that a workbook from a file has no theme to save (the samples here have no theme part), and asks for a file only when it has one, which the check closes unanswered; the theme tests write the file")},
            {QStringLiteral("formulas.evaluate"), QStringLiteral("it tells in a message to select a cell with a formula (none is selected here), and shows its dialog only for one")},
            {QStringLiteral("data.circleInvalid"), QStringLiteral("it tells in a message that every cell follows its rule (no rule is set here), and draws ovals only when one does not")},
            {QStringLiteral("view.syncScroll"), QStringLiteral("it matters only while two windows are side by side, and changes whether their scrolling goes together; the window tests scroll two windows with it on and off")},
            {QStringLiteral("view.resetWindowPosition"), QStringLiteral("it moves two windows that are side by side back to the halves of the screen, and with no second window it says so in the status bar; the window tests run it")},
            {QStringLiteral("win.new@blank"), QStringLiteral("a new workbook has no file yet, so it says to save first (a status line is only what it said); the window tests open the second window from a file")},
            {QStringLiteral("object.snapGrid"), QStringLiteral("it turns a preference on or off for the next drag of an object by the mouse; the grid object tests drag with it on and off")},
            {QStringLiteral("object.snapShape"), QStringLiteral("it turns a preference on or off for the next drag of an object by the mouse; the grid object tests drag with it on and off")},
            {QStringLiteral("win.unhide"), QStringLiteral("with no window hidden it says so in the status bar; the window tests unhide one and pick among several")},
            {QStringLiteral("outline.auto"), QStringLiteral("it tells in a message that no formula calls for a group (the workbooks here have no sum of lines), and groups only when one does; the outline tests run it")},
            {QStringLiteral("style.modify@file"), QStringLiteral("it needs a style the workbook has (the gallery's are in once a cell uses them), asks which in a list, and changes nothing when none is chosen; the Cell Styles tests run it with one")},
            {QStringLiteral("outline.showDetail"), QStringLiteral("it tells in a message that no collapsed group is chosen (the workbooks here have no outline), and shows lines only for a group; the outline tests run it with one")},
            {QStringLiteral("outline.hideDetail"), QStringLiteral("it tells in a message that no group is chosen (the workbooks here have no outline), and hides lines only for a group; the outline tests run it with one")},
            {QStringLiteral("outline.clear"), QStringLiteral("it tells in a message that there is no outline to clear (the workbooks here have none); the outline tests run it with one")},
            {QStringLiteral("win.cascade"), QStringLiteral("it sets the open windows in a stack, and with one window the window keeps its place on the screen the checks run on")},
            {QStringLiteral("review.statistics"), QStringLiteral("it tells the numbers in a message and changes nothing in the workbook")},
            {QStringLiteral("style.delete"), QStringLiteral("it needs a style the workbook made for itself, and says so when there is none; the Cell Styles tests run it with one")},
            {QStringLiteral("object.selectObjects"), QStringLiteral("it turns a mode on or off (a box drawn over empty cells then picks the objects inside it); the Shapes tests draw the box")},
            {QStringLiteral("insert.picture"), QStringLiteral("it asks for a picture file, and with none chosen nothing changes; the chart tests put pictures in")},
            {QStringLiteral("chart.stock@blank"), QStringLiteral("it needs the selected cells to hold as many columns as the form has series (the workbooks here do not), and says so in a message when they do not; everyStockFormOnTheRibbonMakesItsForm in the chart tests runs it with cells that fit")},
            {QStringLiteral("chart.stock.hlc@blank"), QStringLiteral("it needs the selected cells to hold as many columns as the form has series (the workbooks here do not), and says so in a message when they do not; everyStockFormOnTheRibbonMakesItsForm in the chart tests runs it with cells that fit")},
            {QStringLiteral("chart.stock.ohlc@blank"), QStringLiteral("it needs the selected cells to hold as many columns as the form has series (the workbooks here do not), and says so in a message when they do not; everyStockFormOnTheRibbonMakesItsForm in the chart tests runs it with cells that fit")},
            {QStringLiteral("chart.stock.vhlc@blank"), QStringLiteral("it needs the selected cells to hold as many columns as the form has series (the workbooks here do not), and says so in a message when they do not; everyStockFormOnTheRibbonMakesItsForm in the chart tests runs it with cells that fit")},
            {QStringLiteral("chart.stock.vohlc"), QStringLiteral("it needs the selected cells to hold as many columns as the form has series (the workbooks here do not), and says so in a message when they do not; everyStockFormOnTheRibbonMakesItsForm in the chart tests runs it with cells that fit")},
            {QStringLiteral("chartdesign.saveTemplate"), QStringLiteral("it writes a template file and nothing on the screen changes; the chart tests open the file")},
            {QStringLiteral("chartdesign.saveAsPicture"), QStringLiteral("it writes a picture file and nothing on the screen changes; the chart tests open the file")},
        };
        m_app.neverRun = {
            {QStringLiteral("object.changePictureClipboard"), QStringLiteral("it is on only with a picture picked and a picture on the clipboard, which no place here has together; CrunchObjectMenuTests::changePictureFromTheClipboard runs it")},
            {QStringLiteral("edit.repeat"), QStringLiteral("it is on only after a command that can be repeated was given, and no place here gave one; CrunchLines13Tests::repeatDoesTheLastFormatAgainAsOneStep runs it")},
            {QStringLiteral("design.themes.reset"), QStringLiteral("it is on only once the theme differs from the one the workbook was opened with, which no place here changes; theMenusChangeTheThemeInOneStepAndTheCellsFollow runs it")},
            {QStringLiteral("cond.clearSelection"), QStringLiteral("it is on only when a rule of conditional formatting covers the selected cells, and no place here has a rule; the conditional formatting tests run it")},
            {QStringLiteral("cond.clearTable"), QStringLiteral("it is on only when a table holds the selection and a rule of conditional formatting covers some of the table, and no place here has a rule; the conditional formatting tests run it")},
            {QStringLiteral("cond.clearPivot"), QStringLiteral("it is on only when a pivot table holds the selection and a rule of conditional formatting covers some of it, and no place here has a rule; the conditional formatting tests run it")},
            {QStringLiteral("cond.clearSheet"), QStringLiteral("it is on only when the sheet has a rule of conditional formatting, and no place here has one; the conditional formatting tests run it")},        };
    }

    // ---- 1. the first five minutes
    // A new window, and one from File > New, take typing without a click first.
    void typingNeedsNoClick()
    {
        const QStringList failed = checkTypingWithoutAClick(m_app);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.join(QLatin1Char('\n'))));
    }

    // A formula typed in one cell whose result is a block fills the cells below it.
    void aFormulaTypedInOneCellFillsThreeCells()
    {
        Watch watch;
        std::unique_ptr<CrunchWindow> w(launchBlank());
        enter(w.get(), 0, 0, QStringLiteral("=SEQUENCE(3)"));
        QTRY_COMPARE(shown(w.get(), 0, 0), QStringLiteral("1"));
        QTRY_COMPARE(shown(w.get(), 1, 0), QStringLiteral("2"));
        QTRY_COMPARE(shown(w.get(), 2, 0), QStringLiteral("3"));
        QCOMPARE(shown(w.get(), 3, 0), QString());
    }

    // The first five minutes, in parts that each stand alone (one function of 304 s, nearly all of it a wait for a blank preview, went over the test library's limit of 300 s per function).
    void aNewWindowHoldsAReadyWorkbookThatTakesTyping()
    {
        Watch watch;
        std::unique_ptr<CrunchWindow> w(launchBlank());
        QStringList told;
        w->setNotifier([&](const QString &title, const QString &text) { told << title + QLatin1String(": ") + text; });
        // A new window holds a workbook that is ready, named for what it is.
        QVERIFY2(w->hasWorkbook(), "a window with no file holds no workbook, only an empty grid");
        QVERIFY(w->session() != nullptr);
        QVERIFY2(w->windowTitle().contains(w->displayName()), qPrintable(w->windowTitle()));
        QVERIFY(w->windowTitle().contains(QLatin1String("JeffCrunch")));
        QVERIFY2(!saysNotYet(w->statusText()), qPrintable(QStringLiteral("the status line says ") + w->statusText()));
        QVERIFY(!w->isModified());

        // Typing goes into the cells, a formula works, and the title shows the change.
        enter(w.get(), 0, 0, QStringLiteral("21"));
        QVERIFY2(w->isModified(), "typing into a window with no file changes nothing");
        enter(w.get(), 0, 1, QStringLiteral("=A1*2"));
        QVERIFY(waitFor([&] { return quiet(w.get()); }));
        QCOMPARE(shown(w.get(), 0, 0), QStringLiteral("21"));
        QCOMPARE(shown(w.get(), 0, 1), QStringLiteral("42"));
        QVERIFY2(w->isWindowModified(), qPrintable(w->windowTitle()));   // (the title is "name[*]": the program puts the star in place of [*] while it is changed)
        QVERIFY2(!saysNotYet(w->statusText()), qPrintable(w->statusText()));
        QVERIFY2(told.isEmpty(), qPrintable(told.join('\n')));

        // Undo takes the formula back, Redo puts it again.
        QAction *undo = w->act(QStringLiteral("edit.undo")), *redo = w->act(QStringLiteral("edit.redo"));
        QVERIFY(waitFor([&] { return undo->isEnabled(); }));
        undo->trigger();
        QVERIFY(waitFor([&] { return quiet(w.get()); }));
        QCOMPARE(shown(w.get(), 0, 1), QString());
        QCOMPARE(shown(w.get(), 0, 0), QStringLiteral("21"));
        QVERIFY(waitFor([&] { return redo->isEnabled(); }));
        redo->trigger();
        QVERIFY(waitFor([&] { return quiet(w.get()); }));
        QCOMPARE(shown(w.get(), 0, 1), QStringLiteral("42"));
    }

    // Save As in the program's own format (the name is picked in the test's folder): the window takes the file's name, the file is among the recent ones, and it opens again with the same cells.
    void aSavedWorkbookIsNamedListedAsRecentAndOpensAgain()
    {
        Watch watch;
        std::unique_ptr<CrunchWindow> w(launchBlank());
        enter(w.get(), 0, 0, QStringLiteral("21"));
        enter(w.get(), 0, 1, QStringLiteral("=A1*2"));
        QVERIFY(waitFor([&] { return quiet(w.get()); }));
        const QString path = tempFile(QStringLiteral("five.xlsx"));
        QFile::remove(path);
        w->setSavePicker([&](const QString &, const QString &) { return path; });
        QSignalSpy saved(w.get(), &CrunchWindow::saved);
        w->act(QStringLiteral("file.saveAs"))->trigger();
        QVERIFY(saved.count() > 0 || saved.wait(20000));
        QVERIFY(saved.last().at(1).toBool());
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!w->isModified());
        QVERIFY2(w->windowTitle().startsWith(QFileInfo(path).completeBaseName()), qPrintable(w->windowTitle()));
        QVERIFY2(!w->isWindowModified(), qPrintable(w->windowTitle()));

        // The saved file is among the recent ones, on the File screen's Open page.
        QVERIFY(Settings::get().recentFiles().contains(path));
        w->showFileScreen(QStringLiteral("open"));
        QVERIFY(listsRecentFile(w->findChild<FileScreen *>(), path));
        w->hideFileScreen();

        // Closed (nothing changed since the save: no question), and opened again: the same cells.
        const CloseResult closed = closeWindow(w.get(), watch);
        QVERIFY(closed.closed);
        QCOMPARE(closed.asked, 0);
        w.reset();
        std::unique_ptr<CrunchWindow> again(new CrunchWindow());
        again->resize(1100, 640);
        again->show();
        QVERIFY(again->openFile(path));
        QVERIFY(waitFor([&] { return again->hasWorkbook() && quiet(again.get()); }));
        QCOMPARE(shown(again.get(), 0, 0), QStringLiteral("21"));
        QCOMPARE(shown(again.get(), 0, 1), QStringLiteral("42"));
        QVERIFY(!again->isModified());
        QCOMPARE(again->filePath(), path);

        // An unchanged workbook goes without a question.
        const CloseResult plain = closeWindow(again.get(), watch);
        QVERIFY(plain.closed);
        QCOMPARE(plain.asked, 0);
        QVERIFY2(watch.warnings.isEmpty(), qPrintable(watch.warnings.join('\n')));
    }

    // File > New: a second window with a blank workbook of its own that takes typing.
    void fileNewMakesASecondWindowThatTakesTyping()
    {
        Watch watch;
        std::unique_ptr<CrunchWindow> first(launchBlank());
        const int windows = AppWindow::windows().size();
        QAction *fileNew = first->act(QStringLiteral("file.new"));
        QVERIFY2(fileNew, "JeffCrunch has no File > New");
        fileNew->trigger();
        drain();
        QCOMPARE(AppWindow::windows().size(), windows + 1);
        CrunchWindow *second = nullptr;
        for (AppWindow *other : AppWindow::windows())
            if (other != first.get()) second = asCrunch(other);
        QVERIFY(second);
        QPointer<CrunchWindow> guard(second);
        QVERIFY(waitFor([&] { return second->hasWorkbook() && quiet(second); }));
        enter(second, 0, 0, QStringLiteral("5"));
        QCOMPARE(shown(second, 0, 0), QStringLiteral("5"));
        // (a changed workbook asks before it goes; the answer here is no)
        const CloseResult asked = closeWindow(second, watch);
        QCOMPARE(asked.asked, 1);
        QVERIFY(!asked.closed);
        second->setAttribute(Qt::WA_DeleteOnClose, false);
        delete second;
        QVERIFY2(watch.warnings.isEmpty(), qPrintable(watch.warnings.join('\n')));
    }

    // The print layout: the File screen's Print page, with the sheet drawn (not a blank one).
    void thePrintPageShowsTheSheetNotABlankPage()
    {
        Watch watch;
        std::unique_ptr<CrunchWindow> w(launchBlank());
        enter(w.get(), 0, 0, QStringLiteral("21"));
        QVERIFY(waitFor([&] { return quiet(w.get()); }));
        QVERIFY2(previewShowsTheDocument(m_app, w.get()), "the print preview shows no more than a blank page");
        auto *screen = w->findChild<FileScreen *>();
        QVERIFY(screen && screen->isVisible());
        QCOMPARE(screen->currentPage(), QStringLiteral("print"));
        w->hideFileScreen();
        // (the sheet was changed: the question at the close is answered no, as above)
        closeWindow(w.get(), watch);
        w.reset();
        QVERIFY2(watch.warnings.isEmpty(), qPrintable(watch.warnings.join('\n')));
    }

    // The way these checks see a window does not change by itself: a call that does nothing is seen to do nothing (or every command would pass).
    void aCallThatDoesNothingChangesNothing()
    {
        Watch watch;
        for (bool fromFile : {false, true}) {
            std::unique_ptr<AppWindow> w(fromFile ? m_app.launchWith(m_app.sampleFile) : m_app.launch());
            QVERIFY(w);
            m_app.settle(w.get());
            const Outcome o = observe(m_app, w.get(), nullptr, watch, [] {}, false, 3000);
            QVERIFY2(!o.changed, qPrintable(o.how + o.detail));
        }
    }

    // And an effect that arrives late (a worker, a timer) is still seen: the wait ends when the change comes, and a call that changes nothing is waited for only to the ceiling.
    void aCallWhoseEffectComesLateIsSeen()
    {
        Watch watch;
        std::unique_ptr<AppWindow> w(m_app.launch());
        QVERIFY(w);
        m_app.settle(w.get());
        for (const int late : {300, 700}) {
            QElapsedTimer clock;
            clock.start();
            const Outcome o = observe(m_app, w.get(), nullptr, watch, [late] { QTimer::singleShot(late, [] { QGuiApplication::clipboard()->setText(QStringLiteral("late")); }); }, false, 3000);
            QVERIFY2(o.changed, qPrintable(QString::number(late)));
            QVERIFY(clock.elapsed() >= late - 50);
            QGuiApplication::clipboard()->clear();
        }
    }

    // No command on the ribbon is a stub that never works (a button that is dimmed for good, its tip saying it is not there yet).
    void noRibbonCommandIsAStub()
    {
        std::unique_ptr<AppWindow> w(m_app.launch());
        QStringList stubs;
        for (const QToolButton *b : w->ribbon()->findChildren<QToolButton *>())
            if (const QAction *a = b->defaultAction(); a && a->toolTip().contains(QLatin1String("not available in JeffCrunch yet"))) stubs << a->objectName();
        QVERIFY2(stubs.isEmpty(), qPrintable(stubs.join(QLatin1Char(' '))));
    }

    // Options > Customize > Keyboard lists this app's commands with their keys.
    void keyboardPageListsTheCommands() { checkKeyboardPage(m_app); }

    // Options > Customize > Ribbon lists this app's tabs and groups, and makes a tab of one's own.
    void ribbonPageListsTheTabs() { checkRibbonPage(m_app); }

    // Options > Customize > Quick Toolbar lists this app's quick toolbar and every command, adds commands and separators, and resets.
    void quickToolbarPageCustomizes() { checkQuickToolbarPage(m_app); }

    // Options has a Security page: macros kept and never run, a row for each kind of link the app has (the others say they do not apply), and programs always refused.
    void trustCenterPage() { checkTrustCenterPage(m_app); }

    // The ribbon's right-click menu: Add to and Remove from the quick toolbar, the Customize items, Collapse, and the menu key.
    void ribbonRightClickMenu() { checkRibbonContextMenu(m_app); }

    // ---- 2. the standard commands
    void standardCommands()
    {
        const QStringList fails = checkStandardCommands(m_app);
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // Every tab of the ribbon, at two window widths: nothing cut, overlapping, or sticking out of its group.
    void ribbonLayout()
    {
        const QStringList fails = checkRibbonLayout(m_app);
        qInfo("ribbon layout: %lld failures", qint64(fails.size()));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // Screen reader basics: every control of the window, of each ribbon tab, and of every dialog a command opens has a name a screen reader can read.
    void screenReaderNames()
    {
        int total = 0;
        const QStringList fails = checkAccessibleNames(m_app, &total);
        qInfo("screen reader names: %d controls without a name", total);
        QVERIFY2(fails.isEmpty(), qPrintable(QString::number(total) + QStringLiteral(" controls without a name:\n") + fails.join('\n')));
    }

    // The tabs of the ribbon made as they are first shown (as the program does at its start) look and hold what they do when all are made at once.
    void ribbonTabsMadeLate()
    {
        const QStringList fails = checkLazyRibbon(m_app);
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // Every command's picture draws something: a command named for a picture the program does not have shows only its word.
    void everyCommandPictureDraws()
    {
        const QStringList fails = checkCommandIcons(m_app);
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    // A place made for a check is handed over with the window's own work done: the worker idle, and no page lines, scan, or row heights waiting on a timer.
    void placesAreHandedOverSettled()
    {
        for (const auto &c : m_app.contexts) {
            if (c.fileOnly || !c.name.contains(QLatin1String("pivot table"))) continue;   // (the places that queue calculation)
            std::unique_ptr<AppWindow> w(m_app.launch());
            QVERIFY(w);
            c.enter(w.get(), false);
            m_app.settle(w.get());
            QVERIFY2(!asCrunch(w.get())->busyForTest(), qPrintable(c.name));
            QVERIFY2(quiet(asCrunch(w.get())), qPrintable(c.name));
        }
    }

    // A window that is closed, deleted, and made again at the same address (a menu or box that the program builds anew at each use) is a new window: the allocator hands the freed memory to
    // the next one, so a window is told apart by more than its address (Nov 25: Ctrl+Q of Quick Analysis "did nothing" when the new box had the old one's address).
    void aWindowMadeAgainAtTheSameAddressIsSeen()
    {
        std::unique_ptr<AppWindow> w(m_app.launch());
        QVERIFY(w);
        alignas(QFrame) char room[sizeof(QFrame)];
        auto *box = new (room) QFrame(nullptr, Qt::Popup);
        box->show();
        box->hide();
        QVERIFY(QApplication::topLevelWidgets().contains(box));
        Watch watch;
        bool sameAddress = false;
        const Outcome o = observe(m_app, w.get(), nullptr, watch, [&] {
            box->~QFrame();
            box = new (room) QFrame(nullptr, Qt::Popup);
            sameAddress = reinterpret_cast<char *>(box) == room;
            box->show();
        });
        QVERIFY(sameAddress);
        QCOMPARE(o.how, QStringLiteral("opened a window"));
        QCOMPARE(o.windows, 1);
        QVERIFY(!box->isVisible());   // (closed again, as every window a command opens is)
        box->~QFrame();
    }

    // A box that a command opens and that is gone again by the time the check looks (the system closes a pop-up when the program stops being the active one, as on a busy Mac) was opened: the
    // window is told of it when it is shown, not by what is still on the screen afterward (Nov 26: Meta+Q of Quick Analysis "did nothing" on the Mac build machine, and not on a rerun).
    void aBoxShownAndGoneAgainIsSeen()
    {
        std::unique_ptr<AppWindow> w(m_app.launch());
        QVERIFY(w);
        Watch watch;
        QPointer<QFrame> box;
        const Outcome o = observe(m_app, w.get(), nullptr, watch, [&] {
            box = new QFrame(nullptr, Qt::Popup);
            box->show();
            box->hide();
            delete box.data();
        });
        QVERIFY(!box);
        QCOMPARE(o.how, QStringLiteral("opened a window"));
        QCOMPARE(o.windows, 1);
        // (and a pop-up that was there before the command, shown again by it, is not a new one)
        QFrame old(nullptr, Qt::Popup);
        old.show();
        old.hide();
        const Outcome again = observe(m_app, w.get(), nullptr, watch, [&] { old.show(); old.hide(); }, true);
        QVERIFY(again.how.isEmpty());
        QCOMPARE(again.windows, 0);
    }

    // A key that is sent when the window is not the active one reaches no shortcut, and the command then seems to do nothing (Dec 12: F7 of Spelling "did nothing" on the Windows runner, and
    // Nov 23 in a loaded gate): the key is sent again, to a count, until the command's own signal says it arrived. The first send here has the activation taken away just before it.
    void aKeySentWhileTheWindowIsNotActiveIsSentAgain()
    {
        std::unique_ptr<AppWindow> w(m_app.launch());
        std::unique_ptr<AppWindow> other(m_app.launch());
        QVERIFY(w && other);
        w->show();
        other->show();
        QAction probe(w.get());   // (a command of its own, so that nothing the program does is run)
        probe.setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_F11));
        probe.setShortcutContext(Qt::WindowShortcut);
        w->addAction(&probe);
        QAction *a = &probe;
        int sends = 0;
        int triggered = 0;
        connect(a, &QAction::triggered, this, [&] { ++triggered; });
        const bool arrived = pressShortcut(w.get(), a, a->shortcuts().first(), [&] {
            if (++sends == 1) {
                other->activateWindow();
                QTRY_COMPARE(QApplication::activeWindow(), static_cast<QWidget *>(other.get()));
            }
        });
        QVERIFY(arrived);
        QCOMPARE(triggered, 1);
        QVERIFY(sends >= 2);
        // (and a key that no command has is given up on, at the count)
        QAction none(w.get());
        int rounds = 0;
        QVERIFY(!pressShortcut(w.get(), &none, QKeySequence(Qt::Key_F24), [&] { ++rounds; }, 5));
        QCOMPARE(rounds, 5);
    }

    // ---- 3. every command
    void everyCommandOnABlankDocument()
    {
        QStringList report;
        const QStringList fails = runEveryAction(m_app, false, &report);
        qInfo("%s", qPrintable(report.last()));
        if (qEnvironmentVariableIsSet("JP_CHECKS_REPORT")) qInfo("%s", qPrintable(report.join('\n')));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }

    void everyCommandOnADocumentFromAFile()
    {
        QStringList report;
        const QStringList fails = runEveryAction(m_app, true, &report);
        qInfo("%s", qPrintable(report.last()));
        if (qEnvironmentVariableIsSet("JP_CHECKS_REPORT")) qInfo("%s", qPrintable(report.join('\n')));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }
    // The commands that no test could enable in either state are named, each with the reason, and no more of them than the list says.
    void commandsNeverRun()
    {
        QStringList report;
        QStringList fails = checkNeverRun(m_app, &report);
        // And none of them is on the ribbon, where a button that never works is a stub.
        std::unique_ptr<AppWindow> w(m_app.launch());
        for (const QToolButton *b : w->ribbon()->findChildren<QToolButton *>())
            if (const QAction *a = b->defaultAction(); a && ownsCommand(m_app, a->objectName()) && m_app.allIds.contains(a->objectName()) && !m_app.ran.contains(a->objectName()) && !m_app.skipped.contains(a->objectName()))
                fails << QStringLiteral("%1 is on the ribbon, and no test could ever enable it").arg(a->objectName());
        qInfo("%s", qPrintable(report.first()));
        if (qEnvironmentVariableIsSet("JP_CHECKS_REPORT")) qInfo("%s", qPrintable(report.join('\n')));
        QVERIFY2(fails.isEmpty(), qPrintable(fails.join('\n')));
    }
};

JP_TEST_CLASS(CrunchAppChecks)
#include "tst_appchecks_crunch.moc"
