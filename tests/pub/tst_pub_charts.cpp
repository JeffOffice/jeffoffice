// JeffPub's tests of charts the person makes: Insert > Chart, the Chart tab's changes, and how they are saved (.jpub keeps the chart, .pub a picture of it).
#include "pubhelpers.h"
#include "app/chartedit.h"
#include "app/chartfromfile.h"
#include "core/chartobject.h"
#include "office/chart_write.h"
#include "../chartembedhelpers.h"
#include "../chartfilehelpers.h"
#include "../chartfilereference.h"
#include <QFile>
#include <limits>
#include "../chartmenu.h"
#include "../withdialog.h"
#include "../chartsheethelpers.h"
#include "../chartgrowthhelpers.h"
#include "../isolatesettings.h"
#include "../keptlimits.h"
#include "core/items.h"
#include "office/package.h"
#include "app/chartactions.h"
#include "app/chartdesign.h"
#include "app/chartdialogs.h"
#include "app/ribbon.h"
#include "app/theme.h"
#include "sheet/chartedit.h"
#include "sheet/chartbook.h"
#include "sheet/chartembed.h"
#include "../chartowncases.h"
#include "../charttextrowshelpers.h"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QRadioButton>
#include <QScopeGuard>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QToolButton>

struct PubEnding {
    static QString ext() { return QStringLiteral(".jpub"); }
};
using PubSide = jp::testing::PageChartSide<jp::MainWindow, PubEnding>;
using PubScenarios = jp::testing::ChartSheetScenarios<PubSide>;
using PubTextRows = jp::testing::ChartTextRowsScenarios<PubSide>;

class PubChartTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }

private:
    static QVector<jp::PictureItem *> chartsOn(const jp::Document &d, int page = 0)
    {
        QVector<jp::PictureItem *> out;
        for (const jp::ItemPtr &it : d.pages[page]->items)
            if (it->type() == jp::ItemType::Picture && !static_cast<jp::PictureItem *>(it.get())->chartXml.isEmpty()) out << static_cast<jp::PictureItem *>(it.get());
        return out;
    }

    static std::unique_ptr<jp::Document> publicationWithChart()
    {
        auto d = jp::Document::blank(QSizeF(612, 792));
        d->pages[0]->items.push_back(jp::makeChartObject(*d, jp::office::sheet::ChartForm::BarStacked, jp::office::sheet::sampleChartData(), QRectF(72, 72, 360, 216)));
        return d;
    }

    static QByteArray pdfContent(const QByteArray &pdf)
    {
        QByteArray all;
        for (qsizetype at = pdf.indexOf("stream\n"); at >= 0; at = pdf.indexOf("stream\n", at + 1)) {
            if (at >= 3 && pdf.mid(at - 3, 3) == "end") continue;
            const qsizetype from = at + 7, to = pdf.indexOf("endstream", from);
            if (to < 0) break;
            if (pdf[from] == 'x') all += qUncompress(QByteArray(4, '\0') + pdf.mid(from, to - from));
        }
        return all;
    }

private Q_SLOTS:
    // Insert > Chart puts a selected chart object on the page; each change of it, and the insert, is a step that undoes and redoes.
    void insertChartThenUndoAndRedo()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        const int before = int(ed->doc()->pages[ed->currentPage()]->items.size());
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before + 1);
        jp::PictureItem *chart = jp::selectedChart(ed);
        QVERIFY(chart);
        const jp::office::sheet::ChartInfo info = jp::selectedChartInfo(ed);
        QVERIFY(info.valid);
        QCOMPARE(info.form, jp::office::sheet::ChartForm::Column);
        QCOMPARE(info.data.values, jp::office::sheet::sampleChartData().values);
        const QByteArray first = chart->chartXml;
        w.act(QStringLiteral("chart.type.doughnut"))->trigger();
        QCOMPARE(jp::selectedChartInfo(ed).form, jp::office::sheet::ChartForm::Doughnut);
        w.act(QStringLiteral("chart.legend.bottom"))->trigger();
        QCOMPARE(jp::selectedChartInfo(ed).legendPosition, QStringLiteral("b"));
        ed->undo();
        QCOMPARE(jp::selectedChartInfo(ed).form, jp::office::sheet::ChartForm::Doughnut);
        ed->undo();
        QCOMPARE(jp::selectedChart(ed)->chartXml, first);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before);
        ed->redo();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before + 1);
        ed->redo();
        ed->redo();
        QCOMPARE(chartsOn(*ed->doc(), ed->currentPage()).size(), 1);
        ed->select(chartsOn(*ed->doc(), ed->currentPage()).first()->id);
        QCOMPARE(jp::selectedChartInfo(ed).form, jp::office::sheet::ChartForm::Doughnut);
        QCOMPARE(jp::selectedChartInfo(ed).legendPosition, QStringLiteral("b"));
        // The chart is an object like the others: moved, sized (drawn again for its frame), and turned.
        const QString drawn = jp::selectedChart(ed)->imageId;
        ed->change(QStringLiteral("Resize"), [&] { jp::selectedChart(ed)->rect.setSize(QSizeF(150, 300)); });
        QVERIFY(jp::selectedChart(ed)->imageId != drawn);
        ed->rotateSelection(30);
        QCOMPARE(jp::selectedChart(ed)->rotation, 30.0);
        QVERIFY(jp::selectedChart(ed)->chartSize == QSizeF(150, 300));
        // (With JP_SHOT_DIR set, the window with a chart on its page is kept as a picture.)
        if (const QString shots = qEnvironmentVariable("JP_SHOT_DIR"); !shots.isEmpty()) {
            ed->rotateSelection(-30);
            ed->change(QStringLiteral("Resize"), [&] { jp::selectedChart(ed)->rect = QRectF(100, 100, 400, 260); });
            w.resize(1280, 800);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QVERIFY(w.grab().save(shots + QStringLiteral("/pub-chart.png")));
        }
    }

    // Every kind Insert > Chart offers is put in with its sample numbers, the Chart Format tab's choices (kind, title, legend, axes, gridlines, style, data labels, swapping rows and columns) are one step
    // each that undoes, and the grid edits the numbers in one step.
    void everyKindAndEveryChoiceOfTheChartTabIsOneStep()
    {
        using jp::office::sheet::ChartForm;
        const struct {
            const char *id;
            ChartForm form;
        } kinds[] = {{"column", ChartForm::Column}, {"columnStacked", ChartForm::ColumnStacked}, {"columnPercent", ChartForm::ColumnPercent}, {"bar", ChartForm::Bar}, {"barStacked", ChartForm::BarStacked},
                     {"line", ChartForm::Line}, {"lineMarkers", ChartForm::LineMarkers}, {"pie", ChartForm::Pie}, {"doughnut", ChartForm::Doughnut}, {"area", ChartForm::Area},
                     {"areaStacked", ChartForm::AreaStacked}, {"scatter", ChartForm::Scatter}, {"radar", ChartForm::Radar}};
        for (const auto &k : kinds) {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            const int before = int(ed->doc()->pages[ed->currentPage()]->items.size());
            w.act(QStringLiteral("insert.chart.") + QLatin1String(k.id))->trigger();
            QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before + 1);
            const jp::office::sheet::ChartInfo info = jp::selectedChartInfo(ed);
            QVERIFY2(info.valid, k.id);
            QCOMPARE(info.form, k.form);
            QCOMPARE(info.data.values, jp::office::sheet::sampleChartData(k.form).values);
            // the kind changes to the others and back
            const bool isLine = k.form == ChartForm::Line;
            w.act(QString::fromLatin1(isLine ? "chart.type.bar" : "chart.type.line"))->trigger();
            QCOMPARE(jp::selectedChartInfo(ed).form, isLine ? ChartForm::Bar : ChartForm::Line);
            ed->undo();
            QCOMPARE(jp::selectedChartInfo(ed).form, k.form);
        }
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        auto info = [&] { return jp::selectedChartInfo(ed); };
        // each choice: the command, what it changes, and that one Undo takes it back
        const bool titleWas = info().titleShown;
        w.act(QStringLiteral("chart.title"))->trigger();
        QCOMPARE(info().titleShown, !titleWas);
        ed->undo();
        QCOMPARE(info().titleShown, titleWas);
        const bool labelsWas = info().dataLabels;
        w.act(QStringLiteral("chart.dataLabels"))->trigger();
        QCOMPARE(info().dataLabels, !labelsWas);
        ed->undo();
        QCOMPARE(info().dataLabels, labelsWas);
        const bool valueAxisWas = info().valueAxisShown, categoryAxisWas = info().categoryAxisShown;
        w.act(QStringLiteral("chart.axis.value"))->trigger();
        QCOMPARE(info().valueAxisShown, !valueAxisWas);
        ed->undo();
        QCOMPARE(info().valueAxisShown, valueAxisWas);
        w.act(QStringLiteral("chart.axis.category"))->trigger();
        QCOMPARE(info().categoryAxisShown, !categoryAxisWas);
        ed->undo();
        QCOMPARE(info().categoryAxisShown, categoryAxisWas);
        const bool gridWas = info().valueGridlines, minorWas = info().valueMinorGridlines, categoryGridWas = info().categoryGridlines;
        w.act(QStringLiteral("chart.grid.valueMajor"))->trigger();
        QCOMPARE(info().valueGridlines, !gridWas);
        ed->undo();
        QCOMPARE(info().valueGridlines, gridWas);
        w.act(QStringLiteral("chart.grid.valueMinor"))->trigger();
        QCOMPARE(info().valueMinorGridlines, !minorWas);
        ed->undo();
        w.act(QStringLiteral("chart.grid.categoryMajor"))->trigger();
        QCOMPARE(info().categoryGridlines, !categoryGridWas);
        ed->undo();
        QCOMPARE(info().categoryGridlines, categoryGridWas);
        const int styleWas = info().style;
        w.act(QStringLiteral("chart.style.5"))->trigger();
        QCOMPARE(info().style, 5);
        ed->undo();
        QCOMPARE(info().style, styleWas);
        for (const char *where : {"top", "right", "bottom", "left"}) {
            w.act(QStringLiteral("chart.legend.") + QLatin1String(where))->trigger();
            QVERIFY2(info().legendShown, where);
        }
        w.act(QStringLiteral("chart.legend.none"))->trigger();
        QVERIFY(!info().legendShown);
        // swapping rows and columns turns the table of numbers on its side, and Undo turns it back
        const auto data = info().data;
        w.act(QStringLiteral("chartdesign.switch"))->trigger();
        QCOMPARE(info().data.categories, data.seriesNames);
        QCOMPARE(info().data.seriesNames, data.categories);
        ed->undo();
        QCOMPARE(info().data.values, data.values);
        // the grid: a changed number and a changed series name are one step
        withDialog([&] { w.act(QStringLiteral("chart.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            jp::testing::SheetCells cells(d);
            QVERIFY(cells.session());
            const jp::testing::SheetCells *table = &cells;
            QCOMPARE(table->rows(), 4);
            QCOMPARE(table->columns(), 3);
            QCOMPARE(table->text(0, 1), data.seriesNames[0]);
            QCOMPARE(table->text(1, 0), data.categories[0]);
            QCOMPARE(table->text(1, 1).toDouble(), data.values[0][0]);
            table->item(1, 1)->setText(QStringLiteral("42"));
            table->item(0, 1)->setText(QStringLiteral("Renamed"));
        });
        QCOMPARE(info().data.values[0][0], 42.0);
        QCOMPARE(info().data.seriesNames[0], QStringLiteral("Renamed"));
        ed->undo();
        QCOMPARE(info().data.values, data.values);
        QCOMPARE(info().data.seriesNames, data.seriesNames);
    }

    // .jpub keeps the chart model: it opens as the same chart, with the same data, that can still be changed.
    // A chart that names a workbook the publication does not hold is read-only (a copy of one is such a chart).
    void aChartThatNamesAWorkbookIsReadOnlyForWantOfTheWorkbookParts()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        jp::PictureItem *chart = jp::selectedChart(ed);
        QVERIFY(chart);
        QVERIFY(jp::changeChartOf(*ed->doc(), *chart, [](jp::office::Chart &c) {
            for (jp::office::ChartSeries &s : c.plots[0].series) {
                s.valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
                s.categoryRef = QStringLiteral("Sheet1!$A$2:$A$4");
            }
            c.externalDataId = QStringLiteral("rId1");
            return true;
        }));
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *chart).isEmpty());
        QVERIFY(!jp::selectedChartInfo(ed).dataEditable);
    }

    // ---- a chart that reads the cells of a workbook kept with it (the editor, the grid, and the kept parts are the ones JeffDeck and JeffWrite use)
    // Three words down A2:A4, the names in B1 and C1, and the numbers under them: the workbook of jp::testing::salesBook, and a chart whose series read those cells.
    static std::unique_ptr<jp::Document> publicationWithWorkbookChart(const QByteArray &book = jp::testing::salesBook(), qint64 *bookBytes = nullptr)
    {
        auto d = jp::Document::blank(QSizeF(612, 792));
        jp::office::sheet::ChartData data;
        data.categories = {QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3")};
        data.seriesNames = {QStringLiteral("Sales"), QStringLiteral("Costs")};
        data.values = {{1, 2, 3}, {4, 5, 6}};
        auto pic = jp::makeChartObject(*d, jp::office::sheet::ChartForm::Column, data, QRectF(72, 72, 360, 216));
        const bool changed = jp::changeChartOf(*d, *pic, [](jp::office::Chart &c) {
            const QStringList names = {QStringLiteral("B"), QStringLiteral("C")};
            for (int i = 0; i < int(c.plots[0].series.size()); ++i) {
                jp::office::ChartSeries &s = c.plots[0].series[i];
                s.nameRef = QStringLiteral("Sheet1!$%1$1").arg(names[i]);
                s.categoryRef = QStringLiteral("Sheet1!$A$2:$A$4");
                s.valueRef = QStringLiteral("Sheet1!$%1$2:$%1$4").arg(names[i]);
            }
            c.externalDataId = QStringLiteral("rId1");
            return true;
        });
        Q_ASSERT(changed);
        Q_UNUSED(changed);
        auto part = [](const QByteArray &bytes, const char *type, const QJsonArray &rels) {
            return QJsonObject{{"type", QString::fromLatin1(type)}, {"data", QString::fromLatin1(bytes.toBase64())}, {"sha", QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex())}, {"rels", rels}};
        };
        const QString main = QStringLiteral("/ppt/charts/chart1.xml"), sheet = QStringLiteral("/ppt/embeddings/Sheet1.xlsx");
        QJsonObject parts;
        parts[main] = part(pic->chartXml, "application/vnd.openxmlformats-officedocument.drawingml.chart+xml",
                           QJsonArray{QJsonObject{{"id", "rId1"}, {"type", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/package"}, {"target", sheet}}});
        parts[sheet] = part(book, "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet", QJsonArray());
        if (bookBytes) *bookBytes = book.size();
        d->pages[0]->props[QStringLiteral("charts")] = QJsonArray{QJsonObject{{"item", pic->id}, {"main", main}, {"frameXml", QString()}, {"parts", parts}}};
        d->pages[0]->items.push_back(pic);
        return d;
    }

    static QByteArray keptPartOf(const jp::Document &d, const QString &name)
    {
        const QJsonObject parts = d.pages[0]->props.value(QStringLiteral("charts")).toArray().first().toObject().value(QStringLiteral("parts")).toObject();
        return QByteArray::fromBase64(parts.value(name).toObject().value(QStringLiteral("data")).toString().toLatin1());
    }

    // (Edit Data on a chart that has a workbook opens the workbook's sheet: the cells are typed into through the panel's session, by row and column from the sheet's first)
    static void typeIntoTheGrid(jp::MainWindow &w, const QString &command, const std::function<void(jp::testing::SheetCells *)> &edit)
    {
        withDialog([&] { w.act(command)->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            jp::testing::SheetCells cells(d);
            QVERIFY(cells.session());
            QVERIFY2(cells.rows() >= 4 && cells.columns() >= 3 && !cells.text(0, 1).isEmpty() && !cells.text(1, 0).isEmpty(), "the panel shows the chart's names and numbers");
            edit(&cells);
        });
    }

    // Format Axis shows the numbers the chart uses for what is automatic, no unit on a logarithmic scale, and what is automatic stays so.
    void formatAxisShowsTheNumbersTheChartUses()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        w.chartActions()->refresh();
        QVERIFY(w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        const int steps = ed->undoStack()->count();
        withDialog([&] { w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *) {});
        QCOMPARE(ed->undoStack()->count(), steps);   // (OK with nothing changed is no step)
        withDialog([&] { w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *d) {
            auto box = [&](const char *name) { return d->findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
            auto check = [&](const char *name) { return d->findChild<QCheckBox *>(QString::fromLatin1(name)); };
            QVERIFY(box("axisMax")->value() > 0);
            const double major = box("axisMajor")->value();
            QVERIFY(major > 0);
            QVERIFY(box("axisMinor")->value() > 0 && box("axisMinor")->value() < major);
            QVERIFY(!box("axisMajor")->isEnabled());
            check("axisLog")->setChecked(true);
            QCOMPARE(box("axisMajor")->text(), QString());
            QCOMPARE(box("axisMinor")->text(), QString());
            check("axisLog")->setChecked(false);
            QCOMPARE(box("axisMajor")->value(), major);
            check("axisMaxAuto")->setChecked(false);
            box("axisMax")->setValue(1000);
            QVERIFY(box("axisMajor")->value() > major);   // (the automatic unit follows)
        });
        office::Chart c;
        QVERIFY(jp::readChartOf(*ed->doc(), *chartsOn(*ed->doc()).first(), &c));
        const office::ChartAxis *axis = office::sheet::primaryAxis(c, false);
        QVERIFY(axis);
        QVERIFY(axis->autoMin && !axis->autoMax);
        QCOMPARE(axis->max, 1000.0);
        QCOMPARE(axis->majorUnit, 0.0);
        QCOMPARE(axis->logBase, 0.0);
    }

    // Edit Data on a chart that reads a workbook is the grid of the cells: the numbers and names go into the workbook and the chart as ONE step, and the commands that would add or take away a
    // row or column say why they are off.
    void aChartWithItsWorkbookIsEditedInTheGridAsOneStep()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        ed->setCurrentPage(0);
        jp::PictureItem *pic = chartsOn(*ed->doc()).first();
        ed->select(pic->id);
        w.chartActions()->refresh();
        QVERIFY(jp::selectedChartInfo(ed).dataEditable);
        QVERIFY(w.act(QStringLiteral("chartdesign.editData"))->isEnabled());
        QVERIFY(!w.act(QStringLiteral("chartdesign.selectData"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("chartdesign.selectData"))->toolTip().contains(QStringLiteral("workbook")));
        for (const char *id : {"chartdesign.switch", "chartdesign.addSeries", "chartdesign.removeSeries"}) QVERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);
        const QByteArray bookBefore = jp::chartWorkbookOf(*ed->doc(), *pic);
        QVERIFY(bookBefore.startsWith("PK"));
        const int stepsBefore = ed->undoStack()->count();
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *table) {
            QCOMPARE(table->rows(), 4);
            QCOMPARE(table->columns(), 3);
            QCOMPARE(table->text(0, 1), QStringLiteral("Sales"));
            QCOMPARE(table->text(2, 0), QStringLiteral("Q2"));
            table->item(2, 1)->setText(QStringLiteral("42"));
            table->item(0, 2)->setText(QStringLiteral("Expenses"));
        });
        QCOMPARE(ed->undoStack()->count(), stepsBefore + 1);
        pic = chartsOn(*ed->doc()).first();
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *pic) != bookBefore);
        jp::office::Chart now;
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &now));
        QCOMPARE(now.plots[0].series[0].values, (QVector<double>{1, 42, 3}));
        QCOMPARE(now.plots[0].series[1].name, QStringLiteral("Expenses"));
        ed->undo();
        pic = chartsOn(*ed->doc()).first();
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *pic), bookBefore);
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &now));
        QCOMPARE(now.plots[0].series[0].values, (QVector<double>{1, 2, 3}));
        ed->redo();
        pic = chartsOn(*ed->doc()).first();
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &now));
        QCOMPARE(now.plots[0].series[0].values, (QVector<double>{1, 42, 3}));
    }

    // ---- Edit Data in the workbook's sheet (slice 5e): a number the chart reads may be a formula
