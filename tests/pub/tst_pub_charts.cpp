// JeffPub's tests of charts the person makes: Insert > Chart, the Chart tab's changes, and how they are saved (.jpub keeps the chart, .pub a picture of it).
#include "pubhelpers.h"
#include "app/chartedit.h"
#include "core/chartobject.h"
#include "office/chart_write.h"
#include "../chartembedhelpers.h"
#include "../chartmenu.h"
#include "../withdialog.h"
#include "app/chartactions.h"
#include "app/chartdesign.h"
#include "app/chartdialogs.h"
#include "app/ribbon.h"
#include "app/theme.h"
#include "sheet/chartedit.h"
#include "sheet/chartembed.h"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QTableWidget>
#include <QToolButton>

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
        withDialog([&] { w.act(QStringLiteral("chart.editData"))->trigger(); }, QStringLiteral("chartDataDialog"), [&](QDialog *d) {
            auto *table = d->findChild<QTableWidget *>(QStringLiteral("chartDataTable"));
            QVERIFY(table);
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

    static void typeIntoTheGrid(jp::MainWindow &w, const QString &command, const std::function<void(QTableWidget *)> &edit)
    {
        withDialog([&] { w.act(command)->trigger(); }, QStringLiteral("chartDataDialog"), [&](QDialog *d) {
            auto *table = d->findChild<QTableWidget *>(QStringLiteral("chartDataTable"));
            QVERIFY(table);
            edit(table);
        });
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
        for (const char *id : {"chartdesign.selectData", "chartdesign.switch"}) {
            QVERIFY2(!w.act(QString::fromLatin1(id))->isEnabled(), id);
            QVERIFY2(w.act(QString::fromLatin1(id))->toolTip().contains(QStringLiteral("workbook")), id);
        }
        const QByteArray bookBefore = jp::chartWorkbookOf(*ed->doc(), *pic);
        QVERIFY(bookBefore.startsWith("PK"));
        const int stepsBefore = ed->undoStack()->count();
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](QTableWidget *table) {
            QCOMPARE(table->rowCount(), 4);
            QCOMPARE(table->columnCount(), 3);
            QCOMPARE(table->item(0, 1)->text(), QStringLiteral("Sales"));
            QCOMPARE(table->item(2, 0)->text(), QStringLiteral("Q2"));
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
            typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](QTableWidget *table) { table->item(3, 2)->setText(QStringLiteral("60")); });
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
        typeIntoTheGrid(w, QStringLiteral("chartdesign.editData"), [](QTableWidget *table) { table->item(2, 1)->setText(QStringLiteral("42")); });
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
        typeIntoTheGrid(into, QStringLiteral("chartdesign.editData"), [](QTableWidget *table) { table->item(3, 2)->setText(QStringLiteral("60")); });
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
        // A workbook of 16 MB and a byte.
        {
            const int before = int(chartsOn(*ed->doc()).size());
            QStringList said;
            pasteBlock(withPart([&](QJsonObject *parts) {
                QJsonObject book = parts->value(sheet).toObject();
                book[QStringLiteral("data")] = QString(jp::office::sheet::kMostEmbeddedWorkbookBytes / 3 * 4 + 8, QLatin1Char('A'));
                book[QStringLiteral("sha")] = QString();
                (*parts)[sheet] = book;
            }), &said);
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
        const int most = jp::kMostKeptWorkbooksInDocument;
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

    // The bytes: five workbooks of 14 MB are more than 64 MB; at open the fifth is not kept, and a paste of one more is not kept either.
    void aDocumentKeepsOnlySoManyBytesOfChartWorkbooks()
    {
        ClipboardRestored restore;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray big(14 << 20, 'x');
        const QString path = dir.filePath(QStringLiteral("big.jpub"));
        {
            auto d = publicationWithWorkbookCharts(5, big);
            QString err;
            QVERIFY2(jp::savePublication(*d, path, QImage(), &err), qPrintable(err));
        }
        jp::MainWindow w;
        QStringList told;
        w.setNotifier([&](const QString &, const QString &text) { told << text; });
        QVERIFY(w.openFile(path));
        jp::Editor *ed = w.editor();
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 4);
        QVERIFY(jp::keptWorkbooksIn(*ed->doc()).bytes <= jp::kMostKeptWorkbookBytesInDocument);
        QCOMPARE(ed->doc()->chartWorkbooksNotKept, 1);
        QCOMPARE(told.size(), 1);
        ed->setCurrentPage(0);
        // Room for 8 MB (64 - 56): a copy of a 14 MB one is not kept, a copy of the numbers only is made.
        ed->select(chartsOn(*ed->doc()).first()->id);
        ed->copy();
        QSignalSpy spy(ed, &jp::Editor::status);
        ed->paste();
        QCOMPARE(jp::keptWorkbooksIn(*ed->doc()).workbooks, 4);
        QVERIFY(!jp::selectedChart(ed)->chartXml.contains("externalData"));
        QCOMPARE(spy.size(), 1);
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
        withDialog([&] { w.act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartDataDialog"), [&](QDialog *d) {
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
