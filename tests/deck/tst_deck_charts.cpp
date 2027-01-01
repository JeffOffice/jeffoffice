// JeffDeck's tests of charts the person makes: Insert > Chart, the Chart tab's changes, and how they are saved.
#include "deckhelpers.h"
#include "../chartlookhelpers.h"
#include "../chartmenu.h"
#include "../withdialog.h"
#include "../chartsheethelpers.h"
#include "../chartgrowthhelpers.h"
#include "../keptlimits.h"
#include "core/deckcompare.h"
#include "app/chartactions.h"
#include "app/chartdesign.h"
#include "app/lossywarning.h"
#include "app/ribbon.h"
#include "app/theme.h"
#include "app/chartdialogs.h"
#include "app/slideclipboard.h"
#include "sheet/chartedit.h"
#include "app/chartedit.h"
#include "core/chartobject.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "core/items.h"
#include "sheet/chartbook.h"
#include "sheet/chartmake.h"
#include "sheet/externalbooks.h"
#include "sheet/xlsxsave.h"
#include "office/theme.h"
#include "sheetedit/editsession.h"
#include "sheetedit/sheetpane.h"
#include "sheet/chartembed.h"
#include "sheet/sheetreader.h"
#include "../chartembedhelpers.h"
#include "../chartowncases.h"
#include "io/presentationfile.h"
#include "../keptlimits.h"
#include "../chartfilehelpers.h"
#include "../charttextrowshelpers.h"
#include "../chartfilereference.h"
#include <QPlainTextEdit>
#include <QInputDialog>
#include <QFile>
#include <QRegularExpression>
#include <limits>
#include <QTableWidget>

#include <QCheckBox>
#include <QSet>
#include <QSignalSpy>
#include <QStatusBar>
#include <QToolButton>
#include <QDoubleSpinBox>
#include <QXmlStreamReader>

struct DeckEnding {
    static QString ext() { return QStringLiteral(".pptx"); }
};
using DeckSide = jp::testing::PageChartSide<DeckWindow, DeckEnding>;
using DeckScenarios = jp::testing::ChartSheetScenarios<DeckSide>;
using DeckTextRows = jp::testing::ChartTextRowsScenarios<DeckSide>;

class DeckChartTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