private:
    // A window with the chart of publicationWithWorkbookChart(book) selected.
    struct SheetChartWindow {
        explicit SheetChartWindow(const QByteArray &book = jp::testing::salesBook())
        {
            ed = w.editor();
            ed->setDocument(publicationWithWorkbookChart(book));
            ed->setCurrentPage(0);
            ed->select(chartsOn(*ed->doc()).first()->id);
            w.chartActions()->refresh();
        }
        jp::PictureItem *pic() { return chartsOn(*ed->doc()).first(); }
        QVector<double> values(int series)
        {
            jp::office::Chart c;
            return jp::readChartOf(*ed->doc(), *pic(), &c) ? c.plots[0].series[series].values : QVector<double>();
        }
        QByteArray book() { return jp::chartWorkbookOf(*ed->doc(), *pic()); }
        jp::MainWindow w;
        jp::Editor *ed = nullptr;
    };

private Q_SLOTS:

    // A formula in a cell the chart reads: the chart shows its result, the workbook keeps the formula and its result and asks to be worked out when opened, and the three are ONE step: one Undo
    // gives back the old bytes and the old numbers together, Redo the new.
    void aFormulaInASeriesCellIsKeptAndTheChartShowsItsValueAsOneStep()
    {
        SheetChartWindow c;
        const QByteArray before = c.book();
        const int steps = c.ed->undoStack()->count();
        typeIntoTheGrid(c.w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *t) { t->item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10")); });
        QCOMPARE(c.ed->undoStack()->count(), steps + 1);
        QCOMPARE(c.values(0), (QVector<double>{1, 2, 30}));
        const QByteArray after = c.book();
        QVERIFY(after != before);
        const QByteArray sheet = jp::testing::bookPart(after);
        QVERIFY2(sheet.contains("SUM(B2:B3)*10"), sheet.constData());
        QVERIFY2(sheet.contains("<v>30</v>"), sheet.constData());
        QVERIFY(jp::testing::bookPart(after, QStringLiteral("/xl/workbook.xml")).contains("fullCalcOnLoad=\"1\""));
        // (the numbers are no longer plain, so the grid of numbers can't edit them; the command is on, and opens the sheet)
        c.w.chartActions()->refresh();
        QVERIFY(jp::selectedChartInfo(c.ed).dataInSheet);
        QVERIFY(!jp::selectedChartInfo(c.ed).dataEditable);
        QVERIFY(c.w.act(QStringLiteral("chartdesign.editData"))->isEnabled());
        QVERIFY(c.w.act(QStringLiteral("chart.editData"))->isEnabled());
        c.ed->undo();
        QCOMPARE(c.book(), before);
        QCOMPARE(c.values(0), (QVector<double>{1, 2, 3}));
        c.ed->redo();
        QCOMPARE(c.book(), after);
        QCOMPARE(c.values(0), (QVector<double>{1, 2, 30}));
        // (the formula is there when the sheet is opened again, and a second edit of the sheet builds on it: B3 now feeds B4)
        typeIntoTheGrid(c.w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *t) { t->item(2, 1)->setText(QStringLiteral("5")); });
        QCOMPARE(c.values(0), (QVector<double>{1, 5, 60}));
    }

    // Format Chart Text and the rows of a workbook chart, through the Pub window (see tests/charttextrowshelpers.h).
    void eachChartElementsTextLookIsSetOnItsOwnInPub()
    {
        PubSide a;
        PubTextRows::eachElementsTextLookIsSetOnItsOwn(a);
    }
    void chartTextBoldAndItalicShowWhatTheChartDrawsInPub()
    {
        PubSide a;
        PubTextRows::theBoxesShowWhatTheChartDraws(a);
    }
    void oneClickOnBoldChangesItAndAnUntouchedVisitChangesNothingInPub()
    {
        PubSide a;
        PubTextRows::oneClickChangesBoldAndAVisitThatTouchesNothingChangesNothing(a);
    }
    void anAxisElementsTextLookSetAloneIsAppliedInPub()
    {
        PubSide a;
        PubTextRows::anAxisElementsTextLookSetAloneIsApplied(a);
    }
    void rowsOfAWorkbookChartAreAddedRemovedAndSwappedInPub()
    {
        PubSide a;
        PubTextRows::rowsOfAWorkbookChartAreAddedRemovedAndSwapped(a);
    }
    void rowsStopAtTheLimitsAndSayWhyInPub()
    {
        PubSide a;
        PubTextRows::rowsStopAtTheLimitsAndSayWhy(a);
    }
    void aSingleDataPointIsChosenInThePaneAndFormattedInPub()
    {
        PubSide a;
        PubTextRows::aSingleDataPointIsChosenInThePaneAndFormatted(a);
    }
    void rowsOfAFreshChartGoTheSameWayInPub()
    {
        PubSide a;
        PubTextRows::rowsOfAFreshChartGoTheSameWay(a);
    }

    // Edit Data after a visit, through the Pub window (see tests/chartgrowthhelpers.h).
    void datesCountedFrom1904AreShownAndKeptInPub()
    {
        PubSide a;
        PubScenarios::datesCountedFrom1904AreShownAndKept(a);
    }
    void aWorkbookOverTheInflatedLimitIsRefusedInWordsInPub()
    {
        PubSide a;
        PubScenarios::aWorkbookOverTheInflatedLimitIsRefusedInWords(a);
    }
    // A chart with data labels saved by another program opens the sheet, and one that can't open it shows its formula numbers read-only (see tests/chartgrowthhelpers.h).
    void aChartWithLabelsSavedByAnotherProgramStillOpensTheSheetInPub()
    {
        PubSide a;
        PubScenarios::aChartWithLabelsSavedByAnotherProgramStillOpensTheSheet(a);
    }
    void aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnlyInPub()
    {
        PubSide a;
        PubScenarios::aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnly(a);
    }
    void aFormulaThatReadsAnotherSheetOfTheWorkbookWorksInPub()
    {
        PubSide a;
        PubScenarios::aFormulaThatReadsAnotherSheetOfTheWorkbookWorks(a);
    }
    void thePanelAtItsLeastSizeShowsEverythingItNeedsInPub()
    {
        PubSide a;
        PubScenarios::thePanelAtItsLeastSizeShowsEverythingItNeeds(a);
    }
    // The pictures of the panel (only with JO_SHOT_DIR set), light and dark.
    void picturesOfTheSheetPanelInPub()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        for (const int theme : {1, 2}) {
            jp::applyUiTheme(theme);
            PubSide a;
            PubScenarios::pictureOfThePanel(a, QStringLiteral("pub"), theme == 1 ? QStringLiteral("light") : QStringLiteral("dark"));
        }
        jp::applyUiTheme(1);
    }
    // A chart copied after a visit and pasted in a window of the same program arrives with its formulas and its grown block, and Edit Data there is the sheet.
    void aCopiedChartKeepsItsFormulasAndItsGrownBlockInPub()
    {
        PubSide a, b;
        jp::testing::ChartPasteScenarios<PubSide>::inAnotherWindowOfTheSameProgram(a, b);
        QApplication::clipboard()->clear();
    }
    // The two halves of a copy from one program to another (only with JO_CLIP_DIR set: each program's test run has its own clipboard, so a script runs the copy half in one and the paste half in the other; only JeffDeck and JeffPub carry a chart to each other: JeffWrite's clipboard has no chart for the others and theirs has none for it).
    void theCopyHalfOfAChartForTheOtherProgramsInPub()
    {
        const QString dir = qEnvironmentVariable("JO_CLIP_DIR");
        if (dir.isEmpty()) QSKIP("JO_CLIP_DIR is not set");
        PubSide a;
        jp::testing::ChartPasteScenarios<PubSide>::copyOut(a, dir + QStringLiteral("/from-pub"));
    }
    void thePasteHalfOfAChartFromTheOtherProgramsInPub()
    {
        const QString dir = qEnvironmentVariable("JO_CLIP_DIR");
        if (dir.isEmpty()) QSKIP("JO_CLIP_DIR is not set");
        PubSide b;
        jp::testing::ChartPasteScenarios<PubSide>::pasteIn(b, dir + QStringLiteral("/from-") + qEnvironmentVariable("JO_CLIP_FROM"));
    }
    void aFreshChartOpensTheSheetAtOnceInPub()
    {
        PubSide a;
        PubScenarios::aFreshChartOpensTheSheetAtOnce(a);
    }
    void aSeriesAndAPointBesideTheBlockAreTakenInInPub()
    {
        PubSide a;
        PubScenarios::aSeriesAndAPointBesideTheBlockAreTakenIn(a);
    }
    void aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulasInPub()
    {
        PubSide a;
        PubScenarios::aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulas(a);
    }
    void swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBackInPub()
    {
        PubSide a;
        PubScenarios::swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBack(a);
    }
    void aLabelTheChartWouldCutIsToldBeforeItIsKeptInPub()
    {
        PubSide a;
        PubScenarios::aLabelTheChartWouldCutIsToldBeforeItIsKept(a);
    }
    void aLabelNewlyCutIsToldByTheLabelAndNotByTheCountInPub()
    {
        PubSide a;
        PubScenarios::aLabelNewlyCutIsToldByTheLabelAndNotByTheCount(a);
    }
    void leavingTheBlockIsSaidBeforeItIsAcceptedInPub()
    {
        PubSide a;
        PubScenarios::leavingTheBlockIsSaidBeforeItIsAccepted(a);
    }
    void cancelEscAndUndoRedoUndoInPub()
    {
        PubSide a;
        PubScenarios::cancelEscAndUndoRedoUndo(a);
    }
    void thePanelMarksTheCellsAndTheFirstColumnHoldsItsWordsInPub()
    {
        PubSide a;
        PubScenarios::thePanelMarksTheCellsAndTheFirstColumnHoldsItsWords(a);
    }

    // A formula that reads another sheet of the same workbook.
    void aFormulaMayReadAnotherSheetOfTheWorkbook()
    {
        SheetChartWindow c(jp::testing::bookWithTwoSheets());
        typeIntoTheGrid(c.w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *t) { t->item(1, 1)->setText(QStringLiteral("=Other!A1+100")); });
        QCOMPARE(c.values(0), (QVector<double>{107, 2, 3}));
    }

    // Cancel, Esc, and Done with nothing changed leave the publication, its steps, and the workbook as they were.
    void cancelEscAndDoneWithNothingChangedChangeNothing()
    {
        SheetChartWindow c;
        const QByteArray before = c.book();
        const int steps = c.ed->undoStack()->count();
        withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            jp::testing::SheetCells(d).item(1, 1)->setText(QStringLiteral("=1+1"));
        }, false);
        withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            jp::testing::SheetCells(d).item(1, 1)->setText(QStringLiteral("=1+1"));
            QTest::keyClick(d, Qt::Key_Escape);
            QVERIFY(!d->isVisible());
        });
        withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [](QDialog *) {});
        QCOMPARE(c.book(), before);
        QCOMPARE(c.values(0), (QVector<double>{1, 2, 3}));
    }

    // A row added above the cells the chart reads moves them, and the chart's references follow (as a chart of JeffCrunch's does); a sheet renamed, or the rows the chart reads taken away, would leave it
    // reading the wrong cells or none: Done is refused, in words (one sentence on show), and Undo in the sheet lets it through.
    void rowsAndColumnsMoveWhereTheChartReadsAndTheChartFollowsOrIsRefusedInWords()
    {
        SheetChartWindow c;
        const QByteArray before = c.book();
        const int steps = c.ed->undoStack()->count();
        withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            jp::testing::SheetCells cells(d);
            auto *dlg = cells.dialog();
            QVERIFY(cells.session()->renameSheet(0, QStringLiteral("Renamed")).ok);
            dlg->accept();
            QVERIFY(dlg->isVisible());
            QVERIFY2(dlg->notice().contains(QStringLiteral("renamed")), qPrintable(dlg->notice()));
            dlg->accept();
            QCOMPARE(dlg->findChildren<QLabel *>(QStringLiteral("chartSheetNotice")).size(), 1);
            cells.session()->undoStack()->undo();
            QVERIFY(cells.session()->deleteRows(0, 1, 3).ok);
            dlg->accept();
            QVERIFY(dlg->isVisible());
            QVERIFY2(dlg->notice().contains(QStringLiteral("taken away")), qPrintable(dlg->notice()));
            cells.session()->undoStack()->undo();
            QVERIFY(!dlg->changed());
            QVERIFY(cells.session()->insertRows(0, 0, 1).ok);
        });
        QCOMPARE(c.ed->undoStack()->count(), steps + 1);
        QCOMPARE(c.values(0), (QVector<double>{1, 2, 3}));
        jp::office::Chart now;
        QVERIFY(jp::readChartOf(*c.ed->doc(), *c.pic(), &now));
        QCOMPARE(now.plots[0].series[0].valueRef, QStringLiteral("Sheet1!$B$3:$B$5"));
        QCOMPARE(now.plots[0].series[1].nameRef, QStringLiteral("Sheet1!$C$2"));
        c.ed->undo();
        QCOMPARE(c.book(), before);
        QVERIFY(jp::readChartOf(*c.ed->doc(), *c.pic(), &now));
        QCOMPARE(now.plots[0].series[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
    }

    // What a person types in the sheet that would fetch from the web or read another file is refused: the switches are on.
    void theSheetNeverFetchesAndNeverFollowsALink()
    {
        SheetChartWindow c;
        const QByteArray before = c.book();
        withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            jp::testing::SheetCells cells(d);
            QVERIFY(cells.session()->neverFollowLinks());
            QVERIFY(cells.session()->noFetchFunctions());
            QVERIFY(cells.dialog()->pane()->takesFocusOnOpen());
            QVERIFY(!cells.session()->type(0, 5, 5, QStringLiteral("=WEBSERVICE(\"http://example.com/\")")).ok);
            QVERIFY(!cells.session()->type(0, 5, 6, QStringLiteral("=IMAGE(\"http://example.com/a.png\")")).ok);
            QVERIFY(!cells.dialog()->changed());
        }, false);
        QCOMPARE(c.book(), before);
    }

    // A workbook past the limits of a sheet shown in the page: its numbers, if plain, are edited in the grid of numbers as before; if a formula is among them, it is refused in words and no dialog opens.
    void aWorkbookPastTheSheetLimitsKeepsTheOldGridOrIsRefusedInWords()
    {
        auto bigBook = [](bool formula) {
            QString rows = jp::testing::bookRow(1, {jp::testing::bookText(QStringLiteral("B1"), QStringLiteral("Sales")), jp::testing::bookText(QStringLiteral("C1"), QStringLiteral("Costs"))});
            rows += jp::testing::bookRow(2, {jp::testing::bookText(QStringLiteral("A2"), QStringLiteral("Q1")), jp::testing::bookNumber(QStringLiteral("B2"), 1), jp::testing::bookNumber(QStringLiteral("C2"), 4)});
            rows += jp::testing::bookRow(3, {jp::testing::bookText(QStringLiteral("A3"), QStringLiteral("Q2")), jp::testing::bookNumber(QStringLiteral("B3"), 2), jp::testing::bookNumber(QStringLiteral("C3"), 5)});
            rows += jp::testing::bookRow(4, {jp::testing::bookText(QStringLiteral("A4"), QStringLiteral("Q3")), formula ? QStringLiteral("<c r=\"B4\"><f>B2+B3</f><v>3</v></c>") : jp::testing::bookNumber(QStringLiteral("B4"), 3), jp::testing::bookNumber(QStringLiteral("C4"), 6)});
            for (int r = 5; r < 5 + 210; ++r) {
                QStringList cells;
                for (int col = 0; col < 100; ++col) cells << jp::testing::bookNumber(QStringLiteral("%1%2").arg(QChar(char('A' + col % 26))).arg(col / 26 * 1000 + r), r);
                rows += jp::testing::bookRow(r, cells);
            }
            return jp::testing::bookOf(rows);
        };
        {
            SheetChartWindow c(bigBook(false));
            QVERIFY(jp::selectedChartInfo(c.ed).dataEditable);
            withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartDataDialog"), [](QDialog *) {}, false);
        }
        {
            SheetChartWindow c(bigBook(true));
            QVERIFY(jp::selectedChartInfo(c.ed).dataInSheet);
            jp::testing::NoModal guard;
            c.w.act(QStringLiteral("chartdesign.editData"))->trigger();
            QCOMPARE(guard.seen(), 0);
            QVERIFY2(!c.w.statusBar()->currentMessage().isEmpty(), "no sentence");
            QCOMPARE(c.values(0), (QVector<double>{1, 2, 3}));
        }
    }

    // A chart that reads a sheet the workbook does not have can't be followed: as before, it is read-only and says why.
    void aChartReadingASheetTheWorkbookLacksIsRefusedInWords()
    {
        SheetChartWindow c(jp::testing::bookOf(jp::testing::bookRow(1, {jp::testing::bookNumber(QStringLiteral("A1"), 1)}), QStringLiteral("Elsewhere")));
        jp::testing::NoModal guard;
        c.w.act(QStringLiteral("chartdesign.editData"))->trigger();
        QCOMPARE(guard.seen(), 0);
        QVERIFY2(!c.w.statusBar()->currentMessage().isEmpty(), "no sentence");
    }

    // The pictures of the panel (only with JO_SHOT_DIR set): light and dark, at the panel's smallest size and at a normal one, with a formula typed in.
    void picturesOfTheSheetPanel()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        for (const int theme : {1, 2}) {
            jp::applyUiTheme(theme);
            for (const bool small : {true, false}) {
                SheetChartWindow c;
                c.w.resize(1100, 760);
                c.w.show();
                const QString name = QStringLiteral("chart-sheet-%1-%2").arg(theme == 1 ? QStringLiteral("light") : QStringLiteral("dark"), small ? QStringLiteral("min") : QStringLiteral("normal"));
                withDialog([&] { c.w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
                    jp::testing::SheetCells cells(d);
                    QVERIFY(cells.session());
                    cells.item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10"));
                    d->resize(small ? d->minimumSize() : QSize(720, 460));
                    QApplication::processEvents();
                    shotOf(d, name);
                }, false);
            }
        }
        jp::applyUiTheme(1);
    }

    // The window's own save: a .jpub keeps the workbook with its formula and its result, and the chart's numbers; the sheet opens on it again.
    void aFormulaWorkbookChartIsKeptByAJpubSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("f.jpub"));
        QByteArray kept;
        {
            SheetChartWindow c;
            typeIntoTheGrid(c.w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *t) { t->item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10")); });
            kept = c.book();
            QVERIFY(c.w.saveTo(file));
        }
        jp::MainWindow w;
        QVERIFY(w.openFile(file));
        const jp::Document &d = *w.editor()->doc();
        jp::PictureItem *pic = chartsOn(d).first();
        QCOMPARE(jp::chartWorkbookOf(d, *pic), kept);
        QVERIFY(jp::testing::bookPart(kept).contains("SUM(B2:B3)*10"));
        jp::office::Chart chart;
        QVERIFY(jp::readChartOf(d, *pic, &chart));
        QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{1, 2, 30}));
        QVERIFY(jp::chartInfoOfPicture(d, *pic).dataInSheet);
        w.editor()->select(pic->id);
        w.chartActions()->refresh();
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *t) { t->item(1, 1)->setText(QStringLiteral("7")); });
        jp::office::Chart again;
        QVERIFY(jp::readChartOf(*w.editor()->doc(), *chartsOn(*w.editor()->doc()).first(), &again));
        QCOMPARE(again.plots[0].series[0].values, (QVector<double>{7, 2, 90}));
    }

    // The save and the open of the window itself: a .jpub keeps the chart part and its workbook part, an unedited open and save changes neither (the bytes of both parts stay), and an edit made
    // after the open is kept through the next save and open.
    void aWorkbookChartIsKeptByteForByteInAJpubAndItsEditIsKeptToo()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        const QString first = dir.filePath(QStringLiteral("first.jpub")), second = dir.filePath(QStringLiteral("second.jpub")), third = dir.filePath(QStringLiteral("third.jpub"));
        QByteArray chartPart;
        {
            jp::MainWindow w;
            w.editor()->setDocument(publicationWithWorkbookChart(book));
            chartPart = chartsOn(*w.editor()->doc()).first()->chartXml;
            QVERIFY(w.saveTo(first));
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(first));
            const jp::Document &d = *w.editor()->doc();
            QCOMPARE(int(chartsOn(d).size()), 1);
            QCOMPARE(chartsOn(d).first()->chartXml, chartPart);
            QCOMPARE(keptPartOf(d, QStringLiteral("/ppt/embeddings/Sheet1.xlsx")), book);
            QCOMPARE(keptPartOf(d, QStringLiteral("/ppt/charts/chart1.xml")), chartPart);
            QVERIFY(jp::chartInfoOfPicture(d, *chartsOn(d).first()).dataEditable);
            QVERIFY(w.saveTo(second));
        }
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(second));
            const jp::Document &d = *w.editor()->doc();
            QCOMPARE(chartsOn(d).first()->chartXml, chartPart);
            QCOMPARE(keptPartOf(d, QStringLiteral("/ppt/embeddings/Sheet1.xlsx")), book);
            // The edit, in the window that opened the file, is one step; it is kept by the save and the open after it.
            jp::Editor *ed = w.editor();
            ed->select(chartsOn(d).first()->id);
            w.chartActions()->refresh();
            typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *table) { table->item(3, 2)->setText(QStringLiteral("60")); });
            QVERIFY(jp::chartWorkbookOf(d, *chartsOn(d).first()) != book);
            QVERIFY(w.saveTo(third));
        }
        jp::MainWindow w;
        QVERIFY(w.openFile(third));
        const jp::Document &d = *w.editor()->doc();
        jp::PictureItem *pic = chartsOn(d).first();
        QVERIFY(keptPartOf(d, QStringLiteral("/ppt/embeddings/Sheet1.xlsx")) != book);
        QCOMPARE(jp::chartWorkbookOf(d, *pic), keptPartOf(d, QStringLiteral("/ppt/embeddings/Sheet1.xlsx")));
        const jp::office::sheet::ChartInfo info = jp::chartInfoOfPicture(d, *pic);
        QVERIFY(info.dataEditable);
        QCOMPARE(info.data.values[1], (QVector<double>{4, 5, 60}));
        QCOMPARE(info.data.values[0], (QVector<double>{1, 2, 3}));
    }

    // A workbook that is larger than a chart's is read with is not read: the chart stays a chart, drawn from its numbers, and its data is read-only.
    void aWorkbookPastTheLimitInAJpubIsNotRead()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = publicationWithWorkbookChart();
        QJsonArray charts = d->pages[0]->props.value(QStringLiteral("charts")).toArray();
        QJsonObject entry = charts.first().toObject();
        QJsonObject parts = entry.value(QStringLiteral("parts")).toObject();
        QJsonObject book = parts.value(QStringLiteral("/ppt/embeddings/Sheet1.xlsx")).toObject();
        book[QStringLiteral("sha")] = QString();
        book[QStringLiteral("data")] = QString(jp::office::sheet::kMostEmbeddedWorkbookBytes / 3 * 4 + 16, QLatin1Char('A'));
        parts[QStringLiteral("/ppt/embeddings/Sheet1.xlsx")] = book;
        entry[QStringLiteral("parts")] = parts;
        charts[0] = entry;
        d->pages[0]->props[QStringLiteral("charts")] = charts;
        const QString path = dir.filePath(QStringLiteral("big.jpub"));
        QString err;
        QVERIFY2(jp::savePublication(*d, path, QImage(), &err), qPrintable(err));
        jp::MainWindow w;
        QStringList told;
        w.setNotifier([&](const QString &, const QString &text) { told << text; });
        QVERIFY(w.openFile(path));
        const jp::Document &back = *w.editor()->doc();
        QCOMPARE(int(chartsOn(back).size()), 1);
        QVERIFY(jp::chartWorkbookOf(back, *chartsOn(back).first()).isEmpty());
        QVERIFY(!jp::chartInfoOfPicture(back, *chartsOn(back).first()).dataEditable);
        // (the chart names no workbook, the entry holds none, and the person is told)
        QVERIFY(!chartsOn(back).first()->chartXml.contains("externalData"));
        QCOMPARE(jp::keptWorkbooksIn(back).workbooks, 0);
        QCOMPARE(told.size(), 1);
    }

    // ---- Insert > Chart > From File (Dec 2): a chart of another file, with its workbook
    // A chart from a presentation: the list says where each chart is, the chosen one goes in as ONE step with its workbook, its numbers are the file's, the grid edits them, and a .jpub keeps the
    // chart, its workbook, and the edit.
    void aChartFromAPresentationComesWithItsWorkbookAndIsEditedInTheGrid()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.slides = 4;
        in.chartOnSlide = {1, 3};
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("deck.pptx"), jp::testing::presentationWithCharts(in)), 1);
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        QVERIFY(w.act(QStringLiteral("insert.chart.fromFile"))->isEnabled());
        const int itemsBefore = int(ed->doc()->pages[ed->currentPage()]->items.size());
        const int stepsBefore = ed->undoStack()->count();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.listed, (QStringList{QStringLiteral("Chart 1, Slide 1"), QStringLiteral("Chart 2, Slide 3")}));
        QCOMPARE(ed->undoStack()->count(), stepsBefore + 1);
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), itemsBefore + 1);
        jp::PictureItem *pic = jp::selectedChart(ed);
        QVERIFY(pic);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *pic), jp::testing::salesBook());
        jp::office::Chart chart;
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &chart));
        QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{1, 2, 3}));
        QCOMPARE(chart.plots[0].series[1].values, (QVector<double>{4, 5, 6}));
        QVERIFY(jp::chartInfoOfPicture(*ed->doc(), *pic).dataEditable);
        // (the chart is a copy: nothing in what it keeps names the file it came from)
        QVERIFY(!keptEntries(*ed->doc(), ed->currentPage()).isEmpty());
        QVERIFY(!QString::fromUtf8(QJsonDocument(keptEntries(*ed->doc(), ed->currentPage())).toJson()).contains(QStringLiteral("deck.pptx")));
        // One step: Undo takes it away, Redo brings it back with its workbook.
        ed->undo();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), itemsBefore);
        ed->redo();
        pic = chartsOn(*ed->doc(), ed->currentPage()).last();
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *pic), jp::testing::salesBook());
        ed->select(pic->id);
        w.chartActions()->refresh();
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *table) { table->item(2, 1)->setText(QStringLiteral("42")); });
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *jp::selectedChart(ed)) != jp::testing::salesBook());
        const QString saved = dir.filePath(QStringLiteral("out.jpub"));
        QVERIFY(w.saveTo(saved));
        jp::MainWindow back;
        QVERIFY(back.openFile(saved));
        const jp::Document &d = *back.editor()->doc();
        const QVector<jp::PictureItem *> charts = chartsOn(d, back.editor()->currentPage());
        QCOMPARE(int(charts.size()), 1);
        const jp::office::sheet::ChartInfo info = jp::chartInfoOfPicture(d, *charts.first());
        QVERIFY(info.dataEditable);
        QCOMPARE(info.data.values[0], (QVector<double>{1, 42, 3}));
        QCOMPARE(info.data.values[1], (QVector<double>{4, 5, 6}));
    }

    // A document lists its charts by the paragraph they follow and a workbook by its sheets (a chart sheet too); a chart of a workbook comes with the numbers it shows (told once), which the grid
    // edits; a chart of a document comes with its workbook.
    void chartsOfADocumentAndOfAWorkbookAreListedWhereTheyAreAndTaken()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const jp::ChartFile doc = jp::openChartFileBytes(jp::testing::documentWithCharts(2));
        QVERIFY(doc.ok());
        QCOMPARE(doc.kind, jp::ChartFileKind::Document);
        QCOMPARE(doc.charts.size(), 2);
        QCOMPARE(doc.charts[0].where, QStringLiteral("Paragraph 2"));
        QCOMPARE(doc.charts[1].where, QStringLiteral("Paragraph 4"));
        const jp::ChartFile book = jp::openChartFileBytes(jp::testing::workbookWithCharts());
        QVERIFY(book.ok());
        QCOMPARE(book.kind, jp::ChartFileKind::Workbook);
        QCOMPARE(book.charts.size(), 2);
        QCOMPARE(book.charts[0].where, QStringLiteral("Sheet \"Q1\""));
        QCOMPARE(book.charts[1].where, QStringLiteral("Chart sheet \"Chart1\""));
        {
            jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("book.xlsx"), jp::testing::workbookWithCharts()), 1);
            jp::MainWindow w;
            w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
            QCOMPARE(ask.listed.size(), 2);
            jp::PictureItem *pic = jp::selectedChart(w.editor());
            QVERIFY(pic);
            jp::office::Chart chart;
            QVERIFY(jp::readChartOf(*w.editor()->doc(), *pic, &chart));
            QCOMPARE(chart.plots[0].series[1].values, (QVector<double>{4, 5, 6}));
            QVERIFY(chart.plots[0].series[1].valueRef.isEmpty());
            QVERIFY(!pic->chartXml.contains("Sheet1!"));
            QVERIFY(jp::chartWorkbookOf(*w.editor()->doc(), *pic).isEmpty());
            QVERIFY(jp::chartInfoOfPicture(*w.editor()->doc(), *pic).dataEditable);
            QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("numbers it shows")));
            // (a chart that comes in with no workbook holds its numbers itself: the grid of numbers, as before)
            withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartDataDialog"), [](QDialog *d) {
                auto *table = d->findChild<QTableWidget *>(QStringLiteral("chartDataTable"));
                QVERIFY(table);
                table->item(1, 1)->setText(QStringLiteral("9"));
            });
            QVERIFY(jp::readChartOf(*w.editor()->doc(), *jp::selectedChart(w.editor()), &chart));
            QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{9, 2, 3}));
        }
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("doc.docx"), jp::testing::documentWithCharts(2)), 0);
        jp::MainWindow w;
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        jp::PictureItem *pic = jp::selectedChart(w.editor());
        QVERIFY(pic);
        QCOMPARE(jp::chartWorkbookOf(*w.editor()->doc(), *pic), jp::testing::salesBook());
    }

    // The list reads the one part that says what the file holds, never the charts' own parts, and shows at most 200 (the rest are told).
    void theListReadsOnlyWhatSaysWhatTheFileHoldsAndShowsAtMostTwoHundred()
    {
        jp::testing::ChartsInPresentation in;
        in.slides = 500;
        in.chartOnSlide = {};
        for (int i = 1; i <= 300; ++i) in.chartOnSlide << i;
        const qint64 takenBefore = jp::chartPartsTakenForTest();
        const jp::ChartFile file = jp::openChartFileBytes(jp::testing::presentationWithCharts(in));
        QVERIFY(file.ok());
        QCOMPARE(int(file.charts.size()), jp::kMostChartsListed);
        QVERIFY(file.more);
        QCOMPARE(file.partsRead, 1);
        QCOMPARE(jp::chartPartsTakenForTest(), takenBefore);
        QCOMPARE(file.charts.last().where, QStringLiteral("Slide 200"));
        // (taking one reads that chart's part, and no other)
        jp::testing::ChartFileAnswers ask(QString(), 0);
        auto doc = jp::Document::blank(QSizeF(612, 792));
        jp::ChartFromFile made;
        QVERIFY(jp::chartFromFile(*doc, file, 5, QRectF(10, 10, 360, 216), 2, &made));
        QCOMPARE(jp::chartPartsTakenForTest(), takenBefore + 1);
    }

    // A chart of a kind that is not drawn is listed, and choosing it says so in words and puts nothing on the page.
    void aChartThatIsNotDrawnIsSaidNoAndNothingIsInserted()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.part = jp::testing::surfaceChartPart();
        in.workbook = false;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("surface.pptx"), jp::testing::presentationWithCharts(in)), 0);
        jp::MainWindow w;
        const int itemsBefore = int(w.editor()->doc()->pages[w.editor()->currentPage()]->items.size());
        const int stepsBefore = w.editor()->undoStack()->count();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.refused.size(), 1);
        QVERIFY2(ask.refused.first().contains(QStringLiteral("so it was not inserted")), qPrintable(ask.refused.first()));
        QCOMPARE(int(w.editor()->doc()->pages[w.editor()->currentPage()]->items.size()), itemsBefore);
        QCOMPARE(w.editor()->undoStack()->count(), stepsBefore);
    }

    // A workbook the chart names by a link to another file is never followed or kept: the chart comes with its numbers, and the person is told it could not keep its workbook.
    void aLinkedWorkbookIsNeverFollowedAndTheChartKeepsItsNumbers()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.linkedWorkbook = true;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("linked.pptx"), jp::testing::presentationWithCharts(in)), 0);
        jp::MainWindow w;
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        jp::PictureItem *pic = jp::selectedChart(w.editor());
        QVERIFY(pic);
        QVERIFY(!pic->chartXml.contains("externalData"));
        QVERIFY(jp::chartWorkbookOf(*w.editor()->doc(), *pic).isEmpty());
        QCOMPARE(jp::keptWorkbooksIn(*w.editor()->doc()).workbooks, 0);
        QVERIFY2(!QString::fromUtf8(QJsonDocument(keptEntries(*w.editor()->doc(), w.editor()->currentPage())).toJson()).contains(QStringLiteral("not-fetched")), "the link was kept");
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("could not keep their workbook")));
        jp::office::Chart chart;
        QVERIFY(jp::readChartOf(*w.editor()->doc(), *pic, &chart));
        QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{1, 2, 3}));
    }

    // A chart that relates to more parts than a chart keeps comes with its numbers, told; the same chart within the limit keeps them all.
    void aChartPastTheKeptPartsLimitComesWithItsNumbersOnly()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.extraParts = 3;
        const QString path = jp::testing::writeChartFile(dir, QStringLiteral("parts.pptx"), jp::testing::presentationWithCharts(in));
        {
            jp::testing::ChartFileAnswers ask(path, 0);
            jp::MainWindow w;
            w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
            QVERIFY(!jp::chartWorkbookOf(*w.editor()->doc(), *jp::selectedChart(w.editor())).isEmpty());
            QCOMPARE(keptEntries(*w.editor()->doc(), w.editor()->currentPage()).first().toObject().value(QStringLiteral("parts")).toObject().size(), 5);
        }
        KeptLimitsLowered lowered(0, 0, 4);
        jp::testing::ChartFileAnswers ask(path, 0);
        jp::MainWindow w;
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        jp::PictureItem *pic = jp::selectedChart(w.editor());
        QVERIFY(pic);
        QVERIFY(jp::chartWorkbookOf(*w.editor()->doc(), *pic).isEmpty());
        QVERIFY(keptEntries(*w.editor()->doc(), w.editor()->currentPage()).isEmpty());
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("too many or too large")));
        QVERIFY(jp::chartInfoOfPicture(*w.editor()->doc(), *pic).dataEditable);
    }

    // The limits on what is read of another party's file: a chart part past what a chart part may be is refused before it is read into a chart, and a document is looked through for charts only so far
    // (past that the list says there is more, and holds none).
    void aChartPartTooLargeAndATextTooLongAreLimited()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.workbook = false;
        QByteArray big = jp::testing::readingChartPart(QString());
        big.insert(big.indexOf("<c:chart>"), "<!--" + QByteArray(jp::office::sheet::kMostChartPartBytes + 16, 'x') + "-->");
        in.part = big;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("big.pptx"), jp::testing::presentationWithCharts(in)), 0);
        jp::MainWindow w;
        const qint64 taken = jp::chartPartsTakenForTest();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.refused.size(), 1);
        QVERIFY2(ask.refused.first().contains(QStringLiteral("too large")), qPrintable(ask.refused.first()));
        QCOMPARE(jp::chartPartsTakenForTest(), taken);
        QVERIFY(!jp::selectedChart(w.editor()));
        const jp::ChartFile longText = jp::openChartFileBytes(jp::testing::documentWithCharts(1, jp::kMostDocumentCharsListed + 1024));
        QVERIFY(!longText.ok());
        QVERIFY(longText.charts.isEmpty());
    }

    // A part a chart relates to is asked for only when the size the file states for it fits what a chart may keep: one that does not fit is never inflated (counted in bytes the package inflated),
    // and a part that does fit is (the same file, with the room to keep it).
    void aPartTooLargeToKeepIsNeverInflated()
    {
        jp::testing::ChartsInPresentation in;
        in.extraParts = 1;
        in.extraPartBytes = 3 << 20;
        const QByteArray bytes = jp::testing::presentationWithCharts(in);
        auto inflatedByTaking = [&](QStringList *told) {
            const jp::ChartFile file = jp::openChartFileBytes(bytes);
            jp::Document doc;
            jp::ChartFromFile made;
            const qint64 before = file.package ? file.package->inflatedBytes() : 0;
            const bool ok = file.ok() && jp::chartFromFile(doc, file, 0, QRectF(0, 0, 200, 120), 5, &made);
            *told = ok ? made.told : QStringList();
            return ok ? file.package->inflatedBytes() - before : qint64(-1);
        };
        QStringList told;
        {
            KeptLimitsLowered lowered(0, 1 << 20);   // (a copy keeps at most half of it: 512 KB)
            const qint64 inflated = inflatedByTaking(&told);
            QVERIFY2(inflated >= 0 && inflated < (1 << 20), qPrintable(QString::number(inflated)));
            QVERIFY(told.join(QLatin1Char(' ')).contains(QStringLiteral("too many or too large")));
        }
        const qint64 inflated = inflatedByTaking(&told);
        QVERIFY2(inflated >= (3 << 20), qPrintable(QString::number(inflated)));
        QVERIFY(told.isEmpty());
    }

    // What is said of a presentation or a workbook whose naming part is over the limit, or that names more slides or sheets than are looked through, is that it is too large to look through: not that
    // it holds no charts.
    void aFileTooLargeToLookThroughIsSaidSoNotSaidToHoldNoCharts()
    {
        auto problemOf = [](const QByteArray &bytes) { return jp::openChartFileBytes(bytes).problem; };
        jp::testing::ChartsInPresentation big;
        big.listPadding = jp::kMostListPartBytes + 1024;
        const QString bigList = problemOf(jp::testing::presentationWithCharts(big));
        QVERIFY2(bigList.contains(QStringLiteral("too large to look through")), qPrintable(bigList));
        jp::testing::ChartsInPresentation many;
        many.chartOnSlide = {};
        many.slideIds = jp::kMostSlidesListed + 1;
        const QString manySlides = problemOf(jp::testing::presentationWithCharts(many));
        QVERIFY2(manySlides.contains(QStringLiteral("too large to look through")), qPrintable(manySlides));
        const QString bigSheets = problemOf(jp::testing::workbookWithCharts(jp::kMostListPartBytes + 1024));
        QVERIFY2(bigSheets.contains(QStringLiteral("too large to look through")), qPrintable(bigSheets));
        const QString manySheets = problemOf(jp::testing::workbookWithCharts(0, jp::kMostSheetsListed + 1));
        QVERIFY2(manySheets.contains(QStringLiteral("too large to look through")), qPrintable(manySheets));
        // (a file with no chart still says it holds none, and one that is no package says so)
        jp::testing::ChartsInPresentation none;
        none.chartOnSlide = {};
        QVERIFY(problemOf(jp::testing::presentationWithCharts(none)).contains(QStringLiteral("holds no charts")));
        QVERIFY(problemOf(QByteArray("not a package")).contains(QStringLiteral(".pptx, .docx, and .xlsx")));
    }

    // A package the reader refuses for its size (more parts than a file may have) is said to be too large, not to be no presentation, document, or workbook.
    void aPackageTheReaderRefusesForItsSizeIsSaidToBeTooLarge()
    {
        const QString many = jp::openChartFileBytes(jp::testing::packageOfManyParts(jp::office::kMostPartsRead + 1)).problem;
        QVERIFY2(many.contains(QStringLiteral("too large to look through")), qPrintable(many));
        QVERIFY(!many.contains(QStringLiteral("can't be read")));
    }

    // A chart whose workbook the file does not have is told so (the part is not there), not that the parts are too many or too large.
    void aChartWhoseWorkbookIsNotInTheFileIsToldSo()
    {
        jp::testing::ChartsInPresentation gone;
        gone.missingBook = true;
        const jp::ChartFile file = jp::openChartFileBytes(jp::testing::presentationWithCharts(gone));
        QVERIFY(file.ok());
        jp::Document doc;
        jp::ChartFromFile made;
        QVERIFY(jp::chartFromFile(doc, file, 0, QRectF(0, 0, 200, 120), 5, &made));
        const QString told = made.told.join(QLatin1Char(' '));
        QVERIFY2(told.contains(QStringLiteral("is not in the file")), qPrintable(told));
        QVERIFY(!told.contains(QStringLiteral("too many or too large")));
        QVERIFY(made.entry.isEmpty());
    }

    // The numbers of a chart from a workbook file are the file's to the last digit it holds (the shortest text that reads back as the same number), and a number an ordinary chart save wrote
    // before is written as it was (a number that reads back at 15 digits keeps its 15-digit text).
    void theNumbersOfAChartFromAFileAreTheFilesToTheLastDigit()
    {
        QByteArray part = jp::testing::readingChartPart(QString());
        const int at = part.indexOf("<c:v>1</c:v>");
        QVERIFY(at > 0);
        part.replace(at, 12, "<c:v>25.396666666666672</c:v>");
        const jp::ChartFile file = jp::openChartFileBytes(jp::testing::workbookWithCharts(0, 0, part));
        QVERIFY(file.ok());
        jp::Document doc;
        jp::ChartFromFile made;
        QVERIFY(jp::chartFromFile(doc, file, 0, QRectF(0, 0, 200, 120), 5, &made));
        jp::office::Chart got;
        QVERIFY(jp::readChartOf(doc, *made.picture, &got));
        QVERIFY2(got.plots[0].series[0].values[0] == 25.396666666666672, qPrintable(QString::number(got.plots[0].series[0].values[0], 'g', 17)));
        // Numbers that read back at 15 digits are written as before.
        jp::office::Chart chart;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &chart));
        const QVector<double> samples = {1, 2.5, 0.1, 123456.789, 1e-5, 1e21, -3.25, 0.333333333333333, 100000000};
        chart.plots[0].series[0].values = samples;
        chart.plots[0].series[0].categories.clear();
        for (int i = 0; i < samples.size(); ++i) chart.plots[0].series[0].categories << QString::number(i);
        const QByteArray xml = jp::office::writeChartPart(chart);
        for (double v : samples) {
            const QByteArray old = QByteArray::number(v, 'g', 15);
            QVERIFY(old.toDouble() == v);
            QVERIFY2(xml.contains("<c:v>" + old + "</c:v>"), old.constData());
        }
    }

    // A chart whose numbers the grid can't hold comes in as it is, and the person is told once with the grid's own reason (here: more than 24 series); one it can hold says nothing of the kind.
    void aChartTheGridCantHoldIsToldToComeInAsItIs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::office::Chart wide;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &wide));
        const jp::office::ChartSeries first = wide.plots[0].series[0];
        wide.plots[0].series.resize(jp::office::sheet::kMostChartSeries + 1, first);
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("wide.xlsx"), jp::testing::workbookWithCharts(0, 0, jp::office::writeChartPart(wide))), 0);
        jp::MainWindow w;
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        jp::PictureItem *pic = jp::selectedChart(w.editor());
        QVERIFY(pic);
        QVERIFY(!jp::chartInfoOfPicture(*w.editor()->doc(), *pic).dataEditable);
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("shown as it is")));
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("more than 24 series or 200 points, so")), qPrintable(w.statusBar()->currentMessage()));
        QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("not numbers")));
        // A chart the grid can hold is told nothing of the kind.
        ask.file = jp::testing::writeChartFile(dir, QStringLiteral("usual.xlsx"), jp::testing::workbookWithCharts());
        jp::MainWindow v;
        v.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QVERIFY(jp::chartInfoOfPicture(*v.editor()->doc(), *jp::selectedChart(v.editor())).dataEditable);
        QVERIFY(!v.statusBar()->currentMessage().contains(QStringLiteral("shown as it is")));
    }

    // Each real cause the grid refuses a chart's numbers has its own true reason (the same in every program and in Edit Data): none stored in the file, series of unequal length, more than the grid holds,
    // values that are not numbers. A chart with no numbers at all is told at insert that its file stores none.
    void eachCauseTheGridRefusesAChartHasItsOwnTrueReason()
    {
        using jp::office::sheet::ChartData;
        ChartData none;
        none.categories = {"a", "b"};
        none.seriesNames = {"S"};
        none.values = {{}};
        QVERIFY2(jp::office::sheet::chartDataRefusal(none).contains(QStringLiteral("stores no numbers")), qPrintable(jp::office::sheet::chartDataRefusal(none)));
        ChartData unequal = none;
        unequal.seriesNames = {"S", "T"};
        unequal.values = {{1, 2}, {1}};
        QVERIFY2(jp::office::sheet::chartDataRefusal(unequal).contains(QStringLiteral("unequal length")), qPrintable(jp::office::sheet::chartDataRefusal(unequal)));
        ChartData many = none;
        many.values = {QVector<double>(jp::office::sheet::kMostChartCategories + 1, 1.0)};
        many.categories = QStringList();
        for (int i = 0; i <= jp::office::sheet::kMostChartCategories; ++i) many.categories << QString::number(i);
        QVERIFY2(jp::office::sheet::chartDataRefusal(many).contains(QStringLiteral("more than 24 series or 200 points, so")), qPrintable(jp::office::sheet::chartDataRefusal(many)));
        ChartData bad = none;
        bad.values = {{1, std::numeric_limits<double>::quiet_NaN()}};
        QVERIFY2(jp::office::sheet::chartDataRefusal(bad).contains(QStringLiteral("are not numbers")), qPrintable(jp::office::sheet::chartDataRefusal(bad)));
        ChartData fine = none;
        fine.values = {{1, 2}};
        QVERIFY(jp::office::sheet::chartDataRefusal(fine).isEmpty());

        // Through the program: a chart whose file stores no numbers is told so at insert; a chart of series of unequal length says that.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::office::Chart empty;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &empty));
        for (jp::office::ChartSeries &s : empty.plots[0].series) s.values.clear();
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("empty.xlsx"), jp::testing::workbookWithCharts(0, 0, jp::office::writeChartPart(empty))), 0);
        {
            jp::MainWindow w;
            w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
            QVERIFY2(jp::selectedChart(w.editor()), qPrintable(ask.refused.join(QLatin1Char(' '))));
            QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("The file stores no numbers for this chart")), qPrintable(w.statusBar()->currentMessage()));
            QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("more than")));
        }
        jp::office::Chart uneven;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &uneven));
        QVERIFY(uneven.plots[0].series.size() >= 2);
        uneven.plots[0].series[1].values.resize(uneven.plots[0].series[1].values.size() - 1);
        ask.file = jp::testing::writeChartFile(dir, QStringLiteral("uneven.xlsx"), jp::testing::workbookWithCharts(0, 0, jp::office::writeChartPart(uneven)));
        {
            jp::MainWindow w;
            w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
            QVERIFY2(jp::selectedChart(w.editor()), qPrintable(ask.refused.join(QLatin1Char(' '))));
            QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("unequal length")), qPrintable(w.statusBar()->currentMessage()));
        }
    }

    // The list dialog says so whenever the list is not the whole file: here, a presentation with more slides than are looked through whose chart is on the first slide.
    void theListSaysWhenItWasCutForAnyReason()
    {
        jp::testing::ChartsInPresentation in;
        in.workbook = false;
        const jp::ChartFile whole = jp::openChartFileBytes(jp::testing::presentationWithCharts(in));
        QVERIFY(whole.ok());
        QCOMPARE(whole.charts.size(), 1);
        QVERIFY(!whole.tooLarge && !whole.more);
        QVERIFY(jp::chartListCutNote(whole).isEmpty());
        in.slideIds = jp::kMostSlidesListed + 1;
        const jp::ChartFile cut = jp::openChartFileBytes(jp::testing::presentationWithCharts(in));
        QVERIFY(cut.ok());
        QCOMPARE(cut.charts.size(), 1);
        QVERIFY(cut.tooLarge && !cut.more);
        QVERIFY2(jp::chartListCutNote(cut).contains(QStringLiteral("first part of the file")), qPrintable(jp::chartListCutNote(cut)));
        QVERIFY(!jp::chartListCutNote(cut).contains(QStringLiteral("first 200")));
    }

    // A chart that has no categories (its series are only numbers, labeled 1, 2, 3) is held by the grid, whose first column then holds those places; the same chart edited keeps its numbers.
    void aChartWithNoCategoriesIsHeldByTheGrid()
    {
        jp::office::Chart plain;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &plain));
        for (jp::office::ChartSeries &s : plain.plots[0].series) {
            s.categories.clear();
            s.categoryRef.clear();
        }
        jp::testing::ChartFileAnswers ask(QString(), 0);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ask.file = jp::testing::writeChartFile(dir, QStringLiteral("plain.xlsx"), jp::testing::workbookWithCharts(0, 0, jp::office::writeChartPart(plain)));
        jp::MainWindow w;
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        jp::PictureItem *pic = jp::selectedChart(w.editor());
        QVERIFY(pic);
        const jp::office::sheet::ChartInfo info = jp::chartInfoOfPicture(*w.editor()->doc(), *pic);
        QVERIFY2(info.dataEditable, qPrintable(ask.refused.join(QLatin1Char(' '))));
        QCOMPARE(info.data.categories, QStringList({"1", "2", "3"}));
        jp::office::sheet::ChartData data = info.data;
        data.values[0][0] += 7;
        QVERIFY(jp::changeSelectedChart(w.editor(), QStringLiteral("Edit"), [&](jp::office::Chart &c) { return jp::office::sheet::chartSetData(c, data, jp::chartThemeOf(*w.editor()->doc())); }));
        QCOMPARE(jp::chartInfoOfPicture(*w.editor()->doc(), *jp::selectedChart(w.editor())).data.values[0][0], 8.0);
    }

    // The most charts a file holds is kept when a chart is taken in: at the most, nothing is added and it is said; one fewer, the chart goes in.
    void theMostChartsInAFileIsKeptWhenAChartIsTakenIn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.workbook = false;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("one.pptx"), jp::testing::presentationWithCharts(in)), 0);
        jp::MainWindow w;
        jp::Document *d = w.editor()->doc();
        for (int i = 0; i < jp::office::sheet::kMostChartsInFile - 1; ++i) d->pages[w.editor()->currentPage()]->items.push_back(jp::makeChartObject(*d, jp::office::sheet::ChartForm::Pie, jp::office::sheet::sampleChartData(), QRectF(10, 10, 100, 60)));
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QVERIFY(ask.refused.isEmpty());
        QCOMPARE(jp::chartObjectsIn(*d), jp::office::sheet::kMostChartsInFile);
        const int steps = w.editor()->undoStack()->count();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.refused.size(), 1);
        QVERIFY2(ask.refused.first().contains(QStringLiteral("already holds the most charts")), qPrintable(ask.refused.first()));
        QCOMPARE(jp::chartObjectsIn(*d), jp::office::sheet::kMostChartsInFile);
        QCOMPARE(w.editor()->undoStack()->count(), steps);
    }

    // A chart with more series than a chart object keeps is refused in words and nothing goes in; one series fewer goes in.
    void aChartWithMoreSeriesThanAChartObjectKeepsIsRefusedInWords()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.workbook = false;
        jp::office::Chart wide;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &wide));
        const jp::office::ChartSeries first = wide.plots[0].series[0];
        wide.plots[0].series.resize(jp::kMostChartObjectSeries + 1, first);
        in.part = jp::office::writeChartPart(wide);
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("wide.pptx"), jp::testing::presentationWithCharts(in)), 0);
        jp::MainWindow v;
        v.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.refused.size(), 1);
        QVERIFY2(ask.refused.first().contains(QStringLiteral("more series or points")), qPrintable(ask.refused.first()));
        QVERIFY(!jp::selectedChart(v.editor()));
        wide.plots[0].series.resize(jp::kMostChartObjectSeries, first);
        in.part = jp::office::writeChartPart(wide);
        ask.refused.clear();
        ask.file = jp::testing::writeChartFile(dir, QStringLiteral("limit.pptx"), jp::testing::presentationWithCharts(in));
        v.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QVERIFY2(ask.refused.isEmpty(), qPrintable(ask.refused.join(QLatin1Char(' '))));
        QVERIFY(jp::selectedChart(v.editor()));
    }

    // The points a chart object keeps: past the limit it is not valid (the function insert asks), at it is. (A part of a file can't reach the limit: the reader reads at most 10,000 points of a series
    // and 100,000 in all, so a part that says it has a million has no more than that.)
    void thePointsOfAChartObjectAreBounded()
    {
        jp::office::Chart points;
        QVERIFY(jp::office::readChart(jp::testing::readingChartPart(QString()), jp::office::defaultTheme(), jp::office::ColorMap(), &points));
        points.plots[0].series.resize(1);
        points.plots[0].series[0].values = QVector<double>(int(jp::kMostChartObjectPoints), 1.0);
        QVERIFY(jp::chartIsWithinLimits(points));
        points.plots[0].series[0].values.append(1.0);
        QVERIFY(!jp::chartIsWithinLimits(points));
        QByteArray huge = jp::testing::readingChartPart(QString());
        huge.replace("<c:ptCount val=\"3\"/>", "<c:ptCount val=\"1000000\"/>");
        jp::office::Chart read;
        QVERIFY(jp::office::readChart(huge, jp::office::defaultTheme(), jp::office::ColorMap(), &read));
        QVERIFY(read.plots[0].series[0].values.size() <= jp::kMostChartObjectPoints);
    }

    // A file that is no presentation, document, or workbook, and one with no charts, are refused in words; nothing is put on the page.
    void aFileThatHoldsNoChartIsRefusedInWords()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation none;
        none.chartOnSlide = {};
        const QString empty = jp::testing::writeChartFile(dir, QStringLiteral("none.pptx"), jp::testing::presentationWithCharts(none));
        const QString text = jp::testing::writeChartFile(dir, QStringLiteral("notes.docx"), QByteArray("this is not a package"));
        jp::testing::ChartFileAnswers ask(empty, 0);
        jp::MainWindow w;
        const int steps = w.editor()->undoStack()->count();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        ask.file = text;
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.refused.size(), 2);
        QVERIFY(ask.refused[0].contains(QStringLiteral("holds no charts")));
        QVERIFY(ask.refused[1].contains(QStringLiteral(".pptx, .docx, and .xlsx")));
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QCOMPARE(ask.listsShown, 0);
    }

    // The reference run (Dec 2): skipped unless JO_CHART_FILES_LIST names files made by other programs; writes one line a chart to JO_CHART_FILES_OUT (see tests/chartfilereference.h).
    void referenceChartsFromFilesOfOtherPrograms()
    {
        if (qEnvironmentVariableIsEmpty("JO_CHART_FILES_LIST") || qEnvironmentVariableIsEmpty("JO_CHART_FILES_OUT")) QSKIP("JO_CHART_FILES_LIST and JO_CHART_FILES_OUT are not set");
        QStringList lines;
        const int failed = jp::testing::referenceChartsFromFiles<jp::MainWindow>(QStringLiteral("jpub"), &lines);
        QFile out(qEnvironmentVariable("JO_CHART_FILES_OUT"));
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        out.write(lines.join(QLatin1Char('\n')).toUtf8());
        QCOMPARE(failed, 0);
    }

    // ---- copies of a chart that has a workbook (Dec 1): every way an object is copied carries the chart's kept parts
    // What the clipboard holds is put back as it was found (the test's own copies are not left on it).
private:
    struct ClipboardRestored {
        QMimeData *before = nullptr;
        ClipboardRestored()
        {
            before = new QMimeData;
            const QMimeData *now = QGuiApplication::clipboard()->mimeData();
            for (const QString &f : now ? now->formats() : QStringList()) before->setData(f, now->data(f));
        }
        ~ClipboardRestored() { QGuiApplication::clipboard()->setMimeData(before); }
    };

private Q_SLOTS:
    static QJsonArray keptEntries(const jp::Document &d, int page = 0) { return d.pages[page]->props.value(QStringLiteral("charts")).toArray(); }

    // The workbook of the chart of an entry, as bytes.
    static QByteArray bookOfEntry(const QJsonObject &e)
    {
        const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
        return QByteArray::fromBase64(parts.value(QStringLiteral("/ppt/embeddings/Sheet1.xlsx")).toObject().value(QStringLiteral("data")).toString().toLatin1());
    }

    // A publication of `n` charts that each read a workbook of `book` (the first is the one publicationWithWorkbookChart makes; the others are copies of it with entries of their own).
    static std::unique_ptr<jp::Document> publicationWithWorkbookCharts(int n, const QByteArray &book = jp::testing::salesBook())
    {
        auto d = publicationWithWorkbookChart(book);
        QJsonArray charts = keptEntries(*d);
        const QJsonObject first = charts.first().toObject();
        const jp::ItemPtr original = d->pages[0]->items.front();
        for (int i = 1; i < n; ++i) {
            jp::ItemPtr copy = original->clone();
            copy->id = jp::newId();
            d->pages[0]->items.push_back(copy);
            QJsonObject e = first;
            e[QStringLiteral("item")] = copy->id;
            charts.append(e);
        }
        d->pages[0]->props[QStringLiteral("charts")] = charts;
        return d;
    }

    static int editableChartsOn(const jp::Document &d)
    {
        int n = 0;
        for (jp::PictureItem *c : chartsOn(d))
            if (jp::chartInfoOfPicture(d, *c).dataEditable) ++n;
        return n;
    }

    // Copy and Paste in the same publication: the copy is edited in the grid like the original, the paste (and the edit after it) is a step each, the two workbooks are two parts (an edit of one is not
    // in the other), and a save and open keeps both.
    void aCopiedWorkbookChartIsPastedWithItsWorkbookAndEditedOnItsOwn()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart(book));
        ed->setCurrentPage(0);
        const QString firstId = chartsOn(*ed->doc()).first()->id;
        ed->select(firstId);
        const int steps = ed->undoStack()->count();
        ed->copy();
        ed->paste();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 2);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 2);
        jp::PictureItem *copy = jp::selectedChart(ed);
        QVERIFY(copy && copy->id != firstId);
        w.chartActions()->refresh();
        QVERIFY(jp::chartInfoOfPicture(*ed->doc(), *copy).dataEditable);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *copy), book);
        QVERIFY(w.act(QStringLiteral("chartdesign.editData"))->isEnabled());
        // The edit of the copy is in the copy's workbook only.
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *table) { table->item(2, 1)->setText(QStringLiteral("42")); });
        copy = jp::selectedChart(ed);
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *copy) != book);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
        const QString path = dir.filePath(QStringLiteral("two.jpub"));
        QVERIFY(w.saveTo(path));
        {
            jp::MainWindow back;
            QVERIFY(back.openFile(path));
            const jp::Document &d = *back.editor()->doc();
            QCOMPARE(int(chartsOn(d).size()), 2);
            QCOMPARE(editableChartsOn(d), 2);
            QCOMPARE(int(keptEntries(d).size()), 2);
            const QJsonArray entries = keptEntries(d);
            QCOMPARE(bookOfEntry(entries[0].toObject()), book);
            QVERIFY(bookOfEntry(entries[1].toObject()) != book);
        }
        // Undo takes the edit, then the paste, with the workbook it brought; Redo brings both back.
        ed->undo();
        ed->undo();
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 1);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 1);
        ed->redo();
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 2);
        QCOMPARE(editableChartsOn(*ed->doc()), 2);
    }

    // The paste into another publication of the same program (another window): the workbook comes with the chart, which edits in the grid and is kept by a save and an open.
    void aWorkbookChartPastedIntoAnotherPublicationIsEditedAndKept()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        jp::MainWindow from;
        from.editor()->setDocument(publicationWithWorkbookChart(book));
        from.editor()->setCurrentPage(0);
        from.editor()->select(chartsOn(*from.editor()->doc()).first()->id);
        from.editor()->cut();
        QCOMPARE(int(chartsOn(*from.editor()->doc()).size()), 0);
        jp::MainWindow into;
        into.editor()->paste();
        const jp::Document &d = *into.editor()->doc();
        QCOMPARE(int(chartsOn(d, into.editor()->currentPage()).size()), 1);
        jp::PictureItem *pasted = chartsOn(d, into.editor()->currentPage()).first();
        QVERIFY(jp::chartInfoOfPicture(d, *pasted).dataEditable);
        QCOMPARE(jp::chartWorkbookOf(d, *pasted), book);
        into.chartActions()->refresh();
        typeIntoTheGrid(into, QStringLiteral("chartdesign.editData"), [](const jp::testing::SheetCells *table) { table->item(3, 2)->setText(QStringLiteral("60")); });
        const QString path = dir.filePath(QStringLiteral("into.jpub"));
        QVERIFY(into.saveTo(path));
        jp::MainWindow back;
        QVERIFY(back.openFile(path));
        const jp::Document &r = *back.editor()->doc();
        QCOMPARE(editableChartsOn(r), 1);
        const jp::office::sheet::ChartInfo info = jp::chartInfoOfPicture(r, *chartsOn(r, back.editor()->currentPage()).first());
        QCOMPARE(info.data.values[1], (QVector<double>{4, 5, 60}));
        QVERIFY(!keptEntries(r, back.editor()->currentPage()).isEmpty());
    }

    // Duplicate, Duplicate Several Times, a duplicated page, and a duplicated master page keep the workbook of a chart for each copy, as one step of Undo each.
    void aDuplicatedWorkbookChartAndPageKeepTheirWorkbooks()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        int steps = ed->undoStack()->count();
        ed->duplicateSelection();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(editableChartsOn(*ed->doc()), 2);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 2);
        ed->undo();
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 1);
        ed->select(chartsOn(*ed->doc()).first()->id);
        jp::Editor::DuplicateSteps several;
        several.copies = 3;
        several.offset = QPointF(20, 20);
        QVERIFY(ed->duplicateSteps(several));
        QCOMPARE(editableChartsOn(*ed->doc()), 4);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 4);
        // A page of them, copied.
        steps = ed->undoStack()->count();
        ed->insertPages(0, 1, true, false, QString());
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(int(ed->doc()->pages.size()), 2);
        QCOMPARE(int(chartsOn(*ed->doc(), 1).size()), 4);
        QCOMPARE(int(keptEntries(*ed->doc(), 1).size()), 4);
        for (jp::PictureItem *c : chartsOn(*ed->doc(), 1)) {
            QVERIFY(jp::chartInfoOfPicture(*ed->doc(), *c).dataEditable);
            QVERIFY(jp::chartWorkbookOf(*ed->doc(), *c).startsWith("PK"));
        }
        // (the copies on the first page are as they were)
        QCOMPARE(int(keptEntries(*ed->doc(), 0).size()), 4);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages.size()), 1);
    }

    // A chart on a master page, copied with the master page, and a chart copied and pasted on a master page, keep their workbooks.
    void aWorkbookChartOnAMasterPageKeepsItsWorkbookWhenCopied()
    {
        ClipboardRestored restore;
        auto d = publicationWithWorkbookChart();
        auto master = d->masters.first();
        master->items.push_back(d->pages[0]->items.front());
        d->pages[0]->items.erase(d->pages[0]->items.begin());
        master->props[QStringLiteral("charts")] = d->pages[0]->props.take(QStringLiteral("charts"));
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(std::move(d));
        const QString first = ed->doc()->masters.first()->id;
        ed->setMasterView(first);
        const int masters = int(ed->doc()->masters.size());
        const QString added = ed->addMaster(true);
        QCOMPARE(int(ed->doc()->masters.size()), masters + 1);
        const auto &made = *ed->doc()->master(added);
        QCOMPARE(int(made.items.size()), 1);
        QCOMPARE(int(made.props.value(QStringLiteral("charts")).toArray().size()), 1);
        QVERIFY(bookOfEntry(made.props.value(QStringLiteral("charts")).toArray().first().toObject()).startsWith("PK"));
        // (a paste on a master page)
        ed->select(made.items.front()->id);
        ed->copy();
        ed->paste();
        QCOMPARE(int(ed->doc()->master(added)->items.size()), 2);
        QCOMPARE(int(ed->doc()->master(added)->props.value(QStringLiteral("charts")).toArray().size()), 2);
    }

    // The kept parts a copy carries are bounded where they are put, and a chart that can't keep its workbook keeps its numbers, names no workbook, and the person is told: a workbook past the one limit
    // (kMostEmbeddedWorkbookBytes), parts past the most one chart keeps, and a clipboard that names a workbook it does not carry.
    void aClipboardChartWithATooLargeWorkbookOrTooManyPartsKeepsItsNumbersOnly()
    {
        ClipboardRestored restore;
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        ed->copy();
        const QByteArray text = QGuiApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-jeffpub-items"));
        QJsonObject block = QJsonDocument::fromJson(text).object();
        QVERIFY(block.contains(QStringLiteral("charts")));
        auto pasteBlock = [&](const QJsonObject &changed, QStringList *said) {
            auto *md = new QMimeData;
            md->setData(QStringLiteral("application/x-jeffpub-items"), QJsonDocument(changed).toJson(QJsonDocument::Compact));
            QGuiApplication::clipboard()->setMimeData(md);
            QSignalSpy spy(ed, &jp::Editor::status);
            ed->paste();
            for (const QList<QVariant> &args : spy) *said << args.first().toString();
        };
        const QString sheet = QStringLiteral("/ppt/embeddings/Sheet1.xlsx");
        auto withPart = [&](const std::function<void(QJsonObject *)> &edit) {
            QJsonObject b = block;
            QJsonArray charts = b.value(QStringLiteral("charts")).toArray();
            QJsonObject e = charts.first().toObject();
            QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
            edit(&parts);
            e[QStringLiteral("parts")] = parts;
            charts[0] = e;
            b[QStringLiteral("charts")] = charts;
            return b;
        };
        // A workbook of a byte more than a chart's may be (the limit lowered to just under this one's: theLimitsAreTheStatedNumbers has the real size).
        {
            KeptLimitsLowered lowered(0, 0, 0, jp::testing::salesBook().size() - 1);
            const int before = int(chartsOn(*ed->doc()).size());
            QStringList said;
            pasteBlock(withPart([&](QJsonObject *) {}), &said);
            QCOMPARE(int(chartsOn(*ed->doc()).size()), before + 1);
            jp::PictureItem *pasted = jp::selectedChart(ed);
            QVERIFY(pasted);
            QVERIFY(!pasted->chartXml.contains("externalData"));
            QVERIFY(!jp::chartInfoOfPicture(*ed->doc(), *pasted).dataEditable);
            QVERIFY(jp::chartInfoOfPicture(*ed->doc(), *pasted).valid);
            QCOMPARE(int(keptEntries(*ed->doc()).size()), 2);   // (its kept parts, less the workbook)
            QVERIFY(bookOfEntry(keptEntries(*ed->doc()).last().toObject()).isEmpty());
            QCOMPARE(said.size(), 1);
            QVERIFY2(said.first().contains(QStringLiteral("1 chart")) && said.first().contains(QStringLiteral("workbook")), qPrintable(said.join('|')));
        }
        // More parts than a chart keeps (33, the workbook among them): the entry is not kept, and the chart names nothing.
        {
            QStringList said;
            pasteBlock(withPart([&](QJsonObject *parts) {
                for (int i = 0; i < jp::kMostKeptChartParts; ++i) (*parts)[QStringLiteral("/ppt/charts/extra%1.xml").arg(i)] = QJsonObject{{"type", "x"}, {"data", ""}, {"rels", QJsonArray()}};
            }), &said);
            jp::PictureItem *pasted = jp::selectedChart(ed);
            QVERIFY(pasted && !pasted->chartXml.contains("externalData"));
            QVERIFY(!jp::chartInfoOfPicture(*ed->doc(), *pasted).dataEditable);
            QCOMPARE(int(keptEntries(*ed->doc()).size()), 2);   // (nothing was kept for this one)
            QCOMPARE(said.size(), 1);
        }
        // A clipboard that names a workbook and carries none.
        {
            QJsonObject b = block;
            b.remove(QStringLiteral("charts"));
            QStringList said;
            pasteBlock(b, &said);
            jp::PictureItem *pasted = jp::selectedChart(ed);
            QVERIFY(pasted && !pasted->chartXml.contains("externalData"));
            QCOMPARE(said.size(), 1);
        }
    }

    // A document keeps at most kMostKeptWorkbooksInDocument workbooks and kMostKeptWorkbookBytesInDocument bytes of them: at open, the ones past it are not kept (their charts keep their numbers) and the
    // person is told; a paste past it keeps the copy's numbers and says so.
    void aDocumentKeepsOnlySoManyChartWorkbooks()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KeptLimitsLowered lowered(4);   // (the real 300 is in theLimitsAreTheStatedNumbers)
        const int most = jp::keptChartLimits().workbooks;
        const QString path = dir.filePath(QStringLiteral("many.jpub"));
        {
            auto d = publicationWithWorkbookCharts(most + 3);
            QString err;
            QVERIFY2(jp::savePublication(*d, path, QImage(), &err), qPrintable(err));
        }
        QStringList told;
        {
            jp::MainWindow w;
            w.setNotifier([&](const QString &, const QString &text) { told << text; });
            QVERIFY(w.openFile(path));
            const jp::Document &d = *w.editor()->doc();
            QCOMPARE(int(chartsOn(d).size()), most + 3);
            QCOMPARE(jp::keptWorkbooksIn(d).workbooks, most);
            QCOMPARE(editableChartsOn(d), most);
            QCOMPARE(d.chartWorkbooksNotKept, 3);
            int naming = 0;
            for (jp::PictureItem *c : chartsOn(d)) naming += c->chartXml.contains("externalData") ? 1 : 0;
            QCOMPARE(naming, most);   // (the three past it name no workbook)
            QCOMPARE(told.size(), 1);
            QVERIFY2(told.first().contains(QStringLiteral("3 chart")), qPrintable(told.first()));
        }
        // A paste past the count.
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(publicationWithWorkbookCharts(most));
            ed->setCurrentPage(0);
            ed->select(chartsOn(*ed->doc()).first()->id);
            ed->copy();
            QSignalSpy spy(ed, &jp::Editor::status);
            ed->paste();
            QCOMPARE(int(chartsOn(*ed->doc()).size()), most + 1);
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, most);
            jp::PictureItem *pasted = jp::selectedChart(ed);
            QVERIFY(pasted && !pasted->chartXml.contains("externalData"));
            QCOMPARE(spy.size(), 1);
            QVERIFY(spy.first().first().toString().contains(QStringLiteral("workbook")));
            // (and a duplicate)
            QSignalSpy again(ed, &jp::Editor::status);
            ed->select(chartsOn(*ed->doc()).first()->id);
            ed->duplicateSelection();
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, most);
            QCOMPARE(again.size(), 1);
            // One taken out leaves room for one.
            ed->select(chartsOn(*ed->doc()).last()->id);
            ed->deleteSelection();
        }
    }

    // The bytes: five charts' kept parts are more than the document keeps when its limit is four and a half of them; at open the fifth is not kept, and a paste of one more is not kept either.
    void aDocumentKeepsOnlySoManyBytesOfChartWorkbooks()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("big.jpub"));
        qint64 one = 0;
        {
            auto d = publicationWithWorkbookCharts(5);
            one = jp::keptWorkbooksIn(*d).bytes / 5;
            QString err;
            QVERIFY2(jp::savePublication(*d, path, QImage(), &err), qPrintable(err));
        }
        QVERIFY(one > 0);
        KeptLimitsLowered lowered(0, one * 4 + one / 2);
        jp::MainWindow w;
        QStringList told;
        w.setNotifier([&](const QString &, const QString &text) { told << text; });
        QVERIFY(w.openFile(path));
        jp::Editor *ed = w.editor();
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 4);
        QVERIFY(jp::keptWorkbooksIn(*ed->doc()).bytes <= jp::keptChartLimits().bytes);
        QCOMPARE(ed->doc()->chartWorkbooksNotKept, 1);
        QCOMPARE(told.size(), 1);
        ed->setCurrentPage(0);
        // Room for half of one: a copy of one is not kept, a copy of the numbers only is made.
        ed->select(chartsOn(*ed->doc()).first()->id);
        ed->copy();
        QSignalSpy spy(ed, &jp::Editor::status);
        ed->paste();
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 4);
        QVERIFY(!jp::selectedChart(ed)->chartXml.contains("externalData"));
        QCOMPARE(spy.size(), 1);
    }

    // ---- what a chart keeps beside it goes with the chart, and with it only (Dec 1)
    static QString workbookNameOfEntry(const QJsonObject &e)
    {
        const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
        const QJsonObject main = parts.value(e.value(QStringLiteral("main")).toString()).toObject();
        for (const QJsonValue &r : main.value(QStringLiteral("rels")).toArray()) {
            const QJsonObject rel = r.toObject();
            if (rel.value(QStringLiteral("type")).toString().endsWith(QLatin1String("/package")) && parts.contains(rel.value(QStringLiteral("target")).toString())) return rel.value(QStringLiteral("target")).toString();
        }
        return QString();
    }

    static int editableChartsAll(const jp::Document &d)
    {
        int n = 0;
        for (int p = 0; p < d.pages.size(); ++p)
            for (jp::PictureItem *c : chartsOn(d, p))
                if (jp::chartInfoOfPicture(d, *c).dataEditable) ++n;
        return n;
    }

    // What is wrong with the kept parts of a document, in a sentence; empty when every chart that names a workbook has its own entry with it, no entry is of a chart the document does not hold, and no
    // entry has a part with no usable name.
    static QString keptProblem(const jp::Document &d)
    {
        const QSet<QString> live = jp::chartIdsIn(d);
        QSet<QString> items;
        QString problem;
        auto entriesOf = [&](const jp::PageBase &p) {
            for (const QJsonValue &v : p.props.value(QStringLiteral("charts")).toArray()) {
                const QJsonObject e = v.toObject();
                const QString item = e.value(QStringLiteral("item")).toString();
                if (items.contains(item)) problem = QStringLiteral("two entries for %1").arg(item);
                items.insert(item);
                if (e.value(QStringLiteral("kind")).toString().isEmpty() && !live.contains(item)) problem = QStringLiteral("an entry for %1, which is no chart").arg(item);
                for (const QString &name : e.value(QStringLiteral("parts")).toObject().keys())
                    if (name.isEmpty()) problem = QStringLiteral("a part with no name");
            }
        };
        for (const auto &p : d.pages) entriesOf(*p);
        for (const auto &m : d.masters) entriesOf(*m);
        auto picturesOf = [&](const jp::ItemList &list) {
            jp::walkItems(list, [&](const jp::ItemPtr &it) {
                if (it->type() != jp::ItemType::Picture) return;
                const auto *pic = static_cast<const jp::PictureItem *>(it.get());
                if (pic->chartXml.contains("externalData") && !items.contains(pic->id)) problem = QStringLiteral("a chart that names a workbook has no entry");
            });
        };
        for (const auto &p : d.pages) picturesOf(p->items);
        for (const auto &m : d.masters) picturesOf(m->items);
        return problem;
    }

    // What the window said that has the word workbook in it.
    static QStringList toldIn(const QSignalSpy &spy)
    {
        QStringList told;
        for (const QList<QVariant> &args : spy)
            if (args.first().toString().contains(QStringLiteral("workbook"))) told << args.first().toString();
        return told;
    }

    // The same chart on a master page (its entry with it).
    static std::unique_ptr<jp::Document> publicationWithChartOnMaster()
    {
        auto d = publicationWithWorkbookChart();
        auto master = d->masters.first();
        master->items.push_back(d->pages[0]->items.front());
        d->pages[0]->items.erase(d->pages[0]->items.begin());
        master->props[QStringLiteral("charts")] = d->pages[0]->props.take(QStringLiteral("charts"));
        return d;
    }

    // The grid of the selected chart, one cell changed.
    static void editTheSelectedChart(jp::MainWindow &w, const QString &text)
    {
        w.chartActions()->refresh();
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [&](const jp::testing::SheetCells *table) { table->item(2, 1)->setText(text); });
    }

    // A chart that names no workbook but keeps a part of `bytes` bytes beside it (a drawing laid over it), in a publication: the entry has two parts.
    static std::unique_ptr<jp::Document> publicationWithAChartKeepingAPart(int bytes)
    {
        auto d = jp::Document::blank(QSizeF(612, 792));
        auto pic = jp::makeChartObject(*d, jp::office::sheet::ChartForm::Column, jp::office::sheet::sampleChartData(), QRectF(72, 72, 360, 216));
        const QString main = QStringLiteral("/ppt/charts/chart1.xml"), extra = QStringLiteral("/ppt/drawings/drawing1.xml");
        QJsonObject parts;
        parts[main] = QJsonObject{{"type", "chart"}, {"data", QString::fromLatin1(pic->chartXml.toBase64())}, {"rels", QJsonArray{QJsonObject{{"id", "rId7"}, {"type", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/chartUserShapes"}, {"target", extra}}}}};
        parts[extra] = QJsonObject{{"type", "drawing"}, {"data", QString::fromLatin1(QByteArray(bytes, 'x').toBase64())}, {"rels", QJsonArray()}};
        d->pages[0]->props[QStringLiteral("charts")] = QJsonArray{QJsonObject{{"item", pic->id}, {"main", main}, {"frameXml", QString()}, {"parts", parts}}};
        d->pages[0]->items.push_back(pic);
        return d;
    }

    // Every duplicate of a chart that is then deleted, and every cut and paste, leaves the document as many kept entries as it has charts: the entry of a chart that is gone is not counted against the
    // limits and not written to the file (130 is more than the 100 workbooks the test lowers the limit to).
    void aDeletedChartsKeptPartsAreNeitherCountedNorSaved()
    {
        ClipboardRestored restore;
        KeptLimitsLowered lowered(100);   // (the real 300 is in theLimitsAreTheStatedNumbers)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        ed->setCurrentPage(0);
        const QString first = chartsOn(*ed->doc()).first()->id;
        const qint64 one = jp::keptWorkbooksIn(*ed->doc()).bytes;
        QVERIFY(one > 0);
        for (int i = 0; i < 130; ++i) {
            ed->select(first);
            ed->duplicateSelection();
            QVERIFY2(jp::selectedChart(ed) && jp::chartInfoOfPicture(*ed->doc(), *jp::selectedChart(ed)).dataEditable, qPrintable(QStringLiteral("copy %1").arg(i)));
            ed->deleteSelection();
        }
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 1);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 1);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).bytes, one);
        QString id = first;
        for (int i = 0; i < 130; ++i) {
            ed->select(id);
            ed->cut();
            ed->paste();
            jp::PictureItem *pasted = jp::selectedChart(ed);
            QVERIFY2(pasted && jp::chartInfoOfPicture(*ed->doc(), *pasted).dataEditable, qPrintable(QStringLiteral("paste %1").arg(i)));
            id = pasted->id;
        }
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 1);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).bytes, one);
        const QString path = dir.filePath(QStringLiteral("one.jpub"));
        QVERIFY(w.saveTo(path));
        {
            jp::MainWindow back;
            QVERIFY(back.openFile(path));
            QCOMPARE(int(keptEntries(*back.editor()->doc(), back.editor()->currentPage()).size()), 1);
            QCOMPARE(back.editor()->doc()->chartWorkbooksNotKept, 0);
            QVERIFY2(keptProblem(*back.editor()->doc()).isEmpty(), qPrintable(keptProblem(*back.editor()->doc())));
        }
        // An entry that no chart of the document names (left there by a file, or an importer) is neither counted nor written.
        QJsonArray charts = keptEntries(*ed->doc());
        QJsonObject orphan = charts.first().toObject();
        orphan[QStringLiteral("item")] = QStringLiteral("gone");
        charts.append(orphan);
        ed->doc()->pages[0]->props[QStringLiteral("charts")] = charts;
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).bytes, one);
        const QString again = dir.filePath(QStringLiteral("again.jpub"));
        QVERIFY(w.saveTo(again));
        jp::MainWindow back;
        QVERIFY(back.openFile(again));
        QCOMPARE(int(keptEntries(*back.editor()->doc(), back.editor()->currentPage()).size()), 1);
    }

    // The history still has the workbook of a chart that was deleted: Undo brings back a chart edited in the grid as it was.
    void aDeletedChartComesBackWithItsWorkbookByUndo()
    {
        ClipboardRestored restore;
        const QByteArray book = jp::testing::salesBook();
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart(book));
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        ed->deleteSelection();
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 0);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 0);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 0);
        ed->undo();
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 1);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 1);
        QCOMPARE(editableChartsOn(*ed->doc()), 1);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
        ed->select(chartsOn(*ed->doc()).first()->id);
        editTheSelectedChart(w, QStringLiteral("42"));
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()) != book);
        ed->undo();
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 1);
    }

    // Insert Page (duplicating a page) and Duplicate Master Page keep the workbook of a chart for the copy, and say so when the document can't hold one more.
    void aDuplicatedPageOrMasterTellsWhenAChartCantKeepItsWorkbook()
    {
        KeptLimitsLowered lowered(1);
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(publicationWithWorkbookChart());
            ed->setCurrentPage(0);
            QSignalSpy spy(ed, &jp::Editor::status);
            ed->insertPages(0, 1, true, false, QString());
            QCOMPARE(toldIn(spy).size(), 1);
            QVERIFY2(toldIn(spy).first().contains(QStringLiteral("1 chart")), qPrintable(toldIn(spy).first()));
            QVERIFY(!chartsOn(*ed->doc(), 1).first()->chartXml.contains("externalData"));
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
            QVERIFY2(keptProblem(*ed->doc()).isEmpty(), qPrintable(keptProblem(*ed->doc())));
        }
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(publicationWithChartOnMaster());
            ed->setMasterView(ed->doc()->masters.first()->id);
            QSignalSpy spy(ed, &jp::Editor::status);
            const QString added = ed->addMaster(true);
            QCOMPARE(toldIn(spy).size(), 1);
            const auto *pic = dynamic_cast<const jp::PictureItem *>(ed->doc()->master(added)->items.front().get());
            QVERIFY(pic && !pic->chartXml.contains("externalData"));
            QVERIFY2(keptProblem(*ed->doc()).isEmpty(), qPrintable(keptProblem(*ed->doc())));
        }
    }

    // The Insert Page dialog's "Duplicate all objects on page" keeps the workbook of a chart (the copy is edited in the grid, saved, and opened again), and says so when it can't.
    void theInsertPageDialogKeepsTheWorkbookOfAChartOrSaysItCant()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        auto duplicateAll = [](jp::MainWindow &w) {
            withDialog([&] { w.act(QStringLiteral("page.insertDialog"))->trigger(); }, QString(), [](QDialog *dlg) {
                for (QRadioButton *r : dlg->findChildren<QRadioButton *>())
                    if (r->text().startsWith(QStringLiteral("Duplicate all objects"))) r->setChecked(true);
            });
        };
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(publicationWithWorkbookChart(book));
            ed->setCurrentPage(0);
            QSignalSpy spy(ed, &jp::Editor::status);
            duplicateAll(w);
            QCOMPARE(int(ed->doc()->pages.size()), 2);
            QCOMPARE(toldIn(spy).size(), 0);
            QCOMPARE(editableChartsAll(*ed->doc()), 2);
            ed->setCurrentPage(1);
            ed->select(chartsOn(*ed->doc(), 1).first()->id);
            editTheSelectedChart(w, QStringLiteral("42"));
            QVERIFY(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc(), 1).first()) != book);
            QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc(), 0).first()), book);
            const QString path = dir.filePath(QStringLiteral("pages.jpub"));
            QVERIFY(w.saveTo(path));
            jp::MainWindow back;
            QVERIFY(back.openFile(path));
            QCOMPARE(editableChartsAll(*back.editor()->doc()), 2);
            QVERIFY2(keptProblem(*back.editor()->doc()).isEmpty(), qPrintable(keptProblem(*back.editor()->doc())));
            QCOMPARE(jp::chartWorkbookOf(*back.editor()->doc(), *chartsOn(*back.editor()->doc(), 0).first()), book);
        }
        {
            KeptLimitsLowered lowered(1);
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(publicationWithWorkbookChart(book));
            ed->setCurrentPage(0);
            QSignalSpy spy(ed, &jp::Editor::status);
            duplicateAll(w);
            QCOMPARE(int(ed->doc()->pages.size()), 2);
            QCOMPARE(toldIn(spy).size(), 1);
            QVERIFY(!chartsOn(*ed->doc(), 1).first()->chartXml.contains("externalData"));
        }
    }

    // Merge to New Publication copies the pages (or the catalog's cells, or what stands outside them) with their charts' workbooks, as far as the new publication keeps them, and says how many it could not.
    void aMergeToANewPublicationKeepsTheWorkbooksItCanAndTellsTheRest()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        auto withRecipients = [&] {
            auto d = publicationWithWorkbookChart(book);
            d->merge.fields = {QStringLiteral("Name")};
            for (const QString &n : {QStringLiteral("Ann"), QStringLiteral("Bo"), QStringLiteral("Cy")}) {
                d->merge.rows << QStringList{n};
                d->merge.include << true;
            }
            return d;
        };
        auto catalog = [&](const QRectF &area) {
            auto d = withRecipients();
            d->catalog.pageId = d->pages[0]->id;
            d->catalog.rect = area;
            d->catalog.rows = 1;
            d->catalog.cols = 1;
            return d;
        };
        // The pages of a publication, each with its chart: all three keep their workbooks.
        {
            auto merged = jp::mergeToNewPublication(*withRecipients());
            QCOMPARE(int(merged->pages.size()), 3);
            QCOMPARE(merged->chartWorkbooksNotKept, 0);
            QCOMPARE(editableChartsAll(*merged), 3);
            QVERIFY2(keptProblem(*merged).isEmpty(), qPrintable(keptProblem(*merged)));
        }
        // The new publication keeps two: the third is told.
        KeptLimitsLowered lowered(2);
        {
            auto merged = jp::mergeToNewPublication(*withRecipients());
            QCOMPARE(merged->chartWorkbooksNotKept, 1);
            QCOMPARE(editableChartsAll(*merged), 2);
            QVERIFY2(keptProblem(*merged).isEmpty(), qPrintable(keptProblem(*merged)));
        }
        {
            auto merged = jp::mergeToNewPublication(*catalog(QRectF(36, 72, 540, 684)));   // (the chart is in the cell the catalog repeats)
            QCOMPARE(int(merged->pages.size()), 3);
            QCOMPARE(merged->chartWorkbooksNotKept, 1);
            QCOMPARE(editableChartsAll(*merged), 2);
            QVERIFY2(keptProblem(*merged).isEmpty(), qPrintable(keptProblem(*merged)));
        }
        {
            auto merged = jp::mergeToNewPublication(*catalog(QRectF(36, 400, 540, 300)));   // (the chart stands outside the cell: it is on every page)
            QCOMPARE(int(merged->pages.size()), 3);
            QCOMPARE(merged->chartWorkbooksNotKept, 1);
            QCOMPARE(editableChartsAll(*merged), 2);
            QVERIFY2(keptProblem(*merged).isEmpty(), qPrintable(keptProblem(*merged)));
        }
        // The command: the window shows the new publication and says it.
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(withRecipients());
            QVERIFY(!ed->isModified());
            QSignalSpy spy(ed, &jp::Editor::status);
            w.act(QStringLiteral("mm.mergeNew"))->trigger();
            QCOMPARE(int(ed->doc()->pages.size()), 3);
            QCOMPARE(toldIn(spy).size(), 1);
            QVERIFY2(toldIn(spy).first().contains(QStringLiteral("1 chart")), qPrintable(toldIn(spy).first()));
            // One that kept its workbook is edited in the grid, saved, and opened again.
            ed->setCurrentPage(0);
            ed->select(chartsOn(*ed->doc(), 0).first()->id);
            editTheSelectedChart(w, QStringLiteral("42"));
            const QString path = dir.filePath(QStringLiteral("merged.jpub"));
            QVERIFY(w.saveTo(path));
            jp::MainWindow back;
            QVERIFY(back.openFile(path));
            QCOMPARE(editableChartsAll(*back.editor()->doc()), 2);
            QVERIFY2(keptProblem(*back.editor()->doc()).isEmpty(), qPrintable(keptProblem(*back.editor()->doc())));
            QCOMPARE(jp::chartWorkbookOf(*back.editor()->doc(), *chartsOn(*back.editor()->doc(), 1).first()), book);
        }
    }

    // A chart dragged away with the mouse, with Ctrl held (a copy), has its workbook for the copy as one step of Undo; it is edited in the grid, and the original is as it was.
    void aChartDraggedAsACopyKeepsItsWorkbookAndSaysWhenItCant()
    {
        const QByteArray book = jp::testing::salesBook();
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart(book));
        ed->setCurrentPage(0);
        jp::Canvas *cv = w.canvas();
        auto dragCopy = [&](const QString &id, const QPointF &by) {
            ed->select(id);
            jp::PictureItem *pic = chartsOn(*ed->doc()).first();
            for (jp::PictureItem *c : chartsOn(*ed->doc()))
                if (c->id == id) pic = c;
            const QPoint a = cv->pageToView(pic->rect.center()).toPoint(), b = cv->pageToView(pic->rect.center() + by).toPoint();
            QTest::mousePress(cv->viewport(), Qt::LeftButton, Qt::ControlModifier, a);
            for (int k = 1; k <= 4; ++k) {
                const QPoint at = a + (b - a) * k / 4;
                QMouseEvent mv(QEvent::MouseMove, QPointF(at), cv->viewport()->mapToGlobal(QPointF(at)), Qt::NoButton, Qt::LeftButton, Qt::ControlModifier);
                QApplication::sendEvent(cv->viewport(), &mv);
            }
            QTest::mouseRelease(cv->viewport(), Qt::LeftButton, Qt::ControlModifier, b);
        };
        const QString firstId = chartsOn(*ed->doc()).first()->id;
        const int steps = ed->undoStack()->count();
        QSignalSpy spy(ed, &jp::Editor::status);
        dragCopy(firstId, QPointF(40, 300));
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 2);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(toldIn(spy).size(), 0);
        QCOMPARE(editableChartsOn(*ed->doc()), 2);
        QVERIFY2(keptProblem(*ed->doc()).isEmpty(), qPrintable(keptProblem(*ed->doc())));
        jp::PictureItem *copy = jp::selectedChart(ed);
        QVERIFY(copy && copy->id != firstId);
        editTheSelectedChart(w, QStringLiteral("42"));
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *jp::selectedChart(ed)) != book);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
        // Past what the document keeps: the copy keeps its numbers, and the window says so.
        KeptLimitsLowered lowered(2);
        dragCopy(firstId, QPointF(150, 0));
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 3);
        QCOMPARE(toldIn(spy).size(), 1);
        QVERIFY(!jp::selectedChart(ed)->chartXml.contains("externalData"));
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 2);
    }

    // A block saved with Save as Building Block holds the chart's workbook; inserting it brings a chart that is edited in the grid, saved, and opened again.
    void aBuildingBlockOfAWorkbookChartKeepsItsWorkbook()
    {
        ClipboardRestored restore;
        jptest::TestModeGuard testMode;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        const QString blockPath = QDir(jp::userBlocksDir()).filePath(QStringLiteral("chart-workbook-block.json"));
        const auto removeBlock = qScopeGuard([&] { QFile::remove(blockPath); });
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart(book));
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        withDialog([&] { w.act(QStringLiteral("obj.saveBlock"))->trigger(); }, QString(), [](QDialog *dlg) {
            auto *line = dlg->findChild<QLineEdit *>();
            QVERIFY(line);
            line->setText(QStringLiteral("chart-workbook-block"));
        });
        QVERIFY(QFileInfo::exists(blockPath));
        QVERIFY(QJsonDocument::fromJson(jp::Editor::readBlockFile(blockPath)).object().contains(QStringLiteral("charts")));
        jp::MainWindow into;
        into.editor()->setCurrentPage(0);
        const int steps = into.editor()->undoStack()->count();
        QCOMPARE(into.editor()->insertBlockFile(blockPath, QStringLiteral("Insert Building Block")).size(), 1);
        QCOMPARE(into.editor()->undoStack()->count(), steps + 1);
        const jp::Document &d = *into.editor()->doc();
        QCOMPARE(editableChartsOn(d), 1);
        QCOMPARE(jp::chartWorkbookOf(d, *chartsOn(d).first()), book);
        editTheSelectedChart(into, QStringLiteral("42"));
        QVERIFY(jp::chartWorkbookOf(d, *chartsOn(d).first()) != book);
        const QString path = dir.filePath(QStringLiteral("block.jpub"));
        QVERIFY(into.saveTo(path));
        jp::MainWindow back;
        QVERIFY(back.openFile(path));
        QCOMPARE(editableChartsOn(*back.editor()->doc()), 1);
        QVERIFY2(keptProblem(*back.editor()->doc()).isEmpty(), qPrintable(keptProblem(*back.editor()->doc())));
        // The block saved from a chart is the first one's: its workbook is as it was.
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
    }

    // Change Template: a chart that has no place in the new design goes to Extra Content, which keeps no workbook: it keeps its numbers, and the person is told.
    void changeTemplateTellsWhenAChartLeavesItsWorkbookBehind()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        jp::ChangeReport report;
        auto made = jp::applyDesign(*ed->doc(), jp::Document::blank(QSizeF(612, 792)), &report);
        QCOMPARE(report.chartsLeftWorkbook, 1);
        QCOMPARE(int(made->extra.size()), 1);
        QVERIFY(!static_cast<jp::PictureItem *>(made->extra.front().get())->chartXml.contains("externalData"));
        QVERIFY(jp::chartInfoOfPicture(*made, *static_cast<jp::PictureItem *>(made->extra.front().get())).valid);
        w.changeTemplate(jp::Document::blank(QSizeF(612, 792)), false);
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("workbook")), qPrintable(w.statusBar()->currentMessage()));
        QVERIFY2(keptProblem(*ed->doc()).isEmpty(), qPrintable(keptProblem(*ed->doc())));
    }

    // Copied in a window that is then closed, a chart is pasted with its workbook into another (the clipboard holds what it needs).
    void aWorkbookChartCopiedFromAWindowThatIsClosedIsPasted()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = jp::testing::salesBook();
        {
            auto from = std::make_unique<jp::MainWindow>();
            from->editor()->setDocument(publicationWithWorkbookChart(book));
            from->editor()->setCurrentPage(0);
            from->editor()->select(chartsOn(*from->editor()->doc()).first()->id);
            from->editor()->copy();
        }
        jp::MainWindow into;
        into.editor()->paste();
        const jp::Document &d = *into.editor()->doc();
        QCOMPARE(editableChartsOn(d), 1);
        QCOMPARE(jp::chartWorkbookOf(d, *chartsOn(d).first()), book);
        editTheSelectedChart(into, QStringLiteral("42"));
        const QString path = dir.filePath(QStringLiteral("closed.jpub"));
        QVERIFY(into.saveTo(path));
        jp::MainWindow back;
        QVERIFY(back.openFile(path));
        QCOMPARE(editableChartsOn(*back.editor()->doc()), 1);
        QVERIFY(jp::chartWorkbookOf(*back.editor()->doc(), *chartsOn(*back.editor()->doc()).first()) != book);
        QVERIFY2(keptProblem(*back.editor()->doc()).isEmpty(), qPrintable(keptProblem(*back.editor()->doc())));
    }

    // Every part a chart keeps counts toward the document's total, whether it has a workbook or not: a chart that keeps only a drawing, duplicated, is held to the total, and a hostile clipboard
    // pasted again and again keeps no more than the total.
    void everyKeptPartOfEveryChartCountsTowardTheTotal()
    {
        ClipboardRestored restore;
        const int part = 20000;
        qint64 one = 0;
        {
            auto d = publicationWithAChartKeepingAPart(part);
            one = jp::keptWorkbooksIn(*d).bytes;
            QVERIFY(one >= part && jp::keptWorkbooksIn(*d).workbooks == 0);
        }
        KeptLimitsLowered lowered(0, one * 3 + one / 2);
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithAChartKeepingAPart(part));
        ed->setCurrentPage(0);
        const QString first = chartsOn(*ed->doc()).first()->id;
        QSignalSpy spy(ed, &jp::Editor::status);
        for (int i = 0; i < 6; ++i) {
            ed->select(first);
            ed->duplicateSelection();
        }
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 7);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 3);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).bytes, one * 3);
        QVERIFY(!spy.isEmpty());
        // A clipboard of such a chart, pasted six times.
        ed->select(first);
        ed->copy();
        for (int i = 0; i < 6; ++i) ed->paste();
        QVERIFY(jp::keptWorkbooksIn(*ed->doc()).bytes <= one * 3 + one / 2);
        QCOMPARE(int(keptEntries(*ed->doc()).size()), 3);
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 13);
    }

    // The most parts one chart keeps (kMostKeptChartParts) holds at paste and at open: a chart with that many keeps them, one with one more keeps none of them and is told.
    void theMostPartsAChartKeepsHoldsAtPasteAndAtOpen()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KeptLimitsLowered lowered(0, 0, 4);   // (the chart, its workbook, and two more)
        auto withExtraParts = [](int extras) {
            auto d = publicationWithWorkbookChart();
            QJsonArray charts = keptEntries(*d);
            QJsonObject e = charts.first().toObject();
            QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
            for (int i = 0; i < extras; ++i) parts[QStringLiteral("/ppt/charts/extra%1.xml").arg(i)] = QJsonObject{{"type", "x"}, {"data", ""}, {"rels", QJsonArray()}};
            e[QStringLiteral("parts")] = parts;
            charts[0] = e;
            d->pages[0]->props[QStringLiteral("charts")] = charts;
            return d;
        };
        for (int extras : {2, 3}) {
            const bool fits = extras == 2;
            // At open.
            const QString path = dir.filePath(QStringLiteral("parts%1.jpub").arg(extras));
            QString err;
            QVERIFY2(jp::savePublication(*withExtraParts(extras), path, QImage(), &err), qPrintable(err));
            {
                jp::MainWindow w;
                QStringList told;
                w.setNotifier([&](const QString &, const QString &text) { told << text; });
                QVERIFY(w.openFile(path));
                QCOMPARE(w.editor()->doc()->chartWorkbooksNotKept, fits ? 0 : 1);
                QCOMPARE(editableChartsAll(*w.editor()->doc()), fits ? 1 : 0);
                QCOMPARE(told.size(), fits ? 0 : 1);
                QCOMPARE(int(keptEntries(*w.editor()->doc(), w.editor()->currentPage()).size()), fits ? 1 : 0);
            }
            // At paste.
            jp::MainWindow src;
            src.editor()->setDocument(withExtraParts(extras));
            src.editor()->setCurrentPage(0);
            src.editor()->select(chartsOn(*src.editor()->doc()).first()->id);
            src.editor()->copy();
            jp::MainWindow into;
            QSignalSpy spy(into.editor(), &jp::Editor::status);
            into.editor()->paste();
            QCOMPARE(editableChartsAll(*into.editor()->doc()), fits ? 1 : 0);
            QCOMPARE(toldIn(spy).size(), fits ? 0 : 1);
            QCOMPARE(int(chartsOn(*into.editor()->doc()).size()), 1);
            QVERIFY(fits || !jp::selectedChart(into.editor())->chartXml.contains("externalData"));
        }
    }

    // What a copy carries is at most half of what a document keeps: a chart whose kept parts come to exactly that is copied with them, and one byte more is copied without (and pasted told).
    void aCopyCarriesNoMoreThanHalfWhatADocumentKeeps()
    {
        ClipboardRestored restore;
        const qint64 one = jp::keptWorkbooksIn(*publicationWithWorkbookChart()).bytes;
        QVERIFY(one > 0);
        for (const bool exactly : {true, false}) {
            KeptLimitsLowered lowered(0, exactly ? one * 2 : one * 2 - 2);
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            ed->setDocument(publicationWithWorkbookChart());
            ed->setCurrentPage(0);
            ed->select(chartsOn(*ed->doc()).first()->id);
            ed->copy();
            const QJsonObject block = QJsonDocument::fromJson(QGuiApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-jeffpub-items"))).object();
            QCOMPARE(block.contains(QStringLiteral("charts")), exactly);
            QSignalSpy spy(ed, &jp::Editor::status);
            ed->paste();
            QCOMPARE(editableChartsOn(*ed->doc()), exactly ? 2 : 1);
            QCOMPARE(toldIn(spy).size(), exactly ? 0 : 1);
        }
    }

    // A chart whose workbook has no usable name or is no package keeps its numbers and names no workbook, at paste and at open, and the person is told; Edit Data is the grid of numbers, not of the workbook.
    void aWorkbookWithNoNameOrNoPackageIsNoWorkbookAtPasteAndAtOpen()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString sheet = QStringLiteral("/ppt/embeddings/Sheet1.xlsx");
        // A package whose directory says its parts inflate to far more than a chart's workbook may (a bomb); the reader refuses it from the directory.
        QByteArray bomb = jp::testing::salesBook();
        for (qsizetype at = bomb.indexOf("PK\x01\x02"); at >= 0 && at + 28 <= bomb.size(); at = bomb.indexOf("PK\x01\x02", at + 4)) {
            bomb[at + 24] = 0;
            bomb[at + 25] = 0;
            bomb[at + 26] = 0;
            bomb[at + 27] = 0x40;
        }
        {
            jp::office::Package fine, refused;
            QVERIFY(fine.readLazy(jp::testing::salesBook(), nullptr, jp::office::sheet::kMostEmbeddedInflatedBytes));
            QVERIFY(!refused.readLazy(bomb, nullptr, jp::office::sheet::kMostEmbeddedInflatedBytes));
        }
        struct Case {
            const char *what;
            std::function<void(QJsonObject *parts, QJsonObject *main)> edit;
        };
        auto setBook = [&](QJsonObject *parts, const QByteArray &bytes) {
            QJsonObject b = parts->value(sheet).toObject();
            b[QStringLiteral("data")] = QString::fromLatin1(bytes.toBase64());
            b[QStringLiteral("sha")] = QString();
            (*parts)[sheet] = b;
        };
        const QVector<Case> cases = {
            {"an empty name", [&](QJsonObject *parts, QJsonObject *main) {
                 const QJsonObject b = parts->value(sheet).toObject();
                 parts->remove(sheet);
                 (*parts)[QString()] = b;
                 QJsonArray rels = main->value(QStringLiteral("rels")).toArray();
                 QJsonObject r = rels[0].toObject();
                 r[QStringLiteral("target")] = QString();
                 rels[0] = r;
                 (*main)[QStringLiteral("rels")] = rels;
             }},
            {"not a package", [&](QJsonObject *parts, QJsonObject *) { setBook(parts, QByteArray("this is not a package")); }},
            {"a package that inflates too far", [&](QJsonObject *parts, QJsonObject *) { setBook(parts, bomb); }},
        };
        auto fixture = [&](const Case &c) {
            auto d = publicationWithWorkbookChart();
            QJsonArray charts = keptEntries(*d);
            QJsonObject e = charts.first().toObject();
            QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
            QJsonObject main = parts.value(e.value(QStringLiteral("main")).toString()).toObject();
            c.edit(&parts, &main);
            parts[e.value(QStringLiteral("main")).toString()] = main;
            e[QStringLiteral("parts")] = parts;
            charts[0] = e;
            d->pages[0]->props[QStringLiteral("charts")] = charts;
            return d;
        };
        for (const Case &c : cases) {
            // At paste.
            {
                jp::MainWindow src;
                src.editor()->setDocument(fixture(c));
                src.editor()->setCurrentPage(0);
                src.editor()->select(chartsOn(*src.editor()->doc()).first()->id);
                src.editor()->copy();
                jp::MainWindow into;
                QSignalSpy spy(into.editor(), &jp::Editor::status);
                into.editor()->paste();
                const jp::Document &d = *into.editor()->doc();
                QCOMPARE(int(chartsOn(d).size()), 1);
                jp::PictureItem *pasted = chartsOn(d).first();
                QVERIFY2(!pasted->chartXml.contains("externalData"), c.what);
                QVERIFY2(jp::chartInfoOfPicture(d, *pasted).valid && !jp::chartInfoOfPicture(d, *pasted).dataEditable, c.what);
                QCOMPARE(toldIn(spy).size(), 1);
                for (const QJsonValue &v : keptEntries(d)) QVERIFY2(workbookNameOfEntry(v.toObject()).isEmpty(), c.what);
                QVERIFY2(keptProblem(d).isEmpty(), qPrintable(keptProblem(d)));
            }
            // At open.
            const QString path = dir.filePath(QStringLiteral("odd.jpub"));
            QString err;
            QVERIFY2(jp::savePublication(*fixture(c), path, QImage(), &err), qPrintable(err));
            jp::MainWindow w;
            QStringList told;
            w.setNotifier([&](const QString &, const QString &text) { told << text; });
            QVERIFY(w.openFile(path));
            const jp::Document &d = *w.editor()->doc();
            QCOMPARE(d.chartWorkbooksNotKept, 1);
            QCOMPARE(told.size(), 1);
            QVERIFY2(!chartsOn(d).first()->chartXml.contains("externalData"), c.what);
            QVERIFY2(!jp::chartInfoOfPicture(d, *chartsOn(d).first()).dataEditable, c.what);
            QVERIFY2(keptProblem(d).isEmpty(), qPrintable(keptProblem(d)));
        }
    }

    // A copy does work in proportion to what it copies, not to the document: the sizes of the parts are known (each part carries its own), so duplicating one chart of a document that keeps many
    // workbooks turns no part to text, and pasting one does the same work whatever else the document holds.
    void aCopyDoesWorkInProportionToWhatItCopies()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // A package of about 200 KB that does not compress (a workbook the size of a real one, but made of noise).
        QByteArray noise(200000, 0);
        quint32 seed = 12345;
        for (char &c : noise) {
            seed = seed * 1664525u + 1013904223u;
            c = char(seed >> 24);
        }
        jp::office::PackageWriter pw;
        pw.addPart(QStringLiteral("/xl/noise.bin"), noise, QStringLiteral("application/octet-stream"));
        pw.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/xl/noise.bin"));
        const QByteArray big = pw.finish();
        QVERIFY(big.size() > 150000);
        auto converted = [&](int charts) {
            const QString path = dir.filePath(QStringLiteral("many%1.jpub").arg(charts));
            QString err;
            if (!jp::savePublication(*publicationWithWorkbookCharts(charts, big), path, QImage(), &err)) return qint64(-1);
            jp::MainWindow w;
            if (!w.openFile(path)) return qint64(-1);
            jp::Editor *ed = w.editor();
            if (jp::keptWorkbooksIn(*ed->doc()).workbooks != charts) return qint64(-2);
            ed->select(chartsOn(*ed->doc()).first()->id);
            const qint64 before = jp::keptBytesConvertedForTest();
            ed->duplicateSelection();
            const qint64 duplicate = jp::keptBytesConvertedForTest() - before;
            if (duplicate != 0) return qint64(-4);
            ed->select(chartsOn(*ed->doc()).first()->id);
            ed->copy();
            const qint64 beforePaste = jp::keptBytesConvertedForTest();
            ed->paste();
            if (jp::keptWorkbooksIn(*ed->doc()).workbooks != charts + 2) return qint64(-3);
            return jp::keptBytesConvertedForTest() - beforePaste;
        };
        const qint64 one = converted(1), four = converted(4);
        QVERIFY2(one > 0, qPrintable(QString::number(one)));
        QCOMPARE(four, one);
        // (the paste turned its own parts to text, a few times over: not those of the other three)
        QVERIFY2(one < 8 * big.size() * 4 / 3, qPrintable(QString::number(one)));
    }

    // The limits are the stated numbers: 300 workbooks (the most charts a file holds), 64 MB of kept parts in all, 32 parts a chart, 16 MB a workbook, and half of the total a copy carries; and a workbook of 16 MB and a byte
    // is refused (this is the one test of the real values: the others lower them).
    void theLimitsAreTheStatedNumbers()
    {
        ClipboardRestored restore;
        const jp::KeptChartLimits l = jp::keptChartLimits();
        QCOMPARE(l.workbooks, 300);
        QCOMPARE(l.workbooks, jp::office::sheet::kMostChartsInFile);
        QCOMPARE(l.bytes, qint64(64) << 20);
        QCOMPARE(l.parts, 32);
        QCOMPARE(l.workbook, qint64(16) << 20);
        QCOMPARE(l.copied, qint64(32) << 20);
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        ed->setDocument(publicationWithWorkbookChart());
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        ed->copy();
        QJsonObject block = QJsonDocument::fromJson(QGuiApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-jeffpub-items"))).object();
        QJsonArray charts = block.value(QStringLiteral("charts")).toArray();
        QJsonObject e = charts.first().toObject();
        QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
        const QString sheet = QStringLiteral("/ppt/embeddings/Sheet1.xlsx");
        QJsonObject book = parts.value(sheet).toObject();
        book[QStringLiteral("data")] = QString(jp::office::sheet::kMostEmbeddedWorkbookBytes / 3 * 4 + 8, QLatin1Char('A'));
        parts[sheet] = book;
        e[QStringLiteral("parts")] = parts;
        charts[0] = e;
        block[QStringLiteral("charts")] = charts;
        auto *md = new QMimeData;
        md->setData(QStringLiteral("application/x-jeffpub-items"), QJsonDocument(block).toJson(QJsonDocument::Compact));
        QGuiApplication::clipboard()->setMimeData(md);
        QSignalSpy spy(ed, &jp::Editor::status);
        ed->paste();
        QCOMPARE(toldIn(spy).size(), 1);
        QVERIFY(!jp::selectedChart(ed)->chartXml.contains("externalData"));
    }

    // A .pub keeps a picture of a chart that has a workbook, and the message after the save says so, as it does for one that has not.
    void pubSavesAPictureOfAWorkbookChartAndNamesIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = publicationWithWorkbookChart();
        QString err;
        const QString path = dir.filePath(QStringLiteral("book.pub"));
        QVERIFY(jp::exportPublisher(*d, path, &err));
        QVERIFY2(err.contains(QStringLiteral("chart")) && err.contains(QStringLiteral("saved as pictures")), qPrintable(err));
        auto back = jp::importPublisherFile(path, &err);
        QVERIFY(back);
        QVERIFY(chartsOn(*back).isEmpty());
        QVERIFY(back->pages[0]->props.value(QStringLiteral("charts")).toArray().isEmpty());
    }

    // A picture of the grid over a chart that reads a workbook (only with JO_SHOT_DIR set).
    void shotOfTheGridOfAWorkbookChart()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("no JO_SHOT_DIR");
        jp::applyUiTheme(1);
        jp::MainWindow w;
        w.resize(1100, 800);
        w.show();
        w.editor()->setDocument(publicationWithWorkbookChart());
        w.editor()->setCurrentPage(0);
        w.editor()->select(chartsOn(*w.editor()->doc()).first()->id);
        w.chartActions()->refresh();
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Chart Format")));
        QApplication::processEvents();
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            QCOMPARE(jp::testing::SheetCells(d).rows(), 4);
            QCOMPARE(jp::testing::SheetCells(d).text(2, 0), QStringLiteral("Q2"));
            shotOf(d, QStringLiteral("pub-workbook-grid"));
            shotOf(&w, QStringLiteral("pub-workbook-grid-window"));
        }, false);
    }

    // The Chart Design commands (shared with JeffDeck): each entry of Chart Parts, Layouts, Colors, and Looks changes the chart as one step, and the buttons beside the chart show.
    void chartPartsColorsAndLooksAreOneStepEach()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        w.resize(1280, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(jp::selectedChart(ed));
        jp::ChartActions *actions = w.chartActions();
        QTRY_VERIFY(actions->buttons() && actions->buttons()->elements()->isVisible());
        QMenu *menu = actions->buttons()->elements()->menu();
        QVERIFY(menu);
        auto chart = [&] {
            jp::office::Chart c;
            [&] { QVERIFY(jp::readChartOf(*ed->doc(), *jp::selectedChart(ed), &c)); }();
            return c;
        };
        const int steps = ed->undoStack()->count();
        const QByteArray first = jp::selectedChart(ed)->chartXml;
        QVERIFY(fireChartMenu(menu, QStringLiteral("errorBarsMenu.Fixed Value (1)")));
        QCOMPARE(jp::office::sheet::errorBarsKind(chart()), QStringLiteral("fixedVal"));
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QVERIFY(fireChartMenu(menu, QStringLiteral("trendlineMenu.Linear")));
        QCOMPARE(jp::office::sheet::elementsOf(chart()).trendline, QStringLiteral("linear"));
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        std::unique_ptr<QMenu> layouts(actions->layoutsMenu(nullptr)), colors(actions->colorsMenu(nullptr)), looks(actions->looksMenu(nullptr));
        QVERIFY(layouts->actions().size() >= 2 && colors->actions().size() >= 2 && looks->actions().size() >= 2);
        QByteArray before = jp::selectedChart(ed)->chartXml;
        for (QMenu *m : {colors.get(), looks.get(), layouts.get()}) {
            m->actions().last()->trigger();
            QVERIFY(jp::selectedChart(ed)->chartXml != before);
            before = jp::selectedChart(ed)->chartXml;
        }
        QCOMPARE(ed->undoStack()->count(), steps + 5);
        for (int i = 0; i < 5; ++i) ed->undo();
        QCOMPARE(jp::selectedChart(ed)->chartXml, first);
        for (int i = 0; i < 2; ++i) ed->redo();
        QCOMPARE(jp::office::sheet::elementsOf(chart()).trendline, QStringLiteral("linear"));
        // Format Chart Part: the look of the chart area and of one series, as one step.
        const int formatSteps = ed->undoStack()->index();
        withDialog([&] { w.act(QStringLiteral("chartdesign.formatPart"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
            dialog->choosePart(2);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
        });
        QCOMPARE(ed->undoStack()->index(), formatSteps + 1);
        QCOMPARE(jp::office::sheet::partLookOf(chart(), jp::office::sheet::ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QCOMPARE(jp::office::sheet::partLookOf(chart(), jp::office::sheet::ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        ed->undo();
        QVERIFY(jp::office::sheet::partLookOf(chart(), jp::office::sheet::ChartPart::Area).fill.name() != QStringLiteral("#fff0c0"));
        // The ribbon shows them on the Chart Format tab.
        QVERIFY(w.ribbon()->tab(QStringLiteral("Chart Format")));
        // .jpub keeps what was added; .pub keeps a picture.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString err;
        const QString path = dir.filePath(QStringLiteral("design.jpub"));
        QVERIFY2(jp::savePublication(*ed->doc(), path, QImage(), &err), qPrintable(err));
        auto back = jp::loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(chartsOn(*back).size()), 1);
        jp::office::Chart again;
        QVERIFY(jp::readChartOf(*back, *chartsOn(*back).first(), &again));
        QCOMPARE(jp::office::sheet::errorBarsKind(again), QStringLiteral("fixedVal"));
        QCOMPARE(jp::office::sheet::elementsOf(again).trendline, QStringLiteral("linear"));
        QVERIFY(jp::exportPublisher(*ed->doc(), dir.filePath(QStringLiteral("design.pub")), &err));
        if (!qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) {
            jp::applyUiTheme(1);
            w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Chart Format")));
            QApplication::processEvents();
            shotOf(&w, QStringLiteral("pub-chart-design"));
            withDialog([&] { w.act(QStringLiteral("chartdesign.formatPart"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) { shotOf(d, QStringLiteral("pub-format-chart-part")); }, false);
        }
    }

    // Current Selection lists the chart's parts, Format Selection opens the format pane at the one chosen, and Reset to Match Style takes away what was set on it as one step (none when the part
    // already matches); the saved .jpub, opened again in a window, keeps what the reset left and what it did not touch.
    void currentSelectionAndResetToMatchStyle()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Chart Format")));
        QComboBox *box = chartPartBoxOn(w.ribbon()->tab(QStringLiteral("Chart Format")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 4);
        QCOMPARE(box->itemText(0), QStringLiteral("Chart Area"));
        QVERIFY(tabHasButtonFor(w.ribbon()->tab(QStringLiteral("Chart Format")), w.act(QStringLiteral("chartdesign.resetStyle"))));
        QVERIFY(tabHasButtonFor(w.ribbon()->tab(QStringLiteral("Chart Format")), w.act(QStringLiteral("chartdesign.formatSelection"))));
        jp::office::Chart c;
        QVERIFY(jp::readChartOf(*ed->doc(), *jp::selectedChart(ed), &c));
        const QColor style = jp::office::chartStyleSeriesColor(c, 1, 2);
        pickChartPart(box, 3);
        withDialog([&] { w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 3);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(3);
            dialog->choosePart(0);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
        });
        auto look = [&](jp::office::sheet::ChartPart part, int series) {
            jp::office::Chart now;
            if (!jp::readChartOf(*ed->doc(), *jp::selectedChart(ed), &now)) qFatal("no chart");
            return jp::office::sheet::partLookOf(now, part, series);
        };
        QCOMPARE(look(jp::office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        const int steps = ed->undoStack()->index();
        w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QCOMPARE(look(jp::office::sheet::ChartPart::Series, 1).fill, style);
        // (the color a chart of this program's own format gives back is the palette's, and a color)
        QVERIFY(style.isValid() && !c.styleBase.isValid() && !c.palette.isEmpty());
        QCOMPARE(style.name(), c.palette[1 % c.palette.size()].name());
        QVERIFY(!look(jp::office::sheet::ChartPart::Series, 1).line.set);
        QCOMPARE(look(jp::office::sheet::ChartPart::Area, 0).fill.name(), QStringLiteral("#fff0c0"));
        ed->undo();
        QCOMPARE(look(jp::office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        ed->redo();
        // a part that already matches its style is no step
        pickChartPart(box, 1);
        w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        // saved through the window and opened again in another
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("c.jpub"));
        QVERIFY(w.saveTo(path));
        jp::MainWindow second;
        QVERIFY(second.openFile(path));
        jp::Editor *again = second.editor();
        QVERIFY(!chartsOn(*again->doc(), again->currentPage()).isEmpty());
        again->select(chartsOn(*again->doc(), again->currentPage()).first()->id);
        jp::office::Chart back;
        QVERIFY(jp::readChartOf(*again->doc(), *jp::selectedChart(again), &back));
        QCOMPARE(jp::office::sheet::partLookOf(back, jp::office::sheet::ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QVERIFY(jp::office::sheet::partLookOf(back, jp::office::sheet::ChartPart::Series, 1).fill.name() != QStringLiteral("#204060"));
        QVERIFY(!jp::office::sheet::partLookOf(back, jp::office::sheet::ChartPart::Series, 1).line.set);
        second.ribbon()->showTab(second.ribbon()->tab(QStringLiteral("Chart Format")));
        QTRY_COMPARE(chartPartBoxOn(second.ribbon()->tab(QStringLiteral("Chart Format")))->count(), 4);
        ed->clearSelection();
        QTRY_COMPARE(box->count(), 0);
    }

    void jpubKeepsTheChart()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = publicationWithChart();
        const QByteArray part = chartsOn(*d).first()->chartXml;
        QString err;
        const QString path = dir.filePath(QStringLiteral("chart.jpub"));
        QVERIFY2(jp::savePublication(*d, path, QImage(), &err), qPrintable(err));
        auto back = jp::loadPublication(path, &err);
        QVERIFY2(back, qPrintable(err));
        const auto charts = chartsOn(*back);
        QCOMPARE(int(charts.size()), 1);
        QCOMPARE(charts[0]->chartXml, part);
        QCOMPARE(charts[0]->rect, QRectF(72, 72, 360, 216));
        QVERIFY(!charts[0]->imageId.isEmpty());
        const auto info = jp::chartInfoOfPicture(*back, *charts[0]);
        QVERIFY(info.valid);
        QCOMPARE(info.form, jp::office::sheet::ChartForm::BarStacked);
        QCOMPARE(info.data.categories, jp::office::sheet::sampleChartData().categories);
        QCOMPARE(info.data.seriesNames, jp::office::sheet::sampleChartData().seriesNames);
        QCOMPARE(info.data.values, jp::office::sheet::sampleChartData().values);
        QVERIFY(jp::changeChartOf(*back, *charts[0], [](jp::office::Chart &c) { return jp::office::sheet::chartSetTitle(c, true, QStringLiteral("Totals")); }));
        QCOMPARE(jp::chartInfoOfPicture(*back, *charts[0]).title, QStringLiteral("Totals"));
        // A file holds only so many charts as charts: the rest stay the pictures they were drawn as.
        for (int i = 0; i < jp::office::sheet::kMostChartsInFile; ++i) back->pages[0]->items.push_back(jp::makeChartObject(*back, jp::office::sheet::ChartForm::Pie, jp::office::sheet::sampleChartData(), QRectF(10, 10, 100, 60)));
        auto copy = jp::Document::blank(QSizeF(612, 792));
        copy->fromJson(back->toJson());
        QCOMPARE(int(chartsOn(*copy).size()), jp::office::sheet::kMostChartsInFile);
        QCOMPARE(int(copy->pages[0]->items.size()), jp::office::sheet::kMostChartsInFile + 1);
        QCOMPARE(copy->chartsKeptAsPictures, 1);
        // Opened as a file, it says so, and Insert > Chart stops at the limit with a message.
        const QString many = dir.filePath(QStringLiteral("many.jpub"));
        QVERIFY2(jp::savePublication(*back, many, QImage(), &err), qPrintable(err));
        jp::MainWindow w;
        QVERIFY(w.openFile(many));
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("kept as pictures only")), qPrintable(w.statusBar()->currentMessage()));
        QSignalSpy said(w.editor(), &jp::Editor::status);
        QVERIFY(jp::insertChart(w.editor(), jp::office::sheet::ChartForm::Column).isEmpty());
        QCOMPARE(said.size(), 1);
    }

    // A chart made with Insert > Chart has a workbook behind it, kept on its page, and its numbers are cells of it. Editing the numbers in the grid, changing its kind, and adding a series are
    // one step each that takes the workbook along; the workbook and the chart part are kept by a .jpub; a chart read from an older file gains its workbook only when it is edited.
    void aChartMadeHereHasAWorkbookThatIsKeptInStepAndInAJpub()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        using namespace jp::office::sheet;
        const QString first = dir.filePath(QStringLiteral("own.jpub")), second = dir.filePath(QStringLiteral("own2.jpub"));
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            w.act(QStringLiteral("insert.chart.column"))->trigger();
            jp::PictureItem *pic = jp::selectedChart(ed);
            QVERIFY(pic);
            QVERIFY(pic->chartXml.contains("<c:externalData"));
            QVERIFY(!pic->chartXml.contains("c:numLit"));
            const QByteArray book = jp::chartWorkbookOf(*ed->doc(), *pic);
            QVERIFY(book.startsWith("PK"));
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
            // told to be its own: the grid edits it as the chart's own numbers, and Undo takes the workbook along
            QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *pic));
            QVERIFY(jp::selectedChartInfo(ed).dataEditable);
            QVERIFY(!jp::selectedChartInfo(ed).dataFromWorkbook);
            w.chartActions()->refresh();
            const int steps = ed->undoStack()->count();
            const qint64 made = jp::office::sheet::chartBooksMadeForTest();
            // (a change of the chart's own numbers, as Select Data and the chart's own commands make: Edit Data opens the workbook's sheet, tested on its own)
            QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Edit Data"), [](jp::office::Chart &c) {
                c.plots[0].series[0].values[0] = 42;
                return true;
            }));
            QCOMPARE(ed->undoStack()->count(), steps + 1);
            QCOMPARE(jp::office::sheet::chartBooksMadeForTest() - made, qint64(1));   // (the edit's workbook: the check that it is ours is known from making it)
            pic = jp::selectedChart(ed);
            QVERIFY(jp::chartWorkbookOf(*ed->doc(), *pic) != book);
            jp::office::Chart chart;
            QVERIFY(jp::readChartOf(*ed->doc(), *pic, &chart));
            QCOMPARE(chart.plots[0].series[0].values[0], 42.0);
            QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *pic));
            ed->undo();
            pic = jp::selectedChart(ed);
            QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *pic), book);
            ed->redo();
            pic = jp::selectedChart(ed);
            // a new kind, and a series added in the grid's selection of data: still one workbook, still ours
            w.act(QStringLiteral("chart.type.pie"))->trigger();
            pic = jp::selectedChart(ed);
            QCOMPARE(jp::selectedChartInfo(ed).form, ChartForm::Pie);
            QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *pic));
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
            QVERIFY(w.saveTo(first));
            if (const QString out = qEnvironmentVariable("JO_CHART_SAMPLES"); !out.isEmpty()) QVERIFY(QFile::copy(first, out + QStringLiteral("/pub-chart.jpub")) || QFile::exists(out + QStringLiteral("/pub-chart.jpub")));
        }
        QByteArray part, book;
        {
            jp::MainWindow w;
            QVERIFY(w.openFile(first));
            const jp::Document &d = *w.editor()->doc();
            jp::PictureItem *pic = chartsOn(d).first();
            part = pic->chartXml;
            book = jp::chartWorkbookOf(d, *pic);
            QVERIFY(book.startsWith("PK"));
            QVERIFY(jp::chartHasOwnWorkbook(d, *pic));
            QCOMPARE(jp::chartInfoOfPicture(d, *pic).form, ChartForm::Pie);
            // opening and saving changes nothing in the chart or its workbook, and makes no workbook
            const qint64 made = jp::office::sheet::chartBooksMadeForTest();
            QVERIFY(w.saveTo(second));
            QCOMPARE(jp::office::sheet::chartBooksMadeForTest(), made);
        }
        jp::MainWindow w;
        QVERIFY(w.openFile(second));
        const jp::Document &d = *w.editor()->doc();
        QCOMPARE(chartsOn(d).first()->chartXml, part);
        QCOMPARE(jp::chartWorkbookOf(d, *chartsOn(d).first()), book);
    }

    // A chart an older file holds with literal numbers and no workbook stays so through opening and saving, and gains its workbook the first time it is edited.
    void aChartWithLiteralNumbersGainsAWorkbookOnlyWhenEdited()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = dir.filePath(QStringLiteral("old.jpub")), second = dir.filePath(QStringLiteral("old2.jpub"));
        QByteArray part;
        {
            jp::MainWindow w;
            w.editor()->setDocument(publicationWithChart());
            part = chartsOn(*w.editor()->doc()).first()->chartXml;
            QVERIFY(!part.contains("externalData"));
            QVERIFY(w.saveTo(first));
        }
        jp::MainWindow w;
        QVERIFY(w.openFile(first));
        jp::Editor *ed = w.editor();
        const qint64 made = jp::office::sheet::chartBooksMadeForTest();
        QVERIFY(w.saveTo(second));
        jp::PictureItem *pic = chartsOn(*ed->doc()).first();
        QCOMPARE(pic->chartXml, part);
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *pic).isEmpty());
        QCOMPARE(jp::office::sheet::chartBooksMadeForTest(), made);
        ed->select(pic->id);
        QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Chart Title"), [](jp::office::Chart &c) { return jp::office::sheet::chartSetTitle(c, true, QStringLiteral("Totals")); }));
        pic = chartsOn(*ed->doc()).first();
        QVERIFY(pic->chartXml.contains("<c:externalData"));
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *pic).startsWith("PK"));
        QCOMPARE(jp::office::sheet::chartBooksMadeForTest(), made + 1);
        ed->undo();
        pic = chartsOn(*ed->doc()).first();
        QCOMPARE(pic->chartXml, part);
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *pic).isEmpty());
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 0);
    }

    // A document holds only so many workbooks: a chart made past that holds its numbers itself, as it did.
    void aChartMadePastTheWorkbookLimitHoldsItsNumbersItself()
    {
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        jp::setKeptChartLimitsForTest(1);
        const auto restore = qScopeGuard([] { jp::setKeptChartLimitsForTest(); });
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *jp::selectedChart(ed)));
        w.act(QStringLiteral("insert.chart.line"))->trigger();
        jp::PictureItem *second = jp::selectedChart(ed);
        QVERIFY(second);
        QVERIFY(!second->chartXml.contains("externalData"));
        QVERIFY(jp::selectedChartInfo(ed).dataEditable);
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
    }

    // A document of a hundred charts made here: asking of each whether it is ours (select it, refresh the commands, read what it says) makes one workbook for each the first time, none the second time
    // through (the answer is kept by content, and the lists hold as many as a file has charts), and an edit of one makes the one workbook its own change needs, which selecting afterwards does not make again.
    void aHundredMadeChartsAreAskedAboutOnceAndAnEditMakesOneWorkbook()
    {
        using namespace jp::office::sheet;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("hundred.jpub"));
        {
            jp::MainWindow w;
            jp::Editor *ed = w.editor();
            for (int i = 0; i < 100; ++i) {
                QVERIFY(!jp::insertChart(ed, ChartForm::Column).isEmpty());
                ChartData data = jp::selectedChartInfo(ed).data;
                data.values[0][0] = 1000 + i;
                QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](jp::office::Chart &c) { return chartSetData(c, data, jp::office::defaultTheme()); }));
            }
            QCOMPARE(int(chartsOn(*ed->doc()).size()), 100);
            QVERIFY(w.saveTo(path));
        }
        setChartBookAnswersKeptForTest(0);   // (a program just started has no answers)
        forgetWhatChartsSaidForTest();
        jp::MainWindow w;
        QVERIFY(w.openFile(path));
        jp::Editor *ed = w.editor();
        QStringList ids;
        for (jp::PictureItem *c : chartsOn(*ed->doc())) ids << c->id;
        QCOMPARE(ids.size(), 100);
        auto pass = [&] {
            for (const QString &id : ids) {
                ed->select(id);
                w.chartActions()->refresh();
                QVERIFY(jp::selectedChartInfo(ed).dataEditable);
                QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *jp::selectedChart(ed)));
            }
        };
        const qint64 before = chartBooksMadeForTest();
        pass();
        QVERIFY(!QTest::currentTestFailed());
        QCOMPARE(chartBooksMadeForTest() - before, qint64(100));
        pass();
        QVERIFY(!QTest::currentTestFailed());
        QCOMPARE(chartBooksMadeForTest() - before, qint64(100));
        ed->select(ids[42]);
        QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Chart Title"), [](jp::office::Chart &c) { return chartSetTitle(c, true, QStringLiteral("Edited")); }));
        QCOMPARE(chartBooksMadeForTest() - before, qint64(101));
        pass();
        QVERIFY(!QTest::currentTestFailed());
        QCOMPARE(chartBooksMadeForTest() - before, qint64(101));
    }

    // What the charts said of themselves is held by bytes as well as by count: charts of 8 series of 60 numbers, asked about one after the other, never hold more than the limit (lowered here to
    // 20 KB), oldest out first, and the same charts with the real limit (16 MB) are all held.
    void whatChartsSaidIsHeldByBytesAsWellAsByCount()
    {
        using namespace jp::office::sheet;
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        QStringList ids;
        for (int i = 0; i < 16; ++i) {
            QVERIFY(!jp::insertChart(ed, ChartForm::Column).isEmpty());
            ChartData data;
            for (int c = 0; c < 60; ++c) data.categories << QString::number(c);
            for (int s = 0; s < 8; ++s) {
                data.seriesNames << QString::number(s);
                QVector<double> v;
                for (int c = 0; c < 60; ++c) v << i * 1000 + s * 10 + c;
                data.values << v;
            }
            QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](jp::office::Chart &c) { return chartSetData(c, data, jp::office::defaultTheme()); }));
            ids << jp::selectedChart(ed)->id;
        }
        qint64 most = 0;
        auto askAll = [&] {
            most = 0;
            for (const QString &id : ids) {
                ed->select(id);
                QVERIFY(jp::selectedChartInfo(ed).dataEditable);
                most = std::max(most, jp::chartsSaidBytesForTest());
            }
        };
        jp::forgetWhatChartsSaidForTest();
        jp::setChartsSaidBytesLimitForTest(20 * 1024);
        const auto restore = qScopeGuard([] { jp::setChartsSaidBytesLimitForTest(); jp::forgetWhatChartsSaidForTest(); });
        askAll();
        QVERIFY(!QTest::currentTestFailed());
        QVERIFY(most <= 20 * 1024);
        QVERIFY(jp::chartsSaidForTest() >= 2 && jp::chartsSaidForTest() < 16);
        QVERIFY(jp::chartsSaidBytesForTest() > 8 * 1024);
        jp::forgetWhatChartsSaidForTest();
        jp::setChartsSaidBytesLimitForTest();
        askAll();
        QVERIFY(!QTest::currentTestFailed());
        QVERIFY(most > 20 * 1024);
        QCOMPARE(jp::chartsSaidForTest(), 16);
    }

    // A chart made here that the document has no room for (a limit of workbooks) holds its numbers itself, and the person is told once with the counted sentence; the edits that follow say nothing more.
    // A chart that had a workbook and is changed so that its workbook no longer fits (past the most one may be) is told once too, and is a chart that holds its numbers from then on.
    void aMadeChartWithNoRoomForItsWorkbookIsToldOnce()
    {
        using namespace jp::office::sheet;
        jp::MainWindow w;
        jp::Editor *ed = w.editor();
        QSignalSpy said(ed, &jp::Editor::status);
        auto workbookTold = [&] {
            int n = 0;
            for (const QList<QVariant> &s : said) n += s.first().toString() == jp::Editor::workbooksLeftText(1) ? 1 : 0;
            return n;
        };
        {
            KeptLimitsLowered lowered(1);
            QVERIFY(!jp::insertChart(ed, ChartForm::Column).isEmpty());
            QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *jp::selectedChart(ed)));
            QCOMPARE(workbookTold(), 0);
            QVERIFY(!jp::insertChart(ed, ChartForm::Line).isEmpty());
            QVERIFY(!jp::selectedChart(ed)->chartXml.contains("externalData"));
            QCOMPARE(workbookTold(), 1);
            QVERIFY(jp::selectedChartInfo(ed).dataEditable);
            QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Chart Title"), [](jp::office::Chart &c) { return chartSetTitle(c, true, QStringLiteral("Again")); }));
            QCOMPARE(workbookTold(), 1);
        }
        // a workbook of 3,650 bytes fits a limit of 5,000 bytes; one of twenty-four series of thirty points does not
        said.clear();
        KeptLimitsLowered lowered(0, 0, 0, 5000);
        QVERIFY(!jp::insertChart(ed, ChartForm::Column).isEmpty());
        QVERIFY(jp::chartHasOwnWorkbook(*ed->doc(), *jp::selectedChart(ed)));
        QCOMPARE(workbookTold(), 0);
        ChartData wide = sampleChartData(ChartForm::Column);
        for (int i = 3; i < 30; ++i) wide.categories << QStringLiteral("Category %1").arg(i + 1);
        wide.values[0].resize(30, 1.5);
        wide.values[1].resize(30, 2.5);
        for (int s = 2; s < 24; ++s) {
            wide.seriesNames << QStringLiteral("Series %1").arg(s + 1);
            wide.values << wide.values[0];
        }
        QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](jp::office::Chart &c) { return chartSetData(c, wide, jp::office::defaultTheme()); }));
        QVERIFY(!jp::chartHasOwnWorkbook(*ed->doc(), *jp::selectedChart(ed)));
        QVERIFY(!jp::selectedChart(ed)->chartXml.contains("externalData"));
        QCOMPARE(workbookTold(), 1);
        QVERIFY(jp::selectedChartInfo(ed).dataEditable);
        QCOMPARE(int(jp::selectedChartInfo(ed).data.values.size()), 24);
        QVERIFY(jp::changeSelectedChart(ed, QStringLiteral("Chart Title"), [](jp::office::Chart &c) { return chartSetTitle(c, true, QStringLiteral("Wide")); }));
        QCOMPARE(workbookTold(), 1);
    }

    // Every kind of chart Insert offers, with every case of data a person can type (jp::testing::ownCaseNames: empty cells, negatives, dates, numbers and formulas as text, a line break, 600 characters,
    // control characters, duplicate and empty names, one series, 24 series of 200 points, padded words and markup), is made, saved as a .jpub, and opened again: still ours, edited in the grid with the
    // numbers typed and the words as a chart keeps them, every cell its references name equal to the numbers and words the chart stores beside them (read with the workbook reader), and a text of "=1+1" is text.
    void everyKindOfChartWithEveryCaseOfDataStaysOursThroughAJpub()
    {
        using namespace jp::office::sheet;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("kinds.jpub"));
        jp::MainWindow maker;
        int checked = 0, saves = 0;
        for (const ChartForm form : chartForms()) {
            // (every case of one kind is a chart of one document: saved and opened once for the kind)
            struct Case {
                ChartData data;
                QByteArray where;
            };
            QVector<Case> cases;
            jp::Editor *ed = maker.editor();
            ed->setDocument(jp::Document::blank(QSizeF(612, 792)));
            for (const QString &name : jp::testing::ownCaseNames()) {
                bool applies = true;
                const ChartData data = jp::testing::ownCaseData(form, name, &applies);
                if (!applies) continue;
                const QByteArray where = QStringLiteral("form %1, case %2").arg(int(form)).arg(name).toUtf8();
                QVERIFY2(!jp::insertChart(ed, form).isEmpty(), where.constData());
                if (name != QLatin1String("typical"))
                    QVERIFY2(jp::changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](jp::office::Chart &c) { return chartSetData(c, data, jp::office::defaultTheme()); }), where.constData());
                QVERIFY2(jp::chartHasOwnWorkbook(*ed->doc(), *jp::selectedChart(ed)), where.constData());
                cases.append({data, where});
            }
            QVERIFY2(maker.saveTo(path), qPrintable(path));
            ++saves;
            QString err;
            const std::unique_ptr<jp::Document> opened = jp::loadPublication(path, &err);   // (what the window's open reads the file with)
            QVERIFY2(opened, qPrintable(err));
            const jp::Document &d = *opened;
            const auto charts = chartsOn(d);
            QCOMPARE(int(charts.size()), int(cases.size()));
            for (int at = 0; at < cases.size(); ++at) {
                const ChartData &data = cases[at].data;
                const QByteArray &where = cases[at].where;
                const jp::PictureItem &pic = *charts[at];
                QVERIFY2(jp::chartHasOwnWorkbook(d, pic), where.constData());
                const ChartInfo info = jp::chartInfoOfPicture(d, pic);
                QVERIFY2(info.dataEditable && !info.dataFromWorkbook, where.constData());
                QVERIFY2(info.data.values == data.values, where.constData());
                const bool bubble = jp::testing::ownFormIsBubble(form), xy = jp::testing::ownFormIsXy(form);
                for (int i = 0; i < data.seriesNames.size(); ++i)
                    if (!bubble || i % 2 == 0) QVERIFY2(info.data.seriesNames[i] == jp::testing::ownNameKept(data.seriesNames[i], bubble ? i / 2 : i), where.constData());
                if (!xy)
                    for (int i = 0; i < data.categories.size(); ++i) QVERIFY2(info.data.categories[i] == jp::testing::ownWordKept(data.categories[i]), where.constData());
                jp::office::Chart stored;
                QVERIFY2(jp::readChartOf(d, pic, &stored), where.constData());
                const QString why = jp::testing::ownBookDisagreesWithChart(stored, jp::chartWorkbookOf(d, pic));
                QVERIFY2(why.isEmpty(), qPrintable(QString::fromUtf8(where) + QStringLiteral(": ") + why));
                ++checked;
            }
        }
        QVERIFY(checked > 200);
        qInfo("%d kinds-by-cases made, saved as a .jpub (%d saves), opened, and read back", checked, saves);
    }

    // A .pub file has no chart other programs would open as one: the chart is saved as a picture, and the report names it.
    void pubSavesAPictureAndNamesIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = publicationWithChart();
        QString err;
        const QString path = dir.filePath(QStringLiteral("chart.pub"));
        QVERIFY(jp::exportPublisher(*d, path, &err));
        QVERIFY2(err.contains(QStringLiteral("chart")) && err.contains(QStringLiteral("saved as pictures")), qPrintable(err));
        auto back = jp::importPublisherFile(path, &err);
        QVERIFY(back);
        QVERIFY(chartsOn(*back).isEmpty());
        int pictures = 0;
        for (const jp::ItemPtr &it : back->pages[0]->items) pictures += it->type() == jp::ItemType::Picture;
        QCOMPARE(pictures, 1);
        QCOMPARE(back->images.size(), 1);
        QVERIFY(!back->images.first().image().isNull());   // (a picture, whatever kind of picture the format keeps)
    }

    // PDF output draws the chart as vector paths and text, not as an image.
    void pdfHoldsTheChartAsPaths()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.editor()->setDocument(publicationWithChart());
        const QString path = dir.filePath(QStringLiteral("chart.pdf"));
        jp::MainWindow::PdfSettings ps;
        ps.preset = jp::MainWindow::PdfSettings::HighQuality;
        QVERIFY(w.exportPdfTo(path, ps));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray pdf = f.readAll();
        QVERIFY(pdf.startsWith("%PDF-"));
        QVERIFY(!pdf.contains("/Subtype /Image"));
        const QByteArray content = pdfContent(pdf);
        QVERIFY(content.contains(" m\n"));   // drawn as paths: a move to, then lines and curves
        QVERIFY(content.contains(" l\n") || content.contains(" c\n"));
    }
};

JP_TEST_CLASS(PubChartTests)
#include "tst_pub_charts.moc"