private:
    static QVector<PictureItem *> chartsOn(const Document &d, int slide = 0)
    {
        QVector<PictureItem *> out;
        for (const ItemPtr &it : d.pages[slide]->items)
            if (it->type() == ItemType::Picture && !static_cast<PictureItem *>(it.get())->chartXml.isEmpty()) out << static_cast<PictureItem *>(it.get());
        return out;
    }

    static std::unique_ptr<Document> deckWithChart(office::sheet::ChartForm form = office::sheet::ChartForm::Column)
    {
        auto d = deck::newPresentation();
        auto pic = jp::makeChartObject(*d, form, office::sheet::sampleChartData(), QRectF(100, 100, 400, 250));
        d->pages[0]->items.push_back(pic);
        return d;
    }

    static QByteArray pdfOf(const Document &d, QString *err)
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("out.pdf"));
        return dir.isValid() && deck::exportPdf(d, path, deck::OutputOptions(), err) ? fileBytes(path) : QByteArray();
    }

    // What a PDF page draws: its compressed streams, one after another.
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
    // Crunch:473 in JeffDeck. A presentation with a chart that has a style, a font, and colors of its own (the same chart as the document and workbook the other programs' tests open:
    // tests/chartlookhelpers.h) holds the chart the shared reader reads from its part, and draws the same picture.
    void aChartKeepsTheStyleFontAndColorsTheFileGaveAndDrawsLikeTheOtherPrograms()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString made = dir.filePath(QStringLiteral("made.pptx")), path = dir.filePath(QStringLiteral("chart.pptx"));
        {
            // (a presentation of the program's own making holds the chart; its chart part is then the styled one)
            DeckWindow first;
            first.act(QStringLiteral("insert.chart.column"))->trigger();
            QVERIFY(first.saveTo(made));
        }
        QFile in(made), f(path);
        QVERIFY(in.open(QIODevice::ReadOnly) && f.open(QIODevice::WriteOnly));
        f.write(jp::testing::withStyledChart(in.readAll()));
        f.close();
        DeckWindow w;
        QStringList said;
        w.setNotifier([&](const QString &, const QString &text) { said << text; });
        QVERIFY2(w.openFile(path), qPrintable(said.join(QLatin1Char('|'))));
        Editor *ed = w.editor();
        const QVector<PictureItem *> charts = chartsOn(*ed->doc(), 0);
        QVERIFY2(!charts.isEmpty(), qPrintable(said.join(QLatin1Char('|'))));
        office::Chart held;
        QVERIFY(readChartOf(*ed->doc(), *charts.first(), &held));
        const QString problem = jp::testing::sameLookProblem(held);
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
    }

    // Insert, undo, redo: the chart is a selected object of the slide with the sample data, and each change of it is one step.
    void insertChartThenUndoAndRedo()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        const int before = int(ed->doc()->pages[ed->currentPage()]->items.size());
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before + 1);
        PictureItem *chart = selectedChart(ed);
        QVERIFY(chart);
        QVERIFY(!chart->imageId.isEmpty());
        QCOMPARE(ed->doc()->images.value(chart->imageId).format, QStringLiteral("svg"));
        office::sheet::ChartInfo info = selectedChartInfo(ed);
        QVERIFY(info.valid);
        QCOMPARE(info.form, office::sheet::ChartForm::Column);
        QCOMPARE(info.data.values, office::sheet::sampleChartData().values);
        QVERIFY(info.dataEditable);
        const QByteArray first = chart->chartXml;
        // A change of kind is one step; its undo gives back the column chart and its redo the pie.
        QVERIFY(w.act(QStringLiteral("chart.type.pie"))->isEnabled());
        w.act(QStringLiteral("chart.type.pie"))->trigger();
        QCOMPARE(selectedChartInfo(ed).form, office::sheet::ChartForm::Pie);
        QVERIFY(selectedChart(ed)->chartXml != first);
        ed->undo();
        QVERIFY(selectedChart(ed));
        QCOMPARE(selectedChartInfo(ed).form, office::sheet::ChartForm::Column);
        QCOMPARE(selectedChart(ed)->chartXml, first);
        // The radar kinds are offered as the others are: the chart part is a radar chart, its style the look chosen, and it is drawn.
        for (const auto &look : {std::make_pair("chart.type.radar", "marker"), std::make_pair("chart.type.radarMarkers", "marker"), std::make_pair("chart.type.radarFilled", "filled")}) {
            QVERIFY(w.act(QString::fromLatin1(look.first))->isEnabled());
            w.act(QString::fromLatin1(look.first))->trigger();
            QVERIFY(selectedChart(ed)->chartXml.contains(QByteArray("<c:radarChart><c:radarStyle val=\"") + look.second + "\"/>"));
            QCOMPARE(selectedChart(ed)->chartXml.contains("<c:symbol val=\"none\"/>"), QByteArray(look.first) == QByteArray("chart.type.radar"));
            QVERIFY(ed->doc()->images.value(selectedChart(ed)->imageId).bytes.contains("<svg"));
            ed->undo();
            QCOMPARE(selectedChart(ed)->chartXml, first);
        }
        // New data and a title.
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Title"), [](office::Chart &c) { return office::sheet::chartSetTitle(c, true, QStringLiteral("Sales")); }));
        QCOMPARE(selectedChartInfo(ed).title, QStringLiteral("Sales"));
        office::sheet::ChartData data = office::sheet::sampleChartData();
        data.values[0][1] = 9.5;
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Data"), [&](office::Chart &c) { return office::sheet::chartSetData(c, data, office::defaultTheme()); }));
        QCOMPARE(selectedChartInfo(ed).data.values[0][1], 9.5);
        ed->undo();
        QCOMPARE(selectedChartInfo(ed).data.values[0][1], 2.5);
        ed->undo();
        QVERIFY(!selectedChartInfo(ed).titleShown);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before);
        ed->redo();
        QCOMPARE(int(ed->doc()->pages[ed->currentPage()]->items.size()), before + 1);
        ed->redo();
        ed->redo();
        ed->redo();
        ed->select(chartsOn(*ed->doc(), ed->currentPage()).first()->id);
        QCOMPARE(selectedChartInfo(ed).data.values[0][1], 9.5);
        QCOMPARE(selectedChartInfo(ed).title, QStringLiteral("Sales"));
        // Sized anew, the chart is drawn again for its frame.
        const QString drawn = selectedChart(ed)->imageId;
        ed->change(QStringLiteral("Resize"), [&] { selectedChart(ed)->rect.setWidth(180); });
        QVERIFY(selectedChart(ed)->imageId != drawn);
        QCOMPARE(selectedChart(ed)->chartSize.width(), 180.0);
        // (With JP_SHOT_DIR set, the window with a chart on its slide is kept as a picture.)
        if (const QString shots = qEnvironmentVariable("JP_SHOT_DIR"); !shots.isEmpty()) {
            ed->change(QStringLiteral("Resize"), [&] { selectedChart(ed)->rect = QRectF(120, 100, 520, 320); });
            w.resize(1280, 800);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QVERIFY(w.grab().save(shots + QStringLiteral("/deck-chart.png")));
        }
    }

    // The Chart tab and the buttons beside a selected chart (the editor every program shares): each entry of Add Chart Element changes the chart as one step, and Undo gives it back.
    void theElementsMenuChangesTheChartOneStepEach()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.resize(1280, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(selectedChart(ed));
        ChartActions *actions = w.chartActions();
        QTRY_VERIFY(actions->buttons() && actions->buttons()->elements()->isVisible());
        QVERIFY(actions->buttons()->looks()->isVisible());
        QVERIFY(actions->buttons()->filters()->isVisible());
        QMenu *menu = actions->buttons()->elements()->menu();
        QVERIFY(menu);
        auto chart = [&] {
            office::Chart c;
            [&] { QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c)); }();
            return c;
        };
        QVERIFY(!selectedChartInfo(ed).titleShown);
        QVERIFY(fireChartMenu(menu, QStringLiteral("chartTitleMenu.Above")));
        QVERIFY(selectedChartInfo(ed).titleShown);
        QVERIFY(fireChartMenu(menu, QStringLiteral("errorBarsMenu.Fixed Value (1)")));
        QCOMPARE(office::sheet::errorBarsKind(chart()), QStringLiteral("fixedVal"));
        QVERIFY(fireChartMenu(menu, QStringLiteral("trendlineMenu.Linear")));
        QCOMPARE(office::sheet::elementsOf(chart()).trendline, QStringLiteral("linear"));
        QVERIFY(fireChartMenu(menu, QStringLiteral("dataLabelsMenu.outEnd")));
        QCOMPARE(office::sheet::elementsOf(chart()).labelPosition, QStringLiteral("outEnd"));
        QVERIFY(fireChartMenu(menu, QStringLiteral("gridlinesMenu.Lines Across, Minor")));
        QVERIFY(office::sheet::elementsOf(chart()).minorGridHorizontal);
        // (A deck has no cells: the entries that read cells are not offered.)
        QVERIFY(!findChartMenuEntry(menu, QStringLiteral("labelsFromCellsAction")));
        QVERIFY(!findChartMenuEntry(menu, QStringLiteral("customErrorBarsAction")));
        // Each was a step: five undos bring back the chart that was inserted.
        for (int i = 0; i < 5; ++i) ed->undo();
        QVERIFY(!selectedChartInfo(ed).titleShown);
        QVERIFY(office::sheet::errorBarsKind(chart()).isEmpty());
        QVERIFY(office::sheet::elementsOf(chart()).trendline.isEmpty());
        // What was added is kept in the file and read again.
        ed->redo();
        ed->redo();
        QString err;
        const QByteArray bytes = deck::exportPresentation(*ed->doc(), &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        office::Chart again;
        QVERIFY(readChartOf(*back, *chartsOn(*back).first(), &again));
        QVERIFY(again.title.present);
        QCOMPARE(office::sheet::errorBarsKind(again), QStringLiteral("fixedVal"));
        // (With JO_SHOT_DIR set: the Chart tab and two of its format panes, in the new look.)
        if (!qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) {
            jp::applyUiTheme(1);
            w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Chart")));
            QApplication::processEvents();
            shotOf(&w, QStringLiteral("deck-chart-design"));
            withDialog([&] { w.act(QStringLiteral("chartdesign.formatPart"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) { shotOf(d, QStringLiteral("deck-format-chart-part")); }, false);
            withDialog([&] { w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *d) { shotOf(d, QStringLiteral("deck-format-axis")); }, false);
        }
    }

    void quickLayoutColorsAndStylesChangeTheChart()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        ChartDesign *design = w.chartActions()->design();
        const QByteArray first = selectedChart(ed)->chartXml;
        std::unique_ptr<QMenu> layouts(design->layoutsMenu(nullptr)), colors(design->colorsMenu(nullptr)), looks(design->stylesMenu(nullptr));
        QVERIFY(layouts->actions().size() >= 2);
        QVERIFY(colors->actions().size() >= 2);
        QVERIFY(looks->actions().size() >= 2);
        colors->actions().last()->trigger();
        const QByteArray colored = selectedChart(ed)->chartXml;
        QVERIFY(colored != first);
        looks->actions().last()->trigger();
        QVERIFY(selectedChart(ed)->chartXml != colored);
        const QByteArray styled = selectedChart(ed)->chartXml;
        layouts->actions().last()->trigger();
        QVERIFY(selectedChart(ed)->chartXml != styled);
        for (int i = 0; i < 3; ++i) ed->undo();
        QCOMPARE(selectedChart(ed)->chartXml, first);
    }

    void switchRowAndColumnSelectDataAndChangeType()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        const office::sheet::ChartData first = selectedChartInfo(ed).data;
        QVERIFY(w.act(QStringLiteral("chartdesign.switch"))->isEnabled());
        w.act(QStringLiteral("chartdesign.switch"))->trigger();
        office::sheet::ChartData now = selectedChartInfo(ed).data;
        QCOMPARE(now.categories, first.seriesNames);
        QCOMPARE(now.seriesNames, first.categories);
        QCOMPARE(now.values[0][0], first.values[0][0]);
        QCOMPARE(now.values[1][0], first.values[0][1]);
        ed->undo();
        QCOMPARE(selectedChartInfo(ed).data.values, first.values);
        // Select Data: a series left out is not in the chart.
        QCOMPARE(int(first.seriesNames.size()), 2);
        withDialog([&] { w.act(QStringLiteral("chartdesign.selectData"))->trigger(); }, QStringLiteral("selectChartDataDialog"), [](QDialog *d) {
            auto *dialog = static_cast<SelectChartDataDialog *>(d);
            QCOMPARE(dialog->seriesShown(), 2);
            dialog->moveSeries(0, 1);
            dialog->setSeriesChecked(0, false);
        });
        now = selectedChartInfo(ed).data;
        QCOMPARE(int(now.seriesNames.size()), 1);
        QCOMPARE(now.seriesNames[0], first.seriesNames[0]);
        ed->undo();
        QCOMPARE(int(selectedChartInfo(ed).data.seriesNames.size()), 2);
        // Change Chart Type: one kind for the whole chart.
        withDialog([&] { w.act(QStringLiteral("chartdesign.changeType"))->trigger(); }, QStringLiteral("changeTypeDialog"), [](QDialog *d) { static_cast<ChangeChartTypeDialog *>(d)->chooseKind(office::sheet::ChartKind::Line); });
        QCOMPARE(selectedChartInfo(ed).form, office::sheet::ChartForm::Line);
        // Format Axis: OK with nothing changed is no step, and a lowest value for the vertical axis.
        const int steps = ed->undoStack()->count();
        withDialog([&] { w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *) {});
        QCOMPARE(ed->undoStack()->count(), steps);
        withDialog([&] { w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *d) {
            QVERIFY(d->findChild<QDoubleSpinBox *>(QStringLiteral("axisMax"))->value() > 0);   // (what the chart uses, though it is automatic)
            QVERIFY(d->findChild<QDoubleSpinBox *>(QStringLiteral("axisMajor"))->value() > 0);
            d->findChild<QCheckBox *>(QStringLiteral("axisMinAuto"))->setChecked(false);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("axisMin"))->setValue(-5);
        });
        office::Chart c;
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        const office::ChartAxis *axis = office::sheet::primaryAxis(c, false);
        QVERIFY(axis && !axis->autoMin);
        QCOMPARE(axis->min, -5.0);
        // Format Chart Part: the page the chart stands on and one series.
        withDialog([&] { w.act(QStringLiteral("chartdesign.formatPart"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<FormatChartPartDialog *>(d);
            QCOMPARE(dialog->partsShown(), 4);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
            dialog->choosePart(3);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(2.5);
        });
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 1).line.width, 2.5);
        QVERIFY(office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 0).fill.name() != QStringLiteral("#204060"));
        ed->undo();
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        QVERIFY(office::sheet::partLookOf(c, office::sheet::ChartPart::Area).fill.name() != QStringLiteral("#fff0c0"));
    }

    // The automatic numbers of Format Axis are those of the chart as the program draws it: a slide's chart is drawn without its trendlines, whose names would make the legend wider and the bubbles of a
    // chart, which the ends of its axes make room for, smaller.
    void theAutomaticNumbersAreOfTheChartAsItIsDrawn()
    {
        office::Chart c;
        office::ChartAxis across, up;
        across.id = 1;
        across.kind = up.kind = office::ChartAxis::Value;
        up.id = 2;
        up.position = QStringLiteral("l");
        c.axes = {across, up};
        c.legend.shown = true;
        office::ChartPlot plot;
        plot.type = office::ChartType::Scatter;
        plot.bubbles = true;
        plot.bubbleScale = 300;
        plot.lines = false;
        plot.axisIds[0] = 1;
        plot.axisIds[1] = 2;
        office::ChartSeries s;
        s.name = QStringLiteral("A");
        s.xValues = {1, 2, 3, 4, 5};
        s.values = {2, 3, 4, 5, 6};
        s.sizes = {5, 5, 5, 5, 5};
        office::ChartTrendline trend;
        trend.name = QStringLiteral("A trendline with a name that takes a good part of the chart");
        s.trendlines << trend;
        plot.series << s;
        c.plots << plot;
        const QSizeF size(300, 200);
        office::Chart with = c;
        with.drawTrendlines = true;
        const auto numbers = [](const std::optional<office::ChartAxisScale> &v) { return v ? QVector<double>{v->min, v->max, v->major, v->minor} : QVector<double>(); };
        const QVector<double> drawn = numbers(office::chartAxisScale(c, size, 1));
        QCOMPARE(int(drawn.size()), 4);
        QVERIFY(drawn != numbers(office::chartAxisScale(with, size, 1)));   // (the case tells them apart)
        QCOMPARE(numbers(axisScaleOf(c, size, true)(across)), drawn);
    }

    // A chart made with Insert > Chart has a workbook behind it: the saved .pptx names it from the chart part (relationship rId1), holds it as an embedded package, and the series read its cells; an
    // edit of the numbers is one step that changes the workbook with the chart; the file opened again is a chart that is edited as before, and opening and saving make no workbook.
    void aChartMadeHereIsSavedWithItsWorkbookAndReadBack()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        PictureItem *pic = selectedChart(ed);
        QVERIFY(pic);
        QVERIFY(chartHasOwnWorkbook(*ed->doc(), *pic));
        const QByteArray book = chartWorkbookOf(*ed->doc(), *pic);
        QVERIFY(book.startsWith("PK"));
        const int steps = ed->undoStack()->index();
        office::sheet::ChartData data = selectedChartInfo(ed).data;
        data.values[1][2] = 99;
        data.categories[0] = QStringLiteral("North");
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return office::sheet::chartSetData(c, data, office::defaultTheme()); }));
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        pic = selectedChart(ed);
        QVERIFY(chartHasOwnWorkbook(*ed->doc(), *pic));
        const QByteArray edited = chartWorkbookOf(*ed->doc(), *pic);
        QVERIFY(edited != book);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("book.pptx")), again = dir.filePath(QStringLiteral("book2.pptx"));
        QVERIFY(w.saveTo(path));
        office::Package pkg;
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(pkg.read(f.readAll()));
        }
        QStringList charts, books;
        for (const QString &name : pkg.partNames()) {
            if (name.startsWith(QLatin1String("/ppt/charts/chart")) && name.endsWith(QLatin1String(".xml"))) charts << name;
            if (name.startsWith(QLatin1String("/ppt/embeddings/"))) books << name;
        }
        QCOMPARE(charts.size(), 1);
        QCOMPARE(books.size(), 1);
        const QByteArray part = pkg.part(charts[0]);
        QVERIFY(part.contains("<c:externalData r:id=\"rId1\">"));
        QVERIFY(part.contains("<c:f>Sheet1!$A$2:$A$4</c:f>"));
        QVERIFY(part.contains("North"));
        QVERIFY(!part.contains("c:numLit"));
        bool linked = false;
        for (const office::Relationship &r : pkg.relationships(charts[0]))
            if (r.id == QLatin1String("rId1") && r.type.endsWith(QLatin1String("/package")) && r.target == books[0]) linked = true;
        QVERIFY(linked);
        QCOMPARE(pkg.part(books[0]), edited);
        // (with JO_CHART_SAMPLES set, the file is kept for the lead to have it opened by another program)
        if (const QString out = qEnvironmentVariable("JO_CHART_SAMPLES"); !out.isEmpty()) QVERIFY(QFile::copy(path, out + QStringLiteral("/deck-chart.pptx")) || QFile::exists(out + QStringLiteral("/deck-chart.pptx")));
        // opened again: a chart that holds its own numbers behind that workbook, the same bytes through a save, and an edit takes the workbook along
        DeckWindow second;
        QVERIFY(second.openFile(path));
        Editor *back = second.editor();
        QVERIFY(!chartsOn(*back->doc(), back->currentPage()).isEmpty());
        back->select(chartsOn(*back->doc(), back->currentPage()).first()->id);
        QVERIFY(chartHasOwnWorkbook(*back->doc(), *selectedChart(back)));
        QCOMPARE(selectedChartInfo(back).data.values, data.values);
        QCOMPARE(selectedChartInfo(back).data.categories, data.categories);
        QVERIFY(!selectedChartInfo(back).dataFromWorkbook);
        const qint64 made = office::sheet::chartBooksMadeForTest();
        QVERIFY(second.saveTo(again));
        QCOMPARE(office::sheet::chartBooksMadeForTest(), made);
        office::Package pkg2;
        {
            QFile f(again);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(pkg2.read(f.readAll()));
        }
        QCOMPARE(pkg2.part(charts[0]), part);
        QCOMPARE(pkg2.part(books[0]), edited);
        QVERIFY(changeSelectedChart(back, QStringLiteral("Chart Kind"), [](office::Chart &c) { return office::sheet::chartSetForm(c, office::sheet::ChartForm::Line, office::defaultTheme()); }));
        QVERIFY(chartHasOwnWorkbook(*back->doc(), *selectedChart(back)));
        QCOMPARE(office::sheet::chartBooksMadeForTest() - made, qint64(1));
        QCOMPARE(keptWorkbooksIn(*back->doc()).workbooks, 1);
    }

    // A chart with no categories shows the places 1, 2, 3 in the grid; its numbers edited there with those left as they were, it still has none, in the chart, in the saved part, and after a reopen.
    void aChartWithNoCategoriesKeepsNoneWhenItsNumbersAreEditedInDeck()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(selectedChart(ed));
        QVERIFY(changeSelectedChart(ed, QStringLiteral("No Categories"), [](office::Chart &c) {
            for (office::ChartPlot &p : c.plots)
                for (office::ChartSeries &s : p.series) {
                    s.categories.clear();
                    s.categoryRef.clear();
                }
            return true;
        }));
        office::sheet::ChartData data = selectedChartInfo(ed).data;
        QCOMPARE(data.categories, QStringList({"1", "2", "3"}));
        data.values[0][1] = 9.5;
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return office::sheet::chartSetData(c, data, office::defaultTheme()); }));
        auto categoriesOf = [](Editor *e) {
            office::Chart c;
            return jp::readChartOf(*e->doc(), *selectedChart(e), &c) && !c.plots.isEmpty() && !c.plots[0].series.isEmpty() ? c.plots[0].series[0].categories.size() : -1;
        };
        QCOMPARE(categoriesOf(ed), 0);
        QCOMPARE(selectedChartInfo(ed).data.values[0][1], 9.5);
        QVERIFY(!selectedChart(ed)->chartXml.contains("<c:cat>"));
        // a label the person changes is a category
        office::sheet::ChartData named = data;
        named.categories[1] = QStringLiteral("Two");
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return office::sheet::chartSetData(c, named, office::defaultTheme()); }));
        QVERIFY(selectedChart(ed)->chartXml.contains("<c:cat>"));
        ed->undo();
        QCOMPARE(categoriesOf(ed), 0);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("nocat.pptx"));
        QVERIFY(w.saveTo(path));
        DeckWindow second;
        QVERIFY(second.openFile(path));
        Editor *back = second.editor();
        QVERIFY(!chartsOn(*back->doc(), back->currentPage()).isEmpty());
        back->select(chartsOn(*back->doc(), back->currentPage()).first()->id);
        QVERIFY(!selectedChart(back)->chartXml.contains("<c:cat>"));
        QCOMPARE(categoriesOf(back), 0);
        QCOMPARE(selectedChartInfo(back).data.categories, QStringList({"1", "2", "3"}));
        QCOMPARE(selectedChartInfo(back).data.values[0][1], 9.5);
    }

    // A negative zero keeps its sign in the numbers saved with a chart (the part says -0, and a reopen reads it back as -0) while the cell of the chart's own sheet holds 0.
    void aNegativeZeroKeepsItsSignInTheChartAndIsZeroInItsSheetInDeck()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(selectedChart(ed));
        office::sheet::ChartData data = selectedChartInfo(ed).data;
        data.values[0][0] = -0.0;
        data.values[0][1] = 0.0;
        QVERIFY(std::signbit(data.values[0][0]));
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return office::sheet::chartSetData(c, data, office::defaultTheme()); }));
        auto signsOf = [](Editor *e, bool *first, bool *second) {
            office::Chart c;
            if (!jp::readChartOf(*e->doc(), *selectedChart(e), &c) || c.plots.isEmpty() || c.plots[0].series.isEmpty() || c.plots[0].series[0].values.size() < 2) return false;
            *first = std::signbit(c.plots[0].series[0].values[0]);
            *second = std::signbit(c.plots[0].series[0].values[1]);
            return true;
        };
        bool negative = false, positive = true;
        QVERIFY(signsOf(ed, &negative, &positive));
        QVERIFY(negative);
        QVERIFY(!positive);
        QVERIFY(selectedChart(ed)->chartXml.contains("<c:v>-0</c:v>"));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("negzero.pptx"));
        QVERIFY(w.saveTo(path));
        office::Package pkg;
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(pkg.read(f.readAll()));
        }
        QStringList charts, books;
        for (const QString &name : pkg.partNames()) {
            if (name.startsWith(QLatin1String("/ppt/charts/chart")) && name.endsWith(QLatin1String(".xml"))) charts << name;
            if (name.startsWith(QLatin1String("/ppt/embeddings/"))) books << name;
        }
        QCOMPARE(charts.size(), 1);
        QCOMPARE(books.size(), 1);
        QVERIFY(pkg.part(charts[0]).contains("<c:v>-0</c:v>"));
        const QMap<QString, QString> cells = sheetCells(pkg.part(books[0]));
        QVERIFY2(cells.contains(QStringLiteral("B2")), "the sheet has no B2");
        QCOMPARE(cells.value(QStringLiteral("B2")), QStringLiteral("<v>0</v>"));
        QCOMPARE(cells.value(QStringLiteral("B3")), QStringLiteral("<v>0</v>"));
        DeckWindow second;
        QVERIFY(second.openFile(path));
        Editor *back = second.editor();
        QVERIFY(!chartsOn(*back->doc(), back->currentPage()).isEmpty());
        back->select(chartsOn(*back->doc(), back->currentPage()).first()->id);
        negative = false;
        positive = true;
        QVERIFY(signsOf(back, &negative, &positive));
        QVERIFY(negative);
        QVERIFY(!positive);
    }

    // A presentation of a hundred charts made here: asking of each whether it is ours (select it, refresh the commands, read what it says) makes one workbook for each the first time, none the second
    // time through (the answer is kept by content, and the lists hold as many as a file has charts), and an edit of one makes the one workbook its own change needs.
    void aHundredMadeChartsAreAskedAboutOnceAndAnEditMakesOneWorkbook()
    {
        using namespace office::sheet;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("hundred.pptx"));
        {
            DeckWindow w;
            Editor *ed = w.editor();
            for (int i = 0; i < 100; ++i) {
                QVERIFY(!insertChart(ed, ChartForm::Column).isEmpty());
                ChartData data = selectedChartInfo(ed).data;
                data.values[0][0] = 1000 + i;
                QVERIFY(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return chartSetData(c, data, office::defaultTheme()); }));
            }
            QCOMPARE(int(chartsOn(*ed->doc(), ed->currentPage()).size()), 100);
            QVERIFY(w.saveTo(path));
        }
        setChartBookAnswersKeptForTest(0);   // (a program just started has no answers)
        forgetWhatChartsSaidForTest();
        DeckWindow w;
        QVERIFY(w.openFile(path));
        Editor *ed = w.editor();
        QStringList ids;
        for (PictureItem *c : chartsOn(*ed->doc(), ed->currentPage())) ids << c->id;
        QCOMPARE(ids.size(), 100);
        auto pass = [&] {
            for (const QString &id : ids) {
                ed->select(id);
                w.chartActions()->refresh();
                QVERIFY(selectedChartInfo(ed).dataEditable);
                QVERIFY(chartHasOwnWorkbook(*ed->doc(), *selectedChart(ed)));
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
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Chart Title"), [](office::Chart &c) { return chartSetTitle(c, true, QStringLiteral("Edited")); }));
        QCOMPARE(chartBooksMadeForTest() - before, qint64(101));
        pass();
        QVERIFY(!QTest::currentTestFailed());
        QCOMPARE(chartBooksMadeForTest() - before, qint64(101));
    }

    // A chart made here that the presentation has no room for (a limit of workbooks) holds its numbers itself, and the person is told once with the counted sentence; the edits that follow say nothing more.
    void aMadeChartWithNoRoomForItsWorkbookIsToldOnce()
    {
        using namespace office::sheet;
        DeckWindow w;
        Editor *ed = w.editor();
        QSignalSpy said(ed, &Editor::status);
        auto workbookTold = [&] {
            int n = 0;
            for (const QList<QVariant> &s : said) n += s.first().toString() == Editor::workbooksLeftText(1) ? 1 : 0;
            return n;
        };
        KeptLimitsLowered lowered(1);
        QVERIFY(!insertChart(ed, ChartForm::Column).isEmpty());
        QVERIFY(chartHasOwnWorkbook(*ed->doc(), *selectedChart(ed)));
        QCOMPARE(workbookTold(), 0);
        QVERIFY(!insertChart(ed, ChartForm::Line).isEmpty());
        QVERIFY(!selectedChart(ed)->chartXml.contains("externalData"));
        QCOMPARE(workbookTold(), 1);
        QVERIFY(selectedChartInfo(ed).dataEditable);
        QVERIFY(changeSelectedChart(ed, QStringLiteral("Chart Title"), [](office::Chart &c) { return chartSetTitle(c, true, QStringLiteral("Again")); }));
        QCOMPARE(workbookTold(), 1);
    }

    // A chart that has a workbook, copied and pasted into a presentation that has no room for another workbook, is told once with the counted sentence, and is a chart that holds its numbers itself.
    void aChartPastedWithNoRoomForItsWorkbookIsToldOnce()
    {
        using namespace office::sheet;
        QString err;
        auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow from;
        from.editor()->setDocument(std::move(d));
        from.editor()->setCurrentPage(0);
        from.editor()->select(chartsOn(*from.editor()->doc()).first()->id);
        from.editor()->copy();
        auto other = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(other, qPrintable(err));
        KeptLimitsLowered lowered(1);
        DeckWindow into;
        into.editor()->setDocument(std::move(other));
        into.editor()->setCurrentPage(0);
        QSignalSpy said(into.editor(), &Editor::status);
        QCOMPARE(jp::keptWorkbooksIn(*into.editor()->doc()).workbooks, 1);
        into.editor()->paste();
        QCOMPARE(chartsIn(*into.editor()->doc()), 2);
        QVERIFY(!jp::selectedChart(into.editor())->chartXml.contains("externalData"));
        QCOMPARE(jp::keptWorkbooksIn(*into.editor()->doc()).workbooks, 1);
        int told = 0;
        for (const QList<QVariant> &s : said) told += s.first().toString() == Editor::workbooksLeftText(1) ? 1 : 0;
        QCOMPARE(told, 1);
        // a chart made here is pasted the same way: it holds its numbers itself, and the person is told
        {
            DeckWindow made;
            QVERIFY(!insertChart(made.editor(), ChartForm::Column).isEmpty());
            QVERIFY(chartHasOwnWorkbook(*made.editor()->doc(), *selectedChart(made.editor())));
            made.editor()->copy();
        }
        into.editor()->paste();
        QCOMPARE(chartsIn(*into.editor()->doc()), 3);
        QVERIFY(!jp::selectedChart(into.editor())->chartXml.contains("externalData"));
        QCOMPARE(jp::keptWorkbooksIn(*into.editor()->doc()).workbooks, 1);
        told = 0;
        for (const QList<QVariant> &s : said) told += s.first().toString() == Editor::workbooksLeftText(1) ? 1 : 0;
        QCOMPARE(told, 2);
        // and a chart of this presentation that has its workbook, copied and pasted in it
        PictureItem *kept = nullptr;
        for (PictureItem *c : chartsOn(*into.editor()->doc()))
            if (!kept && c->chartXml.contains("externalData")) kept = c;
        QVERIFY(kept);
        into.editor()->select(kept->id);
        into.editor()->copy();
        into.editor()->paste();
        QCOMPARE(chartsIn(*into.editor()->doc()), 4);
        QVERIFY(!jp::selectedChart(into.editor())->chartXml.contains("externalData"));
        told = 0;
        for (const QList<QVariant> &s : said) told += s.first().toString() == Editor::workbooksLeftText(1) ? 1 : 0;
        QCOMPARE(told, 3);
    }

    // Every kind of chart Insert offers, with every case of data a person can type (tests/chartowncases.h), is made, saved as a .pptx, and opened again: still ours, edited in the grid with the numbers
    // typed and the words as a chart keeps them, every cell its references name equal to what the chart stores beside them (read with the workbook reader), and a text of "=1+1" is text.
    void everyKindOfChartWithEveryCaseOfDataStaysOursThroughAPptx()
    {
        using namespace office::sheet;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow maker;
        int checked = 0, saves = 0;
        for (const ChartForm form : chartForms()) {
            // (every case of one kind is a chart of one presentation: saved and opened once for the kind)
            struct Case {
                ChartData data;
                QByteArray where;
            };
            QVector<Case> cases;
            // (a window that holds a file, or a presentation changed, opens another file in a window of its own: it starts from a new presentation nobody touched)
            maker.editor()->setDocument(deck::newPresentation());
            Editor *ed = maker.editor();
            for (const QString &name : jp::testing::ownCaseNames()) {
                bool applies = true;
                const ChartData data = jp::testing::ownCaseData(form, name, &applies);
                if (!applies) continue;
                const QByteArray where = QStringLiteral("form %1, case %2").arg(int(form)).arg(name).toUtf8();
                QVERIFY2(!insertChart(ed, form).isEmpty(), where.constData());
                if (name != QLatin1String("typical"))
                    QVERIFY2(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return chartSetData(c, data, office::defaultTheme()); }), where.constData());
                QVERIFY2(chartHasOwnWorkbook(*ed->doc(), *selectedChart(ed)), where.constData());
                cases.append({data, where});
            }
            const QString path = dir.filePath(QStringLiteral("kinds%1.pptx").arg(saves++));
            QVERIFY2(maker.saveTo(path), qPrintable(path));
            QString notes;
            const std::unique_ptr<Document> opened = deck::importAnyPresentationFile(path, &notes);   // (what the window's open reads the file with)
            QVERIFY2(opened, qPrintable(path));
            const Document &d = *opened;
            const auto charts = chartsOn(d);
            QCOMPARE(int(charts.size()), int(cases.size()));
            for (int at = 0; at < cases.size(); ++at) {
                const ChartData &data = cases[at].data;
                const QByteArray &where = cases[at].where;
                const PictureItem &pic = *charts[at];
                QVERIFY2(chartHasOwnWorkbook(d, pic), where.constData());
                const ChartInfo info = chartInfoOfPicture(d, pic);
                QVERIFY2(info.dataEditable && !info.dataFromWorkbook, where.constData());
                QVERIFY2(info.data.values == data.values, where.constData());
                const bool bubble = jp::testing::ownFormIsBubble(form), xy = jp::testing::ownFormIsXy(form);
                for (int i = 0; i < data.seriesNames.size(); ++i)
                    if (!bubble || i % 2 == 0) QVERIFY2(info.data.seriesNames[i] == jp::testing::ownNameKept(data.seriesNames[i], bubble ? i / 2 : i), qPrintable(QString::fromUtf8(where) + QStringLiteral(": name ") + QString::number(i) + QStringLiteral(" is \"") + info.data.seriesNames[i] + QStringLiteral("\", expected \"") + jp::testing::ownNameKept(data.seriesNames[i], bubble ? i / 2 : i) + QStringLiteral("\"")));
                if (!xy)
                    for (int i = 0; i < data.categories.size(); ++i) QVERIFY2(info.data.categories[i] == jp::testing::ownWordKept(data.categories[i]), where.constData());
                office::Chart stored;
                QVERIFY2(readChartOf(d, pic, &stored), where.constData());
                const QString why = jp::testing::ownBookDisagreesWithChart(stored, chartWorkbookOf(d, pic));
                QVERIFY2(why.isEmpty(), qPrintable(QString::fromUtf8(where) + QStringLiteral(": ") + why));
                ++checked;
            }
        }
        QVERIFY(checked > 200);
        qInfo("%d kinds-by-cases made, saved as a .pptx (%d saves), opened, and read back", checked, saves);
    }

    // Files made for another program to open (with JO_CHART_SAMPLES set they are kept in that folder): a scatter chart, a line chart with dates, and a column chart of the odd data (a blank word, an
    // empty series name, a category of 600 characters, a category of "=1+1"); each is opened again here and is still ours with the cells and the chart agreeing.
    void sampleFilesAreMadeForAnotherProgramToOpen()
    {
        using namespace office::sheet;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString out = qEnvironmentVariable("JO_CHART_SAMPLES").isEmpty() ? dir.path() : qEnvironmentVariable("JO_CHART_SAMPLES");
        struct Sample {
            QString file;
            std::function<void(DeckWindow &)> make;
            bool dated;
        };
        const QVector<Sample> samples = {
            {QStringLiteral("deck-scatter.pptx"), [](DeckWindow &w) { QVERIFY(!insertChart(w.editor(), ChartForm::Scatter).isEmpty()); }, false},
            {QStringLiteral("deck-scatter-lines.pptx"),
             [](DeckWindow &w) {
                 QVERIFY(!insertChart(w.editor(), ChartForm::Scatter).isEmpty());
                 QVERIFY(changeSelectedChart(w.editor(), QStringLiteral("Lines"), [](office::Chart &c) {
                     c.plots[0].lines = true;
                     for (office::ChartSeries &s : c.plots[0].series) s.outline = office::ChartLine();
                     return true;
                 }));
             },
             false},
            {QStringLiteral("deck-scatter-smooth.pptx"),
             [](DeckWindow &w) {
                 QVERIFY(!insertChart(w.editor(), ChartForm::Scatter).isEmpty());
                 QVERIFY(changeSelectedChart(w.editor(), QStringLiteral("Smooth"), [](office::Chart &c) {
                     c.plots[0].lines = true;
                     c.plots[0].smooth = true;
                     for (office::ChartSeries &s : c.plots[0].series) {
                         s.smooth = true;
                         s.outline = office::ChartLine();
                     }
                     return true;
                 }));
             },
             false},
            {QStringLiteral("deck-scatter-lines-nomarkers.pptx"),
             [](DeckWindow &w) {
                 QVERIFY(!insertChart(w.editor(), ChartForm::Scatter).isEmpty());
                 QVERIFY(changeSelectedChart(w.editor(), QStringLiteral("Lines"), [](office::Chart &c) {
                     c.plots[0].lines = true;
                     for (office::ChartSeries &s : c.plots[0].series) {
                         s.outline = office::ChartLine();
                         s.marker.symbol = office::ChartMarker::None;
                     }
                     return true;
                 }));
             },
             false},
            {QStringLiteral("deck-scatter-smooth-nomarkers.pptx"),
             [](DeckWindow &w) {
                 QVERIFY(!insertChart(w.editor(), ChartForm::Scatter).isEmpty());
                 QVERIFY(changeSelectedChart(w.editor(), QStringLiteral("Smooth"), [](office::Chart &c) {
                     c.plots[0].lines = true;
                     c.plots[0].smooth = true;
                     for (office::ChartSeries &s : c.plots[0].series) {
                         s.smooth = true;
                         s.outline = office::ChartLine();
                         s.marker.symbol = office::ChartMarker::None;
                     }
                     return true;
                 }));
             },
             false},
            {QStringLiteral("deck-dates.pptx"),
             [](DeckWindow &w) {
                 Editor *ed = w.editor();
                 QVERIFY(!insertChart(ed, ChartForm::Line).isEmpty());
                 // (a chart an older file holds, with dates on its category axis, gains its workbook when it is edited)
                 PictureItem *pic = selectedChart(ed);
                 office::Chart chart;
                 QVERIFY(readChartAsOwnOf(*ed->doc(), *pic, &chart));
                 for (office::ChartSeries &s : chart.plots[0].series) {
                     s.categoryRefNumeric = true;
                     s.categoryNumbers = {46027, 46058, 46086};
                     s.categoryFormat = QStringLiteral("m/d/yyyy");
                     s.categories = {QStringLiteral("1/5/2026"), QStringLiteral("2/5/2026"), QStringLiteral("3/5/2026")};
                 }
                 QVERIFY(changeSelectedChart(ed, QStringLiteral("Dates"), [&](office::Chart &c) {
                     c = chart;
                     return true;
                 }));
             },
             true},
            {QStringLiteral("deck-odd.pptx"),
             [](DeckWindow &w) {
                 Editor *ed = w.editor();
                 QVERIFY(!insertChart(ed, ChartForm::Column).isEmpty());
                 ChartData data = selectedChartInfo(ed).data;
                 data.categories = {QString(), QString(600, QChar(QLatin1Char('x'))), QStringLiteral("=1+1")};
                 data.seriesNames = {QString(), QStringLiteral("Second")};
                 QVERIFY(changeSelectedChart(ed, QStringLiteral("Edit Data"), [&](office::Chart &c) { return chartSetData(c, data, office::defaultTheme()); }));
             },
             false}};
        for (const Sample &sample : samples) {
            DeckWindow w;
            sample.make(w);
            QVERIFY2(!QTest::currentTestFailed(), qPrintable(sample.file));
            QVERIFY2(chartHasOwnWorkbook(*w.editor()->doc(), *selectedChart(w.editor())), qPrintable(sample.file));
            const QString path = QDir(out).filePath(sample.file);
            QFile::remove(path);
            QVERIFY2(w.saveTo(path), qPrintable(sample.file));
            DeckWindow back;
            QVERIFY2(back.openFile(path), qPrintable(sample.file));
            const Document &d = *back.editor()->doc();
            QVERIFY(chartsOn(d).size() == 1);
            QVERIFY2(chartHasOwnWorkbook(d, *chartsOn(d).first()), qPrintable(sample.file));
            QVERIFY2(chartInfoOfPicture(d, *chartsOn(d).first()).dataEditable, qPrintable(sample.file));
            office::Chart stored;
            QVERIFY(readChartOf(d, *chartsOn(d).first(), &stored));
            QCOMPARE(jp::testing::ownBookDisagreesWithChart(stored, chartWorkbookOf(d, *chartsOn(d).first())), QString());
            if (sample.dated) QVERIFY(stored.plots[0].series[0].categoryRefNumeric);
        }
    }

    // Current Selection lists the chart's parts, Format Selection opens the format pane at the one chosen, and Reset to Match Style takes away what was set on it as one step (none when the part
    // already matches); the saved .pptx, opened again in a window, keeps what the reset left and what it did not touch.
    void currentSelectionAndResetToMatchStyle()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(w.ribbon()->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 4);
        QCOMPARE(box->itemText(1), QStringLiteral("Plot Area"));
        QVERIFY(tabHasButtonFor(w.ribbon()->tab(QStringLiteral("Chart")), w.act(QStringLiteral("chartdesign.resetStyle"))));
        QVERIFY(tabHasButtonFor(w.ribbon()->tab(QStringLiteral("Chart")), w.act(QStringLiteral("chartdesign.formatSelection"))));
        office::Chart c;
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        const QColor style = office::chartStyleSeriesColor(c, 1, 2);
        pickChartPart(box, 3);
        withDialog([&] { w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 3);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(3);
            dialog->choosePart(0);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
        });
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        const int steps = ed->undoStack()->index();
        w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 1).fill, style);
        QVERIFY(!office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 1).line.set);
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        ed->undo();
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c));
        QCOMPARE(office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        ed->redo();
        // a part that already matches its style is no step
        pickChartPart(box, 1);
        w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        // saved through the window and opened again in another
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("c.pptx"));
        QVERIFY(w.saveTo(path));
        DeckWindow second;
        QVERIFY(second.openFile(path));
        Editor *again = second.editor();
        QVERIFY(!chartsOn(*again->doc(), again->currentPage()).isEmpty());
        again->select(chartsOn(*again->doc(), again->currentPage()).first()->id);
        office::Chart back;
        QVERIFY(readChartOf(*again->doc(), *selectedChart(again), &back));
        QCOMPARE(office::sheet::partLookOf(back, office::sheet::ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QVERIFY(office::sheet::partLookOf(back, office::sheet::ChartPart::Series, 1).fill.name() != QStringLiteral("#204060"));
        QVERIFY(!office::sheet::partLookOf(back, office::sheet::ChartPart::Series, 1).line.set);
        second.ribbon()->showTab(second.ribbon()->tab(QStringLiteral("Chart")));
        QTRY_COMPARE(chartPartBoxOn(second.ribbon()->tab(QStringLiteral("Chart")))->count(), 4);
        // no chart selected: the box is empty
        ed->clearSelection();
        QTRY_COMPARE(box->count(), 0);
    }

    void chartFiltersLeaveASeriesOutAndKeepTheLastOne()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        ChartDesign *design = w.chartActions()->design();
        QCOMPARE(int(design->filterEntries().size()), 2);
        QVERIFY(design->setSeriesShown(0, false));
        QVERIFY(!design->filterEntries()[0].shown);
        QVERIFY(!design->setSeriesShown(1, false));
        QVERIFY(design->filterEntries()[1].shown);
        ed->undo();
        QVERIFY(design->filterEntries()[0].shown);
    }

    // Switching rows and columns never makes a chart with more series than a chart holds; a chart that reads cells has no numbers of its own to switch.
    void switchingRowsAndColumnsIsHeldToTheMostSeriesAChartHas()
    {
        using namespace office::sheet;
        ChartData wide;
        for (int i = 0; i < kMostChartSeries + 1; ++i) wide.categories << QString::number(i);
        wide.seriesNames << QStringLiteral("A");
        wide.values << QVector<double>(wide.categories.size(), 1.0);
        ChartData out;
        QVERIFY(!jp::switchedChartData(wide, &out));
        wide.categories.removeLast();
        wide.values[0].removeLast();
        QVERIFY(jp::switchedChartData(wide, &out));
        QCOMPARE(int(out.seriesNames.size()), kMostChartSeries);
        QCOMPARE(out.categories, wide.seriesNames);
        office::Chart chart = chartOfData(ChartForm::Column, sampleChartData(), office::defaultTheme());
        QVERIFY(jp::chartOwnData(chart, &out));
        chart.plots[0].series[0].valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
        QVERIFY(!jp::chartOwnData(chart, &out));
    }

    // Title Text takes a line break: Enter starts a new line in its box, Ctrl+Enter is OK, Tab goes on to the buttons, and the presentation keeps the lines.
    void theTitleTextBoxTakesALineBreak()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(selectedChart(ed));
        QMenu *menu = w.chartActions()->elementsMenu(&w);
        QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
        QAction *titleText = nullptr;
        for (QAction *a : menu->findChildren<QAction *>())
            if (a->text() == QStringLiteral("Title Text…")) titleText = a;
        QVERIFY(titleText);
        bool asked = false, leaves = false, byKey = false;
        QTimer poll;
        connect(&poll, &QTimer::timeout, this, [&] {
            auto *ask = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            auto *box = ask ? ask->findChild<QPlainTextEdit *>() : nullptr;
            if (!ask) return;
            asked = true;
            if (box) {
                box->selectAll();
                QTest::keyClicks(box, QStringLiteral("Sales"));
                QTest::keyClick(box, Qt::Key_Return);
                QTest::keyClicks(box, QStringLiteral("in 2025"));
                leaves = box->tabChangesFocus();
                QTest::keyClick(box, Qt::Key_Return, Qt::ControlModifier);
                byKey = !ask->isVisible();
            }
            if (ask->isVisible()) ask->accept();
        });
        poll.start(20);
        titleText->trigger();
        poll.stop();
        QVERIFY(asked && leaves && byKey);
        QString err;
        auto back = deck::importPresentation(deck::exportPresentation(*ed->doc(), &err), &err);
        QVERIFY2(back, qPrintable(err));
        office::Chart now, again;
        QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &now) && readChartOf(*back, *chartsOn(*back).first(), &again));
        QCOMPARE(now.title.text, QStringLiteral("Sales\nin 2025"));
        QCOMPARE(again.title.text, QStringLiteral("Sales\nin 2025"));
    }

    // The Chart Parts menu has a Data Table list: the table on and off, and its four options (alone, and only while the table is on); each is one step, drawn on the slide, and kept in the file.
    void theChartPartsMenuHasADataTableAndItsOptions()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(selectedChart(ed));
        QMenu *menu = w.chartActions()->elementsMenu(&w);
        auto chart = [&] {
            office::Chart c;
            [&] { QVERIFY(readChartOf(*ed->doc(), *selectedChart(ed), &c)); }();
            return c;
        };
        QVERIFY(!chart().dataTable.present);
        QAction *keys = findChartMenuEntry(menu, QStringLiteral("dataTableMenu.Legend Keys"));
        QVERIFY(keys && !keys->isEnabled() && !keys->isChecked());
        QVERIFY(fireChartMenu(menu, QStringLiteral("dataTableMenu.Show Data Table")));
        QVERIFY(chart().dataTable.present && chart().dataTable.horzBorder && chart().dataTable.vertBorder && chart().dataTable.outline && !chart().dataTable.keys);
        keys = findChartMenuEntry(menu, QStringLiteral("dataTableMenu.Legend Keys"));
        QVERIFY(keys->isEnabled());
        QVERIFY(findChartMenuEntry(menu, QStringLiteral("dataTableMenu.Show Data Table"))->isChecked());
        QVERIFY(fireChartMenu(menu, QStringLiteral("dataTableMenu.Legend Keys")));
        QVERIFY(fireChartMenu(menu, QStringLiteral("dataTableMenu.Lines Between Columns")));
        QVERIFY(chart().dataTable.keys && !chart().dataTable.vertBorder && chart().dataTable.horzBorder);
        // it is in the file
        QString err;
        const QByteArray bytes = deck::exportPresentation(*ed->doc(), &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        office::Chart again;
        QVERIFY(readChartOf(*back, *chartsOn(*back).first(), &again));
        QVERIFY(again.dataTable.present && again.dataTable.keys && !again.dataTable.vertBorder && again.dataTable.horzBorder && again.dataTable.outline);
        // one step each: three steps back, no table
        ed->undo();
        QVERIFY(chart().dataTable.keys && chart().dataTable.vertBorder);
        ed->undo();
        QVERIFY(chart().dataTable.present && !chart().dataTable.keys);
        ed->undo();
        QVERIFY(!chart().dataTable.present);
        // a deck saved as an OpenDocument file does not keep a table: the entry is off, with the reason
        ed->setFilePath(QStringLiteral("/tmp/none.odp"));
        QAction *shown = findChartMenuEntry(menu, QStringLiteral("dataTableMenu.Show Data Table"));
        QVERIFY(shown && !shown->isEnabled() && shown->toolTip().contains(QStringLiteral("doesn't keep a data table")));
        ed->setFilePath(QStringLiteral("/tmp/none.pptx"));
        QVERIFY(findChartMenuEntry(menu, QStringLiteral("dataTableMenu.Show Data Table"))->isEnabled());
        // a pie has none
        w.act(QStringLiteral("insert.chart.pie"))->trigger();
        QMenu *pieMenu = w.chartActions()->elementsMenu(&w);
        QVERIFY(!findChartMenuEntry(pieMenu, QStringLiteral("dataTableMenu.Show Data Table")));
        ed->undo();
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 1);
        // (With JO_SHOT_DIR set: a column chart with its table, and the right-click menu of a chart.)
        if (!qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) {
            jp::applyUiTheme(1);
            ed->select(chartsOn(*ed->doc()).first()->id);
            QVERIFY(fireChartMenu(menu, QStringLiteral("dataTableMenu.Show Data Table")));
            w.resize(1280, 800);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QApplication::processEvents();
            shotOf(&w, QStringLiteral("deck-chart-data-table"));
            std::unique_ptr<QMenu> context(w.slideContextMenu());
            context->popup(w.canvas()->mapToGlobal(QPoint(380, 260)));
            QApplication::processEvents();
            shotOf(context.get(), QStringLiteral("deck-chart-context-menu"));
            context->close();
        }
    }

    // A chart's right-click menu has JeffCrunch's chart entries (Chart Data, Swap Rows and Columns, Chart Kind, Format Chart Part, and the two axes), by those names; for a chart whose numbers are not its
    // own the data entries are shown off with the reason the Chart tab gives; a shape's menu has none of them.
    void aChartsRightClickMenuHasTheChartEntries()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        const QStringList ids = {QStringLiteral("chartdesign.selectData"), QStringLiteral("chartdesign.switch"), QStringLiteral("chartdesign.changeType"), QStringLiteral("chartdesign.formatPart"),
                                 QStringLiteral("chartdesign.axisH"), QStringLiteral("chartdesign.axisV")};
        const QStringList names = {QStringLiteral("Chart Data…"), QStringLiteral("Swap Rows and Columns"), QStringLiteral("Chart Kind…"), QStringLiteral("Format Chart Part…"),
                                   QStringLiteral("Format Horizontal Axis…"), QStringLiteral("Format Vertical Axis…")};
        auto entries = [&](QMenu *menu) {
            QList<QAction *> found;
            for (const QString &id : ids) {
                QAction *one = nullptr;
                for (QAction *a : menu->actions())
                    if (a->objectName() == id) one = a;
                found << one;
            }
            return found;
        };
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        PictureItem *pic = selectedChart(ed);
        QVERIFY(pic);
        {
            std::unique_ptr<QMenu> menu(w.slideContextMenu());
            const QList<QAction *> found = entries(menu.get());
            for (int i = 0; i < ids.size(); ++i) {
                QVERIFY2(found[i], qPrintable(ids[i]));
                QCOMPARE(found[i]->text(), names[i]);
                QVERIFY2(found[i]->isEnabled(), qPrintable(ids[i]));
            }
            // (the entries are the window's own actions: one that is chosen does what the Chart tab's does)
            QVERIFY(found[0] == w.act(ids[0]));
            QVERIFY(menu->toolTipsVisible());
        }
        // a chart that reads a workbook: the data entries are off, with the reason
        QVERIFY(jp::changeChartOf(*ed->doc(), *pic, [](office::Chart &c) {
            for (office::ChartSeries &s : c.plots[0].series) s.valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
            c.externalDataId = QStringLiteral("rId9");
            return true;
        }));
        ed->select(pic->id);
        {
            std::unique_ptr<QMenu> menu(w.slideContextMenu());
            const QList<QAction *> found = entries(menu.get());
            for (int i = 0; i < 2; ++i) {
                QVERIFY2(found[i] && !found[i]->isEnabled(), qPrintable(ids[i]));
                QVERIFY2(found[i]->toolTip().contains(QStringLiteral("workbook")), qPrintable(ids[i]));
            }
            QVERIFY(found[2]->isEnabled() && found[3]->isEnabled());
        }
        // a shape has none
        auto shape = std::make_shared<ShapeItem>();
        shape->shape = QStringLiteral("rect");
        shape->rect = QRectF(600, 380, 200, 80);
        ed->surfaceItems().push_back(shape);
        ed->select(shape->id);
        QVERIFY(!selectedChart(ed));
        std::unique_ptr<QMenu> menu(w.slideContextMenu());
        for (QAction *a : entries(menu.get())) QVERIFY(!a);
    }

    // The names are JeffCrunch's: one name for one thing in every program.
    void theChartTabAndItsCommandsHaveJeffCrunchsNames()
    {
        DeckWindow w;
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(w.ribbon()->tab(QStringLiteral("Chart")));
        QVERIFY(!w.ribbon()->tab(QStringLiteral("Chart Design")));
        QCOMPARE(w.act(QStringLiteral("chartdesign.selectData"))->text(), QStringLiteral("Chart Data…"));
        QCOMPARE(w.act(QStringLiteral("chartdesign.changeType"))->text(), QStringLiteral("Chart Kind…"));
        QCOMPARE(w.act(QStringLiteral("chartdesign.switch"))->text(), QStringLiteral("Swap Rows and Columns"));
        // (the old numbered styles are Chart Styles, on the Chart Format tab; the new looks are Looks, on the Chart tab: no menu has two names, and no name is two menus)
        auto menuNames = [&](const QString &tab) {
            QSet<QString> names;
            for (QToolButton *b : w.ribbon()->tab(tab)->findChildren<QToolButton *>())
                if (b->menu() && !b->text().isEmpty()) names.insert(b->text());
            return names;
        };
        const QSet<QString> design = menuNames(QStringLiteral("Chart")), format = menuNames(QStringLiteral("Chart Format"));
        QVERIFY(design.contains(QStringLiteral("Looks")) && design.contains(QStringLiteral("Chart Parts")) && design.contains(QStringLiteral("Layouts")) && design.contains(QStringLiteral("Colors")));
        QVERIFY(format.contains(QStringLiteral("Chart Styles")));
        QVERIFY(!design.contains(QStringLiteral("Chart Styles")) && !format.contains(QStringLiteral("Looks")));
        // (the groups that fold into a button have the same names on both tabs, as they do in JeffCrunch: only menus are compared)
        QSet<QString> shared = QSet<QString>(design).intersect(format);
        for (const QString &group : {QStringLiteral("Data"), QStringLiteral("Format"), QStringLiteral("Chart Layouts")}) shared.remove(group);
        QVERIFY2(shared.isEmpty(), qPrintable(QStringList(shared.values()).join(QLatin1Char(','))));
    }

    // New numbers are new series: a filter belongs to the series that was there, and a chart always draws something; the sheet shows every series, and one that was filtered stays filtered.
    void switchingAfterFilteringLeavesSomethingDrawnAndEditDataKeepsTheFilter()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        office::sheet::ChartData data;
        data.categories = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")};
        data.seriesNames = {QStringLiteral("S1"), QStringLiteral("S2"), QStringLiteral("S3"), QStringLiteral("S4")};
        for (int s = 0; s < 4; ++s) data.values << QVector<double>{1.0 + s, 2.0 + s, 3.0 + s};
        auto pic = jp::makeChartObject(*ed->doc(), office::sheet::ChartForm::Column, data, QRectF(100, 100, 400, 250));
        QVERIFY(pic);
        ed->surfaceItems().push_back(pic);
        ed->select(pic->id);
        ChartDesign *design = w.chartActions()->design();
        for (int i = 0; i < 3; ++i) QVERIFY(design->setSeriesShown(i, false));
        QVERIFY(design->switchRowsAndColumns());
        const auto entries = design->filterEntries();
        QCOMPARE(int(entries.size()), 3);
        for (const auto &e : entries) QVERIFY(e.shown);
        QVERIFY(design->setSeriesShown(0, false));
        // (a chart made here has its workbook: Edit Data opens its sheet, whose cells are the same series, so what is filtered stays filtered)
        withDialog([&] { design->editData(); }, QStringLiteral("chartSheetDialog"), [](QDialog *) {});
        int hidden = 0;
        for (const auto &e : design->filterEntries()) hidden += e.shown ? 0 : 1;
        QCOMPARE(hidden, 1);
    }

    // The numbers of a chart that another program saved with its workbook (c:f references and c:externalData) or that is too big to edit here are not edited: the commands are off, the tooltip says why,
    // and a command that is made anyway says it.
    void aChartWhoseNumbersAreNotItsOwnHasItsDataCommandsOffWithTheReason()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        QVERIFY(w.act(QStringLiteral("chartdesign.switch"))->isEnabled());
        QCOMPARE(w.act(QStringLiteral("chartdesign.switch"))->toolTip(), w.act(QStringLiteral("chartdesign.switch"))->text());
        PictureItem *pic = selectedChart(ed);
        QVERIFY(pic);
        QVERIFY(jp::changeChartOf(*ed->doc(), *pic, [](office::Chart &c) {
            for (office::ChartSeries &s : c.plots[0].series) {
                s.valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
                s.categoryRef = QStringLiteral("Sheet1!$A$2:$A$4");
                s.nameRef = QStringLiteral("Sheet1!$B$1");
            }
            c.externalDataId = QStringLiteral("rId9");
            return true;
        }));
        ed->select(pic->id);
        w.chartActions()->refresh();
        const char *ids[] = {"chart.editData", "chartdesign.editData", "chartdesign.selectData", "chartdesign.switch"};
        for (const char *id : ids) {
            QVERIFY2(!w.act(QString::fromLatin1(id))->isEnabled(), id);
            QVERIFY2(w.act(QString::fromLatin1(id))->toolTip().contains(QStringLiteral("workbook")), id);
        }
        QVERIFY(w.act(QStringLiteral("chartdesign.changeType"))->isEnabled());
        // (the old Edit Data command, asked for anyway, says why)
        w.chartActions()->design()->editData();
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("workbook")));
        // A chart past what a chart made here holds (25 series) has them off too, with the limit in the reason.
        w.act(QStringLiteral("insert.chart.column"))->trigger();
        PictureItem *big = selectedChart(ed);
        QVERIFY(big && big != pic);
        QVERIFY(jp::changeChartOf(*ed->doc(), *big, [](office::Chart &c) {
            while (c.plots[0].series.size() < office::sheet::kMostChartSeries + 1) c.plots[0].series.append(c.plots[0].series.last());
            return true;
        }));
        ed->select(big->id);
        w.chartActions()->refresh();
        for (const char *id : ids) {
            QVERIFY2(!w.act(QString::fromLatin1(id))->isEnabled(), id);
            QVERIFY2(w.act(QString::fromLatin1(id))->toolTip().contains(QString::number(office::sheet::kMostChartSeries)), id);
        }
        QVERIFY(!jp::chartOwnData(office::Chart(), nullptr));
    }

    // Select Data: after Swap Rows and Columns the series that were unchecked are left out, and a series nobody named stays unnamed.
    void selectDataSwapLeavesOutUncheckedSeriesAndKeepsUnnamedOnesUnnamed()
    {
        office::sheet::ChartData data;
        data.categories = {QStringLiteral("a"), QStringLiteral("b")};
        data.seriesNames = {QString(), QStringLiteral("Named"), QStringLiteral("Gone")};
        data.values = {{1, 2}, {3, 4}, {5, 6}};
        SelectChartDataDialog dialog(data);
        dialog.setSeriesChecked(2, false);
        dialog.switchRowsAndColumns();
        const office::sheet::ChartData made = dialog.result();
        QCOMPARE(made.seriesNames, (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
        QCOMPARE(made.categories, (QStringList{QString(), QStringLiteral("Named")}));
        QCOMPARE(dialog.seriesShown(), 2);
        QVERIFY(dialog.seriesChecked(0) && dialog.seriesChecked(1));
    }

    // The buttons stand outside the chart (at its left when there is no room at its right), clear of its handles, and say when a mouse button was let go.
    void theChartButtonsStandClearOfTheChartAndSayWhenAMouseButtonIsReleased()
    {
        QWidget view;
        view.resize(400, 300);
        ChartDesign *design = nullptr;
        struct Host : ChartDesignHost {
            QWidget *chartParent() override { return nullptr; }
            bool chartNow(office::Chart *) override { return false; }
            office::Theme chartTheme() override { return office::Theme(); }
            bool changeChart(const QString &, const std::function<void(office::Chart *)> &) override { return false; }
            void chartNotice(const QString &, const QString &, bool) override {}
        } host;
        design = new ChartDesign(&host, &view);
        ChartButtons buttons(design, &view, [](const QString &) { return QIcon(); });
        auto clear = [&](const QRect &chart) {
            buttons.place(chart);
            for (QToolButton *b : {buttons.elements(), buttons.looks(), buttons.filters()}) {
                QVERIFY(b->isVisible() || !view.isVisible());
                QVERIFY2(!b->geometry().intersects(chart.adjusted(-6, -6, 6, 6)), "a button is over the chart or its handles");
            }
        };
        view.show();
        clear(QRect(20, 40, 200, 150));    // room at the right
        QVERIFY(buttons.elements()->x() > 220);
        clear(QRect(150, 40, 245, 150));   // none at the right: at the left
        QVERIFY(buttons.elements()->x() + buttons.elements()->width() < 150);
        QSignalSpy released(&buttons, &ChartButtons::released);
        QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QTRY_COMPARE(released.count(), 1);
    }

    // A chart made here is a chart part in the .pptx, and opens as a chart that can be changed, with the same data.
    void pptxKeepsTheChartAsAChartPart()
    {
        auto d = deckWithChart(office::sheet::ChartForm::Line);
        PictureItem *made = chartsOn(*d).first();
        made->rotation = 15;
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(';')));
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        const QByteArray part = pkg.part(QStringLiteral("/ppt/charts/chart1.xml"));
        QVERIFY(part.contains("<c:chartSpace"));
        QVERIFY(part.contains("<c:lineChart"));
        QVERIFY(pkg.part(QStringLiteral("/ppt/slides/slide1.xml")).contains("drawingml/2006/chart"));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const QVector<PictureItem *> charts = chartsOn(*back);
        QCOMPARE(int(charts.size()), 1);
        QCOMPARE(charts[0]->rect, made->rect);
        QCOMPARE(charts[0]->rotation, 15.0);
        const office::sheet::ChartInfo info = jp::chartInfoOfPicture(*back, *charts[0]);
        QVERIFY(info.valid);
        QCOMPARE(info.form, office::sheet::ChartForm::Line);
        QCOMPARE(info.data.categories, office::sheet::sampleChartData().categories);
        QCOMPARE(info.data.values, office::sheet::sampleChartData().values);
        QVERIFY(info.dataEditable);
        // It can be changed after it was opened, and saved again as the changed chart.
        QVERIFY(jp::changeChartOf(*back, *charts[0], [](office::Chart &c) { return office::sheet::chartSetTitle(c, true, QStringLiteral("Again")); }));
        const QByteArray again = deck::exportPresentation(*back, &err);
        auto third = deck::importPresentation(again, &err);
        QVERIFY(third);
        QCOMPARE(int(chartsOn(*third).size()), 1);
        QCOMPARE(jp::chartInfoOfPicture(*third, *chartsOn(*third).first()).title, QStringLiteral("Again"));
        // A chart read and not changed is written as it was read.
        auto plain = deck::importPresentation(bytes, &err);
        QCOMPARE(office::Package().read(deck::exportPresentation(*plain, &err)), true);
    }

    // A .odp has no chart that opens as one here: the chart is a picture, and the copy report says so.
    void odpSavesAPictureAndNamesIt()
    {
        auto d = deckWithChart();
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.join(QLatin1Char(' ')).contains(QStringLiteral("Charts are saved as pictures")), qPrintable(skipped.join(';')));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY(back);
        QVERIFY(chartsOn(*back).isEmpty());
        int pictures = 0;
        for (const ItemPtr &it : back->pages[0]->items) pictures += it->type() == ItemType::Picture;
        QVERIFY(pictures >= 1);
    }

    // PDF output draws the chart as vector paths and text, not as an image.
    void pdfHoldsTheChartAsPaths()
    {
        auto d = deckWithChart(office::sheet::ChartForm::ColumnStacked);
        QString err;
        const QByteArray pdf = pdfOf(*d, &err);
        QVERIFY2(!pdf.isEmpty(), qPrintable(err));
        QVERIFY(!pdf.contains("/Subtype /Image"));
        const QByteArray content = pdfContent(pdf);
        QVERIFY(content.contains(" m\n"));   // drawn as paths: a move to, then lines and curves
        QVERIFY(content.contains(" l\n") || content.contains(" c\n"));
    }

    // The most charts a file holds as charts: past them the pictures stay and the parts go.
    void aFileHoldsOnlySoManyCharts()
    {
        auto d = deck::newPresentation();
        for (int i = 0; i < office::sheet::kMostChartsInFile + 5; ++i) d->pages[0]->items.push_back(jp::makeChartObject(*d, office::sheet::ChartForm::Pie, office::sheet::sampleChartData(), QRectF(10 + i, 10, 120, 80)));
        QCOMPARE(int(chartsOn(*d).size()), office::sheet::kMostChartsInFile + 5);
        auto copy = std::make_unique<Document>();
        copy->fromJson(d->toJson());
        QCOMPARE(int(chartsOn(*copy).size()), office::sheet::kMostChartsInFile);
        // A part of a chart that has more series or points than a chart object keeps is not read as a chart.
        PictureItem *one = chartsOn(*copy).first();
        office::Chart big;
        QVERIFY(jp::readChartOf(*copy, *one, &big));
        // (a copy: resize() may move the list, and a reference to its own first item would then be to freed memory)
        const office::ChartSeries first = big.plots[0].series[0];
        big.plots[0].series.resize(jp::kMostChartObjectSeries + 1, first);
        PictureItem wide = *one;
        wide.chartXml = office::writeChartPart(big);
        QVERIFY(!jp::readChartOf(*copy, wide, nullptr));
    }

    // The words of the chart dialogs and commands were moved out of the word processor's window into the shared ones: in every language the new context holds the translation the old one had.
    void movedChartTextKeepsItsTranslations()
    {
        const QStringList moved = {
            "Chart Title", "Words for the title of the chart:", "Title of the Axis of Values", "Title of the Axis of Categories", "Words for the title of the axis (leave empty for none):", "Chart Data",
            "Add Row", "Add Column", "Remove Last Row", "Remove Last Column", "Row %1 has a cell that is not a number, so the data was not changed.",
            "The first column holds the words under the points. The first row holds the names of the series. The other cells are numbers."};
        const QStringList commands = {"Column", "Stacked Column", "100% Stacked Column", "Bar", "Stacked Bar", "Line", "Line with Markers", "Pie", "Doughnut", "Area", "Stacked Area", "Scatter",
                                      "Edit Data\u2026", "Edit Chart Title\u2026", "Axis of Values", "Axis of Categories", "Title of the Axis of Values\u2026", "Title of the Axis of Categories\u2026",
                                      "Major Gridlines of Values", "Minor Gridlines of Values", "Major Gridlines of Categories", "Style %1", "Data Labels", "No Legend", "Legend at Right",
                                      "Legend at Top", "Legend at Left", "Legend at Bottom", "Chart Title"};
        int checked = 0;
        for (const char *lang : {"de", "es", "fr", "it", "nl", "pt_BR", "pt_PT"}) {
            QFile ts(QStringLiteral(JD_SOURCE_DIR "/translations/jeffoffice_%1.ts").arg(QLatin1String(lang)));
            QVERIFY(ts.open(QIODevice::ReadOnly));
            QHash<QString, QString> made;   // (context, a tab, and the text) to what it was translated to
            QXmlStreamReader xml(&ts);
            QString context, source;
            while (!xml.atEnd()) {
                xml.readNext();
                if (!xml.isStartElement()) continue;
                if (xml.name() == QLatin1String("name")) context = xml.readElementText();
                else if (xml.name() == QLatin1String("source")) source = xml.readElementText();
                else if (xml.name() == QLatin1String("translation") && xml.attributes().value(QLatin1String("type")) != QLatin1String("vanished")) made.insert(context + QLatin1Char('\t') + source, xml.readElementText(QXmlStreamReader::SkipChildElements));
            }
            QVERIFY(!xml.hasError());
            auto check = [&](const QString &from, const QString &to, const QStringList &texts) {
                for (const QString &text : texts) {
                    const QString was = made.value(from + QLatin1Char('\t') + text);
                    if (was.isEmpty()) continue;   // (a language that never had it)
                    ++checked;
                    QVERIFY2(made.value(to + QLatin1Char('\t') + text) == was, qPrintable(QStringLiteral("%1: \"%2\" is not translated in %3").arg(QLatin1String(lang), text, to)));
                }
            };
            check(QStringLiteral("jp::WriteWindow"), QStringLiteral("jp::ChartDialogs"), moved);
            check(QStringLiteral("jp::WriteWindow"), QStringLiteral("jp::ChartActions"), commands);
        }
        QVERIFY2(checked > 100, qPrintable(QString::number(checked)));
    }

    // The chart of the imported sample (it has a workbook and shapes over it), as a slide's picture.
    static PictureItem *importedChart(Document &d, int slide = 0)
    {
        const QVector<PictureItem *> charts = chartsOn(d, slide);
        return charts.isEmpty() ? nullptr : charts.first();
    }

    static QString slideXml(const QByteArray &bytes)
    {
        office::Package pkg;
        return pkg.read(bytes) ? QString::fromUtf8(pkg.part(QStringLiteral("/ppt/slides/slide1.xml"))) : QString();
    }

    // A chart opened from a file is read again, after a resize or an edit, with the theme and the color map of its slide: on a dark master its words stay light.
    void aChartKeepsItsColorsAfterAResize()
    {
        Parts p = chartPptx();
        QByteArray master = p.data["/ppt/slideMasters/slideMaster1.xml"].xml;
        QVERIFY(master.contains("bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\""));
        master.replace("bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\"", "bg1=\"dk1\" tx1=\"lt1\" bg2=\"dk2\" tx2=\"lt2\"");
        p.data["/ppt/slideMasters/slideMaster1.xml"].xml = master;
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        PictureItem *chart = importedChart(*d);
        QVERIFY(chart);
        office::Chart before;
        QVERIFY(jp::readChartOf(*d, *chart, &before));
        QVERIFY2(before.textColor.lightness() > 128, "the words of a chart on a dark master are light");
        chart->rect.setWidth(chart->rect.width() + 100);
        QVERIFY(jp::redrawResizedCharts(*d));
        office::Chart after;
        QVERIFY(jp::readChartOf(*d, *chart, &after));
        QCOMPARE(after.textColor, before.textColor);
        QVERIFY(after.textColor.lightness() > 128);
    }

    // A chart copied to another slide has no workbook or shapes over it to name; one that is changed in kind keeps the ones it has.
    void aPastedChartNamesNoWorkbookAndAChangeOfKindKeepsIt()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        PictureItem *chart = importedChart(*d);
        QVERIFY(chart);
        // A copy of it on the slide (a paste makes a new object with its own number: nothing the file kept is its own).
        ItemPtr copy = chart->clone();
        copy->id = newId();
        copy->sourceId = 0;
        copy->rect.translate(40, 40);
        d->pages[0]->items.push_back(copy);
        // The chart is changed to a pie: its workbook and shapes stay.
        QVERIFY(jp::changeChartOf(*d, *chart, [&](office::Chart &c) { return office::sheet::chartSetForm(c, office::sheet::ChartForm::Pie, jp::chartThemeOfPicture(*d, *chart)); }));
        QVERIFY(chart->chartXml.contains("externalData"));
        QVERIFY(chart->chartXml.contains("userShapes"));
        // What the chart editor's menus add (a title with its words, a legend below) is kept with the workbook too.
        QVERIFY(jp::changeChartOf(*d, *chart, [](office::Chart &c) {
            office::sheet::setChartTitleText(&c, QStringLiteral("Kept title"));
            office::sheet::setLegend(&c, QStringLiteral("b"));
            return true;
        }));
        QVERIFY(chart->chartXml.contains("Kept title") && chart->chartXml.contains("externalData") && chart->chartXml.contains("userShapes"));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        int withWorkbook = 0, without = 0;
        for (const QString &name : pkg.partNames()) {
            if (!name.startsWith(QStringLiteral("/ppt/charts/chart"))) continue;
            const QByteArray part = pkg.part(name);
            if (part.contains("<c:pieChart")) {
                // Whichever names the workbook has the link in its relationships; the one that does not says nothing of it.
                const bool names = part.contains("externalData");
                if (names) {
                    ++withWorkbook;
                    QVERIFY(!pkg.relationshipsOfType(name, QStringLiteral("/package")).isEmpty());
                    QVERIFY(!pkg.relationshipsOfType(name, QStringLiteral("/chartUserShapes")).isEmpty());
                } else {
                    ++without;
                    QVERIFY(!part.contains("userShapes"));
                }
            } else {
                // The copy is a column chart still: it names nothing.
                QVERIFY2(!part.contains("externalData") && !part.contains("userShapes"), qPrintable(name));
                ++without;
            }
        }
        QCOMPARE(withWorkbook, 1);
        QCOMPARE(without, 1);
        QVERIFY(pkg.hasPart(QStringLiteral("/ppt/embeddings/Sheet1.xlsx")));
        // Every link a chart part names is there.
        for (const QString &name : pkg.partNames())
            if (name.startsWith(QStringLiteral("/ppt/charts/chart")))
                for (const office::Relationship &r : pkg.relationships(name)) QVERIFY2(r.external || pkg.hasPart(r.target), qPrintable(r.target));
    }

    // ---- the numbers of a chart another program saved with its workbook
    // The sample chart with a workbook that is a workbook (the cells its references name) and a second series that reads its own column.
    static Parts workbookChartPptx(const QByteArray &book = jp::testing::salesBook())
    {
        Parts p = chartPptx();
        QString chart = QString::fromUtf8(p.data["/ppt/charts/chart1.xml"].xml);
        const int second = chart.indexOf(QStringLiteral("<c:ser>"), chart.indexOf(QStringLiteral("<c:ser>")) + 1);
        QString tail = chart.mid(second);
        tail.replace(QStringLiteral("$B$"), QStringLiteral("$C$"));
        p.data["/ppt/charts/chart1.xml"].xml = (chart.left(second) + tail).toUtf8();
        p.data["/ppt/embeddings/Sheet1.xlsx"].xml = book;
        return p;
    }

    // Edit Data on such a chart is the grid of the cells: values and names change in the workbook and in the chart, as one step; saved, the workbook part is the new workbook (and only it), the chart
    // part has the new numbers, and both read again.
    void theNumbersOfAChartWithItsWorkbookAreEditedAsOneStepAndSavedInBoth()
    {
        QString err;
        auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        Editor *ed = w.editor();
        ed->setCurrentPage(0);
        PictureItem *pic = chartsOn(*ed->doc()).first();
        ed->select(pic->id);
        w.chartActions()->refresh();
        // The commands that change numbers and names are on, and so are Add Series, Remove Series, and Swap Rows and Columns (the cells are plain, in a block); the list of series says why it is off.
        QVERIFY(w.act(QStringLiteral("chartdesign.editData"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("chart.editData"))->isEnabled());
        for (const char *id : {"chartdesign.switch", "chartdesign.addSeries", "chartdesign.removeSeries"}) QVERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);
        QVERIFY(!w.act(QStringLiteral("chartdesign.selectData"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("chartdesign.selectData"))->toolTip().contains(QStringLiteral("workbook")));
        const QByteArray bookBefore = jp::chartWorkbookOf(*ed->doc(), *pic);
        QVERIFY(bookBefore.startsWith("PK"));
        // Refreshing the commands again and again, with the same chart selected, opens its workbook no more.
        const qint64 opened = office::sheet::embeddedWorkbooksOpenedForTest();
        const qint64 said = jp::chartInfosMadeForTest();
        for (int i = 0; i < 12; ++i) {
            w.chartActions()->refresh();
            QVERIFY(w.chartActions()->design()->dataProblem().isEmpty());
            QVERIFY(!w.chartActions()->design()->structureProblem().isEmpty());
        }
        QCOMPARE(office::sheet::embeddedWorkbooksOpenedForTest() - opened, qint64(0));
        QCOMPARE(jp::chartInfosMadeForTest() - said, qint64(0));
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *dlg) {
            const jp::testing::SheetCells cells(dlg);
            QVERIFY(cells.session());
            const jp::testing::SheetCells *table = &cells;
            QCOMPARE(table->rows(), 4);
            QCOMPARE(table->columns(), 3);
            QCOMPARE(table->text(0, 1), QStringLiteral("Sales"));
            QCOMPARE(table->text(2, 0), QStringLiteral("Q2"));
            QCOMPARE(table->text(3, 2), QStringLiteral("6"));
            table->item(2, 1)->setText(QStringLiteral("42"));
            table->item(0, 2)->setText(QStringLiteral("Expenses"));
        });
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *pic) != bookBefore);
        office::Chart now;
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &now));
        QCOMPARE(now.plots[0].series[0].values, (QVector<double>{1, 42, 3}));
        QCOMPARE(now.plots[0].series[1].name, QStringLiteral("Expenses"));
        QVERIFY(jp::chartInfoOfPicture(*ed->doc(), *pic).dataEditable);
        // One step: Undo puts back the chart and the workbook, Redo the edit.
        ed->undo();
        pic = chartsOn(*ed->doc()).first();
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *pic), bookBefore);
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &now));
        QCOMPARE(now.plots[0].series[0].values, (QVector<double>{10, 20, 40}));
        ed->redo();
        pic = chartsOn(*ed->doc()).first();
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &now));
        QCOMPARE(now.plots[0].series[0].values, (QVector<double>{1, 42, 3}));
        // Saved: one workbook part, the new one, which opens as a workbook with the new numbers; the chart part names the same cells with the new values; and it all reads again.
        const QByteArray bytes = deck::exportPresentation(*ed->doc(), &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        int books = 0;
        for (const QString &name : pkg.partNames())
            if (name.endsWith(QStringLiteral(".xlsx"))) ++books;
        QCOMPARE(books, 1);
        const QByteArray book = pkg.part(QStringLiteral("/ppt/embeddings/Sheet1.xlsx"));
        office::sheet::ChartData cells;
        office::Chart saved;
        QVERIFY(office::readChart(pkg.part(QStringLiteral("/ppt/charts/chart1.xml")), office::defaultTheme(), office::ColorMap(), &saved));
        QCOMPARE(saved.plots[0].series[0].values, (QVector<double>{1, 42, 3}));
        QCOMPARE(saved.plots[0].series[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QVERIFY2(office::sheet::embeddedChartProblem(saved, book, &cells).isEmpty(), qPrintable(office::sheet::embeddedChartProblem(saved, book)));
        QCOMPARE(cells.values[0], (QVector<double>{1, 42, 3}));
        QCOMPARE(cells.seriesNames[1], QStringLiteral("Expenses"));
        // (the workbook opens as a workbook with the numbers, as JeffCrunch reads it)
        office::Package inner;
        QVERIFY(inner.readLazy(book));
        office::sheet::Workbook wb;
        QVERIFY(wb.open(inner));
        office::sheet::Sheet sheet;
        QVERIFY(wb.readSheet(0, &sheet));
        const std::optional<office::sheet::Cell> cell = sheet.cells.find(2, 1);
        QVERIFY(cell && cell->number == 42);
        auto again = deck::importPresentation(bytes, &err);
        QVERIFY2(again, qPrintable(err));
        PictureItem *back = chartsOn(*again).first();
        QCOMPARE(jp::chartWorkbookOf(*again, *back), book);
        QVERIFY(jp::chartInfoOfPicture(*again, *back).dataEditable);
        QCOMPARE(jp::chartInfoOfPicture(*again, *back).data.values[0], (QVector<double>{1, 42, 3}));
    }

    // ---- a bubble chart another program saved with its workbook (Dec 2)
    // The sheet holds x numbers in A, y numbers in B, sizes in C, a word of the other program's in E9, and a part of its own; the chart part is written here from the model, so that it is one
    // this program keeps whole. `loss` is put into it before the x numbers when the chart is to have something that would be lost.
    static Parts foreignBubblePptx(const QByteArray &loss, QByteArray *book)
    {
        using namespace jp::testing;
        Parts p = chartPptx();
        office::sheet::ChartData data;
        data.categories = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4")};
        data.seriesNames = {QStringLiteral("Sales"), QStringLiteral("Sales size")};
        data.values = {QVector<double>{8, 3, 1, 2}, QVector<double>{5, 6, 7, 8}};
        office::Chart chart = office::sheet::chartOfData(office::sheet::ChartForm::Bubble, data, office::defaultTheme());
        office::ChartSeries &s = chart.plots[0].series[0];
        s.nameRef = QStringLiteral("Sheet1!$B$1");
        s.xRef = QStringLiteral("Sheet1!$A$2:$A$5");
        s.valueRef = QStringLiteral("Sheet1!$B$2:$B$5");
        s.sizeRef = QStringLiteral("Sheet1!$C$2:$C$5");
        chart.externalDataId = QStringLiteral("rId1");
        QByteArray part = office::writeChartPart(chart);
        if (!loss.isEmpty()) part.replace("<c:xVal>", loss + "<c:xVal>");
        p.data["/ppt/charts/chart1.xml"].xml = part;
        *book = bookOf(bookRow(1, {bookText(QStringLiteral("A1"), QStringLiteral("x")), bookText(QStringLiteral("B1"), QStringLiteral("Sales")), bookText(QStringLiteral("C1"), QStringLiteral("Size"))})
                           + bookRow(2, {bookNumber(QStringLiteral("A2"), 1), bookNumber(QStringLiteral("B2"), 8), bookNumber(QStringLiteral("C2"), 5)})
                           + bookRow(3, {bookNumber(QStringLiteral("A3"), 2), bookNumber(QStringLiteral("B3"), 3), bookNumber(QStringLiteral("C3"), 6)})
                           + bookRow(4, {bookNumber(QStringLiteral("A4"), 3), bookNumber(QStringLiteral("B4"), 1), bookNumber(QStringLiteral("C4"), 7)})
                           + bookRow(5, {bookNumber(QStringLiteral("A5"), 4), bookNumber(QStringLiteral("B5"), 2), bookNumber(QStringLiteral("C5"), 8)})
                           + bookRow(9, {bookText(QStringLiteral("E9"), QStringLiteral("the other program's note"))}));
        p.data["/ppt/embeddings/Sheet1.xlsx"].xml = *book;
        return p;
    }

    // The cells of a saved workbook's sheet part, as the text of each cell's element, by name.
    static QMap<QString, QString> sheetCells(const QByteArray &book)
    {
        QMap<QString, QString> cells;
        office::Package inner;
        if (!inner.readLazy(book)) return cells;
        const QString xml = QString::fromUtf8(inner.part(QStringLiteral("/xl/worksheets/sheet1.xml")));
        static const QRegularExpression cell(QStringLiteral("<c r=\"([A-Z]+[0-9]+)\"[^>]*?(?:/>|>(.*?)</c>)"));
        for (auto it = cell.globalMatch(xml); it.hasNext();) {
            const auto m = it.next();
            cells.insert(m.captured(1), m.captured(2));
        }
        return cells;
    }

    // A bubble chart of another program whose numbers are plain cells is followed like ours: an x, a y, and a size are edited, and saved and read again only those cells and their cached numbers
    // change; everything else the other program wrote (its note cell, its part) is still there.
    void aBubbleChartOfAnotherProgramIsEditedThroughItsCells()
    {
        QByteArray book;
        QString err;
        auto d = deck::importPresentation(pack(foreignBubblePptx(QByteArray(), &book)), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        Editor *ed = w.editor();
        ed->setCurrentPage(0);
        PictureItem *pic = chartsOn(*ed->doc()).first();
        ed->select(pic->id);
        w.chartActions()->refresh();
        QVERIFY(w.act(QStringLiteral("chartdesign.editData"))->isEnabled());
        office::sheet::ChartInfo info = jp::selectedChartInfo(ed);
        QVERIFY(info.dataEditable && info.dataFromWorkbook);
        QCOMPARE(info.data.categories, (QStringList{QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4")}));
        QCOMPARE(info.data.values[1], (QVector<double>{5, 6, 7, 8}));
        office::sheet::ChartData edited = info.data;
        edited.categories[1] = QStringLiteral("2.5");
        edited.values[0][2] = 77;
        edited.values[1][3] = 99;
        QVERIFY(jp::changeSelectedChartData(ed, QStringLiteral("Edit Data"), edited));
        const QByteArray bytes = deck::exportPresentation(*ed->doc(), &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        const QByteArray saved = pkg.part(QStringLiteral("/ppt/embeddings/Sheet1.xlsx"));
        QMap<QString, QString> was = sheetCells(book), now = sheetCells(saved);
        QVERIFY(was.size() >= 14);
        QCOMPARE(now.keys(), was.keys());
        QStringList changed;
        for (auto it = was.cbegin(); it != was.cend(); ++it)
            if (now.value(it.key()) != it.value()) changed << it.key();
        QCOMPARE(changed, (QStringList{QStringLiteral("A3"), QStringLiteral("B4"), QStringLiteral("C5")}));
        QVERIFY(now.value(QStringLiteral("A3")).contains(QStringLiteral("2.5")));
        QVERIFY(now.value(QStringLiteral("B4")).contains(QStringLiteral("77")));
        QVERIFY(now.value(QStringLiteral("C5")).contains(QStringLiteral("99")));
        office::Package inner;
        QVERIFY(inner.readLazy(saved));
        QVERIFY(inner.part(QStringLiteral("/docProps/custom-note.xml")).contains("kept as it is"));
        // the chart part has the new numbers and the same references, and nothing else of the chart differs
        office::Chart back;
        QVERIFY(office::readChart(pkg.part(QStringLiteral("/ppt/charts/chart1.xml")), office::defaultTheme(), office::ColorMap(), &back));
        const office::ChartSeries &s = back.plots[0].series[0];
        QCOMPARE(s.xValues, (QVector<double>{1, 2.5, 3, 4}));
        QCOMPARE(s.values, (QVector<double>{8, 3, 77, 2}));
        QCOMPARE(s.sizes, (QVector<double>{5, 6, 7, 99}));
        QCOMPARE(s.xRef, QStringLiteral("Sheet1!$A$2:$A$5"));
        QCOMPARE(s.sizeRef, QStringLiteral("Sheet1!$C$2:$C$5"));
    }

    // A chart that is refused is refused with a reason, in the tooltip of each command and in the notice of Edit Data: a bubble chart of another program with a part this program would lose has
    // no numbers to change here, and says that, never an empty sentence.
    void everyRefusalOfAChartsNumbersHasAReason()
    {
        QByteArray book;
        QString err;
        auto d = deck::importPresentation(pack(foreignBubblePptx(QByteArray("<c:pictureOptions><c:pictureFormat val=\"stack\"/></c:pictureOptions>"), &book)), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        Editor *ed = w.editor();
        ed->setCurrentPage(0);
        PictureItem *pic = chartsOn(*ed->doc()).first();
        ed->select(pic->id);
        w.chartActions()->refresh();
        QVERIFY(!jp::selectedChartInfo(ed).dataEditable);
        QVERIFY(!jp::chartIsChangeable(*ed->doc(), *pic));
        for (const char *id : {"chart.editData", "chartdesign.editData", "chartdesign.selectData", "chartdesign.switch"}) {
            QVERIFY2(!w.act(QString::fromLatin1(id))->isEnabled(), id);
            QVERIFY2(!w.act(QString::fromLatin1(id))->toolTip().isEmpty() && w.act(QString::fromLatin1(id))->toolTip() != w.act(QString::fromLatin1(id))->text(), id);
        }
        QVERIFY(!w.chartActions()->design()->dataRefusal().isEmpty());
        // every branch of the reasons of the numbers: none of them is empty
        using namespace jp::office::sheet;
        office::Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), office::defaultTheme());
        QVector<office::Chart> refused;
        refused << office::Chart();                                      // no series
        office::Chart pivot = chart;
        pivot.pivotName = QStringLiteral("PivotTable1");
        refused << pivot;
        office::Chart cells = chart;
        cells.plots[0].series[0].valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
        refused << cells;                                                // reads cells, no workbook
        office::Chart kept = chart;
        kept.externalDataId = QStringLiteral("rId1");
        refused << kept;                                                 // a workbook that is not there
        for (const office::Chart &c : refused) {
            const QString why = chartDataProblem(c, nullptr, QByteArray());
            QVERIFY2(!why.isEmpty(), qPrintable(why));
        }
        QVERIFY(!chartDataProblem(kept, nullptr, QByteArray("not a workbook")).isEmpty());
        ChartData bad = sampleChartData(ChartForm::Column);
        QVector<ChartData> grids{ChartData(), bad, bad, bad};
        grids[1].values = {QVector<double>{1}};
        grids[2].values[0].resize(1);
        grids[3].values[0][0] = std::numeric_limits<double>::infinity();
        for (const ChartData &g : grids) QVERIFY(!chartDataRefusal(g).isEmpty());
    }

    // ---- copies of a chart that has a workbook (Dec 1): copy and paste, Duplicate Slide, slides pasted in another presentation, and Reuse Slides keep the workbook for each copy
    // What the clipboard holds is put back as it was found.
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
    static int editableChartsIn(const Document &d)
    {
        int n = 0;
        for (int s = 0; s < d.pages.size(); ++s)
            for (PictureItem *c : chartsOn(d, s))
                if (jp::chartInfoOfPicture(d, *c).dataEditable) ++n;
        return n;
    }

    static int chartsIn(const Document &d)
    {
        int n = 0;
        for (int s = 0; s < d.pages.size(); ++s) n += int(chartsOn(d, s).size());
        return n;
    }

    // Insert > Chart > From File (Dec 2): a chart of a document goes in as ONE step with its workbook, on the slide being edited; it is edited in the grid and saved in the .pptx with its workbook, which
    // reads again; one of a kind that is not drawn is said no.
    void aChartFromAFileComesWithItsWorkbookAndIsSavedInThePptx()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("doc.docx"), jp::testing::documentWithCharts(2)), 1);
        DeckWindow w;
        Editor *ed = w.editor();
        QVERIFY(w.act(QStringLiteral("insert.chart.fromFile"))->isEnabled());
        const int stepsBefore = ed->undoStack()->count();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.listed, (QStringList{QStringLiteral("Chart 1, Paragraph 2"), QStringLiteral("Chart 2, Paragraph 4")}));
        QCOMPARE(ed->undoStack()->count(), stepsBefore + 1);
        PictureItem *pic = jp::selectedChart(ed);
        QVERIFY(pic);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *pic), jp::testing::salesBook());
        office::Chart chart;
        QVERIFY(jp::readChartOf(*ed->doc(), *pic, &chart));
        QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{1, 2, 3}));
        ed->undo();
        QVERIFY(chartsOn(*ed->doc(), ed->currentPage()).isEmpty());
        ed->redo();
        pic = chartsOn(*ed->doc(), ed->currentPage()).last();
        ed->select(pic->id);
        w.chartActions()->refresh();
        QVERIFY(jp::chartInfoOfPicture(*ed->doc(), *pic).dataEditable);
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *dlg) {
            const jp::testing::SheetCells cells(dlg);
            QVERIFY(cells.session());
            const jp::testing::SheetCells *table = &cells;
            QVERIFY(table->rows() >= 4 && table->columns() >= 3);
            QVERIFY(!table->text(0, 1).isEmpty() && !table->text(1, 0).isEmpty());
            table->item(2, 2)->setText(QStringLiteral("77"));
        });
        const QString saved = dir.filePath(QStringLiteral("out.pptx"));
        QVERIFY(w.saveTo(saved));
        DeckWindow back;
        QVERIFY(back.openFile(saved));
        const QVector<PictureItem *> charts = chartsOn(*back.editor()->doc(), back.editor()->currentPage());
        QCOMPARE(int(charts.size()), 1);
        const office::sheet::ChartInfo info = jp::chartInfoOfPicture(*back.editor()->doc(), *charts.first());
        QVERIFY(info.dataEditable);
        QCOMPARE(info.data.values[1], (QVector<double>{4, 77, 6}));
        QVERIFY(!jp::chartWorkbookOf(*back.editor()->doc(), *charts.first()).isEmpty());
    }

    // Edit Data opens the workbook's sheet: a formula in a cell the chart reads gives the chart its result, as ONE step with the workbook (one Undo gives back both); Cancel changes nothing; the main
    // presentation format keeps the workbook with its formula and the chart's numbers, and a copy is left for the other program when JO_REF_DIR names a folder.
    void aFormulaInAChartsWorkbookIsOneStepAndIsSavedInThePptx()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString err;
        auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        Editor *ed = w.editor();
        ed->setCurrentPage(0);
        PictureItem *pic = chartsOn(*ed->doc()).first();
        ed->select(pic->id);
        w.chartActions()->refresh();
        const QByteArray before = jp::chartWorkbookOf(*ed->doc(), *pic);
        auto values = [&] {
            office::Chart c;
            return jp::readChartOf(*ed->doc(), *chartsOn(*ed->doc()).first(), &c) ? c.plots[0].series[0].values : QVector<double>();
        };
        int steps = ed->undoStack()->count();
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [](QDialog *dlg) {
            jp::testing::SheetCells(dlg).item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10"));
        }, false);
        QCOMPARE(ed->undoStack()->count(), steps);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), before);
        QCOMPARE(values(), (QVector<double>{10, 20, 40}));   // (the numbers the chart part stored, which are not the workbook's)
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [](QDialog *dlg) {
            jp::testing::SheetCells(dlg).item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10"));
        });
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(values(), (QVector<double>{1, 2, 30}));
        const QByteArray after = jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first());
        QVERIFY(after != before);
        ed->undo();
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), before);
        QCOMPARE(values(), (QVector<double>{10, 20, 40}));   // (the numbers the chart part stored, which are not the workbook's)
        ed->redo();
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), after);
        QCOMPARE(values(), (QVector<double>{1, 2, 30}));
        const QString saved = dir.filePath(QStringLiteral("out.pptx"));
        QVERIFY(w.saveTo(saved));
        if (const QString ref = qEnvironmentVariable("JO_REF_DIR"); !ref.isEmpty()) QFile::copy(saved, ref + QStringLiteral("/chart-formula.pptx"));
        DeckWindow back;
        QVERIFY(back.openFile(saved));
        const QVector<PictureItem *> charts = chartsOn(*back.editor()->doc(), back.editor()->currentPage());
        QCOMPARE(int(charts.size()), 1);
        const QByteArray kept = jp::chartWorkbookOf(*back.editor()->doc(), *charts.first());
        QVERIFY(jp::testing::bookPart(kept).contains("SUM(B2:B3)*10"));
        QVERIFY(jp::testing::bookPart(kept).contains("<v>30</v>"));
        office::Chart chart;
        QVERIFY(jp::readChartOf(*back.editor()->doc(), *charts.first(), &chart));
        QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{1, 2, 30}));
        QVERIFY(jp::chartInfoOfPicture(*back.editor()->doc(), *charts.first()).dataInSheet);
    }

    // Format Chart Text and the rows of a workbook chart, through the Deck window (see tests/charttextrowshelpers.h).
    // A .odp holds no chart that opens as one: the save says the charts become pictures before anything is written, so the look of a chart's text is not lost without word.
    void aChartsTextLooksAreToldToBePicturesWhenSavedAsAnOdp()
    {
        DeckSide a;
        a.madeFresh();
        DeckTextRows::showEveryElement(a);
        QStringList told;
        jp::setLossyStandIn([&told](const jp::LossyAsk &ask, bool *) {
            told = ask.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        const auto clear = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
        a.reopenAs(QStringLiteral(".odp"));
        QVERIFY2(told.join(QLatin1Char(' ')).contains(QStringLiteral("hart")), qPrintable(told.join(QLatin1Char(';'))));
        QCOMPARE(a.chartCount(), 0);
    }
    void eachChartElementsTextLookIsSetOnItsOwnInDeck()
    {
        DeckSide a;
        DeckTextRows::eachElementsTextLookIsSetOnItsOwn(a);
    }
    void chartTextBoldAndItalicShowWhatTheChartDrawsInDeck()
    {
        DeckSide a;
        DeckTextRows::theBoxesShowWhatTheChartDraws(a);
    }
    void oneClickOnBoldChangesItAndAnUntouchedVisitChangesNothingInDeck()
    {
        DeckSide a;
        DeckTextRows::oneClickChangesBoldAndAVisitThatTouchesNothingChangesNothing(a);
    }
    void anAxisElementsTextLookSetAloneIsAppliedInDeck()
    {
        DeckSide a;
        DeckTextRows::anAxisElementsTextLookSetAloneIsApplied(a);
    }
    void rowsOfAWorkbookChartAreAddedRemovedAndSwappedInDeck()
    {
        DeckSide a;
        DeckTextRows::rowsOfAWorkbookChartAreAddedRemovedAndSwapped(a);
    }
    void rowsStopAtTheLimitsAndSayWhyInDeck()
    {
        DeckSide a;
        DeckTextRows::rowsStopAtTheLimitsAndSayWhy(a);
    }
    void aSingleDataPointIsChosenInThePaneAndFormattedInDeck()
    {
        DeckSide a;
        DeckTextRows::aSingleDataPointIsChosenInThePaneAndFormatted(a);
    }
    void rowsOfAFreshChartGoTheSameWayInDeck()
    {
        DeckSide a;
        DeckTextRows::rowsOfAFreshChartGoTheSameWay(a);
    }

    // Edit Data after a visit, through the Deck window (see tests/chartgrowthhelpers.h).
    void datesCountedFrom1904AreShownAndKeptInDeck()
    {
        DeckSide a;
        DeckScenarios::datesCountedFrom1904AreShownAndKept(a);
    }
    void aWorkbookOverTheInflatedLimitIsRefusedInWordsInDeck()
    {
        DeckSide a;
        DeckScenarios::aWorkbookOverTheInflatedLimitIsRefusedInWords(a);
    }
    // A chart with data labels saved by another program opens the sheet, and one that can't open it shows its formula numbers read-only (see tests/chartgrowthhelpers.h).
    // The file for the lead's check of a chart with data labels, a formula, and a series added (only when JO_REF_DIR names the folder).
    void referenceFileOfAChartWithLabelsInDeck()
    {
        const QString ref = qEnvironmentVariable("JO_REF_DIR");
        if (ref.isEmpty()) QSKIP("JO_REF_DIR is not set");
        DeckSide a;
        DeckScenarios::referenceFileOfAChartWithLabels(a, ref);
    }
    void aChartWithLabelsSavedByAnotherProgramStillOpensTheSheetInDeck()
    {
        DeckSide a;
        DeckScenarios::aChartWithLabelsSavedByAnotherProgramStillOpensTheSheet(a);
    }
    void aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnlyInDeck()
    {
        DeckSide a;
        DeckScenarios::aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnly(a);
    }
    void aFormulaThatReadsAnotherSheetOfTheWorkbookWorksInDeck()
    {
        DeckSide a;
        DeckScenarios::aFormulaThatReadsAnotherSheetOfTheWorkbookWorks(a);
    }
    void thePanelAtItsLeastSizeShowsEverythingItNeedsInDeck()
    {
        DeckSide a;
        DeckScenarios::thePanelAtItsLeastSizeShowsEverythingItNeeds(a);
    }
    // The pictures of the panel (only with JO_SHOT_DIR set), light and dark.
    void picturesOfTheSheetPanelInDeck()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        for (const int theme : {1, 2}) {
            jp::applyUiTheme(theme);
            DeckSide a;
            DeckScenarios::pictureOfThePanel(a, QStringLiteral("deck"), theme == 1 ? QStringLiteral("light") : QStringLiteral("dark"));
        }
        jp::applyUiTheme(1);
    }
    // A chart copied after a visit and pasted in a window of the same program arrives with its formulas and its grown block, and Edit Data there is the sheet.
    void aCopiedChartKeepsItsFormulasAndItsGrownBlockInDeck()
    {
        DeckSide a, b;
        jp::testing::ChartPasteScenarios<DeckSide>::inAnotherWindowOfTheSameProgram(a, b);
        QApplication::clipboard()->clear();
    }
    // The two halves of a copy from one program to another (only with JO_CLIP_DIR set: each program's test run has its own clipboard, so a script runs the copy half in one and the paste half in the other; only JeffDeck and JeffPub carry a chart to each other: JeffWrite's clipboard has no chart for the others and theirs has none for it).
    void theCopyHalfOfAChartForTheOtherProgramsInDeck()
    {
        const QString dir = qEnvironmentVariable("JO_CLIP_DIR");
        if (dir.isEmpty()) QSKIP("JO_CLIP_DIR is not set");
        DeckSide a;
        jp::testing::ChartPasteScenarios<DeckSide>::copyOut(a, dir + QStringLiteral("/from-deck"));
    }
    void thePasteHalfOfAChartFromTheOtherProgramsInDeck()
    {
        const QString dir = qEnvironmentVariable("JO_CLIP_DIR");
        if (dir.isEmpty()) QSKIP("JO_CLIP_DIR is not set");
        DeckSide b;
        jp::testing::ChartPasteScenarios<DeckSide>::pasteIn(b, dir + QStringLiteral("/from-") + qEnvironmentVariable("JO_CLIP_FROM"));
    }
    void aFreshChartOpensTheSheetAtOnceInDeck()
    {
        DeckSide a;
        DeckScenarios::aFreshChartOpensTheSheetAtOnce(a);
    }
    void aSeriesAndAPointBesideTheBlockAreTakenInInDeck()
    {
        DeckSide a;
        DeckScenarios::aSeriesAndAPointBesideTheBlockAreTakenIn(a);
    }
    void aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulasInDeck()
    {
        DeckSide a;
        DeckScenarios::aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulas(a);
    }
    void swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBackInDeck()
    {
        DeckSide a;
        DeckScenarios::swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBack(a);
    }
    void aLabelTheChartWouldCutIsToldBeforeItIsKeptInDeck()
    {
        DeckSide a;
        DeckScenarios::aLabelTheChartWouldCutIsToldBeforeItIsKept(a);
    }
    void aLabelNewlyCutIsToldByTheLabelAndNotByTheCountInDeck()
    {
        DeckSide a;
        DeckScenarios::aLabelNewlyCutIsToldByTheLabelAndNotByTheCount(a);
    }
    void leavingTheBlockIsSaidBeforeItIsAcceptedInDeck()
    {
        DeckSide a;
        DeckScenarios::leavingTheBlockIsSaidBeforeItIsAccepted(a);
    }
    void cancelEscAndUndoRedoUndoInDeck()
    {
        DeckSide a;
        DeckScenarios::cancelEscAndUndoRedoUndo(a);
    }
    void aGrownChartWithAFormulaIsSavedForTheReferenceCheckInDeck()
    {
        DeckSide a;
        DeckScenarios::aGrownChartWithAFormulaIsSavedForTheReferenceCheck(a);
    }
    void thePanelMarksTheCellsAndTheFirstColumnHoldsItsWordsInDeck()
    {
        DeckSide a;
        DeckScenarios::thePanelMarksTheCellsAndTheFirstColumnHoldsItsWords(a);
    }

    // What the sheet's cells hold goes in the chart as JeffCrunch's own chart takes it (an error and an empty cell are gaps, a formula's result is the number it is, a date and a percent are their numbers), and the
    // saved chart holds a gap as a point it does not store, never the word for a number that is not one.
    void errorEmptyAndFormattedCellsGoInTheChartAsGapsAndNumbers()
    {
        DeckSide a;
        a.made();
        a.visit([](const jp::testing::SheetCells &t) {
            t.item(1, 1)->setText(QStringLiteral("=1/0"));
            t.item(2, 1)->setText(QString());
            t.item(3, 1)->setText(QStringLiteral("=0.1+0.2"));
            t.item(1, 2)->setText(QStringLiteral("=DATE(2024,1,2)"));
            t.item(2, 2)->setText(QStringLiteral("50%"));
            t.item(3, 2)->setText(QStringLiteral("=-0*1"));
        });
        auto check = [&](DeckSide &side) {
            const office::Chart c = side.chart();
            const QVector<double> b = jp::testing::chartSeriesAt(c, 0).values, d = jp::testing::chartSeriesAt(c, 1).values;
            QCOMPARE(int(b.size()), 3);
            QVERIFY(std::isnan(b[0]) && std::isnan(b[1]));
            QCOMPARE(b[2], 0.30000000000000004);
            QCOMPARE(d[0], 45293.0);
            QCOMPARE(d[1], 0.5);
            QCOMPARE(d[2], 0.0);
        };
        check(a);
        QVERIFY2(!jp::selectedChart(a.ed())->chartXml.toLower().contains("nan"), "a gap is a point that is not stored");
        QVERIFY(jp::selectedChart(a.ed())->chartXml.contains("0.30000000000000004"));
        a.reopen();
        check(a);
        QVERIFY(!jp::selectedChart(a.ed())->chartXml.toLower().contains("nan"));
    }

    // References the sheet can't follow (a list of blocks, a name, a whole column, a block of two columns) leave the chart read-only for its cells, with the reason, and not a chart whose shape can be changed.
    void referencesThatCannotBeFollowedMakeTheChartReadOnly()
    {
        office::Chart c = office::sheet::chartOfData(office::sheet::ChartForm::Column, office::sheet::sampleChartData(), office::defaultTheme());
        QByteArray book;
        QVERIFY(office::sheet::chartMakeBook(c, &book));
        QVERIFY(office::sheet::embeddedChartSheetProblem(c).isEmpty());
        QVERIFY(office::sheet::chartReadsBlock(c));
        QVERIFY(office::sheet::chartInfoOf(c, office::writeChartPart(c), book).dataInSheet);
        for (const QString &ref : {QStringLiteral("(Sheet1!$B$2:$B$3,Sheet1!$B$4)"), QStringLiteral("SalesNumbers"), QStringLiteral("Sheet1!$B:$B"), QStringLiteral("Sheet1!$B$2:$C$4")}) {
            office::Chart bad = c;
            bad.plots[0].series[0].valueRef = ref;
            QVERIFY2(!office::sheet::embeddedChartSheetProblem(bad).isEmpty(), qPrintable(ref));
            QVERIFY2(!office::sheet::chartReadsBlock(bad), qPrintable(ref));
            const office::sheet::ChartInfo info = office::sheet::chartInfoOf(bad, office::writeChartPart(bad), book);
            QVERIFY2(!info.dataInSheet && !info.dataEditable, qPrintable(ref));
        }
    }

    // A link to another file inside the workbook (made by the sheet's own save): the panel reads nothing of that file, while the workbook loads or when a cell is typed; the cell keeps the value saved.
    void aLinkInAChartsWorkbookIsNeverFollowedInTheSheet()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString other = dir.filePath(QStringLiteral("other.xlsx"));
        {
            QFile f(other);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(jp::testing::salesBook());
        }
        DeckSide a;
        a.made();
        QByteArray linked;
        {
            jp::crunch::SheetPane pane;
            QString why;
            QVERIFY2(pane.openBytes(a.book(), true, &why), qPrintable(why));
            jp::crunch::EditSession *s = pane.session();
            QVERIFY(s);
            s->setOpenBookFinder([&](const QString &name) { return name == QLatin1String("other.xlsx") ? other : QString(); });
            const auto out = s->type(0, 1, 1, QStringLiteral("='[other.xlsx]Sheet1'!B2"));
            QVERIFY2(out.ok, qPrintable(out.problem));
            jp::crunch::EditSession::Snapshot snap;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            QVERIFY2(office::sheet::saveXlsx(*pane.loader()->result()->book, snap.changes, &linked, &why), qPrintable(why));
        }
        office::Package package;
        QVERIFY(package.readLazy(linked));
        bool hasLink = false;
        for (const QString &name : package.partNames()) hasLink = hasLink || name.contains(QStringLiteral("externalLink"));
        QVERIFY(hasLink);
        // (the other file now holds another number: following the link would show it)
        {
            QFile f(other);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(jp::testing::bookOf(jp::testing::bookRow(2, {jp::testing::bookNumber(QStringLiteral("B2"), 777)})));
        }
        QVERIFY(jp::changeChartWorkbookOf(*a.ed()->doc(), *jp::selectedChart(a.ed()), linked, [](office::Chart &) { return true; }));
        a.refresh();
        QVERIFY(a.info().dataInSheet);
        a.visit([&](const jp::testing::SheetCells &t) {
            const auto &externals = t.dialog()->pane()->loader()->result()->externals;
            QVERIFY(externals);
            QCOMPARE(externals->fileTouches(), 0);
            QCOMPARE(externals->fileReads(), 0);
            QCOMPARE(t.text(1, 1), QStringLiteral("1"));
            // (the sheet's own way of bringing the links up to date: with links followed it would read the file, and the cell would show the 777 it holds now)
            int updated = -1;
            t.session()->updateAllExternalLinks(&updated);
            QCOMPARE(updated, 0);
            t.item(3, 1)->setText(QStringLiteral("=[1]Sheet1!B3"));
            QCOMPARE(t.text(1, 1), QStringLiteral("1"));
            QCOMPARE(externals->fileTouches(), 0);
            QCOMPARE(externals->fileReads(), 0);
        });
        QCOMPARE(jp::testing::chartSeriesAt(a.chart(), 0).values.value(0), 1.0);
    }

    void aChartOfAKindThatIsNotDrawnIsSaidNoInJeffDeck()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.part = jp::testing::surfaceChartPart();
        in.workbook = false;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("surface.pptx"), jp::testing::presentationWithCharts(in)), 0);
        DeckWindow w;
        const int stepsBefore = w.editor()->undoStack()->count();
        w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
        QCOMPARE(ask.refused.size(), 1);
        QVERIFY(ask.refused.first().contains(QStringLiteral("so it was not inserted")));
        QCOMPARE(w.editor()->undoStack()->count(), stepsBefore);
        QVERIFY(chartsOn(*w.editor()->doc(), w.editor()->currentPage()).isEmpty());
    }

    // The reference run (Dec 2): skipped unless JO_CHART_FILES_LIST names files made by other programs; writes one line a chart to JO_CHART_FILES_OUT (see tests/chartfilereference.h).
    void referenceChartsFromFilesOfOtherPrograms()
    {
        if (qEnvironmentVariableIsEmpty("JO_CHART_FILES_LIST") || qEnvironmentVariableIsEmpty("JO_CHART_FILES_OUT")) QSKIP("JO_CHART_FILES_LIST and JO_CHART_FILES_OUT are not set");
        QStringList lines;
        const int failed = jp::testing::referenceChartsFromFiles<DeckWindow>(QStringLiteral("pptx"), &lines);
        QFile out(qEnvironmentVariable("JO_CHART_FILES_OUT"));
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        out.write(lines.join(QLatin1Char('\n')).toUtf8());
        QCOMPARE(failed, 0);
    }

    // A chart with a workbook is copied and pasted on its slide and into another presentation, and its slide is duplicated: each copy has its own workbook part (an edit of one is not in the others),
    // each is edited in the grid, and the saved file has a workbook part for each, all linked, which read again.
    void aCopiedWorkbookChartKeepsItsWorkbookEverywhereItIsCopied()
    {
        ClipboardRestored restore;
        QString err;
        const QByteArray book = jp::testing::salesBook();
        auto d = deck::importPresentation(pack(workbookChartPptx(book)), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        Editor *ed = w.editor();
        ed->setDocument(std::move(d));
        ed->setCurrentPage(0);
        const QString firstId = chartsOn(*ed->doc()).first()->id;
        ed->select(firstId);
        int steps = ed->undoStack()->count();
        ed->copy();
        ed->paste();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(int(chartsOn(*ed->doc()).size()), 2);
        QCOMPARE(editableChartsIn(*ed->doc()), 2);
        QCOMPARE(int(ed->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray().size()), 2);
        // The pasted chart is edited in the grid; the first one's workbook is as it was.
        w.chartActions()->refresh();
        PictureItem *copy = jp::selectedChart(ed);
        QVERIFY(copy && copy->id != firstId);
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *dlg) {
            const jp::testing::SheetCells cells(dlg);
            QVERIFY(cells.session());
            const jp::testing::SheetCells *table = &cells;
            table->item(2, 1)->setText(QStringLiteral("42"));
        });
        QVERIFY(jp::chartWorkbookOf(*ed->doc(), *jp::selectedChart(ed)) != book);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
        // Duplicate Slide: both charts, each with its workbook.
        steps = ed->undoStack()->count();
        const int slides = int(ed->doc()->pages.size());
        w.act(QStringLiteral("slide.duplicate"))->trigger();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(int(ed->doc()->pages.size()), slides + 1);
        QCOMPARE(editableChartsIn(*ed->doc()), 4);
        // Paste into another presentation.
        ed->setCurrentPage(0);
        ed->select(chartsOn(*ed->doc()).first()->id);
        ed->copy();
        DeckWindow other;
        other.editor()->paste();
        QCOMPARE(chartsIn(*other.editor()->doc()), 1);
        QCOMPARE(editableChartsIn(*other.editor()->doc()), 1);
        QCOMPARE(jp::chartWorkbookOf(*other.editor()->doc(), *chartsOn(*other.editor()->doc(), other.editor()->currentPage()).first()), book);
        // Saved: a workbook part for each of the 4 charts (and the 1), every link there, and each reads again as an editable chart.
        for (const Document *doc : {ed->doc(), other.editor()->doc()}) {
            const QByteArray bytes = deck::exportPresentation(*doc, &err);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            office::Package pkg;
            QVERIFY(pkg.read(bytes, &err));
            int books = 0;
            for (const QString &name : pkg.partNames()) {
                if (name.endsWith(QStringLiteral(".xlsx"))) ++books;
                if (name.startsWith(QStringLiteral("/ppt/charts/chart")))
                    for (const office::Relationship &r : pkg.relationships(name)) QVERIFY2(r.external || pkg.hasPart(r.target), qPrintable(r.target));
            }
            QCOMPARE(books, chartsIn(*doc));
            auto again = deck::importPresentation(bytes, &err);
            QVERIFY2(again, qPrintable(err));
            QCOMPARE(chartsIn(*again), chartsIn(*doc));
            QCOMPARE(editableChartsIn(*again), chartsIn(*doc));
        }
        // Undo takes the Duplicate Slide with the workbooks it brought.
        ed->undo();
        QCOMPARE(int(ed->doc()->pages.size()), slides);
        QCOMPARE(int(ed->doc()->pages[0]->props.value(QStringLiteral("charts")).toArray().size()), 2);
    }

    // Slides pasted from the clipboard and Reuse Slides keep the workbooks of their charts, as far as the presentation keeps them (kMostKeptWorkbooksInDocument); the ones past that are told.
    void slidesCopiedBetweenPresentationsKeepTheirChartWorkbooksWithinTheLimit()
    {
        ClipboardRestored restore;
        QString err;
        auto from = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(from, qPrintable(err));
        auto to = deck::newPresentation();
        QStringList notes;
        QVERIFY(deck::insertSlideFrom(*to, int(to->pages.size()), *from, 0, true, &notes) >= 0);
        QCOMPARE(editableChartsIn(*to), 1);
        QVERIFY(notes.isEmpty());
        // Slides copied to the clipboard and pasted.
        deck::copySlidesToClipboard(*from, {0});
        QCOMPARE(deck::pasteSlidesFromClipboard(*to, int(to->pages.size()), true, &notes), 1);
        QCOMPARE(editableChartsIn(*to), 2);
        // A presentation that holds the most, and one more slide with a workbook chart.
        Parts p = workbookChartPptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        const qsizetype named = xml.indexOf(QStringLiteral("name=\"Chart 8\"")), at = xml.lastIndexOf(QStringLiteral("<p:graphicFrame>"), named), end = xml.indexOf(QStringLiteral("</p:graphicFrame>"), named) + 17;
        QVERIFY(named > 0 && at > 0);
        const QString frame = xml.mid(at, end - at);
        KeptLimitsLowered lowered(3);   // (the real 300 is in the JeffPub test of the stated numbers)
        const int most = jp::keptChartLimits().workbooks;
        QString more;
        for (int i = 0; i < most + 2; ++i) {
            QString copy = frame;
            copy.replace(QStringLiteral("id=\"9\" name=\"Chart 8\""), QStringLiteral("id=\"%1\" name=\"Chart %1\"").arg(100 + i));
            more += copy;
        }
        xml.insert(end, more);
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString said;
        auto full = deck::importPresentation(pack(p), &said);
        QVERIFY(full);
        QCOMPARE(jp::keptWorkbooksIn(*full).workbooks, most);
        QCOMPARE(full->chartWorkbooksNotKept, 3);
        QVERIFY2(said.contains(QStringLiteral("chart workbooks")) && said.contains(QStringLiteral("3 chart")), qPrintable(said));
        QCOMPARE(chartsIn(*full), most + 3);
        QCOMPARE(editableChartsIn(*full), most);
        // Duplicate Slide in it: the copies keep their numbers.
        const int slides = int(full->pages.size());
        QVERIFY(deck::duplicateSlide(*full, 0) >= 0);
        QCOMPARE(int(full->pages.size()), slides + 1);
        QCOMPARE(jp::keptWorkbooksIn(*full).workbooks, most);
        for (PictureItem *c : chartsOn(*full, 1)) QVERIFY(!c->chartXml.contains("externalData") || jp::chartInfoOfPicture(*full, *c).dataEditable);
        // Reuse Slides into it: told.
        notes.clear();
        QVERIFY(deck::insertSlideFrom(*full, int(full->pages.size()), *from, 0, true, &notes) >= 0);
        QCOMPARE(jp::keptWorkbooksIn(*full).workbooks, most);
        QCOMPARE(notes.size(), 1);
        QVERIFY2(notes.first().contains(QStringLiteral("workbook")), qPrintable(notes.first()));
        QVERIFY(!chartsOn(*full, int(full->pages.size()) - 1).first()->chartXml.contains("externalData"));
    }

    // What the window said that has the word workbook in it.
    static QStringList toldIn(const QSignalSpy &spy)
    {
        QStringList told;
        for (const QList<QVariant> &args : spy)
            if (args.first().toString().contains(QStringLiteral("workbook"))) told << args.first().toString();
        return told;
    }

    static int keptEntriesIn(const Document &d)
    {
        int n = 0;
        for (const auto &p : d.pages) n += int(p->props.value(QStringLiteral("charts")).toArray().size());
        for (const auto &m : d.masters) n += int(m->props.value(QStringLiteral("charts")).toArray().size());
        return n;
    }

    // Every link a chart part of the saved file names is there, and a workbook part is there for each chart that names one.
    static void checkSavedLinks(const Document &doc, int workbooks)
    {
        QString err;
        const QByteArray bytes = deck::exportPresentation(doc, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        int books = 0;
        for (const QString &name : pkg.partNames()) {
            if (name.endsWith(QStringLiteral(".xlsx"))) ++books;
            if (name.startsWith(QStringLiteral("/ppt/charts/chart")))
                for (const office::Relationship &r : pkg.relationships(name)) QVERIFY2(r.external || pkg.hasPart(r.target), qPrintable(r.target));
        }
        QCOMPARE(books, workbooks);
    }

    // Cut and paste of a chart, over and over, and a deleted chart, leave as many kept entries as there are charts; Undo of a delete brings the chart back editable.
    void cutAndPasteOfAWorkbookChartLeavesAsManyEntriesAsCharts()
    {
        ClipboardRestored restore;
        QString err;
        const QByteArray book = jp::testing::salesBook();
        auto d = deck::importPresentation(pack(workbookChartPptx(book)), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        Editor *ed = w.editor();
        ed->setDocument(std::move(d));
        ed->setCurrentPage(0);
        const qint64 one = jp::keptWorkbooksIn(*ed->doc()).bytes;
        QVERIFY(one > 0);
        QString id = chartsOn(*ed->doc()).first()->id;
        for (int i = 0; i < 3; ++i) {
            ed->select(id);
            ed->cut();
            QCOMPARE(keptEntriesIn(*ed->doc()), 0);
            ed->paste();
            QCOMPARE(chartsIn(*ed->doc()), 1);
            QCOMPARE(keptEntriesIn(*ed->doc()), 1);
            QCOMPARE(editableChartsIn(*ed->doc()), 1);
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).bytes, one);
            id = jp::selectedChart(ed)->id;
        }
        checkSavedLinks(*ed->doc(), 1);
        // Delete, then Undo.
        ed->select(id);
        ed->deleteSelection();
        QCOMPARE(chartsIn(*ed->doc()), 0);
        QCOMPARE(keptEntriesIn(*ed->doc()), 0);
        ed->undo();
        QCOMPARE(editableChartsIn(*ed->doc()), 1);
        QCOMPARE(jp::chartWorkbookOf(*ed->doc(), *chartsOn(*ed->doc()).first()), book);
        QCOMPARE(keptEntriesIn(*ed->doc()), 1);
        // A deleted slide's charts are not kept either.
        QVERIFY(deck::duplicateSlide(*ed->doc(), 0) >= 0);
        QCOMPARE(keptEntriesIn(*ed->doc()), 2);
        QCOMPARE(int(jp::keptWorkbooksIn(*ed->doc()).workbooks), 2);
        ed->setCurrentPage(1);
        w.act(QStringLiteral("slide.delete"))->trigger();
        QCOMPARE(int(jp::keptWorkbooksIn(*ed->doc()).workbooks), 1);
    }

    // Duplicate Slide, the Slide Sorter's duplicate, and slides to the clipboard keep the workbooks the presentation can keep, and say how many charts could not keep theirs.
    void slideCopiesSayWhenAChartCantKeepItsWorkbook()
    {
        ClipboardRestored restore;
        QString err;
        auto open = [&](DeckWindow &w) {
            auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
            Q_ASSERT(d);
            w.resize(1200, 800);
            w.show();
            w.editor()->setDocument(std::move(d));
            w.editor()->setCurrentPage(0);
        };
        {
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            QSignalSpy spy(ed, &Editor::status);
            const qint64 before = jp::keptBytesConvertedForTest();
            w.act(QStringLiteral("slide.duplicate"))->trigger();
            QCOMPARE(toldIn(spy).size(), 0);
            QCOMPARE(editableChartsIn(*ed->doc()), 2);
            QCOMPARE(jp::keptBytesConvertedForTest(), before);   // (no part was turned to text to count its size)
        }
        {
            KeptLimitsLowered lowered(1);
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            QSignalSpy spy(ed, &Editor::status);
            w.act(QStringLiteral("slide.duplicate"))->trigger();
            QCOMPARE(toldIn(spy).size(), 1);
            QVERIFY2(toldIn(spy).first().contains(QStringLiteral("1 chart")), qPrintable(toldIn(spy).first()));
            QCOMPARE(chartsIn(*ed->doc()), 2);
            QCOMPARE(editableChartsIn(*ed->doc()), 1);
            QVERIFY(!chartsOn(*ed->doc(), 1).first()->chartXml.contains("externalData"));
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
        }
        {
            KeptLimitsLowered lowered(1);
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            QSignalSpy spy(ed, &Editor::status);
            w.act(QStringLiteral("view.sorter"))->trigger();
            w.slideSorter()->select({0}, 0);
            w.slideSorter()->duplicateSelected();
            QCOMPARE(toldIn(spy).size(), 1);
            QCOMPARE(chartsIn(*ed->doc()), 2);
            QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 1);
        }
        // Slides to the clipboard: a presentation of two slides with a workbook chart each, copied into one that keeps one.
        {
            auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
            QVERIFY(d);
            QVERIFY(deck::duplicateSlide(*d, 0) >= 0);
            QCOMPARE(editableChartsIn(*d), 2);
            QCOMPARE(deck::copySlidesToClipboard(*d, {0, 1}), 0);
            KeptLimitsLowered lowered(1);
            QCOMPARE(deck::copySlidesToClipboard(*d, {0, 1}), 1);
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            w.editor()->setDocument(std::move(d));
            QSignalSpy spy(w.editor(), &Editor::status);
            w.act(QStringLiteral("view.sorter"))->trigger();
            w.slideSorter()->select({0, 1}, 1);
            w.slideSorter()->copySelected();
            QCOMPARE(toldIn(spy).size(), 1);
            // What was copied is what the clipboard holds: one chart with its workbook, one without.
            DeckWindow other;
            other.editor()->setDocument(deck::newPresentation());
            QStringList notes;
            QCOMPARE(deck::pasteSlidesFromClipboard(*other.editor()->doc(), 1, true, &notes), 2);
            QCOMPARE(editableChartsIn(*other.editor()->doc()), 1);
        }
    }

    // Reuse of a layout whose chart has a workbook (a slide brought into a presentation with the layout it stands on): the layout's chart keeps its workbook as far as the presentation keeps them, and
    // says so when it can't.
    void aLayoutsChartKeepsItsWorkbookWhenTheLayoutIsBroughtInOrSaysItCant()
    {
        QString err;
        auto from = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(from, qPrintable(err));
        {
            // The chart stands on the layout, not on the slide.
            Page &slide = *from->pages[0];
            MasterPage *layout = from->master(slide.masterId);
            QVERIFY(layout);
            ItemPtr chart;
            for (const ItemPtr &it : slide.items)
                if (it->type() == ItemType::Picture && !static_cast<PictureItem *>(it.get())->chartXml.isEmpty()) chart = it;
            QVERIFY(chart);
            layout->items.push_back(chart);
            slide.items.erase(std::find(slide.items.begin(), slide.items.end(), chart));
            layout->props[QStringLiteral("charts")] = slide.props.take(QStringLiteral("charts"));
        }
        auto mastersWithWorkbook = [](const Document &d) {
            int n = 0;
            for (const auto &m : d.masters)
                for (const ItemPtr &it : m->items)
                    if (it->type() == ItemType::Picture && static_cast<const PictureItem *>(it.get())->chartXml.contains("externalData")) ++n;
            return n;
        };
        // Where the presentation has room: the layout's chart keeps its workbook.
        {
            auto to = deck::newPresentation();
            QStringList notes;
            int left = 0;
            QVERIFY(deck::insertSlideFrom(*to, int(to->pages.size()), *from, 0, true, &notes, &left) >= 0);
            QCOMPARE(left, 0);
            QVERIFY(notes.isEmpty());
            QCOMPARE(mastersWithWorkbook(*to), 1);
            QCOMPARE(jp::keptWorkbooksIn(*to).workbooks, 1);
        }
        // Where it has none: it keeps its numbers, and `notes` and `left` say so.
        {
            auto other = deck::importPresentation(pack(workbookChartPptx()), &err);
            QVERIFY(other);
            auto to = deck::newPresentation();
            QVERIFY(deck::insertSlideFrom(*to, int(to->pages.size()), *other, 0, false) >= 0);
            QCOMPARE(jp::keptWorkbooksIn(*to).workbooks, 1);
            KeptLimitsLowered lowered(1);
            QStringList notes;
            int left = 0;
            QVERIFY(deck::insertSlideFrom(*to, int(to->pages.size()), *from, 0, true, &notes, &left) >= 0);
            QCOMPARE(left, 1);
            QCOMPARE(notes.size(), 1);
            QVERIFY2(notes.first().contains(QStringLiteral("1 chart")), qPrintable(notes.first()));
            QCOMPARE(mastersWithWorkbook(*to), 0);
            QCOMPARE(jp::keptWorkbooksIn(*to).workbooks, 1);
        }
    }

    // A chart that stands on a layout keeps its workbook through a save in the presentation format and an open: one made here, and one a file brought.
    void aLayoutsChartKeepsItsWorkbookThroughASaveAndAnOpen()
    {
        auto onLayout = [](Document &d) -> PictureItem * {
            for (const auto &m : d.masters)
                for (const ItemPtr &it : m->items)
                    if (it->type() == ItemType::Picture && !static_cast<PictureItem *>(it.get())->chartXml.isEmpty()) return static_cast<PictureItem *>(it.get());
            return nullptr;
        };
        auto moveToLayout = [](Document &d) {
            Page &slide = *d.pages[0];
            MasterPage *layout = d.master(slide.masterId);
            ItemPtr chart;
            for (const ItemPtr &it : slide.items)
                if (it->type() == ItemType::Picture && !static_cast<PictureItem *>(it.get())->chartXml.isEmpty()) chart = it;
            if (!layout || !chart) return false;
            layout->items.push_back(chart);
            slide.items.erase(std::find(slide.items.begin(), slide.items.end(), chart));
            layout->props[QStringLiteral("charts")] = slide.props.take(QStringLiteral("charts"));
            return true;
        };
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString err;
        for (const bool madeHere : {true, false}) {
            std::unique_ptr<Document> from;
            DeckWindow w;
            if (madeHere) {
                QVERIFY(!insertChart(w.editor(), jp::office::sheet::ChartForm::Column).isEmpty());
                QVERIFY(moveToLayout(*w.editor()->doc()));
            } else {
                from = deck::importPresentation(pack(workbookChartPptx()), &err);
                QVERIFY2(from, qPrintable(err));
                QVERIFY(moveToLayout(*from));
            }
            Document &doc = madeHere ? *w.editor()->doc() : *from;
            QVERIFY(onLayout(doc));
            QVERIFY2(!chartWorkbookOf(doc, *onLayout(doc)).isEmpty(), madeHere ? "made here, before the save" : "from a file, before the save");
            QVERIFY(deck::duplicateSlide(doc, 0) >= 0);
            QVERIFY2(!chartWorkbookOf(doc, *onLayout(doc)).isEmpty(), "after Duplicate Slide");
            const QString path = dir.filePath(QStringLiteral("layout.pptx"));
            QVERIFY2(deck::savePresentationFile(doc, path, &err), qPrintable(err));
            const auto back = deck::importPresentationFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            PictureItem *chart = onLayout(*back);
            QVERIFY(chart);
            QVERIFY2(!chartWorkbookOf(*back, *chart).isEmpty(), madeHere ? "made here, after the open" : "from a file, after the open");
            QVERIFY(chartInfoOfPicture(*back, *chart).dataEditable);
        }
    }

    // Compare: taking in a slide the other presentation added, with a chart whose workbook the presentation can't keep, says so.
    void takingInASlideInCompareSaysWhenItsChartCantKeepItsWorkbook()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString err;
        auto base = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(base, qPrintable(err));
        const QString minePath = dir.filePath(QStringLiteral("mine.pptx")), theirsPath = dir.filePath(QStringLiteral("theirs.pptx"));
        QVERIFY2(deck::savePresentationFile(*base, minePath, &err), qPrintable(err));
        QVERIFY(deck::duplicateSlide(*base, 0) >= 0);
        QVERIFY2(deck::savePresentationFile(*base, theirsPath, &err), qPrintable(err));
        DeckWindow w;
        QVERIFY(w.openFile(minePath));
        QVERIFY2(w.compareWith(theirsPath, &err), qPrintable(err));
        QVERIFY(w.comparison());
        int added = -1;
        for (int i = 0; i < w.comparison()->changes.size(); ++i)
            if (w.comparison()->changes.changes[i].target.path == QLatin1String("slide")) added = i;
        QVERIFY(added >= 0);
        KeptLimitsLowered lowered(1);
        QSignalSpy spy(w.editor(), &Editor::status);
        const int slides = int(w.editor()->doc()->pages.size());
        QVERIFY(w.acceptChange(added));
        QCOMPARE(int(w.editor()->doc()->pages.size()), slides + 1);
        QCOMPARE(toldIn(spy).size(), 1);
        QCOMPARE(chartsIn(*w.editor()->doc()), 2);
        QCOMPARE(editableChartsIn(*w.editor()->doc()), 1);
        QCOMPARE(jp::keptWorkbooksIn(*w.editor()->doc()).workbooks, 1);
        w.editor()->markSaved();
    }

    // A workbook with no usable name, or that is no package, is no workbook: at paste and at open the chart keeps its numbers and names none, nothing is written that links to a part that is not there, and the
    // person is told.
    void aWorkbookWithNoNameOrNoPackageIsNoWorkbookAtPasteAndAtOpen()
    {
        ClipboardRestored restore;
        QString err;
        const QString sheet = QStringLiteral("/ppt/embeddings/Sheet1.xlsx");
        QByteArray bomb = jp::testing::salesBook();
        for (qsizetype at = bomb.indexOf("PK\x01\x02"); at >= 0 && at + 28 <= bomb.size(); at = bomb.indexOf("PK\x01\x02", at + 4)) {
            bomb[at + 24] = 0;
            bomb[at + 25] = 0;
            bomb[at + 26] = 0;
            bomb[at + 27] = 0x40;
        }
        // At open: a file whose embedded workbook is not a package, or one the package limits refuse.
        for (const QByteArray &bytes : {QByteArray("this is not a package"), bomb}) {
            QString said;
            auto d = deck::importPresentation(pack(workbookChartPptx(bytes)), &said);
            QVERIFY(d);
            QCOMPARE(chartsIn(*d), 1);
            QCOMPARE(d->chartWorkbooksNotKept, 1);
            QVERIFY2(said.contains(QStringLiteral("1 chart")), qPrintable(said));
            QVERIFY(!chartsOn(*d).first()->chartXml.contains("externalData"));
            QVERIFY(jp::chartInfoOfPicture(*d, *chartsOn(*d).first()).valid);
            QVERIFY(!jp::chartInfoOfPicture(*d, *chartsOn(*d).first()).dataEditable);
            checkSavedLinks(*d, 0);
        }
        // At paste: the workbook part is under no name.
        auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow from;
        from.editor()->setDocument(std::move(d));
        from.editor()->setCurrentPage(0);
        from.editor()->select(chartsOn(*from.editor()->doc()).first()->id);
        from.editor()->copy();
        QJsonObject block = QJsonDocument::fromJson(QGuiApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-jeffpub-items"))).object();
        QJsonArray charts = block.value(QStringLiteral("charts")).toArray();
        QJsonObject e = charts.first().toObject();
        QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
        const QString main = e.value(QStringLiteral("main")).toString();
        const QJsonObject book = parts.value(sheet).toObject();
        parts.remove(sheet);
        parts[QString()] = book;
        QJsonObject mainPart = parts.value(main).toObject();
        QJsonArray rels = mainPart.value(QStringLiteral("rels")).toArray();
        for (int i = 0; i < rels.size(); ++i) {
            QJsonObject r = rels[i].toObject();
            if (r.value(QStringLiteral("target")).toString() == sheet) r[QStringLiteral("target")] = QString();
            rels[i] = r;
        }
        mainPart[QStringLiteral("rels")] = rels;
        parts[main] = mainPart;
        e[QStringLiteral("parts")] = parts;
        charts[0] = e;
        block[QStringLiteral("charts")] = charts;
        auto *md = new QMimeData;
        md->setData(QStringLiteral("application/x-jeffpub-items"), QJsonDocument(block).toJson(QJsonDocument::Compact));
        QGuiApplication::clipboard()->setMimeData(md);
        DeckWindow into;
        QSignalSpy spy(into.editor(), &Editor::status);
        into.editor()->paste();
        QCOMPARE(chartsIn(*into.editor()->doc()), 1);
        QVERIFY(!jp::selectedChart(into.editor())->chartXml.contains("externalData"));
        QVERIFY(!jp::chartInfoOfPicture(*into.editor()->doc(), *jp::selectedChart(into.editor())).dataEditable);
        QCOMPARE(toldIn(spy).size(), 1);
        for (const auto &p : into.editor()->doc()->pages)
            for (const QJsonValue &v : p->props.value(QStringLiteral("charts")).toArray()) QVERIFY(!v.toObject().value(QStringLiteral("parts")).toObject().contains(QString()));
        checkSavedLinks(*into.editor()->doc(), 0);
        // The chart part still has its cell references and their cached numbers (the standard's schema makes the workbook's name optional and the cache optional too): it saves, opens again as a chart,
        // is drawn, and its numbers can't be edited in the grid (there are no cells), while its other changes work.
        auto again = deck::importPresentation(deck::exportPresentation(*into.editor()->doc(), &err), &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(chartsIn(*again), 1);
        QVERIFY(jp::chartInfoOfPicture(*again, *chartsOn(*again).first()).valid);
        QVERIFY(!jp::chartInfoOfPicture(*again, *chartsOn(*again).first()).dataEditable);
        QVERIFY(chartsOn(*again).first()->chartXml.contains("<c:f>"));
    }

    // The grid shows every digit of a number and an edit elsewhere leaves it, and every other cell, as it was in the workbook.
    void theGridKeepsEveryDigitOfANumberAndAnEditElsewhereLeavesItAsItWas()
    {
        using namespace jp::testing;
        const QByteArray book = bookOf(bookRow(1, {bookText(QStringLiteral("B1"), QStringLiteral("Sales")), bookText(QStringLiteral("C1"), QStringLiteral("Costs"))}) +
                                       bookRow(2, {bookText(QStringLiteral("A2"), QStringLiteral("Q1")), bookNumber(QStringLiteral("B2"), 0.30000000000000004), bookNumber(QStringLiteral("C2"), 4)}) +
                                       bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) +
                                       bookRow(4, {bookText(QStringLiteral("A4"), QStringLiteral("Q3")), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)}));
        QString err;
        auto d = deck::importPresentation(pack(workbookChartPptx(book)), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        w.editor()->setCurrentPage(0);
        w.editor()->select(chartsOn(*w.editor()->doc()).first()->id);
        w.chartActions()->refresh();
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *dlg) {
            const jp::testing::SheetCells cells(dlg);
            QVERIFY(cells.session());
            const jp::testing::SheetCells *table = &cells;
            QCOMPARE(table->text(1, 1), QStringLiteral("0.3"));   // (the sheet shows 15 digits; the cell, and the chart, keep every one)
            table->item(3, 2)->setText(QStringLiteral("7"));
        });
        const QByteArray bytes = deck::exportPresentation(*w.editor()->doc(), &err);
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        office::Package inner;
        QVERIFY(inner.readLazy(pkg.part(QStringLiteral("/ppt/embeddings/Sheet1.xlsx"))));
        const QByteArray sheet = inner.part(QStringLiteral("/xl/worksheets/sheet1.xml"));
        QVERIFY(sheet.contains("0.30000000000000004"));
        QVERIFY(sheet.contains("<v>7</v>"));
    }

    // A reference that can't be followed keeps the chart read-only, with the reason (here a second series that reads the cells of the first).
    void aChartWhoseReferencesCantBeFollowedStaysReadOnlyWithItsWorkbook()
    {
        Parts p = workbookChartPptx();
        QString chart = QString::fromUtf8(p.data["/ppt/charts/chart1.xml"].xml);
        chart.replace(QStringLiteral("$C$"), QStringLiteral("$B$"));
        p.data["/ppt/charts/chart1.xml"].xml = chart.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        const PictureItem *pic = chartsOn(*d).first();
        QVERIFY(!jp::chartInfoOfPicture(*d, *pic).dataEditable);
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        w.editor()->setCurrentPage(0);
        w.editor()->select(chartsOn(*w.editor()->doc()).first()->id);
        w.chartActions()->refresh();
        QVERIFY(!w.act(QStringLiteral("chartdesign.editData"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("chartdesign.editData"))->toolTip().contains(QStringLiteral("workbook")));
    }

    // Pictures of the panel on a chart made here that was visited and grown by a series (only when JO_SHOT_DIR is set): light and dark, at the least size and at a usual one.
    void shotsOfThePanelOfAChartMadeHere()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("set JO_SHOT_DIR for a screenshot");
        for (const int theme : {1, 2}) {
            jp::applyUiTheme(theme);
            DeckSide a;
            a.made();
            a.visit([](const jp::testing::SheetCells &t) { t.item(1, 1)->setText(QStringLiteral("5")); });
            for (const QSize size : {QSize(420, 300), QSize(720, 460)}) {
                const QString name = QStringLiteral("deck-chart-sheet-%1-%2").arg(theme == 1 ? QStringLiteral("light") : QStringLiteral("dark")).arg(size.width());
                a.visit([&](const jp::testing::SheetCells &t) {
                    t.item(0, 3)->setText(QStringLiteral("Extra"));
                    t.item(1, 3)->setText(QStringLiteral("9"));
                    t.item(2, 3)->setText(QStringLiteral("8"));
                    t.item(3, 3)->setText(QStringLiteral("7"));
                    t.dialog()->resize(size);
                    QApplication::processEvents();
                    shotOf(t.dialog(), name);
                }, false);
            }
        }
        jp::applyUiTheme(1);
    }

    // A screenshot of the data grid on such a chart (only when JO_SHOT_DIR is set).
    void shotOfTheGridOfAChartWithItsWorkbook()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("set JO_SHOT_DIR for a screenshot");
        jp::applyUiTheme(1);
        QString err;
        auto d = deck::importPresentation(pack(workbookChartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        w.editor()->setCurrentPage(0);
        w.editor()->select(chartsOn(*w.editor()->doc()).first()->id);
        w.chartActions()->refresh();
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [](QDialog *dlg) { shotOf(dlg, QStringLiteral("deck-embedded-chart-data")); }, false);
    }

    // A frame's turn is the file's rot: sixty-thousandths of a degree, clockwise. Turned back to zero it says nothing.
    void aChartsTurnIsWrittenAsTheFileFormatDefinesIt()
    {
        auto d = deckWithChart();
        PictureItem *chart = chartsOn(*d).first();
        QString err;
        chart->rotation = 90;
        QVERIFY(slideXml(deck::exportPresentation(*d, &err)).contains(QStringLiteral("rot=\"5400000\"")));
        chart->rotation = 15.5;
        QVERIFY(slideXml(deck::exportPresentation(*d, &err)).contains(QStringLiteral("rot=\"930000\"")));
        chart->rotation = -30;   // (a turn counterclockwise is the same as 330 degrees clockwise)
        QVERIFY(slideXml(deck::exportPresentation(*d, &err)).contains(QStringLiteral("rot=\"19800000\"")));
        // And one the file turns by its definition is read as degrees clockwise.
        chart->rotation = 90;
        auto turned = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY(turned);
        QCOMPARE(chartsOn(*turned).first()->rotation, 90.0);
        // Turned back to zero, the old turn is gone from the frame.
        chartsOn(*turned).first()->rotation = 0;
        const QString xml = slideXml(deck::exportPresentation(*turned, &err));
        QVERIFY(xml.contains(QStringLiteral("drawingml/2006/chart")));
        QVERIFY2(!xml.contains(QStringLiteral("rot=")), qPrintable(xml.left(1500)));
    }

    // A chart inside a group is a chart in the file too.
    void aChartInAGroupIsWrittenAsAChartPart()
    {
        auto d = deck::newPresentation();
        auto group = std::make_shared<GroupItem>();
        group->rect = QRectF(50, 50, 500, 300);
        group->children.push_back(jp::makeChartObject(*d, office::sheet::ChartForm::Doughnut, office::sheet::sampleChartData(), QRectF(60, 60, 300, 200)));
        d->pages[0]->items.push_back(group);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        QVERIFY(pkg.part(QStringLiteral("/ppt/charts/chart1.xml")).contains("<c:doughnutChart"));
        const QString xml = slideXml(bytes);
        QVERIFY(xml.contains(QStringLiteral("<p:grpSp>")) && xml.contains(QStringLiteral("drawingml/2006/chart")));
    }

    // The most charts a file keeps as charts: a file with more says so when it is opened, and Insert stops there with a message.
    void theLimitOnChartsIsSaidOnOpenAndOnInsert()
    {
        Parts p = chartPptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        const qsizetype named = xml.indexOf(QStringLiteral("name=\"Chart 8\"")), from = xml.lastIndexOf(QStringLiteral("<p:graphicFrame>"), named), to = xml.indexOf(QStringLiteral("</p:graphicFrame>"), named) + 17;
        QVERIFY(named > 0 && from > 0);
        const QString frame = xml.mid(from, to - from);
        QString more;
        for (int i = 0; i < office::sheet::kMostChartsInFile + 3; ++i) {
            QString copy = frame;
            copy.replace(QStringLiteral("id=\"9\" name=\"Chart 8\""), QStringLiteral("id=\"%1\" name=\"Chart %1\"").arg(100 + i));
            more += copy;
        }
        xml.insert(to, more);
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString notes;
        auto d = deck::importPresentation(pack(p), &notes);
        QVERIFY(d);
        QCOMPARE(jp::chartObjectsIn(*d), office::sheet::kMostChartsInFile);
        QVERIFY2(notes.contains(QStringLiteral("more charts than can be changed")), qPrintable(notes));
        // At the limit, Insert > Chart adds none and says why.
        DeckWindow w;
        w.editor()->setDocument(std::move(d));
        QSignalSpy said(w.editor(), &Editor::status);
        const int items = int(w.editor()->doc()->pages[0]->items.size());
        w.editor()->setCurrentPage(0);
        QVERIFY(jp::insertChart(w.editor(), office::sheet::ChartForm::Column).isEmpty());
        QCOMPARE(int(w.editor()->doc()->pages[0]->items.size()), items);
        QCOMPARE(said.size(), 1);
        QVERIFY(said.first().first().toString().contains(QStringLiteral("most charts")));
    }

    // A chart that is not changed is written as the file had it, byte for byte; the other parts it links to come with it.
    void anUnchangedChartPartIsWrittenAsItWasRead()
    {
        Parts p = chartPptx();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        office::Package pkg;
        QVERIFY(pkg.read(bytes, &err));
        QCOMPARE(pkg.part(QStringLiteral("/ppt/charts/chart1.xml")), p.data["/ppt/charts/chart1.xml"].xml);
        // And again, through a second save of what that gave.
        auto again = deck::importPresentation(bytes, &err);
        office::Package second;
        QVERIFY(second.read(deck::exportPresentation(*again, &err), &err));
        QCOMPARE(second.part(QStringLiteral("/ppt/charts/chart1.xml")), p.data["/ppt/charts/chart1.xml"].xml);
    }

    // A chart is not read, checked, and drawn again each time something asks what it is.
    void aChartIsReadOnceForAllThatAskWhatItIs()
    {
        auto d = deckWithChart();
        PictureItem *chart = chartsOn(*d).first();
        chart->chartXml += " ";   // (a part this thread has not been asked about)
        const qint64 before = jp::chartInfosMadeForTest();
        for (int i = 0; i < 12; ++i) QVERIFY(jp::chartInfoOfPicture(*d, *chart).valid);
        QCOMPARE(jp::chartInfosMadeForTest() - before, qint64(1));
        // A change makes a new part, which is read once.
        QVERIFY(jp::changeChartOf(*d, *chart, [](office::Chart &c) { return office::sheet::chartSetTitle(c, true, QStringLiteral("T")); }));
        const qint64 mid = jp::chartInfosMadeForTest();
        for (int i = 0; i < 12; ++i) QVERIFY(jp::chartInfoOfPicture(*d, *chart).titleShown);
        QCOMPARE(jp::chartInfosMadeForTest() - mid, qint64(1));
    }

    // A chart part's text in a file is not decoded when it is longer than a part may be.
    void anOversizeChartPartIsNotDecoded()
    {
        PictureItem small;
        small.chartXml = "<c:chartSpace/>";
        small.chartSize = QSizeF(10, 10);
        PictureItem back;
        back.fromJson(small.toJson());
        QCOMPARE(back.chartXml, small.chartXml);
        QJsonObject big = small.toJson();
        big["chart"] = QString(int(kMaxChartPartBytes) / 3 * 4 + 1000, QLatin1Char('A'));
        PictureItem refused;
        refused.fromJson(big);
        QVERIFY(refused.chartXml.isEmpty());
    }
};

JP_TEST_CLASS(DeckChartTests)
#include "tst_deck_charts.moc"
