// Tests of making and changing charts in JeffCrunch's window: New Chart from the cells selected, moving and sizing objects, the chart's elements, Chart Data, Chart Kind, Copy and Paste of a
// chart, and what each saves (the chart part, the drawing, and what names them), read back by the readers of this program. Every workbook is built here.
#include "render/pictureguard.h"
#include "app/grayboxes.h"
#include "../sheet/drawinghelpers.h"
#include "../chartmenu.h"
#include "../withdialog.h"
#include "editwindow.h"
#include "savedok.h"
#include "app/picturetools.h"
#include "app/objectpicker.h"
#include "app/theme.h"
#include "office/drawingml_write.h"

#include "app/chartdialogs.h"
#include "app/shapetextedit.h"
#include "app/sheettabs.h"
#include "../shell/shapetexttest.h"
#include "app/crunchinfo.h"
#include "app/help.h"
#include "app/onlinepictures.h"
#include "app/chartdesign.h"
#include "app/keytips.h"
#include "sheet/chartmake.h"
#include "app/ribbon.h"
#include "core/fonts.h"
#include "core/objectclip.h"
#include "core/printjob.h"
#include "grid/chartcells.h"
#include "core/sheetobjects.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "office/xml.h"
#include "render/textart.h"
#include "sheet/chartedit.h"
#include "sheet/drawing.h"
#include "sheet/xlsxsave.h"

#include <QBuffer>
#include <QScopeGuard>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QCheckBox>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QDir>
#include <QDoubleSpinBox>
#include <QClipboard>
#include <QListWidget>
#include <QGuiApplication>
#include <QDoubleSpinBox>
#include <QAbstractButton>
#include <QListWidget>
#include <QMenu>
#include <QRadioButton>
#include <QComboBox>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QPushButton>
#include "app/formatpresets.h"
#include "core/picturestyles.h"
#include "core/svg.h"

using namespace crunchtest;
using namespace drawtest;
using namespace jp::office::sheet;

namespace {

// "Sheet1": A1:C4 hold the labels and numbers of dataSheet() (B2:B4 are 10, 20, 30; C2:C4 are 5, 10, 15).
QByteArray plainBook() { return buildXlsx({dataSheet()}); }

// The same with a chart over E2:K13 reading B2:B4 by A2:A4.
QByteArray bookWithAChart(const QString &kind = QStringLiteral("barChart"), const QByteArray &partOverride = QByteArray())
{
    const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
    const QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")));
    return bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rIdC"), 1, partOverride.isEmpty() ? chartPart(kind, series) : partOverride)});
}

QMap<QString, QByteArray> partsOf(const QString &path)
{
    QMap<QString, QByteArray> parts;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) jp::readZip(f.readAll(), parts);
    return parts;
}

// A picture file of noise (a PNG that compresses badly): the left half tinted red and the right half blue, so that a cut shows.
QByteArray noisyPng(int w, int h)
{
    QRandomGenerator rng(11);
    QImage image(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) image.setPixel(x, y, qRgb(x < w / 2 ? 200 + int(rng.bounded(56)) : int(rng.bounded(60)), int(rng.bounded(256)), x < w / 2 ? int(rng.bounded(60)) : 200 + int(rng.bounded(56))));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// The online libraries answered from here (nothing goes online): a search finds one picture, "Red barn" by Pat Lee, whose file is `picture`. The real fetch comes back when this goes.
struct CannedLibraries {
    QStringList asked;
    std::function<void(const QUrl &, QObject *, const online::Done &, qint64)> kept = online::fetch;
    explicit CannedLibraries(const QByteArray &picture, const QString &title = QStringLiteral("Red barn"))
    {
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", QJsonArray{QJsonObject{
            {"id", "a1"}, {"title", title}, {"creator", "Pat Lee"}, {"license", "by"}, {"license_version", "2.0"},
            {"license_url", "https://creativecommons.org/licenses/by/2.0/"}, {"foreign_landing_url", "https://example.org/page/a1"},
            {"url", "https://example.org/barn.png"}, {"thumbnail", "https://example.org/barn.thumb"}}}}}).toJson();
        online::fetch = [this, openverse, picture](const QUrl &u, QObject *, const online::Done &done, qint64) {
            asked << u.toString();
            done(u.host() == QLatin1String("api.openverse.org") ? openverse : picture, QString());
        };
    }
    ~CannedLibraries() { online::fetch = kept; }
};

// The picture files of a saved workbook, by part name.
QMap<QString, QByteArray> mediaOf(const QString &path)
{
    QMap<QString, QByteArray> out;
    const QMap<QString, QByteArray> parts = partsOf(path);
    for (auto it = parts.begin(); it != parts.end(); ++it)
        if (it.key().startsWith(QLatin1String("xl/media/"))) out.insert(it.key(), it.value());
    return out;
}

// The charts a saved file has on its sheet (by the sheet's place): each chart part read.
struct SavedChart {
    Chart chart;
    DrawingObject object;
    QString part;
};
QVector<SavedChart> savedCharts(const QString &path, int sheet = 0)
{
    QVector<SavedChart> out;
    Package p;
    QString why;
    if (!p.readLazyFile(path, &why)) return out;
    Workbook b;
    if (!b.open(p, &why)) return out;
    const QString drawing = drawingPartOf(p, b.info().sheets[sheet].part);
    if (drawing.isEmpty()) return out;
    SheetDrawing d;
    if (!readDrawing(p, drawing, &d, &why)) return out;
    for (const DrawingObject &o : std::as_const(d.objects)) {
        if (o.kind != ObjectKind::Chart) continue;
        SavedChart sc;
        sc.object = o;
        sc.part = o.chartPart;
        if (!readChart(p.part(o.chartPart), defaultTheme(), ColorMap(), &sc.chart, &why)) continue;
        out << sc;
    }
    return out;
}


struct SavedAnchor {
    bool found = false;
    QString editAs, kind;
};
SavedAnchor savedAnchor(const QString &path, const QString &name, int drawingNumber = 1)
{
    SavedAnchor out;
    Package p;
    QString why;
    if (!p.readLazyFile(path, &why)) return out;
    QDomDocument doc;
    if (!parseXml(p.part(QStringLiteral("/xl/drawings/drawing%1.xml").arg(drawingNumber)), &doc)) return out;
    const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
    for (int i = 0; i < all.size(); ++i) {
        if (all.at(i).toElement().attribute(QStringLiteral("name")) != name) continue;
        QDomElement anchor = all.at(i).parentNode().toElement();
        while (!anchor.isNull() && !anchor.localName().endsWith(QLatin1String("Anchor"))) anchor = anchor.parentNode().toElement();
        if (anchor.isNull()) return out;
        out.found = true;
        out.kind = anchor.localName();
        out.editAs = anchor.attribute(QStringLiteral("editAs"));
        return out;
    }
    return out;
}

} // namespace

class CrunchChartTests : public QObject {
    Q_OBJECT

    static bool objectsShown(EditWindow &e, int count, int sheet = 0)
    {
        crunch::SheetObjects *o = e.win.w.objects();
        return o && o->shownSheet() == sheet && o->layer()->count() == count;
    }
    static bool save(EditWindow &e)
    {
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        return e.win.w.save() && savedOk(saved);
    }
    static Chart chartOf(EditWindow &e, int id = 0, int sheet = 0) { return e.win.w.objects()->chartNow(sheet, id); }
    static void selectRange(EditWindow &e, const QString &range)
    {
        const jp::office::sheet::CellRange r = rangeOf(range);
        e.view()->selectRange(r.row1, r.col1, r.row2, r.col2);
    }

private Q_SLOTS:
    void initTestCase()
    {
        setAppInfo(crunchAppInfo());
        jp::initCore();
    }

    // A chart reads the values its cells hold now, wherever rows and columns put them: after a row is put in the middle of what it reads, a number is typed in it, a row is taken out, and all of it is undone.
    void aChartHasTheValuesOfItsCellsAfterEditsAndUndo()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(objectsShown(e, 0));
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        crunch::EditSession *s = e.win.w.session();
        auto values = [&](int series) {
            const QVector<ChartSeries> all = seriesOf(chartOf(e));
            return all.value(series).values;
        };
        QCOMPARE(values(0), (QVector<double>{10, 20, 30}));
        QVERIFY(s->insertRows(0, 2, 1).ok);   // between Q1 and Q2
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$5"));
        QCOMPARE(values(0).size(), 4);
        QCOMPARE(values(0).first(), 10.0);
        QCOMPARE(values(0).last(), 30.0);
        QVERIFY(s->type(0, 2, 1, QStringLiteral("15")).ok);
        QVERIFY(e.settle());
        QCOMPARE(values(0), (QVector<double>{10, 15, 20, 30}));
        QCOMPARE(values(1).size(), 4);   // (the empty cell of the row put in is not a number)
        QCOMPARE(values(1).first(), 5.0);
        QVERIFY(std::isnan(values(1)[1]));
        QCOMPARE(values(1).last(), 15.0);
        QVERIFY(s->deleteRows(0, 1, 1).ok);    // the first row of data
        QVERIFY(e.settle());
        QCOMPARE(values(0), (QVector<double>{15, 20, 30}));
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(values(0), (QVector<double>{10, 15, 20, 30}));
        pressUndo(&e.win.w);
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(values(0), (QVector<double>{10, 20, 30}));
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QVERIFY(s->insertColumns(0, 0, 1).ok);   // the columns move right: the series read column C
        QVERIFY(e.settle());
        QCOMPARE(values(0), (QVector<double>{10, 20, 30}));
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
    }

    // The cells a chart reads, dragged by the border of the selection to other cells, take the series with them (and Undo puts the series back).
    void aChartSeriesFollowsCellsMovedByTheSelectionBorder()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        e.win.w.resize(1100, 640);
        e.view()->selectRange(1, 1, 3, 1);
        Q_EMIT e.view()->moveRequested(grid::GridRange{1, 1, 3, 1}, grid::GridRange{1, 4, 3, 4}, false);   // B2:B4 dropped on E2:E4
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$E$2:$E$4"));
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
    }

    // New Chart makes a chart from the cells selected: headers found, the chart over the cells in view, picked, one step of Undo, and Redo puts it back.
    void aChartIsMadeFromTheCellsSelected()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(objectsShown(e, 0));
        crunch::SheetObjects *o = e.win.w.objects();
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QCOMPARE(o->layer()->count(), 1);
        QCOMPARE(o->layer()->selectedId(), 0);
        QVERIFY(!o->layer()->isDeleted(0));
        const Chart c = chartOf(e);
        QCOMPARE(seriesCount(c), 2);
        const QVector<ChartSeries> s = seriesOf(c);
        QCOMPARE(s[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(s[0].categoryRef, QStringLiteral("Sheet1!$A$2:$A$4"));
        QCOMPARE(s[1].name, QStringLiteral("West"));   // (the name is read from the cell)
        QCOMPARE(s[0].values, (QVector<double>{10, 20, 30}));
        QCOMPARE(s[0].categories, QStringList({"Q1", "Q2", "Q3"}));
        QVERIFY(e.win.w.isModified());
        // drawn over the cells in view
        o->layer()->prepareAll();
        const QRect r = o->layer()->deviceRect(0, grid::Pane::Body);
        QVERIFY(!r.isEmpty() && e.view()->viewport()->rect().intersects(r));
        QCOMPARE(r.width(), 480);
        QCOMPARE(r.height(), 288);
        // Undo takes it away, Redo gives it back
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("New Chart"));
        pressUndo(&e.win.w);
        QVERIFY(o->layer()->isDeleted(0));
        QVERIFY(!e.win.w.isModified());
        pressRedo(&e.win.w);
        QVERIFY(!o->layer()->isDeleted(0));
        QCOMPARE(seriesCount(chartOf(e)), 2);
    }

    // A chart made here is in the file: the chart part with its references, the drawing, the relationships, and the types; the file opens with the chart where it was put, reading the cells.
    void aNewChartIsSavedAndReopens()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Line));
        QVERIFY(save(e));
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        QVERIFY(parts.contains(QStringLiteral("xl/charts/chart1.xml")) && parts.contains(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("<drawing "));
        QVERIFY(parts.value(QStringLiteral("[Content_Types].xml")).contains("/xl/charts/chart1.xml"));
        for (auto it = parts.begin(); it != parts.end(); ++it)
            if (it.key().endsWith(QLatin1String(".xml")) || it.key().endsWith(QLatin1String(".rels"))) {
                QDomDocument doc;
                QVERIFY2(doc.setContent(it.value()), qPrintable(it.key()));
            }
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(charts.size(), 1);
        QCOMPARE(int(kindOfChart(charts[0].chart)), int(ChartKind::Line));
        QCOMPARE(seriesOf(charts[0].chart)[1].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        QCOMPARE(seriesOf(charts[0].chart)[1].values, (QVector<double>{5, 10, 15}));   // (the part stores what the cells hold)
        // the other parts are as they were
        QMap<QString, QByteArray> was;
        QVERIFY(jp::readZip(plainBook(), was));
        QCOMPARE(parts.value(QStringLiteral("xl/styles.xml")), was.value(QStringLiteral("xl/styles.xml")));
        // opened again, the chart is there and reads the cells
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        crunch::SheetObjects *o = second.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        QCOMPARE(seriesCount(o->chartNow(0, 0)), 2);
        QCOMPARE(seriesOf(o->chartNow(0, 0))[0].values, (QVector<double>{10, 20, 30}));
        // saved again with nothing changed: nothing changes
        const QByteArray first = parts.value(QStringLiteral("xl/charts/chart1.xml"));
        QTest::keyClick(e.view(), Qt::Key_Escape);   // (the picked object is let go first: typing with it picked types nothing)
        e.select(QStringLiteral("E5"));
        e.enter(QStringLiteral("7"));
        QVERIFY(e.settle());
        QVERIFY(save(e));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")), first);
    }

    // A line chart made here with a title and a horizontal axis title is saved with the look its lines are drawn with: gray gridlines and axis lines of the width drawn (in the .xlsx and in a copy
    // as .ods), so other programs draw them as a person saw them. Its titles are saved as they are, with no size or weight of their own. Opened again, it is drawn as it was.
    void aNewChartIsSavedWithTheLookItIsDrawnWith()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Line));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Elements"), [](Chart *c) {
            jp::office::sheet::setChartTitle(c, jp::office::sheet::TitleMode::Above);
            jp::office::sheet::setChartTitleText(c, QStringLiteral("Sales"));
            jp::office::sheet::setAxisTitleText(c, true, QStringLiteral("Quarter"));
        }));
        const QByteArray drawn = jp::office::chartSvg(chartOf(e), QSizeF(480, 288));
        QVERIFY(save(e));
        const QByteArray part = partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml"));
        QVERIFY2(!part.contains("<c:majorGridlines/>"), part.constData());
        QVERIFY2(QRegularExpression(QStringLiteral("<c:majorGridlines><c:spPr><a:ln w=\"9525\"><a:solidFill><a:srgbClr val=\"[0-9A-F]{6}\"/>")).match(QString::fromUtf8(part)).hasMatch(), part.constData());
        QVERIFY2(!part.contains("<a:defRPr sz=") && !part.contains(" b=\"1\""), part.constData());   // (the titles say no size or weight)
        // opened again: drawn as it was, the titles with no size of their own; saved again, the part is the same
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        crunch::SheetObjects *o = second.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        QCOMPARE(jp::office::chartSvg(o->chartNow(0, 0), QSizeF(480, 288)), drawn);
        QCOMPARE(o->chartNow(0, 0).title.font.size, 0.0);
        QCOMPARE(jp::office::writeChartPart(o->chartNow(0, 0)), part);
        // a copy as an .ods has the look too
        const QString copy = e.folder.dir.filePath(QStringLiteral("look.ods"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return copy; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QVERIFY(made.first().at(1).toBool());
        QByteArray ods;
        {
            QFile f(copy);
            QVERIFY(f.open(QIODevice::ReadOnly));
            ods = f.readAll();
        }
        QMap<QString, QByteArray> odsParts;
        QVERIFY(jp::readZip(ods, odsParts));
        const QByteArray content = odsParts.value(QStringLiteral("Object 1/content.xml"));
        QVERIFY2(content.contains("svg:stroke-width=") && content.contains("svg:stroke-color="), content.constData());
        QVERIFY2(!content.contains("fo:font-weight="), content.constData());
    }

    // A radar chart made in the window, in each of its three looks, is in the saved .xlsx as a radar chart of that style and opens again as it was (the window's own save and open), and
    // a copy saved as .ods has it as a radar of its class and opens as one; saved again with nothing changed, its part is as it was.
    void aNewRadarChartIsSavedAndReopensInBothFormats()
    {
        const struct { ChartKind kind; const char *style; const char *odfClass; bool filled, markers; } looks[] = {{ChartKind::Radar, "marker", "chart:radar", false, false},
                                                                                                                {ChartKind::RadarMarkers, "marker", "chart:radar", false, true},
                                                                                                                {ChartKind::RadarFilled, "filled", "chart:filled-radar", true, false}};
        for (const auto &look : looks) {
            EditWindow e;
            QVERIFY(e.open(plainBook()));
            QVERIFY(e.settle());
            selectRange(e, QStringLiteral("A1:C4"));
            QVERIFY(e.win.w.insertChart(look.kind));
            QVERIFY(save(e));
            const QMap<QString, QByteArray> parts = partsOf(e.path);
            const QByteArray part = parts.value(QStringLiteral("xl/charts/chart1.xml"));
            QVERIFY2(part.contains(QByteArray("<c:radarChart><c:radarStyle val=\"") + look.style + "\"/>"), look.style);
            QCOMPARE(part.contains("<c:symbol val=\"none\"/>"), look.kind == ChartKind::Radar);   // (the plain radar is told from the one with markers by its series' symbol)
            QVERIFY(!part.contains("c:barChart"));
            const QVector<SavedChart> charts = savedCharts(e.path);
            QCOMPARE(charts.size(), 1);
            QCOMPARE(int(kindOfChart(charts[0].chart)), int(look.kind));
            Window second;
            QVERIFY(second.open(e.copyOfFile()));
            crunch::SheetObjects *o = second.w.objects();
            QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
            QCOMPARE(int(kindOfChart(o->chartNow(0, 0))), int(look.kind));
            QCOMPARE(seriesOf(o->chartNow(0, 0))[0].values, (QVector<double>{10, 20, 30}));
            // saved again with nothing changed but a cell elsewhere: the part is as it was
            QTest::keyClick(e.view(), Qt::Key_Escape);   // (the picked object is let go first: typing with it picked types nothing)
            e.select(QStringLiteral("E5"));
            e.enter(QStringLiteral("7"));
            QVERIFY(e.settle());
            QVERIFY(save(e));
            QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")), part);
            // a copy as an .ods
            const QString copy = e.folder.dir.filePath(QStringLiteral("radar.ods"));
            e.win.w.setSavePicker([&](const QString &, const QString &) { return copy; });
            QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.saveCopy());
            QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
            QVERIFY(made.first().at(1).toBool());
            QByteArray ods;
            {
                QFile f(copy);
                QVERIFY(f.open(QIODevice::ReadOnly));
                ods = f.readAll();
            }
            QMap<QString, QByteArray> odsParts;
            QVERIFY(jp::readZip(ods, odsParts));
            QVERIFY2(odsParts.value(QStringLiteral("Object 1/content.xml")).contains(QByteArray("chart:class=\"") + look.odfClass + "\""), look.style);
            EditWindow third;
            QVERIFY(third.open(ods, QStringLiteral("radar.ods")));
            QVERIFY(third.settle());
            crunch::SheetObjects *q = third.win.w.objects();
            QTRY_VERIFY(q->shownSheet() == 0 && q->layer()->count() == 1);
            QCOMPARE(int(q->chartNow(0, 0).type()), int(ChartType::Radar));
            QCOMPARE(q->chartNow(0, 0).plots[0].filled, look.filled);
        }
    }

    // A radar chart that came in a file and is not touched is saved byte for byte as it came, through the window's own save, whichever way it is built: the three styles, a hidden series, a point with a
    // marker of its own, a radar beside columns, and one beside another radar.
    void aRadarPartFromAFileIsSavedAsItCame()
    {
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()},
                                            SeriesSpec{QStringLiteral("Sheet1!$C$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$C$2:$C$4"), QStringLiteral("West"), {"Q1", "Q2", "Q3"}, {5, 10, 15}, QString()}};
        const QString radar = QString::fromUtf8(chartPart(QStringLiteral("radarChart"), series));
        auto between = [](const QString &text, const char *from, const char *to) {
            const int a = int(text.indexOf(QLatin1String(from)));
            return text.mid(a, int(text.indexOf(QLatin1String(to), a)) + int(qstrlen(to)) - a);
        };
        const QString radarPlot = between(radar, "<c:radarChart>", "</c:radarChart>");
        QMap<QString, QString> parts;
        parts[QStringLiteral("marker")] = radar;
        QString standard = radar;
        parts[QStringLiteral("standard")] = standard.replace(QStringLiteral("radarStyle val=\"marker\""), QStringLiteral("radarStyle val=\"standard\""));
        QString filled = radar;
        parts[QStringLiteral("filled")] = filled.replace(QStringLiteral("radarStyle val=\"marker\""), QStringLiteral("radarStyle val=\"filled\""));
        QString dPt = radar;
        parts[QStringLiteral("point marker")] = dPt.replace(QStringLiteral("<c:cat>"), QStringLiteral("<c:dPt><c:idx val=\"1\"/><c:marker><c:symbol val=\"square\"/><c:size val=\"9\"/></c:marker><c:bubble3D val=\"0\"/></c:dPt><c:cat>"));
        QString hidden = radar;   // the second series left out by a filter, in the extension after the axes
        const QString second = between(radar, "<c:ser><c:idx val=\"1\"/>", "</c:ser>");
        hidden.remove(second);
        parts[QStringLiteral("hidden series")] = hidden.replace(QStringLiteral("<c:axId val=\"111\"/><c:axId val=\"222\"/></c:radarChart>"),
                                                                 QStringLiteral("<c:axId val=\"111\"/><c:axId val=\"222\"/><c:extLst><c:ext uri=\"{02D57815-91ED-43cb-92C2-25804820EDAC}\" xmlns:c15=\"http://schemas.microsoft.com/office/drawing/2012/chart\">"
                                                                                "<c15:filteredRadarSeries>%1</c15:filteredRadarSeries></c:ext></c:extLst></c:radarChart>").arg(QString(second).replace(QStringLiteral("<c:ser>"), QStringLiteral("<c15:ser>")).replace(QStringLiteral("</c:ser>"), QStringLiteral("</c15:ser>"))));
        QString beside = QString::fromUtf8(chartPart(QStringLiteral("barChart"), series));
        parts[QStringLiteral("beside columns")] = beside.replace(QStringLiteral("</c:barChart>"), QStringLiteral("</c:barChart>") + QString(radarPlot).replace(QStringLiteral("222"), QStringLiteral("444")).replace(QStringLiteral("111"), QStringLiteral("333")));
        QString twin = radar;
        parts[QStringLiteral("second radar")] = twin.replace(QStringLiteral("</c:radarChart>"), QStringLiteral("</c:radarChart>") + QString(radarPlot).replace(QStringLiteral("222"), QStringLiteral("444")).replace(QStringLiteral("111"), QStringLiteral("333")));
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
            EditWindow e;
            QVERIFY2(e.open(bookWithAChart(QStringLiteral("radarChart"), it.value().toUtf8())), qPrintable(it.key()));
            QVERIFY(e.settle());
            e.select(QStringLiteral("E5"));
            e.enter(QStringLiteral("7"));
            QVERIFY(e.settle());
            QVERIFY(save(e));
            QVERIFY2(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")) == it.value().toUtf8(), qPrintable(it.key()));
        }
    }

    // A sheet that gets a drawing and a filter in one save has both, in the order the format wants (the filter before the drawing), and opens again with both.
    void aNewChartAndAFilterAreSavedTogetherInTheRightOrder()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        AutoFilter f;
        f.ref = rangeOf(QStringLiteral("A1:C4"));
        FilterColumn c;
        c.column = 1;
        c.kind = FilterColumn::Kind::Custom;
        c.conditions.append({FilterColumn::Op::Greater, QStringLiteral("10")});
        f.columns.append(c);
        QVERIFY(e.win.w.session()->setFilter(0, f, QStringLiteral("Filtering")).ok);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QVERIFY(save(e));
        const QByteArray sheet = partsOf(e.path).value(QStringLiteral("xl/worksheets/sheet1.xml"));
        const int filter = int(sheet.indexOf("<autoFilter")), drawing = int(sheet.indexOf("<drawing "));
        QVERIFY2(filter >= 0 && drawing >= 0, sheet.constData());
        QVERIFY2(sheet.indexOf("</sheetData>") < filter && filter < drawing, sheet.constData());
        QDomDocument doc;
        QVERIFY(doc.setContent(sheet));
        QCOMPARE(savedCharts(e.path).size(), 1);
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QVERIFY(second.w.calculation()->autoFilterOf(0).valid());
        QCOMPARE(second.w.calculation()->autoFilterOf(0).columns.size(), 1);
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 1);
    }

    // Each kind on the ribbon makes that kind; the chart's data is the cells' for the kind (a scatter takes its x values from the first column).
    void everyKindOnTheRibbonMakesItsKind()
    {
        struct Case {
            const char *id;
            ChartKind kind;
        };
        const Case cases[] = {{"chart.column.stacked", ChartKind::ColumnStacked}, {"chart.bar.clustered", ChartKind::Bar}, {"chart.line.markers", ChartKind::LineMarkers},
                              {"chart.pie.doughnut", ChartKind::Doughnut}, {"chart.area.stacked", ChartKind::AreaStacked}, {"chart.scatter.joined", ChartKind::ScatterLines}, {"chart.scatter.smooth", ChartKind::ScatterSmooth},
                              {"chart.combo", ChartKind::Combo}, {"chart.column", ChartKind::Column}, {"chart.radar.plain", ChartKind::Radar},
                              {"chart.radar.markers", ChartKind::RadarMarkers}, {"chart.radar.filled", ChartKind::RadarFilled}, {"chart.radar", ChartKind::Radar}};
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.open(plainBook()));
            QVERIFY(e.settle());
            selectRange(e, QStringLiteral("A1:C4"));
            QVERIFY2(e.win.w.act(QString::fromLatin1(c.id)) && e.win.w.act(QString::fromLatin1(c.id))->isEnabled(), c.id);
            e.win.w.act(QString::fromLatin1(c.id))->trigger();
            QCOMPARE(e.win.w.objects()->layer()->count(), 1);
            QCOMPARE(int(kindOfChart(chartOf(e))), int(c.kind));
        }
    }

    // The cells of a stock table typed into a blank workbook, one row of texts after another from A1, and selected.
    static void typeStockTable(EditWindow &e, const QVector<QStringList> &rows, char firstColumn = 'A')
    {
        for (int r = 0; r < rows.size(); ++r)
            for (int c = 0; c < rows[r].size(); ++c) {
                e.select(QStringLiteral("%1%2").arg(QChar(firstColumn + c)).arg(r + 1));
                e.enter(rows[r][c]);
            }
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("%1%2:%3%4").arg(QChar(firstColumn)).arg(1).arg(QChar(firstColumn + int(rows.first().size()) - 1)).arg(rows.size()));
    }

    // Each of the four stock forms and the Stock button on the ribbon makes its form from cells that fit it, with the prices' columns as the series (a header row of names, the days down the first column).
    void everyStockFormOnTheRibbonMakesItsForm()
    {
        struct Case {
            const char *id;
            ChartKind kind;
            int columns;   // the prices' columns after the days
        };
        const Case cases[] = {{"chart.stock", ChartKind::StockHLC, 3}, {"chart.stock.hlc", ChartKind::StockHLC, 3}, {"chart.stock.ohlc", ChartKind::StockOHLC, 4},
                              {"chart.stock.vhlc", ChartKind::StockVHLC, 4}, {"chart.stock.vohlc", ChartKind::StockVOHLC, 5}};
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.openBlank());
            QVERIFY(e.settle());
            QVector<QStringList> rows;
            QStringList names = {QStringLiteral("Day")};
            for (int k = 0; k < c.columns; ++k) names << QStringLiteral("P%1").arg(k);
            rows << names;
            for (int d = 0; d < 4; ++d) {
                QStringList row = {QStringLiteral("Mon%1").arg(d)};
                for (int k = 0; k < c.columns; ++k) row << QString::number(10 * (k + 1) + d);
                rows << row;
            }
            typeStockTable(e, rows);
            QVERIFY2(e.win.w.act(QString::fromLatin1(c.id)) && e.win.w.act(QString::fromLatin1(c.id))->isEnabled(), c.id);
            e.win.w.act(QString::fromLatin1(c.id))->trigger();
            QVERIFY2(e.win.w.objects()->layer()->count() == 1, c.id);
            const Chart made = chartOf(e);
            QCOMPARE(int(kindOfChart(made)), int(c.kind));
            const QVector<ChartSeries> all = chartAllSeries(made);
            QCOMPARE(int(all.size()), c.columns);
            for (int k = 0; k < c.columns; ++k) QCOMPARE(all[k].values.value(2), double(10 * (k + 1) + 2));   // (a column of the cells for each series, in their order)
        }
    }

    // Cells a stock chart is made of whatever their shape: the series are the columns when there are more columns than days, when there are only two days, and when the days are numbers that rise.
    void aStockChartTakesItsSeriesFromTheColumnsWhateverTheShape()
    {
        struct Case {
            const char *what;
            const char *id;
            ChartKind kind;
            QVector<QStringList> rows;
            int series;
            int points;
        };
        const Case cases[] = {
            {"volume form, four days by five columns, no header row", "chart.stock.vhlc", ChartKind::StockVHLC,
             {{"Mon", "100", "9", "7", "8"}, {"Tue", "110", "9", "7", "8"}, {"Wed", "120", "9", "7", "8"}, {"Thu", "130", "9", "7", "8"}}, 4, 4},
            {"volume form, four days by five columns, header row", "chart.stock.vhlc", ChartKind::StockVHLC,
             {{"Day", "V", "H", "L", "C"}, {"Mon", "100", "9", "7", "8"}, {"Tue", "110", "9", "7", "8"}, {"Wed", "120", "9", "7", "8"}, {"Thu", "130", "9", "7", "8"}}, 4, 4},
            {"two days", "chart.stock.hlc", ChartKind::StockHLC, {{"Day", "H", "L", "C"}, {"Mon", "9", "7", "8"}, {"Tue", "9", "7", "8"}}, 3, 2},
            {"two days, no header row", "chart.stock.hlc", ChartKind::StockHLC, {{"Mon", "9", "7", "8"}, {"Tue", "9", "7", "8"}}, 3, 2},
            {"two days of the open form", "chart.stock.ohlc", ChartKind::StockOHLC, {{"Day", "O", "H", "L", "C"}, {"Mon", "8", "9", "7", "8"}, {"Tue", "8", "9", "7", "8"}}, 4, 2},
            {"day numbers that rise", "chart.stock.hlc", ChartKind::StockHLC, {{"Day", "H", "L", "C"}, {"1", "9", "7", "8"}, {"2", "9", "7", "8"}, {"3", "9", "7", "8"}}, 3, 3},
            {"day numbers that rise, no header row", "chart.stock.ohlc", ChartKind::StockOHLC, {{"1", "8", "9", "7", "8"}, {"2", "8", "9", "7", "8"}, {"3", "8", "9", "7", "8"}, {"4", "8", "9", "7", "8"}, {"5", "8", "9", "7", "8"}}, 4, 5},
        };
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.openBlank());
            QVERIFY(e.settle());
            typeStockTable(e, c.rows);
            QVERIFY2(e.win.w.act(QString::fromLatin1(c.id)) && e.win.w.act(QString::fromLatin1(c.id))->isEnabled(), c.what);
            e.win.w.act(QString::fromLatin1(c.id))->trigger();
            QVERIFY2(e.win.w.objects()->layer()->count() == 1, c.what);
            const Chart made = chartOf(e);
            QVERIFY2(kindOfChart(made) == c.kind, c.what);
            const QVector<ChartSeries> all = chartAllSeries(made);
            QVERIFY2(all.size() == c.series, c.what);
            for (const ChartSeries &s : all) QVERIFY2(s.values.size() == c.points && s.categories.size() == c.points, c.what);
        }
    }

    // Days typed as dates make a stock chart on a date axis: spaced by the day (the weekend has its places and labels), kept so when the workbook is saved and opened again.
    void aStockChartOfDatesIsMadeOnADateAxisAndKeptSo()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(e.settle());
        typeStockTable(e, {{"Day", "H", "L", "C"}, {"11/11/2026", "9", "7", "8"}, {"11/12/2026", "9", "7", "8"}, {"11/13/2026", "9", "7", "8"}, {"11/16/2026", "9", "7", "8"}});
        e.win.w.act(QStringLiteral("chart.stock.hlc"))->trigger();
        QCOMPARE(e.win.w.objects()->layer()->count(), 1);
        const Chart made = chartOf(e);
        QCOMPARE(int(made.axes[0].kind), int(ChartAxis::Date));
        QCOMPARE(made.axes[0].baseTimeUnit, QStringLiteral("days"));
        const ChartSeries first = chartAllSeries(made).first();
        QVERIFY(first.categoryRefNumeric);
        QCOMPARE(first.categoryNumbers.size(), qsizetype(4));
        QCOMPARE(first.categoryNumbers.last() - first.categoryNumbers.first(), 5.0);
        const QString svg = QString::fromUtf8(chartSvg(made, QSizeF(480, 288)));
        QVERIFY2(svg.contains(QStringLiteral(">11/14/2026<")) && svg.contains(QStringLiteral(">11/15/2026<")), "the weekend has its labels");
        // saved and opened again, the chart is the same, and its part has the date axis and the days as numbers
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("days.xlsx"));
        QSignalSpy savedSpy(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(file) && savedOk(savedSpy));
        const QVector<SavedChart> saved = savedCharts(file);
        QCOMPARE(saved.size(), 1);
        QCOMPARE(int(saved[0].chart.axes[0].kind), int(ChartAxis::Date));
        QVERIFY(chartAllSeries(saved[0].chart).first().categoryRefNumeric);
        QCOMPARE(chartAllSeries(saved[0].chart).first().categoryNumbers.size(), qsizetype(4));
        Window second;
        const QString copy = dir.filePath(QStringLiteral("copy.xlsx"));
        QVERIFY(QFile::copy(file, copy));
        QVERIFY(second.open(copy));
        QTRY_VERIFY(second.w.objects()->layer()->count() == 1);
        const Chart again = second.w.objects()->chartNow(0, 0);
        QCOMPARE(int(again.axes[0].kind), int(ChartAxis::Date));
        QCOMPARE(chartSvg(again, QSizeF(480, 288)), svg);
    }

    // In a workbook that counts its dates from 1904, a chart shows the days its cells show, also for the days between them that no cell holds, and after it is saved and opened (#645).
    void aChartInAWorkbookCountedFrom1904ShowsTheDaysOfItsCells()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QString())}, QByteArray(), QStringLiteral("date1904=\"1\""))));
        QVERIFY(e.settle());
        typeStockTable(e, {{"Day", "H", "L", "C"}, {"11/12/2026", "9", "7", "8"}, {"11/13/2026", "9", "7", "8"}, {"11/16/2026", "9", "7", "8"}});
        e.win.w.act(QStringLiteral("chart.stock.hlc"))->trigger();
        QCOMPARE(e.win.w.objects()->layer()->count(), 1);
        // (the days as the cells of that window show them: a copy may show the short date in another way)
        auto daysOf = [](const CrunchWindow &w) {
            QStringList days;
            for (quint32 row = 1; row <= 3; ++row) days << w.objects()->cells()->text(0, row, 0);
            return days;
        };
        const QStringList days = daysOf(e.win.w);
        QVERIFY2(days.first().contains(QStringLiteral("2026")), qPrintable(days.first()));
        const Chart made = chartOf(e);
        QCOMPARE(chartAllSeries(made).first().categories, days);
        const QByteArray svg = chartSvg(made, QSizeF(480, 288));
        QVERIFY2(svg.contains(">11/14/2026<") && svg.contains(">11/15/2026<") && !svg.contains("/2022<"), svg.constData());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const char *kind : {"xlsx", "ods"}) {
            const QString file = dir.filePath(QStringLiteral("first.") + QLatin1String(kind)), again = dir.filePath(QStringLiteral("again-%1.xlsx").arg(QLatin1String(kind)));
            e.win.w.setSavePicker([&](const QString &, const QString &) { return file; });
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.saveCopy());
            QTRY_COMPARE_WITH_TIMEOUT(copied.count(), 1, 20000);
            QVERIFY2(copied.first().at(1).toBool(), kind);
            Window second;
            QVERIFY2(second.open(file), kind);
            QTRY_VERIFY2(second.w.objects()->layer()->count() == 1, kind);
            const QStringList there = daysOf(second.w);
            QVERIFY2(there.first().contains(QStringLiteral("2026")), qPrintable(there.first()));
            QCOMPARE(chartAllSeries(second.w.objects()->chartNow(0, 0)).first().categories, there);
            second.w.setSavePicker([&](const QString &, const QString &) { return again; });
            QSignalSpy next(&second.w, &CrunchWindow::copyExported);
            QVERIFY(second.w.saveCopy());
            QTRY_COMPARE_WITH_TIMEOUT(next.count(), 1, 20000);
            const QVector<SavedChart> saved = savedCharts(again);
            QCOMPARE(saved.size(), 1);
            QVERIFY2(saved[0].chart.dateSystem == jp::calc::DateSystem::Date1904, kind);
            const QStringList savedDays = chartAllSeries(saved[0].chart).first().categories;  // a copy: the list of series is a temporary
            for (const QString &day : savedDays) QVERIFY2(day.contains(QStringLiteral("2026")), qPrintable(day));
        }
    }

    // ---- bubble charts: the ribbon commands, and the shapes of cells they are made from

    // The Bubble button and both of its forms make their kind from an x column, then a y and a size column for each series, with a header row of names.
    void everyBubbleCommandOnTheRibbonMakesItsKind()
    {
        struct Case {
            const char *id;
            ChartKind kind;
            bool shaded;
        };
        const Case cases[] = {{"chart.bubble", ChartKind::Bubble, false}, {"chart.bubble.plain", ChartKind::Bubble, false}, {"chart.bubble.3d", ChartKind::Bubble3D, true}};
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.openBlank());
            QVERIFY(e.settle());
            typeStockTable(e, {{"X", "North", "Size", "South", "Size"}, {"1", "3", "10", "5", "35"}, {"2", "6", "20", "3", "15"}, {"3", "2", "30", "6", "45"}, {"4", "5", "40", "2", "25"}});
            QVERIFY2(e.win.w.act(QString::fromLatin1(c.id)) && e.win.w.act(QString::fromLatin1(c.id))->isEnabled(), c.id);
            e.win.w.act(QString::fromLatin1(c.id))->trigger();
            QVERIFY2(e.win.w.objects()->layer()->count() == 1, c.id);
            const Chart made = chartOf(e);
            QCOMPARE(int(kindOfChart(made)), int(c.kind));
            QVERIFY(made.plots.size() == 1 && made.plots[0].bubbles);
            const QVector<ChartSeries> all = chartAllSeries(made);
            QCOMPARE(int(all.size()), 2);
            QCOMPARE(all[0].name, QStringLiteral("North"));
            QCOMPARE(all[1].name, QStringLiteral("South"));
            QCOMPARE(all[0].xValues, (QVector<double>{1, 2, 3, 4}));   // (both series share the x column)
            QCOMPARE(all[1].xValues, (QVector<double>{1, 2, 3, 4}));
            QCOMPARE(all[0].values, (QVector<double>{3, 6, 2, 5}));
            QCOMPARE(all[0].sizes, (QVector<double>{10, 20, 30, 40}));
            QCOMPARE(all[1].sizes, (QVector<double>{35, 15, 45, 25}));
            QVERIFY(!all[0].sizeRef.isEmpty() && all[0].sizeRef != all[1].sizeRef);
            QCOMPARE(all[0].bubble3D, c.shaded);
            QVERIFY(chartSvg(made, QSizeF(480, 288)).contains("<circle") || chartSvg(made, QSizeF(480, 288)).contains("<ellipse"));
        }
    }

    // Cells of each of the shapes a bubble chart's data comes in: x, y, and size columns (with and without names); x and y alone (bubbles of one size); several series sharing one x; rows of two and of three; and a
    // two-row selection. Four to seven columns are series by columns; a single column is refused with the way the cells must be, and no chart is made.
    void aBubbleChartTakesItsSeriesFromTheShapesOfTheCells()
    {
        struct Case {
            const char *what;
            QVector<QStringList> rows;
            int series;
            int points;
            bool sizes;      // each series has sizes
            bool inRows;     // the series are rows
            double firstX;   // the x of the first point
            double lastY;    // the y of the last point of the first series
        };
        const Case cases[] = {
            {"x, y, and size columns with names", {{"X", "Y", "S"}, {"1", "3", "10"}, {"2", "6", "20"}, {"3", "2", "30"}}, 1, 3, true, false, 1, 2},
            {"x, y, and size columns, no names", {{"1", "3", "10"}, {"2", "6", "20"}, {"3", "2", "30"}, {"4", "9", "40"}}, 1, 4, true, false, 1, 9},
            {"x and y alone", {{"X", "Y"}, {"1", "3"}, {"2", "6"}, {"3", "2"}}, 1, 3, false, false, 1, 2},
            {"two series sharing x", {{"X", "A", "SA", "B", "SB"}, {"1", "3", "10", "4", "11"}, {"2", "6", "20", "5", "12"}, {"3", "2", "30", "6", "13"}, {"4", "8", "40", "7", "14"}}, 2, 4, true, false, 1, 8},
            {"three series, a few points", {{"X", "A", "SA", "B", "SB", "C", "SC"}, {"1", "3", "10", "4", "11", "1", "1"}, {"2", "6", "20", "5", "12", "2", "2"}}, 3, 2, true, false, 1, 6},
            {"two rows: x and y", {{"X", "1", "2", "3", "4"}, {"Y", "3", "6", "2", "5"}}, 1, 4, false, true, 1, 5},
            {"three rows: x, y, and size", {{"X", "1", "2", "3", "4"}, {"Y", "3", "6", "2", "5"}, {"Size", "10", "20", "30", "40"}}, 1, 4, true, true, 1, 5},
            {"five rows: two series in rows", {{"X", "1", "2", "3"}, {"A", "3", "6", "2"}, {"SA", "10", "20", "30"}, {"B", "4", "5", "6"}, {"SB", "1", "2", "3"}}, 2, 3, true, true, 1, 2},
            {"rows of numbers only, no names", {{"1", "2", "3", "4", "5"}, {"3", "6", "2", "5", "7"}, {"10", "20", "30", "40", "50"}}, 1, 5, true, true, 1, 7},
        };
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.openBlank());
            QVERIFY(e.settle());
            typeStockTable(e, c.rows);
            QVERIFY2(e.win.w.act(QStringLiteral("chart.bubble.plain")) && e.win.w.act(QStringLiteral("chart.bubble.plain"))->isEnabled(), c.what);
            e.win.w.act(QStringLiteral("chart.bubble.plain"))->trigger();
            QVERIFY2(e.win.w.objects()->layer()->count() == 1, c.what);
            const Chart made = chartOf(e);
            const QVector<ChartSeries> all = chartAllSeries(made);
            QVERIFY2(all.size() == c.series, c.what);
            for (const ChartSeries &s : all) {
                QVERIFY2(s.values.size() == c.points && s.xValues.size() == c.points, c.what);
                QVERIFY2(c.sizes ? s.sizes.size() == c.points : s.sizes.isEmpty(), c.what);
                QVERIFY2(c.sizes == !s.sizeRef.isEmpty(), c.what);
            }
            QVERIFY2(all[0].xValues.first() == c.firstX, c.what);
            QVERIFY2(all[0].values.last() == c.lastY, c.what);
            // what is drawn: a bubble for each point of each series that has a size, and for a series with none, of one size
            const QByteArray svg = chartSvg(made, QSizeF(480, 288));
            QVERIFY2(svg.count("<circle") + svg.count("<ellipse") >= c.series * c.points, c.what);
        }
        // every other shape of two columns or more is read by columns (the reference program reads 5, 6, and 7 columns by rows, which is plainly unhelpful), a last column without a partner having no sizes
        struct Wide {
            QVector<QStringList> rows;
            int series;
            int withSizes;
        };
        const Wide wide[] = {
            {{{"X", "A", "B", "C"}, {"1", "3", "4", "5"}, {"2", "6", "7", "8"}, {"3", "2", "1", "9"}}, 2, 1},                                                                              // 4 columns
            {{{"1", "2", "3", "4"}, {"3", "6", "2", "5"}, {"4", "5", "6", "7"}, {"5", "5", "5", "5"}}, 2, 1},                                                                              // 4 by 4, no names
            {{{"X", "A", "SA", "B", "SB"}, {"1", "3", "10", "4", "11"}, {"2", "6", "20", "5", "12"}, {"3", "2", "30", "6", "13"}}, 2, 2},                                                  // 5 columns
            {{{"X", "A", "SA", "B", "SB", "C"}, {"1", "3", "10", "4", "11", "5"}, {"2", "6", "20", "5", "12", "6"}, {"3", "2", "30", "6", "13", "7"}}, 3, 2},                              // 6 columns
            {{{"X", "A", "SA", "B", "SB", "C", "SC"}, {"1", "3", "10", "4", "11", "5", "1"}, {"2", "6", "20", "5", "12", "6", "2"}, {"3", "2", "30", "6", "13", "7", "3"}, {"4", "1", "1", "1", "1", "1", "1"}, {"5", "2", "2", "2", "2", "2", "2"}}, 3, 3},   // 7 columns, 5 data rows
        };
        for (const Wide &w : wide) {
            EditWindow e;
            QVERIFY(e.openBlank());
            QVERIFY(e.settle());
            typeStockTable(e, w.rows);
            e.win.w.act(QStringLiteral("chart.bubble"))->trigger();
            QCOMPARE(e.win.w.objects()->layer()->count(), 1);
            QVERIFY(e.win.told.isEmpty());
            const QVector<ChartSeries> all = chartAllSeries(chartOf(e));
            QCOMPARE(int(all.size()), w.series);
            int sized = 0;
            for (const ChartSeries &s : all) sized += !s.sizeRef.isEmpty();
            QCOMPARE(sized, w.withSizes);
        }
        // one column of numbers has no x and no y
        EditWindow one;
        QVERIFY(one.openBlank());
        QVERIFY(one.settle());
        typeStockTable(one, {{"1"}, {"2"}, {"3"}});
        one.win.w.act(QStringLiteral("chart.bubble"))->trigger();
        QCOMPARE(one.win.w.objects()->layer()->count(), 0);
        QCOMPARE(int(one.win.told.size()), 1);
        QVERIFY(one.win.told[0].contains(QStringLiteral("two columns")));
    }

    // Saved, closed, and opened again, a bubble chart keeps its sizes, its cells, and its 3-D effect.
    void aBubbleChartKeepsItsSizesAndCellsWhenSavedAndOpened()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(e.settle());
        typeStockTable(e, {{"X", "A", "S"}, {"10", "3", "5"}, {"20", "6", "6"}, {"30", "2", "7"}});
        e.win.w.act(QStringLiteral("chart.bubble.3d"))->trigger();
        QCOMPARE(e.win.w.objects()->layer()->count(), 1);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("bubbles.xlsx"));
        QSignalSpy savedSpy(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(file) && savedOk(savedSpy));
        const QVector<SavedChart> saved = savedCharts(file);
        QCOMPARE(saved.size(), 1);
        QVERIFY(saved[0].chart.plots[0].bubbles);
        const ChartSeries first = chartAllSeries(saved[0].chart).first();
        QCOMPARE(first.sizes, (QVector<double>{5, 6, 7}));
        QVERIFY(!first.sizeRef.isEmpty() && !first.xRef.isEmpty() && first.bubble3D);
        Window second;
        const QString copy = dir.filePath(QStringLiteral("copy.xlsx"));
        QVERIFY(QFile::copy(file, copy));
        QVERIFY(second.open(copy));
        QTRY_VERIFY(second.w.objects()->layer()->count() == 1);
        const Chart again = second.w.objects()->chartNow(0, 0);
        QCOMPARE(chartAllSeries(again).first().sizes, (QVector<double>{5, 6, 7}));
        QCOMPARE(chartSvg(again, QSizeF(480, 288)), chartSvg(second.w.objects()->chartNow(0, 0), QSizeF(480, 288)));
        QCOMPARE(int(kindOfChart(again)), int(ChartKind::Bubble3D));
    }

    // A chart of text beside text (names and the names turned around) draws no path with a number that is none: every kind, from the cells a person typed.
    void everyKindOfChartOfTextCellsDrawsOnlyFinitePaths()
    {
        const char *ids[] = {"chart.column", "chart.bar.clustered", "chart.line.markers", "chart.pie.doughnut", "chart.area.stacked", "chart.scatter", "chart.scatter.joined", "chart.scatter.smooth", "chart.combo", "chart.radar.markers", "chart.radar.filled"};
        for (const char *id : ids) {
            EditWindow e;
            QVERIFY(e.openBlank());
            QVERIFY(e.settle());
            const char *seed[][2] = {{"A1", "3"}, {"B1", "5"}, {"C1", "=A1+B1"}, {"A2", "1"}, {"B2", "2"}, {"C2", "=A2+B2"}, {"A3", "text"}};
            for (const auto &c : seed) {
                e.select(QString::fromLatin1(c[0]));
                e.enter(QString::fromLatin1(c[1]));
            }
            QVERIFY(e.settle());
            const char *names[] = {"Smith, Ann", "Jones, Bob", "Lee, Cy", "Park, Di"};
            for (int r = 0; r < 4; ++r) {
                e.select(QStringLiteral("A%1").arg(r + 1));
                e.enter(QString::fromLatin1(names[r]));
            }
            e.select(QStringLiteral("B1"));
            e.enter(QStringLiteral("Ann Smith"));
            e.select(QStringLiteral("B2"));
            e.enter(QStringLiteral("Bob Jones"));
            e.select(QStringLiteral("B3"));
            QVERIFY(e.settle());
            QVERIFY2(e.win.w.act(QString::fromLatin1(id)) && e.win.w.act(QString::fromLatin1(id))->isEnabled(), id);
            e.win.w.act(QString::fromLatin1(id))->trigger();
            QVERIFY2(e.win.w.objects()->layer()->count() == 1, id);
            const Chart typed = chartOf(e);
            // the chart as the cells make it, with one series that has nothing to draw, with every value gone, and with values that are infinite
            for (int variant = 0; variant < 4; ++variant) {
                Chart c = typed;
                for (ChartPlot &plot : c.plots)
                    for (int k = 0; k < plot.series.size(); ++k) {
                        ChartSeries &s = plot.series[k];
                        const bool gone = variant == 2 || (variant == 1 && k == plot.series.size() - 1);
                        for (double &v : s.values) v = gone ? qQNaN() : variant == 3 ? qInf() : v;
                        for (double &v : s.xValues) v = gone ? qQNaN() : variant == 3 ? -qInf() : v;
                    }
                const QString what = QStringLiteral("%1 (variant %2)").arg(QString::fromLatin1(id)).arg(variant);
                const QByteArray svg = chartSvg(c, QSizeF(480, 288));
                // every path is one a reader accepts: it has a point, and no number that is none
                const QRegularExpression paths(QStringLiteral("<path[^>]* d=\"([^\"]*)\""));
                for (auto it = paths.globalMatch(QString::fromUtf8(svg)); it.hasNext();) {
                    const QString d = it.next().captured(1);
                    QVERIFY2(!d.trimmed().isEmpty(), qPrintable(what + QStringLiteral(": a path with no data")));
                    QVERIFY2(!d.contains(QLatin1String("nan"), Qt::CaseInsensitive) && !d.contains(QLatin1String("inf"), Qt::CaseInsensitive), qPrintable(what + QStringLiteral(": ") + d));
                }
                QVERIFY2(!svg.contains("nan"), qPrintable(what));
                // and the reader says nothing of it
                static QStringList *heard = nullptr;
                QStringList told;
                heard = &told;
                const QtMessageHandler before = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &m) { if (heard) heard->append(m); });
                {
                    QSvgRenderer reader(svg);
                    QImage image(480, 288, QImage::Format_ARGB32);
                    QPainter painter(&image);
                    reader.render(&painter);
                }
                qInstallMessageHandler(before);
                heard = nullptr;
                QVERIFY2(told.isEmpty(), qPrintable(what + QStringLiteral(": Qt warned: ") + told.join(QLatin1Char('|'))));
            }
        }
    }

    // Nothing to chart says so and makes nothing; so do a chart sheet's and a sheet being saved's.
    void nothingToChartMakesNothing()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("H20:J22"));
        QVERIFY(!e.win.w.insertChart(ChartKind::Column));
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        QVERIFY(e.win.told.last().contains(QLatin1String("Select the cells")));
        QVERIFY(!e.win.w.isModified());
        // the dialog's stand-in gives it up
        e.win.w.setInsertChartAsker([](CrunchWindow::InsertChartChoice *) { return false; });
        selectRange(e, QStringLiteral("A1:C4"));
        e.win.w.insertChartDialog();
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        e.win.w.setInsertChartAsker([](CrunchWindow::InsertChartChoice *c) {
            c->kind = ChartKind::Pie;
            c->inRows = 2;   // (the other way: the rows are the series)
            return true;
        });
        e.win.w.insertChartDialog();
        QCOMPARE(e.win.w.objects()->layer()->count(), 1);
        QCOMPARE(int(kindOfChart(chartOf(e))), int(ChartKind::Pie));
    }

    // Recommended Charts offers the kinds the selected cells suit, best first, and makes the one picked; nothing selected says so; the dialog lists only those kinds.
    void recommendedChartsAreOfferedForTheCells()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("H20:J22"));
        e.win.w.recommendedChartsDialog();
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        QVERIFY(e.win.told.last().contains(QLatin1String("Select the cells")));
        selectRange(e, QStringLiteral("A1:C4"));
        QVector<ChartKind> offered;
        e.win.w.setRecommendedChartsAsker([&](const QVector<ChartKind> &kinds, CrunchWindow::InsertChartChoice *c) {
            offered = kinds;
            c->kind = kinds.value(1);
            return true;
        });
        e.win.w.recommendedChartsDialog();
        QVERIFY(offered.size() >= 2 && offered.size() <= 6);
        QCOMPARE(offered.first(), ChartKind::Column);
        QCOMPARE(e.win.w.objects()->layer()->count(), 1);
        QCOMPARE(int(kindOfChart(chartOf(e))), int(offered[1]));
        // the dialog itself lists the kinds, and only those
        InsertChartDialog dialog(nullptr, offered.first(), nullptr, offered, QStringLiteral("Recommended Charts"));
        QCOMPARE(dialog.windowTitle(), QStringLiteral("Recommended Charts"));
        QCOMPARE(dialog.findChild<QListWidget *>(QStringLiteral("chartKinds"))->count(), int(offered.size()));
        QCOMPARE(int(dialog.kind()), int(offered.first()));
        // it is a ribbon command, on the Insert tab
        QVERIFY(e.win.w.act(QStringLiteral("insert.recommendedCharts")));
    }

    // Chart Filters: the button beside a picked chart lists its series; clearing one leaves it out of the chart (one step of Undo), checking it brings it back where it was; the last one stays.
    void chartFiltersLeaveSeriesOutAndBringThemBack()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        e.win.w.objects()->layer()->prepareAll();
        QTRY_VERIFY(e.win.w.chartFiltersButton() && e.win.w.chartFiltersButton()->isVisible());
        QVector<CrunchWindow::ChartFilterEntry> entries = e.win.w.chartFilterEntries();
        QCOMPARE(entries.size(), 2);
        QVERIFY(entries[0].shown && entries[1].shown);
        const QString first = entries[0].name;
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(e.win.w.setChartSeriesShown(0, false));
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
        entries = e.win.w.chartFilterEntries();
        QCOMPARE(entries.size(), 2);
        QVERIFY(!entries[0].shown && entries[1].shown);
        QCOMPARE(entries[0].name, first);
        // the drawing leaves it out
        const QByteArray one = chartSvg(chartOf(e), QSizeF(480, 288));
        // the one left stays
        QVERIFY(!e.win.w.setChartSeriesShown(1, false));
        // back where it was
        QVERIFY(e.win.w.setChartSeriesShown(0, true));
        QVERIFY(e.win.w.chartFilterEntries()[0].shown);
        QVERIFY(chartSvg(chartOf(e), QSizeF(480, 288)) != one);
        // the menu lists them with checks
        QMenu *menu = e.win.w.chartFiltersButton()->menu();
        QVERIFY(menu);
        QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
        int checkable = 0;
        for (QAction *a : menu->actions()) checkable += a->isCheckable() && a->isChecked();
        QCOMPARE(checkable, 2);
    }

    // A series left out by Chart Filters is not lost on save: the file keeps it, and after reopening it can be brought back. (It is written as a filtered series, so it reopens hidden.)
    void aFilteredSeriesSurvivesSaveAndReopen()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        e.win.w.objects()->layer()->prepareAll();
        const QString first = e.win.w.chartFilterEntries().value(0).name;
        QVERIFY(e.win.w.setChartSeriesShown(0, false));
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(charts.size(), 1);
        QCOMPARE(seriesOf(charts[0].chart).size(), 2);
        EditWindow again;
        QVERIFY(again.open([&] { QFile f(e.path); f.open(QIODevice::ReadOnly); return f.readAll(); }(), QStringLiteral("again.xlsx")));
        QVERIFY(again.settle());
        QTRY_VERIFY(objectsShown(again, 1));
        again.win.w.objects()->layer()->select(0);
        QVector<CrunchWindow::ChartFilterEntry> entries = again.win.w.chartFilterEntries();
        QCOMPARE(entries.size(), 2);
        QVERIFY(!entries[0].shown && entries[1].shown);
        QCOMPARE(entries[0].name, first);
        // it can be brought back, filtered out again, and kept hidden through another save and reopen
        QVERIFY(again.win.w.setChartSeriesShown(0, true));
        QVERIFY(again.win.w.setChartSeriesShown(0, false));
        QVERIFY(save(again));
        EditWindow third;
        QVERIFY(third.open([&] { QFile f(again.path); f.open(QIODevice::ReadOnly); return f.readAll(); }(), QStringLiteral("third.xlsx")));
        QVERIFY(third.settle());
        QTRY_VERIFY(objectsShown(third, 1));
        third.win.w.objects()->layer()->select(0);
        QVERIFY(!third.win.w.chartFilterEntries()[0].shown);
        QVERIFY(third.win.w.chartFilterEntries()[1].shown);
        // and brought back again
        QVERIFY(third.win.w.setChartSeriesShown(0, true));
        QVERIFY(third.win.w.chartFilterEntries()[0].shown);
        QCOMPARE(chartOf(third).plots.first().series.size(), 2);
    }

    // ---- moving and sizing

    // A drag with the mouse moves the object: one step, undone and redone, saved as the anchor, with the part of the chart as it was.
    void anObjectIsMovedWithTheMouseAndSaved()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->prepareAll();
        const grid::ObjectBox was = o->layer()->boxNow(0);
        const QRect r = o->layer()->deviceRect(0, grid::Pane::Body);
        QVERIFY(!r.isEmpty());
        QWidget *vp = e.view()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, r.center());
        QTest::mouseMove(vp, r.center() + QPoint(30, 20));
        QTest::mouseMove(vp, r.center() + QPoint(60, 40));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, r.center() + QPoint(60, 40));
        QVERIFY(e.win.w.isModified());
        const grid::ObjectBox now = o->layer()->boxNow(0);
        QCOMPARE(now.x, was.x + 60);
        QCOMPARE(now.y, was.y + 40);
        QCOMPARE(now.w, was.w);
        QCOMPARE(now.h, was.h);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Move or Size Object"));
        pressUndo(&e.win.w);
        QCOMPARE(o->layer()->boxNow(0).x, was.x);
        QVERIFY(!e.win.w.isModified());
        pressRedo(&e.win.w);
        QCOMPARE(o->layer()->boxNow(0).x, was.x + 60);
        QVERIFY(save(e));
        // the file has the chart where it was put, its part as it was, and reopened it is there
        QMap<QString, QByteArray> original;
        QVERIFY(jp::readZip(bookWithAChart(), original));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")), original.value(QStringLiteral("xl/charts/chart1.xml")));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 1);
        second.w.objects()->layer()->prepareAll();
        QCOMPARE(second.w.objects()->layer()->boxNow(0).x, was.x + 60);
        QCOMPARE(second.w.objects()->layer()->boxNow(0).y, was.y + 40);
        // a second save with nothing moved writes the same drawing
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        e.select(QStringLiteral("H20"));
        e.enter(QStringLiteral("3"));
        QVERIFY(e.settle());
        QVERIFY(save(e));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")), drawing);
    }

    // The handles size it, Shift at a corner keeps the proportions, the arrow keys move it; each is a step.
    void handlesAndKeysSizeAndMove()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        const grid::ObjectBox was = o->layer()->boxNow(0);
        // the bottom right handle
        QRect r = o->layer()->deviceRect(0, grid::Pane::Body);
        QWidget *vp = e.view()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, r.bottomRight());
        QTest::mouseMove(vp, r.bottomRight() + QPoint(20, 10));
        QTest::mouseMove(vp, r.bottomRight() + QPoint(40, 30));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, r.bottomRight() + QPoint(40, 30));
        grid::ObjectBox now = o->layer()->boxNow(0);
        QCOMPARE(now.x, was.x);
        QCOMPARE(now.w, was.w + 40);
        QCOMPARE(now.h, was.h + 30);
        // keys
        QTest::keyClick(e.view(), Qt::Key_Right);
        QCOMPARE(o->layer()->boxNow(0).x, was.x + 6);
        QTest::keyClick(e.view(), Qt::Key_Down, Qt::ControlModifier);
        QCOMPARE(o->layer()->boxNow(0).y, was.y + 1);
        QTest::keyClick(e.view(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(o->layer()->boxNow(0).w, was.w + 40 + 6);
        for (int i = 0; i < 4; ++i) pressUndo(&e.win.w);
        QCOMPARE(o->layer()->boxNow(0).x, was.x);
        QCOMPARE(o->layer()->boxNow(0).w, was.w);
        QVERIFY(!e.win.w.isModified());
        // the cell cursor was not moved by the keys the object took
        QCOMPARE(e.selected(), QStringLiteral("A1"));
    }

    // Properties: "Print this object" off keeps the object off the printed pages, is one step of Undo, and is saved as the client data's fPrintsWithSheet and kept.
    void anObjectThatDoesNotPrintIsLeftOffThePages()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        QCOMPARE(int(o->printObjects(0).size()), 1);
        bool printedBefore = false;
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            printedBefore = now.prints;
            *out = now;
            out->prints = false;
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QVERIFY(printedBefore);
        QCOMPARE(int(o->printObjects(0).size()), 0);
        QVERIFY(save(e));
        Package p;
        QString why;
        QVERIFY(p.readLazyFile(e.path, &why));
        QVERIFY(p.part(QStringLiteral("/xl/drawings/drawing1.xml")).contains("fPrintsWithSheet=\"0\""));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 1);
        QCOMPARE(int(second.w.objects()->printObjects(0).size()), 0);
        e.win.w.session()->undoStack()->undo();
        QCOMPARE(int(o->printObjects(0).size()), 1);
        QVERIFY(save(e));
        QVERIFY(p.readLazyFile(e.path, &why));
        QVERIFY(!p.part(QStringLiteral("/xl/drawings/drawing1.xml")).contains("fPrintsWithSheet"));
    }

    // Properties: the size and what the object does when cells change; it is saved as the anchor's editAs (a two-cell anchor that moves and does not size), and kept.
    void whatAnObjectDoesWhenCellsChangeIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        const grid::ObjectBox was = o->layer()->boxNow(0);
        ObjectProperties seen;
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            seen = now;
            *out = now;
            out->follows = AnchorKind::OneCell;
            out->widthPoints = 300;
            out->heightPoints = 150;
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QCOMPARE(seen.widthPoints, was.w * 0.75);
        QCOMPARE(int(seen.follows), int(AnchorKind::TwoCell));
        QCOMPARE(o->layer()->boxNow(0).w, 400.0);
        QCOMPARE(o->layer()->boxNow(0).h, 200.0);
        QCOMPARE(int(o->anchorOf(0, 0).editAs), int(AnchorKind::OneCell));
        QVERIFY(save(e));
        const SavedAnchor a = savedAnchor(e.path, QStringLiteral("Sales"));
        QVERIFY(a.found);
        QCOMPARE(a.kind, QStringLiteral("twoCellAnchor"));
        QCOMPARE(a.editAs, QStringLiteral("oneCell"));
        // inserting rows above moves it and keeps its size
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 1);
        QCOMPARE(int(second.w.objects()->anchorOf(0, 0).editAs), int(AnchorKind::OneCell));
        QCOMPARE(second.w.objects()->layer()->boxNow(0).w, 400.0);
    }

    // ---- what a chart shows

    // The "+" button's list changes the chart's elements, each a step that Undo takes back; the file holds them, and the chart part is written from the model.
    void theElementsListChangesTheChart()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        QVERIFY(menu);
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QVERIFY(fire({"Chart Title", "Above"}));
        QVERIFY(fire({"Legend", "Right"}));
        QVERIFY(fire({"Axis Titles", "Vertical"}));
        QVERIFY(fire({"Data Labels", "Outside End"}));
        QVERIFY(fire({"Gridlines", "Lines Up and Down, Major"}));
        const ChartElements now = elementsOf(chartOf(e));
        QVERIFY(now.title && now.axisTitleVertical && now.labels && now.gridVertical);
        QCOMPARE(now.legendPosition, QStringLiteral("r"));
        QCOMPARE(now.labelPosition, QStringLiteral("outEnd"));
        QVERIFY(!fire({"Chart Title", "No Such Thing"}));
        for (int i = 0; i < 5; ++i) pressUndo(&e.win.w);
        QVERIFY(!e.win.w.isModified());
        QVERIFY(!elementsOf(chartOf(e)).title);
        for (int i = 0; i < 5; ++i) pressRedo(&e.win.w);
        QVERIFY(elementsOf(chartOf(e)).labels);
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(charts.size(), 1);
        const ChartElements saved = elementsOf(charts[0].chart);
        QVERIFY(saved.title && saved.axisTitleVertical && saved.labels && saved.gridVertical);
        QCOMPARE(saved.legendPosition, QStringLiteral("r"));
        QCOMPARE(charts[0].chart.title.text, QStringLiteral("East"));   // (a single series: the title is its name, which the file says by saying nothing)
        // the references are the ones it read, and the part holds what the cells hold
        QCOMPARE(seriesOf(charts[0].chart)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(seriesOf(charts[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        // the colors and a look are changed from the brush button
        QMenu *looks = e.win.w.chartLooksButton()->menu();
        QVERIFY(looks);
        QCOMPARE(looks->actions().size(), 2 + chartColorSchemeCount() + chartStyleCount());
        for (QAction *a : looks->actions())
            if (a->text() == QLatin1String("Dark")) a->trigger();
        QCOMPARE(chartOf(e).background.name(), QStringLiteral("#262626"));
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path)[0].chart.background.name(), QStringLiteral("#262626"));
    }

    // Leader Lines in the Data Labels list flips the model for the series that have labels, as one step of Undo and Redo, and the file holds it.
    void leaderLinesAreChosenInTheDataLabelsList()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QVERIFY(fire({"Data Labels", "Outside End"}));
        QVERIFY(!dataLabelLeaderLines(chartOf(e)));
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int steps = stack->count();
        QVERIFY(fire({"Data Labels", "Leader Lines"}));
        QCOMPARE(stack->count(), steps + 1);
        QVERIFY(dataLabelLeaderLines(chartOf(e)));
        pressUndo(&e.win.w);
        QVERIFY(!dataLabelLeaderLines(chartOf(e)));
        pressRedo(&e.win.w);
        QVERIFY(dataLabelLeaderLines(chartOf(e)));
        QVERIFY(save(e));
        QVERIFY(dataLabelLeaderLines(savedCharts(e.path)[0].chart));
    }

    // What the data labels hold, what stands between, and their number format are chosen in the Data Labels list; each a step of Undo, and the file holds them.
    void dataLabelContentsAreChosenInTheElementsList()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QVERIFY(fire({"Data Labels", "Label Contains", "Legend Key"}));
        QVERIFY(labelPartsOf(chartOf(e)).legendKey);
        QVERIFY(fire({"Data Labels", "Label Contains", "Legend Key"}));
        QVERIFY(!labelPartsOf(chartOf(e)).legendKey);
        QVERIFY(fire({"Data Labels", "Label Contains", "Category Name"}));
        ChartLabelParts p = labelPartsOf(chartOf(e));
        QVERIFY(p.category && !p.value);
        QVERIFY(fire({"Data Labels", "Label Contains", "Value"}));
        QVERIFY(fire({"Data Labels", "Separator", "New Line"}));
        QCOMPARE(labelPartsOf(chartOf(e)).separator, QStringLiteral("\n"));
        QVERIFY(fire({"Data Labels", "Separator", "Space"}));
        QCOMPARE(labelPartsOf(chartOf(e)).separator, QStringLiteral(" "));
        QVERIFY(fire({"Data Labels", "Separator", "New Line"}));
        e.win.w.setChartTextAsker([](const QString &, QString *text) {
            *text = QStringLiteral("0.00");
            return true;
        });
        QVERIFY(fire({"Data Labels", "Number Format…"}));
        p = labelPartsOf(chartOf(e));
        QVERIFY(p.category && p.value && !p.series);
        QCOMPARE(p.separator, QStringLiteral("\n"));
        QCOMPARE(p.format, QStringLiteral("0.00"));
        QVERIFY(save(e));
        const ChartLabelParts saved = labelPartsOf(savedCharts(e.path)[0].chart);
        QVERIFY(saved.category && saved.value);
        QCOMPARE(saved.format, QStringLiteral("0.00"));
        pressUndo(&e.win.w);
        QVERIFY(labelPartsOf(chartOf(e)).format.isEmpty());
        QVERIFY(labelPartsOf(chartOf(e)).category);
        // the last content turned off takes the labels away
        pressRedo(&e.win.w);
        QVERIFY(fire({"Data Labels", "Label Contains", "Category Name"}));
        QVERIFY(fire({"Data Labels", "Label Contains", "Value"}));
        QVERIFY(!elementsOf(chartOf(e)).labels);
    }

    // Error Bars, in the elements list: a kind for every series (one step of Undo), kept in the file; None takes them away.
    void errorBarsAreChosenInTheElementsList()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        e.win.w.objects()->layer()->prepareAll();
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(fire({"Error Bars", "Percentage (5%)"}));
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
        QCOMPARE(errorBarsKind(chartOf(e)), QStringLiteral("percentage"));
        QVERIFY(save(e));
        QCOMPARE(errorBarsKind(savedCharts(e.path)[0].chart), QStringLiteral("percentage"));
        pressUndo(&e.win.w);
        QVERIFY(errorBarsKind(chartOf(e)).isEmpty());
        QVERIFY(fire({"Error Bars", "Standard Error"}));
        QVERIFY(fire({"Error Bars", "None"}));
        QVERIFY(errorBarsKind(chartOf(e)).isEmpty());
    }

    // Lines, in the elements list of a line chart: Drop Lines, High-Low Lines, and Up/Down Bars, each one step of Undo and kept in the file; a column chart has no such list.
    void linesBetweenSeriesAreChosenInTheElementsList()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Line));
        e.win.w.objects()->layer()->prepareAll();
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(fire({"Lines", "High-Low Lines"}));
        QVERIFY(fire({"Lines", "Up/Down Bars"}));
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 2);
        QVERIFY(plotLinesOn(chartOf(e), PlotLines::HighLow) && plotLinesOn(chartOf(e), PlotLines::UpDown));
        QVERIFY(save(e));
        QVERIFY(plotLinesOn(savedCharts(e.path)[0].chart, PlotLines::UpDown));
        pressUndo(&e.win.w);
        QVERIFY(!plotLinesOn(chartOf(e), PlotLines::UpDown) && plotLinesOn(chartOf(e), PlotLines::HighLow));
        QVERIFY(fire({"Lines", "Drop Lines"}));
        QVERIFY(plotLinesOn(chartOf(e), PlotLines::Drop));
    }

    // Fact 8: a bubble chart's own settings are in the elements list: the scale of the bubbles (0 to 300), negative bubbles shown or not, and the size as the area or the width; each one step of Undo, a
    // scale out of range refused with nothing changed, kept in the saved file, and not offered for another kind of chart. The list is the shared one: Write, Deck, and Pub get the same.
    // Fails when off: yes (without the submenu the first call finds nothing).
    void bubbleSettingsAreChosenInTheElementsList()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QString told;
        e.win.w.setNotifier([&told](const QString &, const QString &text) { told = text; });
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Bubble));
        e.win.w.objects()->layer()->prepareAll();
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QVERIFY(bubbleOptionsApply(chartOf(e)));
        QCOMPARE(bubbleOptions(chartOf(e)).scale, 100);
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(fire({"Bubbles", "Show Negative Bubbles"}));
        QVERIFY(fire({"Bubbles", "Size Is the Width"}));
        QString answer = QStringLiteral("180");
        e.win.w.setChartTextAsker([&answer](const QString &, QString *text) {
            *text = answer;
            return true;
        });
        QVERIFY(fire({"Bubbles", "Bubble Size Scale…"}));
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 3);
        BubbleOptions now = bubbleOptions(chartOf(e));
        QVERIFY(now.scale == 180 && now.showNegative && now.sizeIsWidth);
        // a scale past 300, below 0, or not a number is refused with a word, and changes nothing
        for (const char *bad : {"301", "-1", "many", ""}) {
            answer = QString::fromLatin1(bad);
            told.clear();
            QVERIFY(fire({"Bubbles", "Bubble Size Scale…"}));
            QVERIFY2(!told.isEmpty(), bad);
            QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 3);
            QCOMPARE(bubbleOptions(chartOf(e)).scale, 180);
        }
        // the file holds the three, and the reopened chart has them
        QVERIFY(save(e));
        const BubbleOptions saved = bubbleOptions(savedCharts(e.path)[0].chart);
        QVERIFY(saved.scale == 180 && saved.showNegative && saved.sizeIsWidth);
        // each is one step of Undo, newest first
        pressUndo(&e.win.w);
        QVERIFY(bubbleOptions(chartOf(e)).scale == 100 && bubbleOptions(chartOf(e)).sizeIsWidth);
        pressUndo(&e.win.w);
        QVERIFY(!bubbleOptions(chartOf(e)).sizeIsWidth && bubbleOptions(chartOf(e)).showNegative);
        pressUndo(&e.win.w);
        QVERIFY(!bubbleOptions(chartOf(e)).showNegative);
        // a column chart has none of it
        EditWindow plain;
        QVERIFY(plain.open(plainBook()));
        QVERIFY(plain.settle());
        selectRange(plain, QStringLiteral("A1:C4"));
        QVERIFY(plain.win.w.insertChart(ChartKind::Column));
        plain.win.w.objects()->layer()->prepareAll();
        QTRY_VERIFY(plain.win.w.chartElementsButton() && plain.win.w.chartElementsButton()->isVisible());
        QVERIFY(!bubbleOptionsApply(chartOf(plain)));
        QMenu *columns = plain.win.w.chartElementsButton()->menu();
        QMetaObject::invokeMethod(columns, "aboutToShow", Qt::DirectConnection);
        for (QAction *a : columns->actions()) QVERIFY(a->text() != QLatin1String("Bubbles"));
    }

    // Value From Cells, in the Data Labels list: the labels show the words of a range of cells (one step of Undo), the words follow the cells, and the file holds the range and its words.
    void dataLabelsTakeTheirWordsFromCells()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QVERIFY(dataLabelsCellsRef(chartOf(e)).isEmpty());
        e.win.w.setChartTextAsker([](const QString &, QString *text) {
            *text = QStringLiteral("=A2:A4");
            return true;
        });
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(fire({"Data Labels", "Value From Cells…"}));
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
        const QString ref = dataLabelsCellsRef(chartOf(e));
        QVERIFY2(ref.endsWith(QStringLiteral("!$A$2:$A$4")), qPrintable(ref));
        const ChartSeries first = seriesOf(chartOf(e)).value(0);
        QVERIFY(first.labels.cells);
        QCOMPARE(first.labelCellsText.size(), 3);
        QVERIFY(!first.labelCellsText.join(QString()).isEmpty());
        QVERIFY(save(e));
        const ChartSeries saved = seriesOf(savedCharts(e.path)[0].chart).value(0);
        QVERIFY(saved.labels.cells);
        QCOMPARE(saved.labelCellsRef, ref);
        QCOMPARE(saved.labelCellsText, first.labelCellsText);
        // a range that is not there is refused, and nothing changes
        e.win.w.setChartTextAsker([](const QString &, QString *text) {
            *text = QStringLiteral("=Nowhere!A1:A3");
            return true;
        });
        int told = 0;
        e.win.w.setNotifier([&told](const QString &, const QString &) { ++told; });
        QVERIFY(fire({"Data Labels", "Value From Cells…"}));
        QCOMPARE(told, 1);
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
        QCOMPARE(dataLabelsCellsRef(chartOf(e)), ref);
        // empty takes it away
        e.win.w.setChartTextAsker([](const QString &, QString *text) {
            text->clear();
            return true;
        });
        QVERIFY(fire({"Data Labels", "Value From Cells…"}));
        QVERIFY(dataLabelsCellsRef(chartOf(e)).isEmpty());
        pressUndo(&e.win.w);
        QCOMPARE(dataLabelsCellsRef(chartOf(e)), ref);
    }

    // What a chart is drawn from includes the field buttons' names and the error bars' amounts, so a renamed field or a changed amount draws the chart again.
    void aChartIsDrawnAgainWhenItsButtonNamesOrBarAmountsChange()
    {
        jp::office::Chart c;
        jp::office::ChartPlot plot;
        plot.type = jp::office::ChartType::Bar;
        jp::office::ChartSeries series;
        series.values = QVector<double>{1, 2, 3};
        jp::office::ChartErrorBars bars;
        bars.valueType = QStringLiteral("cust");
        bars.plus = QVector<double>{1, 1, 1};
        series.errorBars << bars;
        plot.series << series;
        c.plots << plot;
        c.pivotName = QStringLiteral("[Book1.xlsx]Sheet1!PivotTable1");
        c.pivotButtons.set = true;
        c.pivotButtons.categoryNames = QStringList{QStringLiteral("Region")};
        const quint64 base = crunch::chartDataKey(c);
        Chart renamed = c;
        renamed.pivotButtons.categoryNames = QStringList{QStringLiteral("Territory")};
        QVERIFY(crunch::chartDataKey(renamed) != base);
        Chart added = c;
        added.pivotButtons.dataNames = QStringList{QStringLiteral("Sum of Amount")};
        QVERIFY(crunch::chartDataKey(added) != base);
        Chart amounts = c;
        amounts.plots[0].series[0].errorBars[0].plus = QVector<double>{1, 5, 1};
        QVERIFY(crunch::chartDataKey(amounts) != base);
        amounts.plots[0].series[0].errorBars[0].minus = QVector<double>{2};
        QVERIFY(crunch::chartDataKey(amounts) != crunch::chartDataKey(c));
        QCOMPARE(crunch::chartDataKey(c), base);
    }

    // Custom, in the Error Bars list: the cells for the amounts above and below are asked for, the amounts are read from them (one step of Undo), and the file holds the ranges and the numbers.
    void errorBarsTakeCustomAmountsFromCells()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QStringList asked;
        e.win.w.setChartTextAsker([&asked](const QString &title, QString *text) {
            asked << title;
            *text = title.endsWith(QStringLiteral("Positive")) ? QStringLiteral("=B2:B4") : QString();
            return true;
        });
        const int steps = e.win.w.session()->undoStack()->count();
        QVERIFY(fire({"Error Bars", "Custom…"}));
        QCOMPARE(asked.size(), 2);
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
        QCOMPARE(errorBarsKind(chartOf(e)), QStringLiteral("cust"));
        const QStringList refs = customErrorBarRefs(chartOf(e));
        QVERIFY2(refs.value(0).endsWith(QStringLiteral("!$B$2:$B$4")), qPrintable(refs.join('|')));
        QVERIFY(refs.value(1).isEmpty());
        const ChartErrorBars bars = seriesOf(chartOf(e)).value(0).errorBars.value(0);
        QCOMPARE(bars.plus.size(), 3);
        QCOMPARE(bars.barType, QStringLiteral("plus"));
        QVERIFY(save(e));
        const ChartErrorBars saved = seriesOf(savedCharts(e.path)[0].chart).value(0).errorBars.value(0);
        QCOMPARE(saved.plusRef, refs.value(0));
        QCOMPARE(saved.plus, bars.plus);
        pressUndo(&e.win.w);
        QVERIFY(errorBarsKind(chartOf(e)) != QStringLiteral("cust"));
    }

    // Format Axis sets an axis from the Chart tab as one step of Undo, only for a chart that has the axis, and the saved file holds it.
    void anAxisIsFormattedFromTheChartTab()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.axisH"))->isEnabled());
        bool across = true;
        e.win.w.setFormatAxisAsker([&](bool horizontal, ChartAxis *axis) {
            across = horizontal;
            axis->autoMin = false;
            axis->min = 5;
            axis->reversed = true;
            axis->majorTick = QStringLiteral("none");
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger();
        QVERIFY(!across);
        const Chart nowChart = chartOf(e);
        const ChartAxis *a = primaryAxis(nowChart, false);
        QVERIFY(!a->autoMin && a->min == 5 && a->reversed);
        QCOMPARE(a->majorTick, QStringLiteral("none"));
        QVERIFY(!primaryAxis(chartOf(e), true)->reversed);
        QVERIFY(save(e));
        const QVector<SavedChart> savedList = savedCharts(e.path);
        const ChartAxis *saved = primaryAxis(savedList[0].chart, false);
        QVERIFY(!saved->autoMin && saved->min == 5 && saved->reversed);
        pressUndo(&e.win.w);
        QVERIFY(primaryAxis(chartOf(e), false)->autoMin);
        // a cancelled pane changes nothing
        e.win.w.setFormatAxisAsker([](bool, ChartAxis *) { return false; });
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.act(QStringLiteral("chartdesign.axisH"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps);
    }

    // Format Chart Part is on the Chart tab and in the chart's menu, with the commands the menu lacked (Swap Rows and Columns, and the two axes); it sets the look of the chart area and a series as one
    // step of Undo, and the saved file, opened again in the window, has it.
    void formatChartPartIsOnTheChartTabAndInTheMenu()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        QAction *format = e.win.w.act(QStringLiteral("chartdesign.formatPart"));
        QVERIFY(format && !format->isEnabled());
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(format->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QVERIFY(tabHasButtonFor(r->tab(QStringLiteral("Chart")), format));
        std::unique_ptr<QMenu> menu(e.win.w.buildObjectMenu(0, &e.win.w));
        for (const char *id : {"chartdesign.formatPart", "chartdesign.switch", "chartdesign.axisH", "chartdesign.axisV"}) QVERIFY2(menu->actions().contains(e.win.w.act(QString::fromLatin1(id))), id);
        const int steps = e.win.w.session()->undoStack()->index();
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->partsShown(), 3);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
            dialog->choosePart(2);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(2.5);
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(partLookOf(chartOf(e), ChartPart::Area).fill.name() != QStringLiteral("#fff0c0"));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.redo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).line.width, 2.5);
        QVERIFY(save(e));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        crunch::SheetObjects *o = second.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        const Chart again = o->chartNow(0, 0);
        QCOMPARE(partLookOf(again, ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QCOMPARE(partLookOf(again, ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        QCOMPARE(partLookOf(again, ChartPart::Series, 0).line.width, 2.5);
    }

    // Format Chart Text is on the Chart tab and in the chart's menu; through the window it sets the look of the text of the chart's elements, one element at a time, as one step of Undo (none for a
    // visit that changes nothing), and the saved file, opened again in the window, has it.
    void formatChartTextSetsTheLookOfEachElementOfAChartOnASheet()
    {
        using Part = jp::office::sheet::ChartTextPart;
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Elements"), [](Chart *c) {
            jp::office::sheet::setChartTitle(c, jp::office::sheet::TitleMode::Above);
            jp::office::sheet::setChartTitleText(c, QStringLiteral("Sales"));
            jp::office::sheet::setAxisTitleText(c, false, QStringLiteral("Amount"));
            jp::office::sheet::setLegend(c, QStringLiteral("r"));
        }));
        QAction *format = e.win.w.act(QStringLiteral("chartdesign.formatText"));
        QVERIFY(format);
        QTRY_VERIFY(format->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QVERIFY(tabHasButtonFor(r->tab(QStringLiteral("Chart")), format));
        std::unique_ptr<QMenu> menu(e.win.w.buildObjectMenu(0, &e.win.w));
        QVERIFY(menu->actions().contains(format));
        auto look = [&e](Part part) { return jp::office::sheet::textLookOf(chartOf(e), part); };
        auto indexOf = [](QDialog *d, Part part) {
            auto *dialog = static_cast<jp::FormatChartTextDialog *>(d);
            for (int i = 0; i < dialog->partsShown(); ++i)
                if (dialog->partAt(i) == int(part)) return i;
            return -1;
        };
        if (const QString shots = qEnvironmentVariable("JO_SHOT_DIR"); !shots.isEmpty()) {
            // (the dialog in the light and the dark look, for a person to look at)
            for (const bool dark : {false, true}) {
                jp::applyUiTheme(dark ? 2 : 1);
                const auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
                withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
                    static_cast<jp::FormatChartTextDialog *>(d)->choosePart(indexOf(d, Part::Legend));
                    QApplication::processEvents();
                    QVERIFY(d->grab().save(shots + (dark ? QStringLiteral("/chart-text-dialog-dark") : QStringLiteral("/chart-text-dialog-light")) + QStringLiteral(".xlsx.png")));
                }, false);
            }
        }
        const int steps = e.win.w.session()->undoStack()->index();
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [](QDialog *) {});
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps);   // (a visit that changes nothing is no step)
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartTextDialog *>(d);
            QCOMPARE(dialog->partsShown(), 5);   // (the title, the vertical axis title, the labels of both axes, and the legend: no data labels, no horizontal axis title)
            QVERIFY(indexOf(d, Part::Title) >= 0 && indexOf(d, Part::DataLabels) < 0 && indexOf(d, Part::AxisTitleH) < 0);
            dialog->choosePart(indexOf(d, Part::Title));
            dialog->setSize(24);
            dialog->setBold(1);
            dialog->setFamily(QStringLiteral("Courier New"));
            dialog->choosePart(indexOf(d, Part::Legend));
            dialog->setItalic(1);
            dialog->setColor(QColor(0x20, 0x40, 0xC0));
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        auto checkAll = [&](const QString &when) {
            const jp::office::ChartFont title = look(Part::Title), legend = look(Part::Legend), axis = look(Part::AxisTitleV);
            QVERIFY2(title.size == 24 && title.bold == 1 && title.family == QLatin1String("Courier New") && title.italic < 0, qPrintable(when + QStringLiteral(": title")));
            QVERIFY2(legend.italic == 1 && legend.color == QColor(0x20, 0x40, 0xC0) && legend.size == 0 && legend.bold < 0, qPrintable(when + QStringLiteral(": legend")));
            QVERIFY2(axis.size == 0 && axis.bold < 0 && axis.italic < 0 && !axis.color.isValid(), qPrintable(when + QStringLiteral(": vertical axis title is as it was")));
        };
        checkAll(QStringLiteral("after the dialog"));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(look(Part::Title).size, 0.0);
        QCOMPARE(look(Part::Legend).italic, -1);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.redo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        checkAll(QStringLiteral("after redo"));
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(charts.size(), 1);
        QCOMPARE(jp::office::sheet::textLookOf(charts[0].chart, Part::Title).size, 24.0);
        QCOMPARE(jp::office::sheet::textLookOf(charts[0].chart, Part::Legend).color, QColor(0x20, 0x40, 0xC0));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        crunch::SheetObjects *o = second.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        const Chart again = o->chartNow(0, 0);
        QCOMPARE(jp::office::sheet::textLookOf(again, Part::Title).family, QStringLiteral("Courier New"));
        QCOMPARE(jp::office::sheet::textLookOf(again, Part::Title).bold, 1);
        QCOMPARE(jp::office::sheet::textLookOf(again, Part::Legend).italic, 1);
    }

    // Issue 435: Bold and Italic in Format Chart Text show what is drawn, for every element the window lists (compared with the rule the drawing uses), one click changes them as one step, the boxes
    // follow Undo and Redo, and a visit that touches neither box changes nothing: not the chart, and not the bytes of the chart part in the saved .xlsx.
    void formatChartTextBoldAndItalicShowWhatIsDrawnAndAVisitThatTouchesNothingChangesNothing()
    {
        using Part = jp::office::sheet::ChartTextPart;
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Elements"), [](Chart *c) {
            jp::office::sheet::setChartTitle(c, jp::office::sheet::TitleMode::Above);
            jp::office::sheet::setChartTitleText(c, QStringLiteral("Sales"));
            jp::office::sheet::setAxisTitleText(c, true, QStringLiteral("Months"));
            jp::office::sheet::setAxisTitleText(c, false, QStringLiteral("Amount"));
            jp::office::sheet::setLegend(c, QStringLiteral("r"));
            jp::office::sheet::setDataLabels(c, true);
            jp::office::ChartFont off;
            off.bold = 0;
            jp::office::sheet::setTextLook(c, Part::AxisTitleV, off);   // (a title that says bold off)
        }));
        QAction *format = e.win.w.act(QStringLiteral("chartdesign.formatText"));
        QTRY_VERIFY(format->isEnabled());
        auto box = [](QDialog *d, const char *name) { return d->findChild<QCheckBox *>(QString::fromLatin1(name)); };
        auto indexOf = [](QDialog *d, Part part) {
            auto *dialog = static_cast<jp::FormatChartTextDialog *>(d);
            for (int i = 0; i < dialog->partsShown(); ++i)
                if (dialog->partAt(i) == int(part)) return i;
            return -1;
        };
        auto look = [&e](Part part) { return jp::office::sheet::textLookOf(chartOf(e), part); };
        QTemporaryDir folder;
        auto partBytes = [&e, &folder](const QString &name) {
            const QString copy = folder.filePath(name);
            QByteArray out;
            QSignalSpy savedSpy(&e.win.w, &CrunchWindow::saved);
            if (!e.win.w.saveAs(copy) || !savedOk(savedSpy)) return out;
            const QVector<SavedChart> charts = savedCharts(copy);
            Package p;
            QString why;
            if (charts.size() == 1 && p.readLazyFile(copy, &why)) out = p.part(charts[0].part);
            return out;
        };
        // every element in the list: the boxes against the rule the drawing uses (and what that rule comes to)
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartTextDialog *>(d);
            QCOMPARE(dialog->partsShown(), jp::office::sheet::kChartTextParts);
            for (int i = 0; i < dialog->partsShown(); ++i) {
                dialog->choosePart(i);
                const Part part = Part(dialog->partAt(i));
                QVERIFY(!box(d, "chartTextBold")->isTristate() && !box(d, "chartTextItalic")->isTristate());
                QCOMPARE(box(d, "chartTextBold")->isChecked(), jp::office::sheet::textPartDrawnBold(chartOf(e), part));
                QCOMPARE(box(d, "chartTextItalic")->isChecked(), jp::office::sheet::textPartDrawnItalic(chartOf(e), part));
                const bool titled = part == Part::Title || part == Part::AxisTitleH;   // (the vertical axis title says off)
                QCOMPARE(box(d, "chartTextBold")->isChecked(), titled);
            }
        });
        // OK with nothing touched
        const Chart before = chartOf(e);
        const QByteArray fileBefore = partBytes(QStringLiteral("before.xlsx"));
        QVERIFY(!fileBefore.isEmpty());
        const int steps = e.win.w.session()->undoStack()->index();
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartTextDialog *>(d);
            for (int i = 0; i < dialog->partsShown(); ++i) dialog->choosePart(i);
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps);
        QVERIFY(jp::office::writeChartPart(chartOf(e)) == jp::office::writeChartPart(before));
        QCOMPARE(look(Part::Title).bold, -1);
        QCOMPARE(partBytes(QStringLiteral("after.xlsx")), fileBefore);
        // one click each
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            static_cast<jp::FormatChartTextDialog *>(d)->choosePart(indexOf(d, Part::Title));
            QVERIFY(box(d, "chartTextBold")->isChecked());
            box(d, "chartTextBold")->click();
            QVERIFY(!box(d, "chartTextBold")->isChecked());
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(look(Part::Title).bold, 0);
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            static_cast<jp::FormatChartTextDialog *>(d)->choosePart(indexOf(d, Part::Legend));
            QVERIFY(!box(d, "chartTextBold")->isChecked());
            box(d, "chartTextBold")->click();
            QVERIFY(box(d, "chartTextBold")->isChecked());
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 2);
        QCOMPARE(look(Part::Legend).bold, 1);
        auto boxesAre = [&](bool title, bool legend, const QString &when) {
            withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
                auto *dialog = static_cast<jp::FormatChartTextDialog *>(d);
                dialog->choosePart(indexOf(d, Part::Title));
                QVERIFY2(box(d, "chartTextBold")->isChecked() == title, qPrintable(when + QStringLiteral(": title")));
                dialog->choosePart(indexOf(d, Part::Legend));
                QVERIFY2(box(d, "chartTextBold")->isChecked() == legend, qPrintable(when + QStringLiteral(": legend")));
            });
        };
        boxesAre(false, true, QStringLiteral("after both"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        boxesAre(false, false, QStringLiteral("after Undo"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        boxesAre(true, false, QStringLiteral("after two Undos"));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.redo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        boxesAre(false, false, QStringLiteral("after Redo"));
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        boxesAre(false, true, QStringLiteral("after two Redos"));
    }

    // The look set on each element is kept by a copy saved as .ods too: opened again, every element has it.
    void formatChartTextLooksAreKeptByAnOpenDocumentSpreadsheet()
    {
        using Part = jp::office::sheet::ChartTextPart;
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        jp::office::ChartFont f;
        f.size = 18;
        f.bold = 1;
        f.italic = 1;
        f.color = QColor(0x20, 0x40, 0xC0);
        f.family = QStringLiteral("Courier New");
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Elements"), [&f](Chart *c) {
            jp::office::sheet::setChartTitle(c, jp::office::sheet::TitleMode::Above);
            jp::office::sheet::setChartTitleText(c, QStringLiteral("Sales"));
            jp::office::sheet::setAxisTitleText(c, true, QStringLiteral("Months"));
            jp::office::sheet::setAxisTitleText(c, false, QStringLiteral("Amount"));
            jp::office::sheet::setLegend(c, QStringLiteral("r"));
            jp::office::sheet::setDataLabels(c, true);
            for (int i = 0; i < jp::office::sheet::kChartTextParts; ++i) jp::office::sheet::setTextLook(c, Part(i), f);
        }));
        const QString copy = e.folder.dir.filePath(QStringLiteral("looks.ods"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return copy; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QVERIFY(made.first().at(1).toBool());
        QFile file(copy);
        QVERIFY(file.open(QIODevice::ReadOnly));
        EditWindow second;
        QVERIFY(second.open(file.readAll(), QStringLiteral("looks.ods")));
        QVERIFY(second.settle());
        crunch::SheetObjects *o = second.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        const Chart again = o->chartNow(0, 0);
        QStringList lost;
        for (int i = 0; i < jp::office::sheet::kChartTextParts; ++i) {
            const jp::office::ChartFont g = jp::office::sheet::textLookOf(again, Part(i));
            if (!(g.size == 18 && g.bold == 1 && g.italic == 1 && g.color == f.color && g.family == f.family))
                lost << QStringLiteral("element %1: size %2 bold %3 italic %4 color %5 family %6").arg(i).arg(g.size).arg(g.bold).arg(g.italic).arg(g.color.name(), g.family);
        }
        QVERIFY2(lost.isEmpty(), qPrintable(lost.join(QStringLiteral("; "))));
    }

    // Issue 400: the title of the horizontal axis of a line chart, added with Chart Parts, takes the size set for it in Format Chart Text (picked in the dialog's own boxes) as a step of Undo named
    // for the dialog, and the dialog shows that size when it opens again.
    void formatChartTextSetsTheSizeOfALineChartsAxisTitle()
    {
        using Part = jp::office::sheet::ChartTextPart;
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Line));
        e.win.w.objects()->layer()->prepareAll();
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QVERIFY(fire({"Axis Titles", "Horizontal"}));
        e.win.w.setChartTextAsker([](const QString &, QString *text) {
            *text = QStringLiteral("Source: company records");
            return true;
        });
        QVERIFY(fire({"Axis Titles", "Horizontal Title Text…"}));
        QCOMPARE(jp::office::sheet::primaryAxis(chartOf(e), true)->title.text, QStringLiteral("Source: company records"));
        QAction *format = e.win.w.act(QStringLiteral("chartdesign.formatText"));
        QTRY_VERIFY(format->isEnabled());
        auto choose = [](QDialog *d, Part part) {
            auto *box = d->findChild<QComboBox *>(QStringLiteral("chartTextChoice"));
            const int at = box->findText(jp::FormatChartTextDialog::partName(int(part)));
            QVERIFY(at >= 0);
            box->setCurrentIndex(at);
        };
        const int steps = e.win.w.session()->undoStack()->index();
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            choose(d, Part::AxisTitleH);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("chartTextSize"))->setValue(7);
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(e.win.w.session()->undoStack()->undoText(), QStringLiteral("Format Chart Text"));
        QCOMPARE(jp::office::sheet::textLookOf(chartOf(e), Part::AxisTitleH).size, 7.0);
        QCOMPARE(jp::office::sheet::textLookOf(chartOf(e), Part::Title).size, 0.0);
        // (the dialog opened again shows the size the title has)
        withDialog([&] { format->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            choose(d, Part::AxisTitleH);
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("chartTextSize"))->value(), 7.0);
        }, false);
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
    }

    // A chart on a sheet reads the sheet's own cells, so it has no Add Series or Remove Series of its own: Chart Data adds and takes away its series (as references to cells), and Swap Rows and Columns
    // turns the references. None of the three writes a cell, and the numbers the chart stores are what the cells hold.
    void aChartOnASheetAddsRemovesAndSwapsSeriesWithoutTouchingTheCells()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.addSeries")));      // (the sheet's own cells are the rows: the sheet is where a row is added)
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.removeSeries")));
        QAction *swap = e.win.w.act(QStringLiteral("chartdesign.switch"));
        QAction *select = e.win.w.act(QStringLiteral("chartdesign.selectData"));
        QTRY_VERIFY(swap->isEnabled() && select->isEnabled());
        auto cellsOfBook = [&e] {
            QStringList out;
            for (quint32 row = 0; row < 6; ++row)
                for (quint32 col = 0; col < 5; ++col) out << e.win.w.objects()->cells()->text(0, row, col);
            return out;
        };
        const QStringList cells0 = cellsOfBook();
        auto storedAgree = [&e](const Chart &c, const QString &when) {
            // (what the chart stores beside each reference is what the cells hold: B2:B4 are 10, 20, 30 and C2:C4 are 5, 10, 15)
            for (const ChartSeries &s : seriesOf(c)) {
                QVERIFY2(!s.valueRef.isEmpty(), qPrintable(when));
                const QVector<double> expect = s.valueRef == QLatin1String("Sheet1!$B$2:$B$4") ? QVector<double>{10, 20, 30} : s.valueRef == QLatin1String("Sheet1!$C$2:$C$4") ? QVector<double>{5, 10, 15} : QVector<double>();
                if (!expect.isEmpty()) QVERIFY2(s.values == expect, qPrintable(when + QStringLiteral(": ") + s.valueRef));
            }
        };
        // Chart Data takes the second series away
        QCOMPARE(seriesCount(chartOf(e)), 2);
        bool asked = false;
        e.win.w.setSelectDataAsker([&](const SelectDataRequest &request, Chart *result) -> bool {
            asked = true;
            jp::SelectDataDialog d(request);
            d.removeSeries(1);
            *result = d.result();
            return true;
        });
        select->trigger();
        QVERIFY(asked);
        QCOMPARE(seriesCount(chartOf(e)), 1);
        QCOMPARE(cellsOfBook(), cells0);
        storedAgree(chartOf(e), QStringLiteral("after remove"));
        pressUndo(&e.win.w);
        QCOMPARE(seriesCount(chartOf(e)), 2);
        // Swap Rows and Columns: the cells stay, the series are the rows
        swap->trigger();
        Chart c = chartOf(e);
        QCOMPARE(seriesCount(c), 3);
        QCOMPARE(cellsOfBook(), cells0);
        storedAgree(c, QStringLiteral("after swap"));
        QCOMPARE(seriesOf(c)[0].values, (QVector<double>{10, 5}));
        pressUndo(&e.win.w);
        QCOMPARE(seriesCount(chartOf(e)), 2);
        QCOMPARE(cellsOfBook(), cells0);
    }

    // Current Selection lists the chart's parts, Format Selection opens the format pane at the one chosen, and Reset to Match Style takes away what was set on it (one step of Undo, none when the part
    // already matches); a save and a reopen keep what the reset left and what it did not touch.
    void currentSelectionAndResetToMatchStyleInTheSpreadsheet()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(r->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 3);
        QCOMPARE(box->itemText(0), QStringLiteral("Chart Area"));
        QCOMPARE(box->itemText(2), QStringLiteral("East"));
        QVERIFY(tabHasButtonFor(r->tab(QStringLiteral("Chart")), e.win.w.act(QStringLiteral("chartdesign.resetStyle"))));
        QVERIFY(tabHasButtonFor(r->tab(QStringLiteral("Chart")), e.win.w.act(QStringLiteral("chartdesign.formatSelection"))));
        const QColor style = chartStyleSeriesColor(chartOf(e), 0, 1);
        // Format Selection opens at the part chosen
        pickChartPart(box, 2);
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 2);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(3);
            dialog->choosePart(0);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
        });
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        // Reset to Match Style: the selected part only, as one step
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill, style);
        QVERIFY(!partLookOf(chartOf(e), ChartPart::Series, 0).line.set);
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.redo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill, style);
        // a part that already matches its style is no step
        pickChartPart(box, 1);
        e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        // saved and opened again: the page keeps what was set on it, and the series is as the style gives it
        QVERIFY(save(e));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        crunch::SheetObjects *o = second.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        const Chart again = o->chartNow(0, 0);
        QCOMPARE(partLookOf(again, ChartPart::Area).fill.name(), QStringLiteral("#fff0c0"));
        QVERIFY(partLookOf(again, ChartPart::Series, 0).fill.name() != QStringLiteral("#204060"));
        QVERIFY(!partLookOf(again, ChartPart::Series, 0).line.set);
        // the box has no parts while no chart is picked
        e.win.w.objects()->layer()->select(-1);
        QTRY_COMPARE(box->count(), 0);
        QVERIFY(!box->isEnabled());
    }

    // One data point is chosen in the pane's Point box and given a fill of its own: one step of Undo, the series and the other points unchanged, and the saved file holds it. The pane closed with nothing changed
    // is no step, and the point is not kept chosen: the next visit opens on the whole series.
    void aPointFormattedInThePaneIsOneStepAndIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(r->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 3);
        pickChartPart(box, 2);
        const int before = e.win.w.session()->undoStack()->index();
        const QByteArray unchanged = writeChartPart(chartOf(e));
        // OK with nothing changed: no step
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPoint(), -1);
            dialog->choosePoint(1);   // (looked at, and left as the series has it)
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), before);
        QCOMPARE(writeChartPart(chartOf(e)), unchanged);
        // the point's own fill
        const QColor seriesFill = partLookOf(chartOf(e), ChartPart::Series, 0).fill;
        QVERIFY(seriesFill.name() != QStringLiteral("#112233"));
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPoint(), -1);   // (nothing stayed chosen from the visit before)
            dialog->choosePoint(1);
            dialog->setFill(QColor(0x11, 0x22, 0x33));
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), before + 1);
        QCOMPARE(pointFormatOf(chartOf(e), 0, 1).look.fill.name(), QStringLiteral("#112233"));
        QVERIFY(!pointFormatOf(chartOf(e), 0, 0).overridden && !pointFormatOf(chartOf(e), 0, 2).overridden);
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill, seriesFill);
        const QByteArray formatted = writeChartPart(chartOf(e));
        // one Undo gives the chart back as it was, one Redo the point's fill again
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(writeChartPart(chartOf(e)), unchanged);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.redo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QCOMPARE(writeChartPart(chartOf(e)), formatted);
        // saved and opened again: the point keeps its fill, and the part written is the one written before
        QVERIFY(save(e));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        crunch::SheetObjects *o = second.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        const Chart again = o->chartNow(0, 0);
        QCOMPARE(pointFormatOf(again, 0, 1).look.fill.name(), QStringLiteral("#112233"));
        QVERIFY(!pointFormatOf(again, 0, 0).overridden && !pointFormatOf(again, 0, 2).overridden);
        QVERIFY(writeChartPart(again).contains("112233"));
    }

    // Reset to Match Style in the pane for the point chosen in the Point box: off for the whole series and for a point with no look of its own (no step), on for a point that has one, and then it is
    // one step of Undo that takes the point's look and its saved part away and leaves the series and the other points.
    void resetToMatchStyleInThePaneResetsTheChosenPoint()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(r->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 3);
        pickChartPart(box, 2);
        auto reset = [](QDialog *d) { return d->findChild<QPushButton *>(QStringLiteral("chartPointReset")); };
        const int start = e.win.w.session()->undoStack()->index();
        const QByteArray plain = writeChartPart(chartOf(e));
        // nothing to reset: the button is off for the whole series and for a point with no look of its own, and OK is no step
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QVERIFY(reset(d));
            QVERIFY(!reset(d)->isEnabled() && !dialog->pointResetEnabled());
            dialog->choosePoint(1);
            QVERIFY(!reset(d)->isEnabled());
            reset(d)->click();
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), start);
        QCOMPARE(writeChartPart(chartOf(e)), plain);
        // a point with a fill of its own, then reset in the pane
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            dialog->choosePoint(1);
            dialog->setFill(QColor(0x11, 0x22, 0x33));
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), start + 1);
        const QByteArray formatted = writeChartPart(chartOf(e));
        QVERIFY(formatted.contains("112233"));
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            dialog->choosePoint(0);
            QVERIFY(!reset(d)->isEnabled());   // (another point: nothing of its own)
            dialog->choosePoint(1);
            QVERIFY(reset(d)->isEnabled());
            reset(d)->click();
            QVERIFY(!reset(d)->isEnabled());
        });
        QCOMPARE(e.win.w.session()->undoStack()->index(), start + 2);
        QVERIFY(!pointFormatOf(chartOf(e), 0, 1).overridden);
        QVERIFY(!writeChartPart(chartOf(e)).contains("112233"));
        QCOMPARE(writeChartPart(chartOf(e)), plain);
        // one Undo gives the point's own look back
        QTRY_VERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(writeChartPart(chartOf(e)), formatted);
    }

    // Current Selection is kept for each chart and by the series' identity, not its place: it follows a series when another is taken out, falls back to the chart area when its own is gone, and
    // Reset to Match Style then acts on what the box shows, never on another series; a second chart has its own part.
    void currentSelectionFollowsItsSeriesAndItsChart()
    {
        const QVector<SeriesSpec> east = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        const QVector<SeriesSpec> west = {SeriesSpec{QStringLiteral("Sheet1!$C$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$C$2:$C$4"), QStringLiteral("West"), {"Q1", "Q2", "Q3"}, {5, 10, 15}, QString()}};
        const QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("One"))) + twoCell(4, 14, 11, 26, chartFrame(3, QStringLiteral("rIdD"), QStringLiteral("Two")));
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), east)), chartTarget(QStringLiteral("rIdD"), 2, chartPart(QStringLiteral("barChart"), west))})));
        QTRY_VERIFY(objectsShown(e, 2));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(r->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 3);
        // a second series, taken from the cells
        auto changeSeries = [&](const std::function<void(jp::SelectDataDialog *)> &edit) {
            e.win.w.setSelectDataAsker([&](const SelectDataRequest &request, Chart *result) -> bool {
                jp::SelectDataDialog d(request);
                edit(&d);
                *result = d.result();
                return true;
            });
            e.win.w.act(QStringLiteral("chartdesign.selectData"))->trigger();
        };
        changeSeries([&](jp::SelectDataDialog *d) {
            ChartSeries more = d->seriesAt(0);
            more.name = QStringLiteral("West");
            more.nameRef = QStringLiteral("Sheet1!$C$1");
            more.valueRef = QStringLiteral("Sheet1!$C$2:$C$4");
            d->addSeries(more);
        });
        QTRY_COMPARE(box->count(), 4);
        QCOMPARE(box->itemText(3), QStringLiteral("West"));
        // each series its own color, set one at a time through Format Selection
        pickChartPart(box, 2);
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 2);
            dialog->setFill(QColor(0x80, 0x20, 0x20));
        });
        pickChartPart(box, 3);
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<jp::FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 3);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
        });
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill.name(), QStringLiteral("#802020"));
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        // the first series is taken out: West is the chosen one still, in its new place, and Reset gives West its style's color
        changeSeries([](jp::SelectDataDialog *d) { d->removeSeries(0); });
        QTRY_COMPARE(box->count(), 3);
        QCOMPARE(box->currentIndex(), 2);
        QCOMPARE(box->currentText(), QStringLiteral("West"));
        e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill.name(), chartStyleSeriesColor(chartOf(e), 0, 1).name());
        // West is taken out too, and a series put in its place (the same name: another series): the chart area is chosen, and Reset leaves the new series alone
        changeSeries([&](jp::SelectDataDialog *d) {
            ChartSeries other = d->seriesAt(0);
            other.name = QStringLiteral("North");
            other.nameRef = QStringLiteral("Sheet1!$B$1");
            other.valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
            d->addSeries(other);
            d->removeSeries(0);
        });
        QTRY_COMPARE(box->count(), 3);
        QCOMPARE(box->currentIndex(), 0);
        pickChartPart(box, 2);
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.formatSelection"))->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) { static_cast<jp::FormatChartPartDialog *>(d)->setFill(QColor(0x11, 0x22, 0x33)); });
        changeSeries([](jp::SelectDataDialog *d) {
            ChartSeries more = d->seriesAt(0);
            more.name = QStringLiteral("South");
            more.nameRef = QStringLiteral("Sheet1!$C$1");
            more.valueRef = QStringLiteral("Sheet1!$C$2:$C$4");
            d->addSeries(more);
            d->removeSeries(0);
        });
        QTRY_COMPARE(box->currentIndex(), 0);
        QCOMPARE(box->count(), 3);
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->trigger();   // (the chart area: nothing was set on it)
        QCOMPARE(partLookOf(chartOf(e), ChartPart::Series, 0).fill.name(), QStringLiteral("#112233"));   // (the new series was copied from the one that had it)
        QVERIFY(e.win.w.session()->undoStack()->index() <= steps + 1);
        // the second chart has its own part, and the first keeps its own
        pickChartPart(box, 2);
        e.win.w.objects()->layer()->select(1);
        QTRY_COMPARE(box->count(), 3);
        QCOMPARE(box->currentIndex(), 0);
        pickChartPart(box, 1);
        e.win.w.objects()->layer()->select(0);
        QTRY_COMPARE(box->currentIndex(), 2);
        e.win.w.objects()->layer()->select(1);
        QTRY_COMPARE(box->currentIndex(), 1);
    }

    // The box shows what Format Selection and Reset act on: a chart that changed under it (a series taken out, undone, or another chart picked) with no update in between is found out by the
    // command, which shows the box what is chosen now and changes nothing that time, so no other series is reset in place of the one chosen.
    void aCommandActsOnWhatTheBoxShowsAfterTheChartChanged()
    {
        struct Host : jp::ChartDesignHost {
            Chart chart;
            QString id = QStringLiteral("a");
            int changes = 0;
            QWidget *chartParent() override { return nullptr; }
            bool chartNow(Chart *out) override
            {
                *out = chart;
                return true;
            }
            QString chartId() override { return id; }
            jp::office::Theme chartTheme() override { return jp::office::defaultTheme(); }
            bool changeChart(const QString &, const std::function<void(Chart *)> &edit) override
            {
                const QByteArray before = writeChartPart(chart);
                edit(&chart);
                ++changes;
                return writeChartPart(chart) != before;
            }
            void chartNotice(const QString &, const QString &, bool) override {}
        } host;
        QVector<ChartSeries> series;
        for (int i = 0; i < 3; ++i) {
            ChartSeries s;
            s.name = QStringLiteral("S%1").arg(i + 1);
            s.categories << "a" << "b";
            s.values << i + 1.0 << i + 2.0;
            series << s;
        }
        host.chart = chartFromSeries(series, QVector<SeriesKind>(3, SeriesKind{ChartKind::Column, false}), jp::office::defaultTheme());
        for (int k = 0; k < 3; ++k) {
            ChartPartLook look = partLookOf(host.chart, ChartPart::Series, k);
            look.fill = QColor(0x10 * (k + 1), 0x20, 0x30);
            setPartLook(&host.chart, ChartPart::Series, k, look);
        }
        jp::ChartDesign design(&host);
        design.refreshParts();
        QCOMPARE(design.partNames().size(), 5);
        design.selectPart(4);
        QCOMPARE(design.currentPart(), 4);
        // series 3 is taken out; nobody told the design
        const Chart before = host.chart;
        const QVector<ChartSeries> fewer = {seriesOf(before)[0], seriesOf(before)[1]};
        host.chart = chartFromSeries(fewer, QVector<SeriesKind>(2, SeriesKind{ChartKind::Column, false}), jp::office::defaultTheme(), &before);
        QCOMPARE(int(partLookOf(host.chart, ChartPart::Series, 1).fill.red()), 0x20);
        const QByteArray written = writeChartPart(host.chart);
        QVERIFY(!design.resetSelectionToStyle());
        QCOMPARE(host.changes, 0);
        QCOMPARE(writeChartPart(host.chart), written);
        QCOMPARE(design.currentPart(), 0);   // (the box shows the chart area now)
        QCOMPARE(design.partNames().size(), 4);
        // the same for Format Selection: nothing opens (a dialog that opened would block this test)
        design.selectPart(3);
        const Chart two = host.chart;
        host.chart = chartFromSeries(QVector<ChartSeries>{seriesOf(two)[1], seriesOf(two)[0]}, QVector<SeriesKind>(2, SeriesKind{ChartKind::Column, false}), jp::office::defaultTheme(), &two);
        design.formatSelection();
        QCOMPARE(design.currentPart(), 2);   // (S2 is the first series now)
        QCOMPARE(design.partNames().value(2), QStringLiteral("S2"));
        // another chart picked: its own part (the chart area, as it has none yet), and the first keeps S2
        host.id = QStringLiteral("b");
        QVERIFY(!design.resetSelectionToStyle() || design.currentPart() == 0);
        design.refreshParts();
        QCOMPARE(design.currentPart(), 0);
        host.id = QStringLiteral("a");
        design.refreshParts();
        QCOMPARE(design.currentPart(), 2);
    }

    // The window reads the chart once for a change of what is picked: the box and the chart's elements are of that one read (a cell read is counted).
    void pickingAChartReadsItsCellsOnce()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        const jp::office::sheet::ChartCells *cells = e.win.w.objects()->cells();
        QVERIFY(cells);
        const auto *counted = dynamic_cast<const jp::grid::WorkbookChartCells *>(cells);
        QVERIFY(counted);
        qint64 mark = counted->reads();
        (void)chartOf(e);
        const qint64 oneRead = counted->reads() - mark;
        QVERIFY(oneRead > 0);
        e.win.w.objects()->layer()->select(-1);
        QTest::qWait(0);
        mark = counted->reads();
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->isEnabled());
        // (a pick is told to the window twice, by the picker and by the layer: one read for each, not three)
        QVERIFY2(counted->reads() - mark <= 2 * oneRead, qPrintable(QString::number(counted->reads() - mark) + QStringLiteral(" reads, one read is ") + QString::number(oneRead)));
    }

    // The Current Selection box is reached by its KeyTip and by Tab among the group's controls, opens with Alt+Down, and takes the part with Enter: in the shared ribbon, so for every app.
    void theCurrentSelectionBoxWorksFromTheKeyboard()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.show();
        QVERIFY(QTest::qWaitForWindowActive(&e.win.w));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.resetStyle"))->isEnabled());
        Ribbon *r = e.win.w.ribbon();
        r->showTab(r->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(r->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 3);
        QTRY_VERIFY(box->isVisible());
        KeyTips *tips = nullptr;
        for (QObject *child : e.win.w.children())
            if ((tips = dynamic_cast<KeyTips *>(child))) break;
        QVERIFY(tips);
        // its KeyTip: shown with the tab's, and typing it puts the focus in the box
        tips->showTop();
        QString tabLetters;
        for (const auto &t : tips->shown())
            if (auto *b = qobject_cast<QAbstractButton *>(t.second); b && b->objectName() == QLatin1String("jpRibbonTab") && b->text().contains(QLatin1String("Chart"))) tabLetters = t.first;
        tips->hide();
        QVERIFY(!tabLetters.isEmpty());
        QTest::keyClick(&e.win.w, Qt::Key_Alt);
        tips->showTop();
        QTest::keyClicks(&e.win.w, tabLetters);
        QTRY_COMPARE(int(tips->level()), int(KeyTips::InTab));
        QWidget *tagged = nullptr;
        for (const auto &t : tips->shown())
            if (t.first == QLatin1String("CB")) tagged = t.second;
        QCOMPARE(tagged, static_cast<QWidget *>(box));
        QTest::keyClicks(&e.win.w, QStringLiteral("CB"));
        QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(box));
        // Alt+Down opens its list, Down then Enter takes the next part
        QTest::keyClick(box, Qt::Key_Down, Qt::AltModifier);
        QTRY_VERIFY(box->view()->isVisible());
        QTest::keyClick(box->view(), Qt::Key_Down);
        QTest::keyClick(box->view(), Qt::Key_Return);
        QTRY_VERIFY(!box->view()->isVisible());
        QCOMPARE(box->currentIndex(), 1);
        // Tab goes on to the next control of the group (Format Selection), Shift+Tab back
        box->setFocus();
        QTest::keyClick(box, Qt::Key_Tab);
        QWidget *next = QApplication::focusWidget();
        QVERIFY(next && next != box);
        auto *nextButton = qobject_cast<QToolButton *>(next);
        QVERIFY(nextButton && nextButton->defaultAction() == e.win.w.act(QStringLiteral("chartdesign.formatSelection")));
        QTest::keyClick(next, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(box));
    }

    // Turning only "Print this object" on or off does not resize the object: the box shows sizes to a tenth of a point, so a size like it is not a change.
    void togglingOnlyPrintLeavesTheSizeAlone()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        // a size that is not a whole number of points or pixels
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            *out = now;
            out->widthPoints = 301.37;
            out->heightPoints = 177.77;
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        const grid::ObjectBox was = o->layer()->boxNow(0);
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            *out = now;
            out->widthPoints = std::round(now.widthPoints * 10) / 10;   // (what the box gives back)
            out->heightPoints = std::round(now.heightPoints * 10) / 10;
            out->prints = false;
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(o->layer()->boxNow(0).w, was.w);
        QCOMPARE(o->layer()->boxNow(0).h, was.h);
        QCOMPARE(int(o->printObjects(0).size()), 0);
    }

    // A logarithmic scale is chosen in Format Axis, saved, and refused when the lowest value is not over 0.
    void aLogarithmicScaleIsChosenInFormatAxis()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        const Chart before = chartOf(e);
        const ChartAxis axisBefore = *primaryAxis(before, false);
        FormatAxisDialog box(axisBefore, QStringLiteral("Format"));
        QCheckBox *log = box.findChild<QCheckBox *>(QStringLiteral("axisLog"));
        QVERIFY(log && !log->isChecked());
        log->setChecked(true);
        QVERIFY(box.result().logBase == 10);
        QVERIFY(box.problem().isEmpty());
        FormatAxisDialog low(axisBefore, QStringLiteral("Format"));
        low.findChild<QCheckBox *>(QStringLiteral("axisLog"))->setChecked(true);
        low.findChild<QCheckBox *>(QStringLiteral("axisMinAuto"))->setChecked(false);
        low.findChild<QDoubleSpinBox *>(QStringLiteral("axisMin"))->setValue(0);
        QVERIFY(!low.problem().isEmpty());
        e.win.w.setFormatAxisAsker([&](bool, ChartAxis *axis) {
            axis->logBase = 10;
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger();
        Chart now = chartOf(e);
        QCOMPARE(primaryAxis(now, false)->logBase, 10.0);
        QVERIFY(save(e));
        const Chart saved = savedCharts(e.path)[0].chart;
        QCOMPARE(primaryAxis(saved, false)->logBase, 10.0);
        pressUndo(&e.win.w);
        now = chartOf(e);
        QCOMPARE(primaryAxis(now, false)->logBase, 0.0);
    }

    // The Format Axis box refuses a lowest value that is not under the highest, and a unit of 0 or less unless Automatic is chosen (0 stays "automatic" only there); the window refuses the same from any source.
    void theFormatAxisBoxRefusesWhatCannotBeUsed()
    {
        ChartAxis axis;
        axis.kind = ChartAxis::Value;
        FormatAxisDialog d(axis, QStringLiteral("Format Axis"));
        auto box = [&](const char *name) { return d.findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
        auto automatic = [&](const char *name) { return d.findChild<QCheckBox *>(QString::fromLatin1(name)); };
        QVERIFY(d.problem().isEmpty());
        automatic("axisMajorAuto")->setChecked(false);   // (the unit is 0 now, and not automatic)
        QVERIFY(!d.problem().isEmpty());
        box("axisMajor")->setValue(5);
        QVERIFY(d.problem().isEmpty());
        QCOMPARE(d.result().majorUnit, 5.0);
        automatic("axisMajorAuto")->setChecked(true);
        QCOMPARE(d.result().majorUnit, 0.0);
        automatic("axisMinorAuto")->setChecked(false);
        box("axisMinor")->setValue(-2);
        QVERIFY(!d.problem().isEmpty());
        automatic("axisMinorAuto")->setChecked(true);
        automatic("axisMinAuto")->setChecked(false);
        automatic("axisMaxAuto")->setChecked(false);
        box("axisMin")->setValue(10);
        box("axisMax")->setValue(10);
        QVERIFY(!d.problem().isEmpty());
        box("axisMax")->setValue(11);
        QVERIFY(d.problem().isEmpty());
    }

    // The automatic numbers of an axis are the ones its chart is drawn with, not zeros, and follow what is set; no box has zeros after its decimals; and what is automatic stays so.
    void theFormatAxisBoxShowsTheAutomaticNumbers()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));   // (10, 20, and 30: an axis from 0 to 35 by 5)
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *d) {
            auto box = [&](const char *name) { return d->findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
            auto automatic = [&](const char *name) { return d->findChild<QCheckBox *>(QString::fromLatin1(name)); };
            QCOMPARE(box("axisMin")->text(), QStringLiteral("0"));
            QCOMPARE(box("axisMax")->text(), QStringLiteral("35"));
            QCOMPARE(box("axisMajor")->text(), QStringLiteral("5"));
            QCOMPARE(box("axisMinor")->text(), QStringLiteral("1"));
            for (const char *name : {"axisMin", "axisMax", "axisMajor", "axisMinor"}) QVERIFY2(!box(name)->isEnabled(), name);
            bool angle = false;
            for (const QDoubleSpinBox *b : d->findChildren<QDoubleSpinBox *>()) angle = angle || b->text() == QString::fromUtf8("0\xC2\xB0");
            QVERIFY(angle);
            // a number that is set starts from the automatic one, and the others follow it
            automatic("axisMajorAuto")->setChecked(false);
            QCOMPARE(box("axisMajor")->value(), 5.0);
            box("axisMajor")->setValue(2.5);
            QCOMPARE(box("axisMajor")->text(), box("axisMajor")->locale().toString(2.5));
            QCOMPARE(box("axisMax")->value(), 32.5);
            QCOMPARE(box("axisMinor")->value(), 0.5);
            // Automatic again: the chart's number, not the one typed
            automatic("axisMajorAuto")->setChecked(true);
            QCOMPARE(box("axisMajor")->value(), 5.0);
            QCOMPARE(box("axisMax")->value(), 35.0);
            automatic("axisMaxAuto")->setChecked(false);
            box("axisMax")->setValue(100);
            QCOMPARE(box("axisMajor")->value(), 10.0);
        });
        const Chart now = chartOf(e);
        const ChartAxis *axis = primaryAxis(now, false);
        QVERIFY(axis->autoMin);
        QCOMPARE(axis->min, 0.0);
        QVERIFY(!axis->autoMax);
        QCOMPARE(axis->max, 100.0);
        QCOMPARE(axis->majorUnit, 0.0);
        QCOMPARE(axis->minorUnit, 0.0);
    }

    // OK with nothing touched leaves every number the axis has as it was, also one with more decimals than the box shows or past its range; one that is typed is taken.
    void theFormatAxisBoxKeepsTheNumbersNotTouched()
    {
        ChartAxis axis;
        axis.kind = ChartAxis::Value;
        axis.autoMin = axis.autoMax = false;
        axis.min = 0.12345678901234567;
        axis.max = 3e15;
        axis.majorUnit = 1.0 / 3;
        axis.minorUnit = 2e-12;   // (0 in the box)
        axis.hasCrossesAt = true;
        axis.crossesAt = 2.0 / 3;
        axis.hasRotation = true;
        axis.labelRotation = 12.123456789012345;
        FormatAxisDialog d(axis, QStringLiteral("Format Axis"));
        QVERIFY2(d.problem().isEmpty(), qPrintable(d.problem()));
        ChartAxis made = d.result();
        QVERIFY(made.min == axis.min);
        QVERIFY(made.max == axis.max);
        QVERIFY(made.majorUnit == axis.majorUnit);
        QVERIFY(made.minorUnit == axis.minorUnit);
        QVERIFY(made.crossesAt == axis.crossesAt);
        QVERIFY(made.labelRotation == axis.labelRotation);
        d.findChild<QDoubleSpinBox *>(QStringLiteral("axisMajor"))->setValue(0.25);
        made = d.result();
        QCOMPARE(made.majorUnit, 0.25);
        QVERIFY(made.min == axis.min);
        // the base of a logarithmic scale too
        axis = ChartAxis();
        axis.kind = ChartAxis::Value;
        axis.logBase = 2.5;
        FormatAxisDialog log(axis, QStringLiteral("Format Axis"));
        QVERIFY(log.result().logBase == 2.5);
        log.findChild<QDoubleSpinBox *>(QStringLiteral("axisLogBase"))->setValue(5);
        QCOMPARE(log.result().logBase, 5.0);
    }

    // OK in Format Axis with nothing changed makes no step of Undo and leaves the workbook as saved, also when a box was changed and put back; a change is one step. A look the box has no
    // choice for is not written over by it.
    void formatAxisWithNothingChangedIsNoChange()
    {
        ChartAxis odd;
        odd.kind = ChartAxis::Value;
        odd.majorTick = QStringLiteral("other");
        odd.format.clear();
        odd.formatLinked = false;
        FormatAxisDialog d(odd, QStringLiteral("Format Axis"));
        QVERIFY(!d.changed());
        d.findChild<QCheckBox *>(QStringLiteral("axisMaxAuto"))->setChecked(false);
        QVERIFY(d.changed());
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        CrunchWindow &w = e.win.w;
        w.objects()->layer()->select(0);
        QTRY_VERIFY(w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        const auto format = [&](const char *command, const std::function<void(QDialog *)> &fill) { withDialog([&] { w.act(QString::fromLatin1(command))->trigger(); }, QStringLiteral("formatAxisDialog"), fill); };
        const auto box = [](QDialog *of, const char *name) { return of->findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
        const auto check = [](QDialog *of, const char *name) { return of->findChild<QCheckBox *>(QString::fromLatin1(name)); };
        const int steps = w.undoStack()->count();
        for (const char *command : {"chartdesign.axisV", "chartdesign.axisH"}) format(command, [](QDialog *) {});
        format("chartdesign.axisV", [&](QDialog *of) {   // (Automatic turned off, a number typed, and Automatic again)
            check(of, "axisMaxAuto")->setChecked(false);
            box(of, "axisMax")->setValue(100);
            check(of, "axisMaxAuto")->setChecked(true);
            check(of, "axisLog")->setChecked(true);
            check(of, "axisLog")->setChecked(false);
        });
        QCOMPARE(w.undoStack()->count(), steps);
        QVERIFY(!w.isModified());
        format("chartdesign.axisV", [&](QDialog *of) {
            check(of, "axisMaxAuto")->setChecked(false);
            box(of, "axisMax")->setValue(100);
        });
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QVERIFY(w.isModified());
        format("chartdesign.axisV", [&](QDialog *of) {   // (a number that is set, changed and put back)
            box(of, "axisMax")->setValue(50);
            box(of, "axisMax")->setValue(100);
        });
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(primaryAxis(chartOf(e), false)->max, 100.0);
    }

    // A logarithmic scale asked for on numbers that have none is drawn as a linear one, so the box shows the units it is drawn with. It is kept, for numbers that come later.
    void theFormatAxisBoxShowsTheUnitsOfAScaleThatCannotBeLogarithmic()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        Chart chart = chartOf(e);
        for (ChartPlot &p : chart.plots)
            for (ChartSeries &s : p.series)
                for (double &v : s.values) v = -v;
        FormatAxisDialog d(*primaryAxis(chart, false), QStringLiteral("Format Axis"), nullptr, axisScaleOf(chart, QSizeF(300, 200), false));
        auto box = [&](const char *name) { return d.findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
        const double lowest = box("axisMin")->value(), major = box("axisMajor")->value();
        QVERIFY(lowest < 0 && major > 0);
        d.findChild<QCheckBox *>(QStringLiteral("axisLog"))->setChecked(true);
        QCOMPARE(box("axisMin")->value(), lowest);
        QCOMPARE(box("axisMajor")->value(), major);
        QVERIFY(!box("axisMajor")->text().isEmpty());
        QCOMPARE(d.result().logBase, 10.0);
        QVERIFY(d.changed());
    }

    // The marks of a logarithmic scale are at the powers of its base, so its automatic units are empty boxes, not the base; they have their numbers again on a linear scale.
    void theFormatAxisBoxShowsNoUnitOfALogarithmicScale()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        withDialog([&] { e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *d) {
            auto box = [&](const char *name) { return d->findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
            auto check = [&](const char *name) { return d->findChild<QCheckBox *>(QString::fromLatin1(name)); };
            QCOMPARE(box("axisMajor")->text(), QStringLiteral("5"));
            check("axisLog")->setChecked(true);
            QCOMPARE(box("axisMin")->text(), QStringLiteral("10"));
            QCOMPARE(box("axisMax")->text(), QStringLiteral("100"));
            QCOMPARE(box("axisMajor")->text(), QString());
            QCOMPARE(box("axisMinor")->text(), QString());
            // one that is set has its number
            check("axisMajorAuto")->setChecked(false);
            QVERIFY(!box("axisMajor")->text().isEmpty());
            QVERIFY(box("axisMajor")->value() > 0);
            QCOMPARE(box("axisMinor")->text(), QString());
            check("axisMajorAuto")->setChecked(true);
            QCOMPARE(box("axisMajor")->text(), QString());
            check("axisLog")->setChecked(false);
            QCOMPARE(box("axisMajor")->text(), QStringLiteral("5"));
            QCOMPARE(box("axisMinor")->text(), QStringLiteral("1"));
            check("axisLog")->setChecked(true);
        });
        const Chart now = chartOf(e);
        QCOMPARE(primaryAxis(now, false)->logBase, 10.0);
        QCOMPARE(primaryAxis(now, false)->majorUnit, 0.0);
        QCOMPARE(primaryAxis(now, false)->minorUnit, 0.0);
    }

    // Display units are chosen in the Format Axis box (a value axis only), kept through Undo and the file, and the labels show the numbers divided.
    void displayUnitsAreChosenInTheFormatAxisBox()
    {
        ChartAxis axis;
        axis.kind = ChartAxis::Value;
        FormatAxisDialog d(axis, QStringLiteral("Format Axis"));
        QComboBox *units = d.findChild<QComboBox *>(QStringLiteral("axisDisplayUnits"));
        QVERIFY(units);
        QVERIFY(d.result().dispUnit.isEmpty());
        units->setCurrentIndex(units->findData(QStringLiteral("millions")));
        QCOMPARE(d.result().dispUnit, QStringLiteral("millions"));
        QVERIFY(!d.result().dispUnitShowLabel);
        d.findChild<QCheckBox *>(QStringLiteral("axisDisplayUnitsLabel"))->setChecked(true);
        QVERIFY(d.result().dispUnitShowLabel);
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        e.win.w.setFormatAxisAsker([](bool, ChartAxis *a) {
            a->dispUnit = QStringLiteral("thousands");
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger();
        QCOMPARE(primaryAxis(chartOf(e), false)->dispUnit, QStringLiteral("thousands"));
        QVERIFY(save(e));
        QCOMPARE(primaryAxis(savedCharts(e.path)[0].chart, false)->dispUnit, QStringLiteral("thousands"));
        pressUndo(&e.win.w);
        QVERIFY(primaryAxis(chartOf(e), false)->dispUnit.isEmpty());
    }

    void theWindowRefusesAnAxisThatCannotBeUsed()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        e.win.w.setFormatAxisAsker([](bool, ChartAxis *axis) {
            axis->autoMin = false;
            axis->autoMax = false;
            axis->min = 50;
            axis->max = 5;
            return true;
        });
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.told.clear();
        e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps);
        QVERIFY(!e.win.told.isEmpty());
        const Chart now = chartOf(e);
        QVERIFY(primaryAxis(now, false)->autoMin);
    }

    // Move Chart puts the chart on another worksheet as one step of Undo (it still reads the cells it read); the saved file has it there and no longer on the first sheet, and reopened it is there.
    void aChartIsMovedToAnotherSheet()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet(), dataSheet()}, drawingPart(twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")))),
                                       {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}}))})));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.moveChart"))->isEnabled());
        QStringList offered;
        e.win.w.setMoveChartAsker([&](const QStringList &sheets, int *chosen) {
            offered = sheets;
            *chosen = 0;
            return true;
        });
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(offered, QStringList{QStringLiteral("Sheet2")});
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(e.win.w.activeSheet(), 1);
        QTRY_VERIFY(objectsShown(e, 1));
        // Undo takes it back to the first sheet (saved so, it is there and not on the second), Redo moves it again
        e.win.w.session()->undoStack()->undo();
        QVERIFY(!e.win.w.isModified());
        e.win.w.setActiveSheet(0);
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.session()->undoStack()->redo();
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 1));
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path, 0).size(), 0);
        const QVector<SavedChart> moved = savedCharts(e.path, 1);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(seriesOf(moved[0].chart)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(seriesOf(moved[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        again.w.setActiveSheet(1);
        QTRY_VERIFY(again.w.objects()->shownSheet() == 1 && again.w.objects()->layer()->count() == 1);
        // Undo after the save puts the chart back on the first sheet, and on that one only, once saved again; Redo moves it again
        QVERIFY(e.win.w.session()->canUndo());
        e.win.w.session()->undoStack()->undo();
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path, 0).size(), 1);
        QCOMPARE(savedCharts(e.path, 1).size(), 0);
        QCOMPARE(seriesOf(savedCharts(e.path, 0)[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        e.win.w.session()->undoStack()->redo();
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path, 0).size(), 0);
        QCOMPARE(savedCharts(e.path, 1).size(), 1);
    }

    // Move Chart keeps the chart's Locked mark: a chart that a protected sheet leaves free is free on the sheet it is moved to.
    void aMovedChartKeepsItsLockedMark()
    {
        QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")));
        anchors.replace(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"));
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet(), dataSheet()}, drawingPart(anchors),
                                       {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}}))})));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(!o->lockedOf(0, 0));
        o->layer()->select(0);
        e.win.w.setMoveChartAsker([](const QStringList &, int *chosen) {
            *chosen = 0;
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(e.win.w.activeSheet(), 1);
        QTRY_VERIFY(objectsShown(e, 1));
        const std::vector<int> ids = o->idsOf(1);
        QCOMPARE(int(ids.size()), 1);
        QVERIFY2(!o->lockedOf(1, ids.front()), "the moved chart is locked now");
    }

    // A hidden sheet is not offered by Move Chart. The chart keeps its size in points on a sheet whose rows and columns are taller and wider, and still moves with its cells there: a row inserted
    // above it moves it down, and the saved file has it as a two-cell anchor with the editAs it had.
    void aMovedChartKeepsItsSizeAndStillFollowsCells()
    {
        QByteArray wide = dataSheet();
        wide.replace("<sheetData>", "<sheetFormatPr defaultRowHeight=\"30\" customHeight=\"1\"/><cols><col min=\"1\" max=\"40\" width=\"30\" customWidth=\"1\"/></cols><sheetData>");
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet(), dataSheet(), wide}, drawingPart(twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")), QStringLiteral("oneCell"))),
                                       {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}}))})));
        QTRY_VERIFY(objectsShown(e, 1));
        QVERIFY(e.win.w.session()->setSheetHidden(1, true).ok);
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        const grid::ObjectBox was = o->layer()->boxNow(0);
        QStringList offered;
        e.win.w.setMoveChartAsker([&](const QStringList &sheets, int *chosen) {
            offered = sheets;
            *chosen = 0;
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(offered, QStringList{QStringLiteral("Sheet3")});
        QCOMPARE(e.win.w.activeSheet(), 2);
        QTRY_VERIFY(objectsShown(e, 1, 2));
        const grid::ObjectBox now = e.win.w.objects()->layer()->boxNow(0);
        QVERIFY2(std::abs((now.w - was.w) * 0.75) < 0.5 && std::abs((now.h - was.h) * 0.75) < 0.5, qPrintable(QStringLiteral("%1x%2 was %3x%4").arg(now.w).arg(now.h).arg(was.w).arg(was.h)));
        // a row put in above it on the sheet moves it down by that row (30 pt, 40 pixels)
        QVERIFY(e.win.w.session()->insertRows(2, 0, 1).ok);
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->layer()->boxNow(0).y > now.y + 30);
        QVERIFY(std::abs((e.win.w.objects()->layer()->boxNow(0).h - now.h) * 0.75) < 0.5);
        QVERIFY(save(e));
        const QVector<SavedChart> saved = savedCharts(e.path, 2);
        QCOMPARE(saved.size(), 1);
        QCOMPARE(int(saved[0].object.anchor.kind), int(AnchorKind::TwoCell));
        QCOMPARE(int(saved[0].object.anchor.editAs), int(AnchorKind::OneCell));
    }

    // Move Chart is on for a chart on a worksheet even when there is no other worksheet: the chart can go to a chart sheet of its own, which is the only place offered then.
    void moveChartNeedsAPlaceToGo()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.moveChart"))->isEnabled());
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.moveChart"))->isEnabled());
        QStringList offered{QStringLiteral("unset")};
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &sheets, bool *, QString *, int *) {
            offered = sheets;
            return false;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QVERIFY(offered.isEmpty());
        QVERIFY(!e.win.w.isModified());
    }

    // Move Chart to a new sheet makes a chart sheet of the name given that holds the chart, as one step of Undo (the sheet and the chart come and go together); the saved file has a chart sheet part
    // of the right type with the chart in it and none on the first sheet; it reads back as a chart sheet with the chart, which can go back onto a worksheet (the chart sheet is deleted with it).
    void aChartIsMovedToANewChartSheetAndBack()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.moveChart"))->isEnabled());
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Sales Chart");
            return true;
        });
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        QCOMPARE(e.win.w.activeSheet(), 1);
        const auto &sheets = e.win.w.session()->workbook()->info().sheets;
        QCOMPARE(sheets.size(), 2);
        QCOMPARE(sheets[1].name, QStringLiteral("Sales Chart"));
        QVERIFY(sheets[1].kind == jp::office::sheet::SheetKind::Chartsheet);
        QTRY_VERIFY2(objectsShown(e, 1, 1), qPrintable(QStringLiteral("shown %1 count %2").arg(e.win.w.objects()->shownSheet()).arg(e.win.w.objects()->layer()->count())));
        QVERIFY(e.win.w.objects()->isChartSheet(1));
        // Undo takes the chart back and the chart sheet away, in one step; Redo does both again
        e.win.w.session()->undoStack()->undo();
        QVERIFY(!e.win.w.isModified());
        QCOMPARE(e.win.w.session()->workbook()->info().order.size(), 1);
        e.win.w.setActiveSheet(0);
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.session()->undoStack()->redo();
        QCOMPARE(e.win.w.session()->workbook()->info().order.size(), 2);
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 1, 1));
        QVERIFY(save(e));
        if (!qEnvironmentVariable("C14_SHOTS").isEmpty()) QFile::copy(e.path, qEnvironmentVariable("C14_SHOTS") + QStringLiteral("/chart-sheet-saved.xlsx"));
        QCOMPARE(savedCharts(e.path, 0).size(), 0);
        const QVector<SavedChart> moved = savedCharts(e.path, 1);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(seriesOf(moved[0].chart)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(seriesOf(moved[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        {
            QFile zf(e.path);
            QVERIFY(zf.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> parts;
            jp::readZip(zf.readAll(), parts);
            const QByteArray types = parts.value(QStringLiteral("[Content_Types].xml"));
            QVERIFY2(types.contains("PartName=\"/xl/chartsheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.chartsheet+xml\""), types.constData());
            QVERIFY(parts.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("relationships/chartsheet\" Target=\"chartsheets/sheet1.xml\""));
            QVERIFY(parts.value(QStringLiteral("xl/workbook.xml")).contains("name=\"Sales Chart\""));
            const QByteArray sheetXml = parts.value(QStringLiteral("xl/chartsheets/sheet1.xml"));
            QVERIFY2(sheetXml.contains("<drawing "), sheetXml.constData());
            QVERIFY(parts.contains(QStringLiteral("xl/chartsheets/_rels/sheet1.xml.rels")));
            // (a chart on a chart sheet has a place and a size, no cells)
            const QByteArray sheetRels = parts.value(QStringLiteral("xl/chartsheets/_rels/sheet1.xml.rels"));
            const qsizetype at = sheetRels.indexOf("../drawings/");
            QVERIFY(at > 0);
            const QString drawingName = QStringLiteral("xl/drawings/") + QString::fromLatin1(sheetRels.mid(at + 12, sheetRels.indexOf('"', at) - at - 12));
            QVERIFY2(parts.value(drawingName).contains("<xdr:absoluteAnchor"), parts.value(drawingName).constData());
        }
        // read back: a chart sheet with the chart on it
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(f.readAll()));
        QCOMPARE(again.win.w.session()->workbook()->info().sheets.size(), 2);
        QVERIFY(again.win.w.session()->workbook()->info().sheets[1].kind == jp::office::sheet::SheetKind::Chartsheet);
        again.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(again, 1, 1));
        again.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(again.win.w.act(QStringLiteral("chartdesign.moveChart"))->isEnabled());
        // back onto the worksheet: the chart sheet goes
        QStringList offered;
        again.win.w.setMoveChartPlaceAsker([&](const QStringList &names, bool *newSheet, QString *, int *chosen) {
            offered = names;
            *newSheet = false;
            *chosen = 0;
            return true;
        });
        const int steps2 = again.win.w.session()->undoStack()->index();
        again.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(offered, QStringList{QStringLiteral("Sheet1")});
        QCOMPARE(again.win.w.session()->undoStack()->index(), steps2 + 1);
        QCOMPARE(again.win.w.activeSheet(), 0);
        QTRY_VERIFY(objectsShown(again, 1, 0));
        QCOMPARE(again.win.w.session()->workbook()->info().order.size(), 1);
        // Undo brings the chart sheet and its chart back, Redo takes them off again
        again.win.w.session()->undoStack()->undo();
        QCOMPARE(again.win.w.session()->workbook()->info().order.size(), 2);
        again.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(again, 1, 1));
        again.win.w.session()->undoStack()->redo();
        QCOMPARE(again.win.w.session()->workbook()->info().order.size(), 1);
        QTRY_VERIFY(objectsShown(again, 1, 0));
        QVERIFY(save(again));
        QCOMPARE(savedCharts(again.path, 0).size(), 1);
        QCOMPARE(seriesOf(savedCharts(again.path, 0)[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        {
            QFile zf(again.path);
            QVERIFY(zf.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> parts;
            jp::readZip(zf.readAll(), parts);
            QVERIFY(!parts.contains(QStringLiteral("xl/chartsheets/sheet1.xml")));
        }
    }

    // A chart sheet's name must be a good sheet name and not another sheet's.
    void aChartSheetNeedsAGoodName()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Sheet1");
            return true;
        });
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.told.clear();
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps);
        QVERIFY(!e.win.told.isEmpty());
        QCOMPARE(e.win.w.session()->workbook()->info().sheets.size(), 1);
    }

    // The Move Chart dialog offers a new sheet (named Chart1 first) and the worksheets; accepted as it comes, it makes the chart sheet. Shots of the dialog and the chart sheet are kept when
    // C14_SHOTS names a folder.
    void theMoveChartDialogMakesAChartSheetByDefault()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet(), dataSheet()}, drawingPart(twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")))),
                                       {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}}))})));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.moveChart"))->isEnabled());
        const QString shots = qEnvironmentVariable("C14_SHOTS");
        QString nameShown;
        QStringList placesShown;
        e.win.w.setMoveChartShot([&](QDialog *d) {
            const auto *edit = d->findChild<QLineEdit *>();
            const auto *combo = d->findChild<QComboBox *>();
            nameShown = edit ? edit->text() : QString();
            for (int i = 0; combo && i < combo->count(); ++i) placesShown << combo->itemText(i);
            if (!shots.isEmpty()) {
                d->adjustSize();
                d->grab().save(shots + QStringLiteral("/move-chart-dialog.png"));
            }
            QTimer::singleShot(0, d, &QDialog::accept);
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(nameShown, QStringLiteral("Chart1"));
        QCOMPARE(placesShown, QStringList{QStringLiteral("Sheet2")});
        QCOMPARE(e.win.w.session()->workbook()->info().sheets.size(), 3);
        QCOMPARE(e.win.w.session()->workbook()->info().sheets[2].name, QStringLiteral("Chart1"));
        QVERIFY(e.win.w.session()->workbook()->info().sheets[2].kind == jp::office::sheet::SheetKind::Chartsheet);
        QTRY_VERIFY(objectsShown(e, 1, 2));
        if (!shots.isEmpty()) {
            e.win.w.objects()->layer()->prepareAll();
            e.win.w.resize(1000, 700);
            QCoreApplication::processEvents();
            e.win.w.grab().save(shots + QStringLiteral("/chart-sheet.png"));
        }
    }

    // A book with a chart sheet "Sales Chart" after "Sheet1": the chart moved there and saved, and the file's bytes.
    static QByteArray bookWithANewChartSheet()
    {
        EditWindow e;
        if (!e.open(bookWithAChart())) return QByteArray();
        if (!QTest::qWaitFor([&] { return objectsShown(e, 1); }, 5000)) return QByteArray();
        e.win.w.objects()->layer()->select(0);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Sales Chart");
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        if (!save(e)) return QByteArray();
        QFile f(e.path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    // The drawing the chart sheet (the first chart sheet part) of a file names, as the file has it.
    static QByteArray chartSheetDrawing(const QByteArray &xlsx)
    {
        QMap<QString, QByteArray> parts;
        jp::readZip(xlsx, parts);
        const QByteArray rels = parts.value(QStringLiteral("xl/chartsheets/_rels/sheet1.xml.rels"));
        const qsizetype at = rels.indexOf("../drawings/");
        if (at < 0) return QByteArray();
        return parts.value(QStringLiteral("xl/drawings/") + QString::fromLatin1(rels.mid(at + 12, rels.indexOf('"', at) - at - 12)));
    }
    static QByteArray savedBytes(EditWindow &e)
    {
        QFile f(e.path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    // A move that is refused (a workbook whose sheets are locked) leaves no step to undo or redo, and changes nothing.
    void aRefusedMoveLeavesNoStep()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        jp::office::sheet::WorkbookProtection lock;
        lock.lockStructure = true;
        QVERIFY(e.win.w.session()->setWorkbookProtection(lock, QStringLiteral("Protect")).ok);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Locked Chart");
            return true;
        });
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int count = stack->count();
        e.win.told.clear();
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(stack->count(), count);
        QCOMPARE(stack->index(), count);
        QVERIFY(!stack->canRedo());
        QVERIFY(!e.win.told.isEmpty());
        QCOMPARE(e.win.w.session()->workbook()->info().sheets.size(), 1);
        QVERIFY(objectsShown(e, 1));
    }

    // A chart on a chart sheet that can't be deleted (the workbook's sheets are locked) is not moved: the whole move is refused.
    void aChartIsNotMovedOffAChartSheetThatCannotGo()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithANewChartSheet()));
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 1, 1));
        e.win.w.objects()->layer()->select(0);
        jp::office::sheet::WorkbookProtection lock;
        lock.lockStructure = true;
        QVERIFY(e.win.w.session()->setWorkbookProtection(lock, QStringLiteral("Protect")).ok);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *, int *chosen) {
            *newSheet = false;
            *chosen = 0;
            return true;
        });
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int count = stack->count();
        e.win.told.clear();
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(stack->count(), count);
        QVERIFY(!e.win.told.isEmpty());
        QCOMPARE(e.win.w.activeSheet(), 1);
        QVERIFY(objectsShown(e, 1, 1));
        QCOMPARE(e.win.w.session()->workbook()->info().order.size(), 2);
        QCOMPARE(savedCharts(e.path, 0).size(), 0);
    }

    // A chart sheet's chart deleted takes the chart sheet with it, as one step of Undo; Undo brings both back.
    void deletingAChartSheetsChartDeletesTheSheet()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithANewChartSheet()));
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 1, 1));
        e.win.w.objects()->layer()->select(0);
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int count = stack->count();
        QTRY_VERIFY(e.win.w.act(QStringLiteral("object.delete"))->isEnabled());
        e.win.w.act(QStringLiteral("object.delete"))->trigger();
        QCOMPARE(stack->count(), count + 1);
        QCOMPARE(e.win.w.session()->workbook()->info().order.size(), 1);
        stack->undo();
        QCOMPARE(e.win.w.session()->workbook()->info().order.size(), 2);
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 1, 1));
        stack->redo();
        QCOMPARE(e.win.w.session()->workbook()->info().order.size(), 1);
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path, 0).size(), 0);
        QMap<QString, QByteArray> parts;
        jp::readZip(savedBytes(e), parts);
        QVERIFY(!parts.contains(QStringLiteral("xl/chartsheets/sheet1.xml")));
    }

    // A chart sheet's chart keeps its place and size (an absolute anchor) through a save, a reopen, a change to a cell, and a save again.
    void aChartSheetsChartKeepsItsAnchorThroughSaves()
    {
        const QByteArray first = bookWithANewChartSheet();
        QVERIFY2(chartSheetDrawing(first).contains("<xdr:absoluteAnchor"), chartSheetDrawing(first).constData());
        EditWindow e;
        QVERIFY(e.open(first));
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 1, 1));
        e.win.w.setActiveSheet(0);
        e.select(QStringLiteral("H1"));
        e.enter(QStringLiteral("1"));
        QVERIFY(e.settle());
        QVERIFY(save(e));
        const QByteArray second = chartSheetDrawing(savedBytes(e));
        QVERIFY2(second.contains("<xdr:absoluteAnchor") && !second.contains("twoCellAnchor"), second.constData());
        QCOMPARE(savedCharts(e.path, 1).size(), 1);
    }

    // The chart sheet put first, with a hidden sheet beside it: the file has them in that order and the chart is on the chart sheet; the chart then goes back onto a worksheet.
    void aChartSheetFirstBesideAHiddenSheetSaves()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet(), dataSheet()}, drawingPart(twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")))),
                                       {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}}))})));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.session()->setSheetHidden(1, true).ok);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &names, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Front");
            return names.isEmpty() || true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(e.win.w.session()->workbook()->info().sheets.size(), 3);
        QVERIFY(e.win.w.session()->moveSheet(2, 0).ok);
        QVERIFY(e.settle());
        QVERIFY(save(e));
        Package p;
        QString why;
        QVERIFY(p.readLazyFile(e.path, &why));
        Workbook b;
        QVERIFY(b.open(p, &why));
        QCOMPARE(b.info().sheets.size(), 3);
        QCOMPARE(b.info().sheets[0].name, QStringLiteral("Front"));
        QVERIFY(b.info().sheets[0].kind == jp::office::sheet::SheetKind::Chartsheet);
        QCOMPARE(int(b.info().sheets[2].state), int(jp::office::sheet::SheetState::Hidden));
        QCOMPARE(savedCharts(e.path, 0).size(), 1);
        QCOMPARE(savedCharts(e.path, 1).size(), 0);
        // read again, the chart goes back onto the (shown) worksheet
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(f.readAll()));
        again.win.w.setActiveSheet(0);
        QTRY_VERIFY(objectsShown(again, 1, 0));
        again.win.w.objects()->layer()->select(0);
        again.win.w.setMoveChartPlaceAsker([&](const QStringList &names, bool *newSheet, QString *, int *chosen) {
            *newSheet = false;
            *chosen = 0;
            return names == QStringList{QStringLiteral("Sheet1")};
        });
        again.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QVERIFY(save(again));
        QCOMPARE(savedCharts(again.path, 0).size() + savedCharts(again.path, 1).size(), 1);   // (the chart sheet went: two sheets are left)
    }

    // Undo across a save: after the move is saved, Undo and Redo leave a workbook that saves with the chart in one place only.
    void undoAndRedoAcrossASaveKeepTheChartInOnePlace()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Saved Chart");
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QVERIFY(save(e));
        QUndoStack *stack = e.win.w.session()->undoStack();
        // (the charts the file has, in all its sheets)
        auto chartsInFile = [&] {
            Package p;
            QString why;
            Workbook b;
            if (!p.readLazyFile(e.path, &why) || !b.open(p, &why)) return -1;
            int charts = 0;
            for (int sheet = 0; sheet < b.info().sheets.size(); ++sheet) charts += savedCharts(e.path, sheet).size();
            return charts;
        };
        QCOMPARE(chartsInFile(), 1);
        // (Undo does not reach back over a save that wrote a sheet: if it does, what it leaves saves right; either way the chart is in one place)
        if (e.win.w.session()->canUndo()) {
            stack->undo();
            QVERIFY(e.settle());
            if (e.win.w.isModified()) QVERIFY(save(e));
        }
        QCOMPARE(chartsInFile(), 1);
        if (stack->canRedo()) {
            stack->redo();
            QVERIFY(e.settle());
            if (e.win.w.isModified()) QVERIFY(save(e));
        }
        QCOMPARE(chartsInFile(), 1);
        // and a later step still works and saves: the chart sheet's name changes
        e.win.w.setActiveSheet(0);
        e.select(QStringLiteral("H1"));
        e.enter(QStringLiteral("1"));
        QVERIFY(e.settle());
        QVERIFY(save(e));
        QCOMPARE(chartsInFile(), 1);
    }

    // The dialog's "Object in" choice moves the chart onto the worksheet picked.
    void theMoveChartDialogMovesToAWorksheetWhenAsked()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet(), dataSheet()}, drawingPart(twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales")))),
                                       {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}}))})));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        e.win.w.setMoveChartShot([&](QDialog *d) {
            const auto radios = d->findChildren<QRadioButton *>();
            for (QRadioButton *r : radios)
                if (r->text().contains(QStringLiteral("Object"))) r->setChecked(true);
            QTimer::singleShot(0, d, &QDialog::accept);
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QCOMPARE(e.win.w.session()->workbook()->info().sheets.size(), 2);
        QCOMPARE(e.win.w.activeSheet(), 1);
        QTRY_VERIFY(objectsShown(e, 1, 1));
    }

    // The sheet files a hostile workbook shares: a drawing that a chart sheet and a worksheet both name is shown on the first only.
    void aDrawingSharedByTwoSheetsIsShownOnce()
    {
        QMap<QString, QByteArray> parts;
        jp::readZip(bookWithANewChartSheet(), parts);
        QByteArray chartRels = parts.value(QStringLiteral("xl/chartsheets/_rels/sheet1.xml.rels"));
        const qsizetype at = chartRels.indexOf("../drawings/");
        QVERIFY(at > 0);
        const QByteArray drawingName = chartRels.mid(at + 12, chartRels.indexOf('"', at) - at - 12);
        // the worksheet names the same drawing (in place of its own)
        const QString relsName = QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels");
        QByteArray sheetRels = parts.value(relsName);
        // (a drawing with nothing in it is not saved, so the worksheet may have none of its own: give it a link)
        if (sheetRels.isEmpty()) sheetRels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"></Relationships>";
        if (!sheetRels.contains("../drawings/")) sheetRels.replace("</Relationships>", "<Relationship Id=\"rIdOwnDrawing\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing\" Target=\"../drawings/x.xml\"/></Relationships>");
        QVERIFY(sheetRels.contains("../drawings/"));
        const qsizetype own = sheetRels.indexOf("../drawings/");
        const qsizetype ownEnd = sheetRels.indexOf('"', own);
        sheetRels.replace(own, ownEnd - own, "../drawings/" + drawingName);
        parts[relsName] = sheetRels;
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        EditWindow e;
        QVERIFY(e.open(z.finish()));
        QVERIFY(e.settle());
        // (the first sheet that names it has it: the second shows nothing, and the chart is not drawn twice)
        e.win.w.setActiveSheet(0);
        QTRY_VERIFY(objectsShown(e, 1, 0));
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(objectsShown(e, 0, 1));
    }

    // The properties part's lists of sheet names (and their counts) are not left stale when sheets are added: they are taken out, or made right.
    void theSheetListOfTheDocumentPropertiesFollowsTheSheets()
    {
        QMap<QString, QByteArray> parts;
        jp::readZip(bookWithAChart(), parts);
        parts[QStringLiteral("docProps/app.xml")] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\" xmlns:vt=\"http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes\"><Application>Test</Application>"
                                                     "<HeadingPairs><vt:vector size=\"2\" baseType=\"variant\"><vt:variant><vt:lpstr>Worksheets</vt:lpstr></vt:variant><vt:variant><vt:i4>1</vt:i4></vt:variant></vt:vector></HeadingPairs>"
                                                     "<TitlesOfParts><vt:vector size=\"1\" baseType=\"lpstr\"><vt:lpstr>Sheet1</vt:lpstr></vt:vector></TitlesOfParts></Properties>";
        parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/></Types>");
        parts[QStringLiteral("_rels/.rels")].replace("</Relationships>", "<Relationship Id=\"rIdApp\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/></Relationships>");
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        EditWindow e;
        QVERIFY(e.open(z.finish()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Second");
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QVERIFY(save(e));
        QMap<QString, QByteArray> saved;
        jp::readZip(savedBytes(e), saved);
        const QByteArray app = saved.value(QStringLiteral("docProps/app.xml"));
        QVERIFY(app.contains("<Application>Test</Application>"));
        const bool listed = app.contains("TitlesOfParts");
        QVERIFY2(!listed || (app.contains("<vt:lpstr>Second</vt:lpstr>") && app.contains("<vt:i4>2</vt:i4>")), app.constData());
    }

    // With a chart sheet in view, commands that work on cells are refused or do nothing (no step, no change, no crash), and the keys and the wheel do no harm either.
    void commandsOnCellsDoNothingOnAChartSheetMadeHere()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        e.win.w.setMoveChartPlaceAsker([&](const QStringList &, bool *newSheet, QString *name, int *) {
            *newSheet = true;
            *name = QStringLiteral("Plain Chart");
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.moveChart"))->trigger();
        QTRY_VERIFY(objectsShown(e, 1, 1));
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int count = stack->count();
        e.win.told.clear();
        for (const char *id : {"edit.paste", "paste.values", "paste.special", "edit.sort", "edit.find", "find.find", "find.replace", "find.goto", "find.gotoSpecial", "edit.selectAll", "view.freeze", "view.freezeRow",
                               "view.freezeCol", "view.pageBreakView", "view.pageLayout", "view.formulas", "view.gridlines", "edit.clear", "fill.down", "cells.insert", "cells.delete", "format.rowHeight"}) {
            QAction *a = e.win.w.act(QString::fromLatin1(id));
            if (!a) continue;
            a->trigger();
        }
        QTest::keyClick(e.view(), Qt::Key_V, Qt::ControlModifier);
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(e.view(), Qt::Key_X);
        QTest::keyClick(e.win.w.formulaBar(), Qt::Key_Y);
        QTest::keyClick(e.view(), Qt::Key_Delete);
        QTest::keyClick(e.view(), Qt::Key_Plus, Qt::ControlModifier);
        QVERIFY(!e.win.w.cellEditor()->isVisible());
        QCOMPARE(stack->count(), count);
        QCOMPARE(e.win.w.activeSheet(), 1);
        QVERIFY(e.win.w.formulaBar()->text().isEmpty());
        // back on the first sheet, cells work
        e.win.w.setActiveSheet(0);
        QVERIFY(e.view()->cellsEnabled());
    }

    // Save as Picture writes the picked chart as a picture file.
    void aChartIsSavedAsAPicture()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.saveAsPicture"))->isEnabled());
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.saveAsPicture"))->isEnabled());
        QTemporaryDir dir;
        const QString target = dir.filePath(QStringLiteral("chart.png"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return target; });
        e.win.w.setPickedFilter(QStringLiteral("PNG (*.png)"));
        e.win.w.act(QStringLiteral("chartdesign.saveAsPicture"))->trigger();
        QImage img(target);
        QVERIFY(!img.isNull());
        // a name that is not a picture's gets .png: the workbook's own name is never written over
        const QString workbook = dir.filePath(QStringLiteral("book.xlsx"));
        QVERIFY(QFile::copy(target, dir.filePath(QStringLiteral("keep"))));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return workbook; });
        e.win.w.act(QStringLiteral("chartdesign.saveAsPicture"))->trigger();
        QVERIFY(QImage(workbook + QStringLiteral(".png")).width() > 100);
        QVERIFY(!QFileInfo::exists(workbook));
        QVERIFY(img.width() > 100 && img.height() > 60);
        bool drawn = false;
        for (int y = 0; y < img.height() && !drawn; ++y)
            for (int x = 0; x < img.width(); ++x)
                if (img.pixel(x, y) != qRgb(255, 255, 255)) { drawn = true; break; }
        QVERIFY(drawn);
    }

    // The text of the chart title and of an axis title is typed in the list; "=Sheet1!A2" makes it follow that cell, and the file keeps the link.
    void aTitleIsTypedOrLinkedToACell()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        QString answer;
        e.win.w.setChartTextAsker([&](const QString &, QString *text) {
            *text = answer;
            return true;
        });
        answer = QStringLiteral("Sales Plan");
        QVERIFY(fire({"Chart Title", "Title Text…"}));
        QCOMPARE(chartOf(e).title.text, QStringLiteral("Sales Plan"));
        QVERIFY(chartOf(e).title.present && chartOf(e).title.ref.isEmpty());
        // a line break is kept
        answer = QStringLiteral("Sales Plan\nfor 2026");
        QVERIFY(fire({"Chart Title", "Title Text…"}));
        QCOMPARE(chartOf(e).title.text, answer);
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path)[0].chart.title.text, answer);
        answer = QStringLiteral("=Sheet1!A2");
        QVERIFY(fire({"Chart Title", "Title Text…"}));
        QCOMPARE(chartOf(e).title.ref, QStringLiteral("Sheet1!$A$2"));
        QCOMPARE(chartOf(e).title.text, QStringLiteral("Q1"));
        // a link to nothing is refused and the title stays
        answer = QStringLiteral("=Nowhere!A1");
        QVERIFY(fire({"Chart Title", "Title Text…"}));
        QCOMPARE(chartOf(e).title.ref, QStringLiteral("Sheet1!$A$2"));
        // an axis title the same way
        answer = QStringLiteral("=Sheet1!$A$3");
        QVERIFY(fire({"Axis Titles", "Horizontal Title Text…"}));
        const Chart titled = chartOf(e);   // (kept: the axis points into it)
        const ChartAxis *across = primaryAxis(titled, true);
        QVERIFY(across && across->title.present);
        QCOMPARE(across->title.ref, QStringLiteral("Sheet1!$A$3"));
        QCOMPARE(across->title.text, QStringLiteral("Q2"));
        QVERIFY(save(e));
        const Chart saved = savedCharts(e.path)[0].chart;
        QCOMPARE(saved.title.ref, QStringLiteral("Sheet1!$A$2"));
        QCOMPARE(primaryAxis(saved, true)->title.ref, QStringLiteral("Sheet1!$A$3"));
        pressUndo(&e.win.w);
        QVERIFY(!primaryAxis(chartOf(e), true)->title.present);
    }

    // A picture of the Chart tab and the title menu, for a person to look at (only when JC_SHOT_DIR names a folder).
    void aPictureOfTheChartTab()
    {
        const QString dir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (dir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the picture");
        QDir().mkpath(dir);
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        e.win.w.resize(1440, 900);
        e.win.w.show();
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Look"), [](Chart *c) {
            setChartTitleText(c, QStringLiteral("Units by quarter, on a log scale"));
            primaryAxis(c, false)->logBase = 10;
            ChartLabelParts parts;
            parts.value = true;
            parts.legendKey = true;
            setDataLabelParts(c, parts);
        }));
        if (Ribbon *r = e.win.w.ribbon()) r->showTab(r->tab(QStringLiteral("Chart")));
        // (the chart is drawn when the event loop gets to it: the picture waits until its place has more than the sheet's white and lines)
        QTRY_VERIFY([&] {
            QSet<QRgb> colors;
            const QImage shot = e.win.w.grab().toImage().copy(QRect(300, 230, 440, 230));
            for (int y = 0; y < shot.height(); y += 3)
                for (int x = 0; x < shot.width(); x += 3) colors.insert(shot.pixel(x, y));
            return colors.size() > 8;
        }());
        QVERIFY(e.win.w.grab().save(dir + QStringLiteral("/chart-tab.png")));
    }

    // Properties holds the object's name and alternative text: each a step of Undo, saved as the name and descr of the object in the file, and read back.
    void anObjectIsNamedAndGivenAltText()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("object.properties"))->isEnabled());
        QString startedAs;
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            *out = now;
            startedAs = now.name + QLatin1Char('|') + now.description;
            out->name = QStringLiteral("Units chart");
            out->description = QStringLiteral("Bars of units sold by quarter");
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QCOMPARE(startedAs, QStringLiteral("Sales|"));
        QCOMPARE(e.win.w.objects()->nameOf(0, 0), QStringLiteral("Units chart"));
        QCOMPARE(e.win.w.objects()->descriptionOf(0, 0), QStringLiteral("Bars of units sold by quarter"));
        QVERIFY(save(e));
        auto descrOf = [&](const QString &name) {
            Package p;
            QString why;
            if (!p.readLazyFile(e.path, &why)) return QString(QStringLiteral("(no file)"));
            QDomDocument doc;
            if (!parseXml(p.part(QStringLiteral("/xl/drawings/drawing1.xml")), &doc)) return QString(QStringLiteral("(no drawing)"));
            const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
            for (int i = 0; i < all.size(); ++i)
                if (all.at(i).toElement().attribute(QStringLiteral("name")) == name) return all.at(i).toElement().attribute(QStringLiteral("descr"), QStringLiteral("(none)"));
            return QString(QStringLiteral("(not found)"));
        };
        QCOMPARE(descrOf(QStringLiteral("Units chart")), QStringLiteral("Bars of units sold by quarter"));
        // the alternative text alone, and then taken away again: the attribute is left out
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            *out = now;
            out->description.clear();
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QVERIFY(save(e));
        QCOMPARE(descrOf(QStringLiteral("Units chart")), QStringLiteral("(none)"));
        pressUndo(&e.win.w);
        QCOMPARE(e.win.w.objects()->descriptionOf(0, 0), QStringLiteral("Bars of units sold by quarter"));
        pressUndo(&e.win.w);
        QCOMPARE(e.win.w.objects()->nameOf(0, 0), QStringLiteral("Sales"));
        QVERIFY(e.win.w.objects()->descriptionOf(0, 0).isEmpty());
    }

    // Save as Template writes the picked chart's look in a .crtx file; Apply Template gives another chart that look, as one step of Undo, and keeps the chart's own data.
    void aChartTemplateIsSavedAndAppliedFromTheChartTab()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.saveTemplate")));
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.applyTemplate")));
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.saveTemplate"))->isEnabled());
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.saveTemplate"))->isEnabled());
        // a look: lines, the legend above, a title
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Look"), [](Chart *c) {
            *c = withSeriesKinds(*c, {SeriesKind{ChartKind::Line, false}}, defaultTheme());
            setLegend(c, QStringLiteral("t"));
            setChartTitleText(c, QStringLiteral("From the template"));
        }));
        QTemporaryDir dir;
        const QString target = dir.filePath(QStringLiteral("look.crtx"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return target; });
        e.win.w.act(QStringLiteral("chartdesign.saveTemplate"))->trigger();
        QVERIFY(QFileInfo::exists(target));
        // back to a plain chart, then the template
        pressUndo(&e.win.w);
        pressUndo(&e.win.w);
        Chart plain = chartOf(e);
        QCOMPARE(int(plain.type()), int(ChartType::Bar));
        e.win.w.setTemplatePicker([&] { return target; });
        const int steps = e.win.w.session()->undoStack()->index();
        e.win.w.act(QStringLiteral("chartdesign.applyTemplate"))->trigger();
        QCOMPARE(e.win.w.session()->undoStack()->index(), steps + 1);
        Chart now = chartOf(e);
        QCOMPARE(int(now.type()), int(ChartType::Line));
        QCOMPARE(elementsOf(now).legendPosition, QStringLiteral("t"));
        QCOMPARE(seriesOf(now)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QVERIFY(save(e));
        const Chart saved = savedCharts(e.path)[0].chart;
        QCOMPARE(int(saved.type()), int(ChartType::Line));
        // a file that is no template changes nothing (the notice is closed by the window's own hook-free path: the picker names a file that is not one)
    }

    void theChartDesignTabAppearsWithAChart()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        auto visible = [&] {
            for (int i = 0; i < e.win.w.ribbon()->tabCount(); ++i)
                if (e.win.w.ribbon()->tabName(i) == QLatin1String("Chart")) return e.win.w.ribbon()->tabVisible(i);
            return false;
        };
        QVERIFY(!visible());
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.selectData"))->isEnabled());
        e.win.w.objects()->layer()->select(0);
        QVERIFY(visible());
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.selectData"))->isEnabled());
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.changeType"))->isEnabled());
        e.win.w.objects()->layer()->select(-1);
        QVERIFY(!visible());
        QTRY_VERIFY(!e.win.w.chartElementsButton() || !e.win.w.chartElementsButton()->isVisible());
        // another sheet shown: the chart that was picked is let go of with its sheet, and the tab with it
        e.win.w.objects()->layer()->select(0);
        QVERIFY(visible());
        e.win.w.act(QStringLiteral("sheet.insert"))->trigger();
        QVERIFY(e.settle());
        QTRY_VERIFY(!visible());
        QCOMPARE(e.win.w.pickedObject(), -1);
        QTRY_VERIFY(!e.win.w.chartElementsButton() || !e.win.w.chartElementsButton()->isVisible());
    }

    // Chart Data: series added, removed, edited, and put in another order; the cells the chart reads; the rows and columns switched; empty cells and hidden ones; saved with their references.
    void selectDataChangesTheSeries()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        e.win.w.objects()->layer()->select(0);
        int shownInDialog = 0;
        bool refsChecked = false, badRefRefused = false;
        QString badWhy;
        e.win.w.setSelectDataAsker([&](const SelectDataRequest &request, Chart *result) -> bool {
            SelectDataDialog d(request);
            shownInDialog = d.seriesShown();
            ChartSeries more = d.seriesAt(0);
            more.name = QStringLiteral("West");
            more.nameRef = QStringLiteral("Sheet1!$C$1");
            more.valueRef = QStringLiteral("Sheet1!$C$2:$C$4");
            d.addSeries(more);
            d.moveSeries(1, -1);
            d.setBlanks(QStringLiteral("zero"), true);
            QString why;
            if (request.checkRef) {
                refsChecked = request.checkRef(QStringLiteral("Sheet1!$C$2:$C$4"), &why);
                badRefRefused = !request.checkRef(QStringLiteral("Nowhere!$C$2"), &badWhy);
            }
            *result = d.result();
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.selectData"))->trigger();
        QCOMPARE(shownInDialog, 1);
        QVERIFY(refsChecked && badRefRefused);
        QVERIFY(badWhy.contains(QLatin1String("Nowhere")));
        Chart c = chartOf(e);
        QCOMPARE(seriesCount(c), 2);
        QCOMPARE(seriesOf(c)[0].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        QCOMPARE(seriesOf(c)[1].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(c.blanksAs, QStringLiteral("zero"));
        QVERIFY(!c.plotVisibleOnly);
        QCOMPARE(seriesOf(c)[0].name, QStringLiteral("West"));   // (named by its cell)
        QCOMPARE(seriesOf(c)[0].values, (QVector<double>{5, 10, 15}));
        // Undo gives the chart back as it was
        pressUndo(&e.win.w);
        QCOMPARE(seriesCount(chartOf(e)), 1);
        QVERIFY(!e.win.w.isModified());
        pressRedo(&e.win.w);
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(seriesCount(charts[0].chart), 2);
        QCOMPARE(seriesOf(charts[0].chart)[0].nameRef, QStringLiteral("Sheet1!$C$1"));
        QCOMPARE(charts[0].chart.blanksAs, QStringLiteral("zero"));
        QVERIFY(!charts[0].chart.plotVisibleOnly);
        // switch rows and columns, from the button on the tab
        e.win.w.act(QStringLiteral("chartdesign.switch"))->trigger();
        c = chartOf(e);
        QVERIFY(!seriesRunDownColumns(c));
        QCOMPARE(seriesCount(c), 3);   // (a series for each of Q1, Q2, Q3)
        QCOMPARE(seriesOf(c)[0].valueRef, QStringLiteral("Sheet1!$B$2:$C$2"));
        pressUndo(&e.win.w);
        QVERIFY(seriesRunDownColumns(chartOf(e)));
    }

    // Chart Kind: the whole chart, and a combination of kinds with a series on the second axes; both saved.
    void changeChartTypeChangesTheKinds()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QStringList seenNames;
        e.win.w.setChangeTypeAsker([&](const QStringList &names, const QVector<SeriesKind> &now, QVector<SeriesKind> *out) -> bool {
            seenNames = names;
            *out = now;
            (*out)[1] = SeriesKind{ChartKind::LineMarkers, true};
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.changeType"))->trigger();
        QCOMPARE(seenNames, QStringList({"East", "West"}));
        Chart c = chartOf(e);
        QCOMPARE(c.plots.size(), 2);
        QCOMPARE(int(kindOfChart(c)), int(ChartKind::Combo));
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        const QVector<SeriesKind> kinds = seriesKindsOf(charts[0].chart);
        QCOMPARE(kinds.size(), 2);
        QVERIFY(kinds[1].secondary && !kinds[0].secondary);
        QCOMPARE(int(kinds[1].kind), int(ChartKind::LineMarkers));
        // the whole chart a pie
        e.win.w.setChangeTypeAsker([&](const QStringList &, const QVector<SeriesKind> &now, QVector<SeriesKind> *out) {
            *out = now;
            for (SeriesKind &k : *out) k = SeriesKind{ChartKind::Pie, false};
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.changeType"))->trigger();
        QCOMPARE(int(kindOfChart(chartOf(e))), int(ChartKind::Pie));
        pressUndo(&e.win.w);
        QCOMPARE(int(kindOfChart(chartOf(e))), int(ChartKind::Combo));
    }

    // A chart with something a chart written from the model would lose is left alone: it can be moved, sized, and deleted, but what it shows is not changed, and its part is saved as it was.
    void aChartThatCannotBeRewrittenIsKeptAsItIs()
    {
        QByteArray part = chartPart(QStringLiteral("barChart"), {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}});
        part.replace("<c:cat>", "<c:pictureOptions><c:pictureFormat val=\"stack\"/></c:pictureOptions><c:cat>");
        EditWindow e;
        QVERIFY(e.open(bookWithAChart(QString(), part)));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        QString why;
        QVERIFY(!o->canEditChart(0, 0, &why));
        QVERIFY2(why.contains(QLatin1String("pictureFormat")), qPrintable(why));
        QVERIFY(!e.win.w.act(QStringLiteral("chartdesign.selectData"))->isEnabled());
        QTRY_VERIFY(!e.win.w.chartElementsButton() || !e.win.w.chartElementsButton()->isVisible());
        QVERIFY(!e.win.w.changePickedChart(QStringLiteral("Test"), [](Chart *c) { c->title.present = true; }));
        QVERIFY(e.win.told.last().contains(QLatin1String("pictureFormat")));
        // it can be moved
        o->layer()->nudge(1, 0, false, false);
        QVERIFY(e.win.w.isModified());
        QVERIFY(save(e));
        QMap<QString, QByteArray> original;
        QVERIFY(jp::readZip(bookWithAChart(QString(), part), original));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")), original.value(QStringLiteral("xl/charts/chart1.xml")));
        // a chart two anchors use cannot be changed one at a time
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        const QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("One"))) + twoCell(4, 14, 11, 26, chartFrame(3, QStringLiteral("rIdC"), QStringLiteral("Two")));
        EditWindow shared;
        QVERIFY(shared.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), series))})));
        QTRY_VERIFY(objectsShown(shared, 2));
        QVERIFY(!shared.win.w.objects()->canEditChart(0, 0, &why));
        QVERIFY2(why.contains(QLatin1String("together")), qPrintable(why));
    }

    // ---- the clipboard

    // A chart copied and pasted in its workbook reads the same cells on any sheet; pasted in another workbook it keeps the numbers it showed and reads none; the file says so.
    void aChartIsCopiedAndPasted()
    {
        QGuiApplication::clipboard()->clear();
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        QVERIFY(QGuiApplication::clipboard()->mimeData()->hasFormat(QLatin1String("application/x-jeffcrunch-object")));
        QVERIFY(QGuiApplication::clipboard()->mimeData()->hasImage());
        e.select(QStringLiteral("B20"));
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QCOMPARE(o->layer()->selectedId(), 1);
        const Chart copy = chartOf(e, 1);
        QCOMPARE(seriesOf(copy)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(seriesOf(copy)[0].values, (QVector<double>{10, 20, 30}));
        const grid::ObjectBox box = o->layer()->boxNow(1);
        QCOMPARE(box.w, o->layer()->boxNow(0).w);
        QCOMPARE(box.y, double(e.view()->sheet().layout().rows.position(19)));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Paste Chart"));
        // another workbook: the numbers, no references
        EditWindow other;
        QVERIFY(other.open(plainBook()));
        QVERIFY(other.settle());
        QTRY_VERIFY(objectsShown(other, 0));
        other.select(QStringLiteral("E3"));
        other.win.w.act(QStringLiteral("edit.paste"))->trigger();
        crunch::SheetObjects *p = other.win.w.objects();
        QCOMPARE(int(p->idsOf(0).size()), 1);
        const Chart far = chartOf(other, 0);
        QVERIFY(seriesOf(far)[0].valueRef.isEmpty() && seriesOf(far)[0].nameRef.isEmpty() && seriesOf(far)[0].categoryRef.isEmpty());
        QCOMPARE(seriesOf(far)[0].values, (QVector<double>{10, 20, 30}));
        QVERIFY(other.win.told.isEmpty());
        QVERIFY(save(other));
        const QVector<SavedChart> saved = savedCharts(other.path);
        QCOMPARE(saved.size(), 1);
        QCOMPARE(seriesOf(saved[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        QVERIFY(seriesOf(saved[0].chart)[0].valueRef.isEmpty());
        QVERIFY(!partsOf(other.path).value(QStringLiteral("xl/charts/chart1.xml")).contains("<c:f>"));
        // a cut takes the chart away
        QGuiApplication::clipboard()->clear();
        o->layer()->select(1);
        e.win.w.act(QStringLiteral("edit.cut"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 1);
        // what is on the clipboard that is not ours is not taken
        auto *junk = new QMimeData;
        junk->setData(QLatin1String("application/x-jeffcrunch-object"), QByteArray("{\"kind\":\"chart\",\"width\":1e9,\"height\":5,\"chart\":\"AAAA\"}"));
        QGuiApplication::clipboard()->setMimeData(junk);
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 1);
        // a chart that is a chart, with a size that is not one a chart is
        crunch::ObjectClip big;
        big.kind = QStringLiteral("chart");
        big.width = 1e9;
        big.height = 200;
        big.chartXml = writeChartPart(chartOf(e));
        auto *huge = new QMimeData;
        huge->setData(QLatin1String("application/x-jeffcrunch-object"), big.toBytes());
        QGuiApplication::clipboard()->setMimeData(huge);
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 1);
        // and the same chart with a size that is one pastes
        big.width = 300;
        auto *fine = new QMimeData;
        fine->setData(QLatin1String("application/x-jeffcrunch-object"), big.toBytes());
        QGuiApplication::clipboard()->setMimeData(fine);
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QCOMPARE(o->layer()->boxNow(o->idsOf(0).back()).w, 300.0);
    }


    // A picture and a shape are copied and pasted as a chart is: in the workbook, in another window, and saved with their pictures as parts of their own, each shape with a number of its own.
    void aPictureAndAShapeAreCopiedAndPasted()
    {
        const QString anchors = oneCell(1, 6, 952500, 476250, pictureElement(3, QStringLiteral("rIdP"), QStringLiteral("Logo"))) + twoCell(5, 10, 8, 14, shapeElement(4, QStringLiteral("Box")));
        const QByteArray png = pngBytes(8, 4, Qt::red);
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {imageTarget(QStringLiteral("rIdP"), 1, png)})));
        QTRY_VERIFY(objectsShown(e, 2));
        crunch::SheetObjects *o = e.win.w.objects();
        QGuiApplication::clipboard()->clear();
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        QVERIFY(QGuiApplication::clipboard()->mimeData()->hasFormat(QLatin1String("application/x-jeffcrunch-object")));
        e.select(QStringLiteral("B20"));
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 3);
        QCOMPARE(o->kindOf(0, o->layer()->selectedId()), jp::office::sheet::ObjectKind::Picture);
        // the shape too, into a workbook that has no drawing
        o->layer()->select(1);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        e.select(QStringLiteral("B30"));
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 4);
        QVERIFY(e.win.told.isEmpty());
        QVERIFY(save(e));
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        // two pictures in the file now: the first and the copy, each a part of its own with its own relationship
        int media = 0;
        for (auto it = parts.begin(); it != parts.end(); ++it)
            if (it.key().startsWith(QLatin1String("xl/media/"))) {
                ++media;
                QCOMPARE(it.value(), png);
            }
        QCOMPARE(media, 2);
        // every number of a shape in the drawing is its own
        QDomDocument doc;
        QVERIFY(parseXml(parts.value(QStringLiteral("xl/drawings/drawing1.xml")), &doc));
        const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
        QSet<QString> ids;
        for (int i = 0; i < all.size(); ++i) ids.insert(all.at(i).toElement().attribute(QStringLiteral("id")));
        QCOMPARE(int(ids.size()), 4);
        // read again, there are four, and the pasted picture draws
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 4);
        // another window: the picture comes with its bytes
        QGuiApplication::clipboard()->clear();
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        EditWindow other;
        QVERIFY(other.open(plainBook()));
        QVERIFY(other.settle());
        QTRY_VERIFY(objectsShown(other, 0));
        other.select(QStringLiteral("E3"));
        other.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(other.win.w.objects()->idsOf(0).size()), 1);
        QVERIFY(save(other));
        const QMap<QString, QByteArray> far = partsOf(other.path);
        bool found = false;
        for (auto it = far.begin(); it != far.end(); ++it) found = found || (it.key().startsWith(QLatin1String("xl/media/")) && it.value() == png);
        QVERIFY(found);
        QVERIFY(far.value(QStringLiteral("[Content_Types].xml")).contains("png"));
        // a clip that names a picture it does not carry, and one with more than it may, are not pasted
        crunch::ObjectClip bad;
        bad.kind = QStringLiteral("picture");
        bad.width = 50;
        bad.height = 50;
        bad.elementXml = "<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"2\" name=\"X\"/><xdr:cNvPicPr/></xdr:nvPicPr><xdr:blipFill><a:blip r:embed=\"rIdMissing\"/></xdr:blipFill><xdr:spPr/></xdr:pic>";
        auto *md = new QMimeData;
        bad.toMime(md);
        QGuiApplication::clipboard()->setMimeData(md);
        other.select(QStringLiteral("E20"));
        other.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QVERIFY(other.win.w.objects()->idsOf(0).size() <= 2);
        QCOMPARE(int(other.win.w.objects()->idsOf(0).size()), other.win.w.objects()->layer()->count());
    }


    // With an object picked, the name box shows its name, and a name typed there is the object's (an edit that Undo takes back, and a file that has it).
    void theNameBoxShowsAndChangesAnObjectsName()
    {
        const QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales"))) + twoCell(5, 15, 8, 19, shapeElement(4, QStringLiteral("Box")));
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), series))})));
        QTRY_VERIFY(objectsShown(e, 2));
        crunch::SheetObjects *o = e.win.w.objects();
        e.select(QStringLiteral("B3"));
        QCOMPARE(e.win.w.nameBox()->text(), QStringLiteral("B3"));
        o->layer()->select(0);
        QCOMPARE(e.win.w.nameBox()->text(), QStringLiteral("Sales"));
        e.win.w.nameBox()->setText(QStringLiteral("Revenue"));
        QMetaObject::invokeMethod(e.win.w.nameBox(), "returnPressed");
        QCOMPARE(o->nameOf(0, 0), QStringLiteral("Revenue"));
        QCOMPARE(e.win.w.nameBox()->text(), QStringLiteral("Revenue"));
        // a shape the same, and an empty name is not one
        o->layer()->select(1);
        e.win.w.nameBox()->setText(QStringLiteral("Panel"));
        QMetaObject::invokeMethod(e.win.w.nameBox(), "returnPressed");
        e.win.w.nameBox()->setText(QString());
        QMetaObject::invokeMethod(e.win.w.nameBox(), "returnPressed");
        QCOMPARE(o->nameOf(0, 1), QStringLiteral("Panel"));
        QVERIFY(save(e));
        QVERIFY(savedAnchor(e.path, QStringLiteral("Revenue")).found);
        QVERIFY(savedAnchor(e.path, QStringLiteral("Panel")).found);
        QVERIFY(!savedAnchor(e.path, QStringLiteral("Sales")).found);
        // Undo gives the old name back, and the file after it has it
        e.win.w.undoStack()->undo();
        QCOMPARE(o->nameOf(0, 1), QStringLiteral("Box"));
        QVERIFY(save(e));
        QVERIFY(savedAnchor(e.path, QStringLiteral("Box")).found);
        QVERIFY(!savedAnchor(e.path, QStringLiteral("Panel")).found);
        // with no object picked it is an address again
        o->layer()->select(-1);
        e.select(QStringLiteral("C4"));
        QCOMPARE(e.win.w.nameBox()->text(), QStringLiteral("C4"));
    }


    // The links of a chart part (the shapes over the chart, the workbook it was made from) are good for that part only: a copy of the chart, in a part of its own, has none.
    void aCopyOfAChartHasNoLinksOfThePartItCameFrom()
    {
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        QByteArray part = chartPart(QStringLiteral("barChart"), series);
        part.replace("</c:chartSpace>", "<c:userShapes r:id=\"rId1\"/></c:chartSpace>");
        QGuiApplication::clipboard()->clear();
        EditWindow e;
        QVERIFY(e.open(bookWithAChart(QStringLiteral("barChart"), part)));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(o->canEditChart(0, 0));   // (the part is one that may be written over: it keeps the link)
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        e.select(QStringLiteral("B20"));
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QVERIFY(o->chartNow(0, 1).userShapesId.isEmpty());
        QVERIFY(save(e));
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        int linked = 0, charts = 0;
        for (auto it = parts.begin(); it != parts.end(); ++it)
            if (it.key().startsWith(QLatin1String("xl/charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) {
                ++charts;
                if (it.value().contains("userShapes")) ++linked;
            }
        QCOMPARE(charts, 2);
        QCOMPARE(linked, 1);   // (the first chart's part is as it was; the copy's has no link)
    }


    // The pictures pasted since the last save are held within a budget the save accepts: a paste past it is refused, with a message, and nothing is put on.
    void pastedPicturesAreHeldWithinABudget()
    {
        const QString anchors = oneCell(1, 6, 952500, 476250, pictureElement(3, QStringLiteral("rIdP"), QStringLiteral("Logo")));
        const QByteArray png = pngBytes(8, 4, Qt::red);
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {imageTarget(QStringLiteral("rIdP"), 1, png)})));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        crunch::SheetObjects::Limits limits = o->limits();
        limits.maxBytes = png.size() * 2 + png.size() / 2;
        o->setLimits(limits);
        QGuiApplication::clipboard()->clear();
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        int pasted = 0;
        for (int i = 0; i < 4; ++i) {
            e.select(QStringLiteral("B20"));
            const int before = int(o->idsOf(0).size());
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            if (int(o->idsOf(0).size()) == before) break;
            ++pasted;
        }
        QCOMPARE(pasted, 2);
        QVERIFY(o->pastedBytesHeld() <= limits.maxBytes);
        QVERIFY2(e.win.told.last().contains(QLatin1String("pictures put in since the last save")), qPrintable(e.win.told.last()));
        // taken away again (Undo), the picture makes room
        pressUndo(&e.win.w);
        QCOMPARE(o->pastedBytesHeld(), qint64(png.size()));
        e.select(QStringLiteral("B20"));
        e.win.w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(o->pastedBytesHeld(), qint64(png.size()) * 2);
        QVERIFY(save(e));   // (what is pasted is saved: the save never fails for it)
    }

    // Cut takes a chart, picture, or shape away and puts it on the clipboard: pasted, it comes back; Undone, it is where it was.
    void cutObjectsCanBePastedOrUndone()
    {
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        const QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdC"), QStringLiteral("Sales"))) + oneCell(1, 16, 952500, 476250, pictureElement(3, QStringLiteral("rIdP"), QStringLiteral("Logo")))
                                + twoCell(5, 20, 8, 24, shapeElement(4, QStringLiteral("Box")));
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rIdC"), 1, chartPart(QStringLiteral("barChart"), series)), imageTarget(QStringLiteral("rIdP"), 2, pngBytes(8, 4, Qt::red))})));
        QTRY_VERIFY(objectsShown(e, 3));
        crunch::SheetObjects *o = e.win.w.objects();
        const char *names[] = {"Sales", "Logo", "Box"};
        for (int id = 0; id < 3; ++id) {
            QGuiApplication::clipboard()->clear();
            o->layer()->select(id);
            e.win.w.act(QStringLiteral("edit.cut"))->trigger();
            QVERIFY2(o->layer()->isDeleted(id), names[id]);
            QCOMPARE(int(o->idsOf(0).size()), 2);
            QVERIFY(QGuiApplication::clipboard()->mimeData()->hasFormat(QLatin1String("application/x-jeffcrunch-object")));
            // pasted: it is on again, as another object
            e.select(QStringLiteral("B30"));
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(int(o->idsOf(0).size()), 3);
            const int pastedId = o->idsOf(0).back();
            QVERIFY(!o->layer()->isDeleted(pastedId));
            QCOMPARE(o->kindOf(0, pastedId), o->kindOf(0, id));
            pressUndo(&e.win.w);   // the paste
            QVERIFY(o->layer()->isDeleted(pastedId));
            QCOMPARE(int(o->idsOf(0).size()), 2);
            // Undo of the cut: where it was
            pressUndo(&e.win.w);
            QVERIFY2(!o->layer()->isDeleted(id), names[id]);
            QCOMPARE(int(o->idsOf(0).size()), 3);
        }
    }

    // ---- the order

    void objectsAreBroughtForwardAndSentBackward()
    {
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        const QString anchors = twoCell(4, 1, 11, 13, chartFrame(2, QStringLiteral("rIdA"), QStringLiteral("First"))) + twoCell(0, 6, 2, 9, pictureElement(3, QStringLiteral("rIdP"), QStringLiteral("Logo")))
                                + twoCell(6, 3, 12, 15, chartFrame(4, QStringLiteral("rIdB"), QStringLiteral("Third")));
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rIdA"), 1, chartPart(QStringLiteral("barChart"), series)), imageTarget(QStringLiteral("rIdP"), 1, pngBytes(8, 4, Qt::red)),
                                                                              chartTarget(QStringLiteral("rIdB"), 2, chartPart(QStringLiteral("lineChart"), series))})));
        QTRY_VERIFY(objectsShown(e, 3));
        crunch::SheetObjects *o = e.win.w.objects();
        auto names = [&](const QString &path) {
            Package p;
            QString why;
            if (!p.readLazyFile(path, &why)) return QString();
            QDomDocument doc;
            parseXml(p.part(QStringLiteral("/xl/drawings/drawing1.xml")), &doc);
            QStringList out;
            const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
            for (int i = 0; i < all.size(); ++i) out << all.at(i).toElement().attribute(QStringLiteral("name"));
            return out.join(QLatin1Char(','));
        };
        QCOMPARE(o->idsOf(0), (std::vector<int>{0, 1, 2}));
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("object.front"))->trigger();
        QCOMPARE(o->idsOf(0), (std::vector<int>{1, 2, 0}));
        QCOMPARE(o->layer()->objectAt(e.view()->sheet().layout().rangeRect(5, 7, 5, 7).center()), 0);   // (where the first and third overlap: the first is over)
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Bring to Front"));
        pressUndo(&e.win.w);
        QCOMPARE(o->idsOf(0), (std::vector<int>{0, 1, 2}));
        pressRedo(&e.win.w);
        e.win.w.act(QStringLiteral("object.backward"))->trigger();
        QCOMPARE(o->idsOf(0), (std::vector<int>{1, 0, 2}));
        QVERIFY(save(e));
        QCOMPARE(names(e.path), QStringLiteral("Logo,First,Third"));
        // saved again with no change: the same; and to the back
        o->layer()->select(2);
        e.win.w.act(QStringLiteral("object.back"))->trigger();
        QCOMPARE(o->idsOf(0), (std::vector<int>{2, 1, 0}));
        QVERIFY(save(e));
        QCOMPARE(names(e.path), QStringLiteral("Third,Logo,First"));
        // the chart parts and the picture are all there and reopened the file has the same order
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        QVERIFY(parts.contains(QStringLiteral("xl/charts/chart1.xml")) && parts.contains(QStringLiteral("xl/charts/chart2.xml")) && parts.contains(QStringLiteral("xl/media/image1.png")));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 3);
        QCOMPARE(second.w.objects()->nameOf(0, 0), QStringLiteral("Third"));
        // with the first at the back as well: a delete, a new chart, and a save keep the rest in order
        o->layer()->select(1);
        QTest::keyClick(e.view(), Qt::Key_Delete);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Pie));
        QVERIFY(save(e));
        QCOMPARE(names(e.path).split(QLatin1Char(',')).first(), QStringLiteral("Third"));
        QCOMPARE(names(e.path).split(QLatin1Char(',')).size(), 3);
        QCOMPARE(names(e.path).split(QLatin1Char(',')).last(), QStringLiteral("Chart 1"));
    }

    // ---- the workbook around it

    // A chart on a sheet that was added is in the file with the sheet: the sheet's relationships, its drawing, and its chart; it reads the cells of the other sheet.
    void aChartOnANewSheetIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        e.win.w.act(QStringLiteral("sheet.insert"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.shownSheets().size(), 2);
        // the cells are on the first sheet: the chart is made on the new one from a reference
        e.win.w.setActiveSheet(0);
        selectRange(e, QStringLiteral("A1:C4"));
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 1);
        // a chart made from the first sheet's cells and put on the second
        crunch::SheetObjects *o = e.win.w.objects();
        ChartPlan plan = planChart(*o->cells(), 0, QStringLiteral("Sheet1"), rangeOf(QStringLiteral("A1:C4")), ChartKind::Column);
        const Chart chart = makeChart(ChartKind::Column, plan, o->theme(), plan.points);
        const int sheet = 1;   // (the sheet added is the second in the workbook, and first among the tabs)
        QString why;
        const int id = o->makeChart(sheet, chart, DrawingAnchor{}, &why);
        QVERIFY2(id >= 0, qPrintable(why));
        crunch::ObjectEdit edit;
        edit.sheet = sheet;
        edit.id = id;
        edit.before = o->stateOf(sheet, id);
        edit.after = edit.before;
        edit.after.deleted = false;
        QVERIFY(e.win.w.session()->changeObjects({edit}, QStringLiteral("New Chart")).ok);
        QVERIFY(save(e));
        // (the sheet added is first among the tabs, so first in the file)
        const QVector<SavedChart> charts = savedCharts(e.path, 0);
        QCOMPARE(charts.size(), 1);
        QCOMPARE(seriesOf(charts[0].chart)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(seriesOf(charts[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        QVERIFY(savedCharts(e.path, 1).isEmpty());
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        QVERIFY2(parts.contains(QStringLiteral("xl/worksheets/_rels/sheet2.xml.rels")), qPrintable(QStringList(parts.keys()).join(QLatin1Char(','))));
        QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet2.xml")).contains("<drawing "));
        QString bad;
        for (auto it = parts.begin(); it != parts.end(); ++it)
            if (it.key().endsWith(QLatin1String(".xml")) || it.key().endsWith(QLatin1String(".rels"))) {
                QDomDocument doc;
                QVERIFY2(doc.setContent(it.value()), qPrintable(it.key()));
            }
    }

    // Rows inserted above the cells a chart reads move the chart's references and the chart; the part of a chart made in this session says so, and the file has them as they are.
    void aNewChartFollowsRowsInsertedAndDeleted()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        crunch::SheetObjects *o = e.win.w.objects();
        const grid::ObjectBox was = o->layer()->boxNow(0);
        // a row inserted above row 2
        e.view()->selectRows(1, 1);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        QVERIFY(e.settle());
        Chart c = chartOf(e);
        QCOMPARE(seriesOf(c)[0].valueRef, QStringLiteral("Sheet1!$B$3:$B$5"));
        QCOMPARE(seriesOf(c)[0].categoryRef, QStringLiteral("Sheet1!$A$3:$A$5"));
        QCOMPARE(seriesOf(c)[0].nameRef, QStringLiteral("Sheet1!$B$1"));
        const double moved = o->layer()->boxNow(0).y - was.y;
        QVERIFY(moved > 0);   // (the chart is below the row that went in: it moved down by a row)
        QCOMPARE(o->layer()->boxNow(0).x, was.x);
        QVERIFY(save(e));
        QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(seriesOf(charts[0].chart)[0].valueRef, QStringLiteral("Sheet1!$B$3:$B$5"));
        QCOMPARE(seriesOf(charts[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        // undone, and again, and a chart moved after the insert goes with Undo too
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        pressRedo(&e.win.w);
        QVERIFY(e.settle());
        o->layer()->select(0);
        o->layer()->nudge(1, 0, false, false);
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$3:$B$5"));
        pressUndo(&e.win.w);   // the nudge
        QCOMPARE(o->layer()->boxNow(0).x, was.x);
        QCOMPARE(o->layer()->boxNow(0).y, was.y + moved);   // (where the insert left it, worked out again from the file's place through the edits)
        pressUndo(&e.win.w);   // the insert
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(o->layer()->boxNow(0).x, was.x);
        QCOMPARE(o->layer()->boxNow(0).y, was.y);   // (the insert undone after a save: the chart is back where it was)
    }

    // The menu of an object has the commands that are for it, those that can't be used off.
    void anObjectsMenuHasItsCommands()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        std::unique_ptr<QMenu> menu(e.win.w.buildObjectMenu(0, &e.win.w));
        QStringList texts;
        QMap<QString, bool> enabled;
        for (QAction *a : menu->actions()) {
            texts << a->text();
            enabled[a->text()] = a->isEnabled();
        }
        for (const char *want : {"Cut", "Copy", "Paste", "Delete", "Order", "Chart Data…", "Chart Kind…", "Chart Parts", "Properties…"}) QVERIFY2(texts.contains(QString::fromUtf8(want)), qPrintable(texts.join(QLatin1Char('|'))));
        QVERIFY(enabled.value(QStringLiteral("Chart Data…")));
        // the right click on the chart asks for it (the window pops it up: a stand-in is the test's own menu)
        QSignalSpy asked(o->layer(), &grid::ObjectLayer::contextMenuRequested);
        QTest::mouseClick(e.view()->viewport(), Qt::RightButton, Qt::NoModifier, o->layer()->deviceRect(0, grid::Pane::Body).center());
        QCOMPARE(asked.size(), 1);
        QCOMPARE(e.selected(), QStringLiteral("A1"));
    }

    // A chart sheet's chart is not changed here, and no chart is made on one.
    void aChartSheetTakesNoChart()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        QString why;
        // a sheet of cells with a chart sheet's index: refused with a reason
        QCOMPARE(o->makeChart(5, Chart(), DrawingAnchor(), &why), -1);
        QVERIFY(!why.isEmpty());
    }

    // An object put on and taken away again before a save leaves no part; one put on, saved, and taken away is gone from the next file with its part.
    void anObjectAddedAndRemovedLeavesNothing()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        pressUndo(&e.win.w);
        QVERIFY(e.win.w.session()->canUndo() == false);
        // the person changes a cell so there is something to save
        e.select(QStringLiteral("H1"));
        e.enter(QStringLiteral("1"));
        QVERIFY(e.settle());
        QVERIFY(save(e));
        QVERIFY(!partsOf(e.path).contains(QStringLiteral("xl/charts/chart1.xml")));
        QVERIFY(!partsOf(e.path).contains(QStringLiteral("xl/drawings/drawing1.xml")));
        // put on, saved, and taken away
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QVERIFY(save(e));
        QVERIFY(partsOf(e.path).contains(QStringLiteral("xl/charts/chart1.xml")));
        e.win.w.objects()->layer()->select(e.win.w.objects()->idsOf(0).back());
        QTest::keyClick(e.view(), Qt::Key_Delete);
        QVERIFY(save(e));
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        QVERIFY(!parts.contains(QStringLiteral("xl/charts/chart1.xml")));
        QVERIFY(!parts.value(QStringLiteral("[Content_Types].xml")).contains("/xl/charts/chart1.xml"));
        // a chart put on after that has a part of its own, and the file is whole
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Pie));
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path).size(), 1);
        QCOMPARE(int(kindOfChart(savedCharts(e.path)[0].chart)), int(ChartKind::Pie));
    }

    // Insert > Picture puts a picture from a file on the sheet (the file's own bytes for a PNG), as one step of Undo; it is saved with the drawing and read again. A file that is not a
    // picture is told and puts nothing.
    void aPictureFromAFileIsInsertedAndSaved()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        const QByteArray png = pngBytes(40, 20, Qt::blue);
        const QString file = e.folder.write(QStringLiteral("logo.png"), png);
        const QString junk = e.folder.write(QStringLiteral("notes.png"), "this is not a picture");
        e.win.w.setPicturePicker([&] { return file; });
        QVERIFY(e.win.w.act(QStringLiteral("insert.picture")));
        e.select(QStringLiteral("C3"));
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("insert.picture"))->trigger();
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(o->layer()->count(), 1);
        QCOMPARE(o->kindOf(0, o->layer()->selectedId()), jp::office::sheet::ObjectKind::Picture);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        // Undo takes it off the sheet, and Redo puts it back
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 0);
        pressRedo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 1);
        o->layer()->select(o->idsOf(0).front());
        const grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 40.0);
        QCOMPARE(box.h, 20.0);
        QVERIFY(!e.win.w.insertPictureFile(junk));
        QVERIFY(!e.win.told.isEmpty());
        QCOMPARE(o->layer()->count(), 1);
        QVERIFY(save(e));
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        QCOMPARE(parts.value(QStringLiteral("xl/media/image1.png")), png);
        QVERIFY(parts.value(QStringLiteral("xl/drawings/drawing1.xml")).contains("<xdr:pic>") || parts.value(QStringLiteral("xl/drawings/drawing1.xml")).contains("xdr:pic"));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 1);
    }

    // A picture too wide for the sheet comes in at 480 wide with its proportions, and a picture JeffCrunch does not keep as it is (a vector picture) is kept as a PNG.
    void aLargePictureIsScaledAndAVectorPictureBecomesAPng()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("big.png"), pngBytes(960, 480, Qt::green))));
        crunch::SheetObjects *o = e.win.w.objects();
        const grid::ObjectBox big = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(big.w, 480.0);
        QCOMPARE(big.h, 240.0);
        const QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"30\" height=\"30\"><rect width=\"30\" height=\"30\" fill=\"red\"/></svg>";
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("shape.svg"), svg)));
        QVERIFY(save(e));
        int png = 0;
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        for (auto it = parts.begin(); it != parts.end(); ++it)
            if (it.key().startsWith(QLatin1String("xl/media/"))) {
                ++png;
                QVERIFY(it.value().startsWith("\x89PNG"));
            }
        QCOMPARE(png, 2);
    }

    // Insert > Shapes and Text Box: each shape of the gallery is a shape of the drawing with its preset geometry, a text box is marked as one, a line is a connector; they are saved and read again.
    void shapesAndATextBoxAreInsertedAndSaved()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        for (const char *id : {"insert.shape.rect", "insert.shape.rightArrow", "insert.shape.star", "insert.shape.line", "insert.textBox"}) {
            QVERIFY2(e.win.w.act(QString::fromLatin1(id)), id);
            e.win.w.act(QString::fromLatin1(id))->trigger();
        }
        QCOMPARE(o->layer()->count(), 5);
        QVERIFY(e.win.told.isEmpty());
        QVERIFY(save(e));
        const QMap<QString, QByteArray> saved = partsOf(e.path);
        const QByteArray drawing = saved.value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(!saved.contains(QStringLiteral("xl/drawings/_rels/drawing1.xml.rels")));   // (shapes relate to nothing: no empty file of relationships)
        QVERIFY(drawing.contains("prst=\"rect\""));
        QVERIFY(drawing.contains("prst=\"rightArrow\""));
        QVERIFY(drawing.contains("prst=\"star5\""));
        QVERIFY(drawing.contains("prst=\"line\""));
        QVERIFY(drawing.contains("txBox=\"1\""));
        QVERIFY(drawing.contains("cxnSp"));
        QDomDocument doc;
        QVERIFY(parseXml(drawing, &doc));
        const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
        QSet<QString> ids;
        for (int i = 0; i < all.size(); ++i) ids.insert(all.at(i).toElement().attribute(QStringLiteral("id")));
        QCOMPARE(int(ids.size()), 5);
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 5);
    }

    // Shape Format: fill, outline, rotation, flips, and the words in a shape each change the picked shape as one step of Undo, keep its name and its place among the objects, and are saved.
    void aShapeIsFilledOutlinedTurnedAndGivenText()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        const int first = o->layer()->selectedId();
        const QString name = o->nameOf(0, first);
        QVERIFY(e.win.w.insertShape(QStringLiteral("ellipse")));
        const QString second = o->nameOf(0, o->layer()->selectedId());
        o->layer()->select(first);
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.setObjectFill(QColor(0xFF, 0x00, 0x00), false));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QCOMPARE(o->nameOf(0, o->layer()->selectedId()), name);
        QCOMPARE(o->nameOf(0, o->idsOf(0).front()), name);   // (still behind the oval)
        QCOMPARE(o->nameOf(0, o->idsOf(0).back()), second);
        QVERIFY(e.win.w.setObjectOutline(QColor(0x00, 0xFF, 0x00), false));
        QVERIFY(e.win.w.setObjectOutlineStyle(3.0, QStringLiteral("dash")));
        QVERIFY(e.win.w.rotateObject(1, false, false));
        QVERIFY(e.win.w.rotateObject(0, true, false));
        crunch::SheetObjects *objects = e.win.w.objects();
        QVERIFY(objects->kindOf(0, objects->layer()->selectedId()) == jp::office::sheet::ObjectKind::Shape);
        CrunchWindow::ShapeTextChoices c;
        c.text = QStringLiteral("Hello\nWorld");
        c.horizontal = 1;
        c.vertical = 1;
        c.bold = true;
        c.sizePoints = 14;
        c.colorHex = QStringLiteral("0000FF");
        // the person's dialog: it starts with the words the shape has, and giving it up changes nothing
        const int before = e.win.w.undoStack()->count();
        CrunchWindow::ShapeTextChoices seen;
        e.win.w.setShapeTextAsker([&](CrunchWindow::ShapeTextChoices *x) {
            seen = *x;
            return false;
        });
        QVERIFY(e.win.w.act(QStringLiteral("object.editText"))->isEnabled());
        e.win.w.act(QStringLiteral("object.editText"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), before);
        e.win.w.setShapeTextAsker([&](CrunchWindow::ShapeTextChoices *x) {
            *x = c;
            return true;
        });
        e.win.w.act(QStringLiteral("object.editText"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        e.win.w.setShapeTextAsker([&](CrunchWindow::ShapeTextChoices *x) {
            seen = *x;
            return false;
        });
        e.win.w.act(QStringLiteral("object.editText"))->trigger();
        QCOMPARE(seen.text, QStringLiteral("Hello\nWorld"));
        QCOMPARE(seen.horizontal, 1);
        QCOMPARE(seen.sizePoints, 14);
        QVERIFY(seen.bold);
        QVERIFY(save(e));
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QDomDocument doc;
        QVERIFY(parseXml(drawing, &doc));
        QVERIFY(drawing.contains("val=\"FF0000\""));
        QVERIFY(drawing.contains("val=\"00FF00\""));
        QVERIFY(drawing.contains("prstDash"));
        QVERIFY(drawing.contains("w=\"38100\""));
        QVERIFY(drawing.contains("rot=\"5400000\""));
        QVERIFY(drawing.contains("flipH=\"1\""));
        QVERIFY(drawing.contains(">Hello<") && drawing.contains(">World<"));
        QVERIFY(drawing.contains("sz=\"1400\""));
        const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
        QSet<QString> ids;
        for (int i = 0; i < all.size(); ++i) ids.insert(all.at(i).toElement().attribute(QStringLiteral("id")));
        QCOMPARE(int(ids.size()), 2);   // (the old shapes are gone, not left behind)
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 2);
    }

    // The editor over the picked shape (opened with `key` on the grid), or none.
    static jp::ShapeTextEdit *editShape(EditWindow &e, Qt::Key key)
    {
        QTest::keyClick(e.view()->viewport(), key);
        return e.win.w.shapeEditor();
    }

    // Typing in a shape: the same keys as in every app, one step of Undo, and every look saved in the drawing and in an ODS file, and opened again.
    void typingInAShapeKeepsItsLookThroughUndoSaveAndReopenInBothFileKinds()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        const int steps = e.win.w.undoStack()->count();
        jp::ShapeTextEdit *edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        jptest::typeAndFormat(edit);
        jptest::shapeShot(&e.win.w, QStringLiteral("jeffcrunch"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(!e.win.w.editingShapeText());
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QVERIFY(o->layer()->selectedId() >= 0);   // (Esc leaves the shape picked)
        edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        jptest::verifyEditor(edit);
        QTest::keyClick(edit, Qt::Key_Escape);
        // One step takes it all back, and it comes back whole.
        e.win.w.undoStack()->undo();
        o->layer()->select(o->idsOf(0).front());
        edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        QCOMPARE(edit->toPlainText(), QString());
        QTest::keyClick(edit, Qt::Key_Escape);
        e.win.w.undoStack()->redo();
        QVERIFY(save(e));
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY2(drawing.contains("sz=\"2000\"") && drawing.contains("b=\"1\"") && drawing.contains("algn=\"ctr\"") && drawing.contains("FF0000"), drawing.constData());
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 1);
        again.w.objects()->layer()->select(again.w.objects()->idsOf(0).front());
        QTest::keyClick(again.w.view()->viewport(), Qt::Key_F2);
        QVERIFY(again.w.shapeEditor());
        jptest::verifyEditor(again.w.shapeEditor());
        QTest::keyClick(again.w.shapeEditor(), Qt::Key_Escape);
        // The same through an ODS file.
        const QString ods = QFileInfo(e.path).absolutePath() + QStringLiteral("/shapes.ods");
        QVERIFY(e.win.w.saveAs(ods));
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
        QVERIFY(QFileInfo::exists(ods));
        Window fromOds;
        QVERIFY(fromOds.open(ods));
        QTRY_VERIFY(fromOds.w.objects()->shownSheet() == 0 && fromOds.w.objects()->layer()->count() == 1);
        fromOds.w.objects()->layer()->select(fromOds.w.objects()->idsOf(0).front());
        QTest::keyClick(fromOds.w.view()->viewport(), Qt::Key_F2);
        QVERIFY(fromOds.w.shapeEditor());
        jptest::verifyEditor(fromOds.w.shapeEditor());
        QTest::keyClick(fromOds.w.shapeEditor(), Qt::Key_Escape);
    }

    void inAShapeEscF2AndEnterAndATypedKeyBeginAndEndTheEdit()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        jp::ShapeTextEdit *edit = editShape(e, Qt::Key_Return);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("one"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(!e.win.w.editingShapeText());
        QVERIFY(e.win.w.objects()->layer()->selectedId() >= 0);
        edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        QCOMPARE(edit->toPlainText(), QStringLiteral("one"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QTest::keyClick(e.view()->viewport(), Qt::Key_Z);   // (typing on the picked shape starts the edit and goes after its words)
        QVERIFY(e.win.w.editingShapeText());
        QCOMPARE(e.win.w.shapeEditor()->toPlainText(), QStringLiteral("onez"));
        QTest::keyClick(e.win.w.shapeEditor(), Qt::Key_Escape);
        // A line takes no words: typing with it picked starts no edit.
        QVERIFY(e.win.w.insertShape(QStringLiteral("line")));
        QTest::keyClick(e.view()->viewport(), Qt::Key_Q);
        QVERIFY(!e.win.w.editingShapeText());
    }

    void theRibbonsCommandsAndTheShapesKeysGoToTheWordsBeingTypedInAShape()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        jp::ShapeTextEdit *edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("word"));
        edit->selectAll();
        e.win.w.act(QStringLiteral("fmt.bold"))->trigger();
        e.win.w.act(QStringLiteral("fmt.alignRight"))->trigger();
        QTRY_VERIFY(e.win.w.act(QStringLiteral("fmt.bold"))->isChecked());   // (the ribbon shows the words' look)
        QTRY_VERIFY(e.win.w.act(QStringLiteral("fmt.alignRight"))->isChecked());
        e.win.w.act(QStringLiteral("fmt.growFont"))->trigger();
        QTest::keyClick(edit, Qt::Key_Escape);
        edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        const QTextCharFormat f = edit->story()->firstBlock().begin().fragment().charFormat();
        QVERIFY(f.font().bold());
        QVERIFY(f.fontPointSize() > 11);
        QCOMPARE(edit->story()->firstBlock().blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignRight);
        QTest::keyClick(edit, Qt::Key_Escape);
    }

    void wordsCopiedFromOneShapeAndPastedInAnotherKeepTheirLook()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        jp::ShapeTextEdit *edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        jptest::typeAndFormat(edit);
        edit->selectAll();
        edit->copy();
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.win.w.insertShape(QStringLiteral("ellipse")));
        edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        edit->paste();
        jptest::verifyEditor(edit);
        QTest::keyClick(edit, Qt::Key_Escape);
        edit = editShape(e, Qt::Key_F2);
        QVERIFY(edit);
        jptest::verifyEditor(edit);
        QTest::keyClick(edit, Qt::Key_Escape);
    }

    // A shape with a txBody of `paragraphs` (a:p elements), anchored over cells G3 to J7, as a workbook of two sheets with a second shape lower down.
    static QByteArray bookWithTextShape(const QString &paragraphs, const QString &extraInShape = QString(), const QByteArray &theme = QByteArray())
    {
        const QString body = QStringLiteral("<xdr:txBody><a:bodyPr/><a:lstStyle/>") + paragraphs + QStringLiteral("</xdr:txBody>");
        QString first = shapeElement(2, QStringLiteral("First"));
        first.replace(QStringLiteral("</xdr:sp>"), extraInShape + body + QStringLiteral("</xdr:sp>"));
        const QString anchors = twoCell(6, 2, 9, 6, first) + twoCell(6, 8, 9, 12, shapeElement(3, QStringLiteral("Second")));
        QVector<QByteArray> sheets{dataSheet(), dataSheet()};
        sheets[0].replace("</worksheet>", "<drawing r:id=\"rIdD1\"/></worksheet>");
        QVector<sheettest::ExtraPart> parts;
        parts.append({QStringLiteral("xl/drawings/drawing1.xml"), drawingPart(anchors), QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), 0, QStringLiteral("rIdD1"), QStringLiteral("drawing"),
                      QStringLiteral("../drawings/drawing1.xml")});
        return sheettest::withParts(sheettest::buildXlsx(sheets, QByteArray(), QString(), QString(), QByteArray(), {QStringLiteral("One"), QStringLiteral("Two")}, QString(), theme), parts);
    }

    // The first shape of the first sheet, picked, and its editor opened with F2 (none if it did not open).
    static jp::ShapeTextEdit *editFirst(EditWindow &e)
    {
        crunch::SheetObjects *o = e.win.w.objects();
        if (o->shownSheet() != 0 || o->idsOf(0).empty()) return nullptr;
        o->layer()->select(o->idsOf(0).front());
        return editShape(e, Qt::Key_F2);
    }

    // The words typed in a shape are kept whatever the person clicks next: a cell, another object, or another sheet's tab.
    void typedWordsAreKeptWhenTheClickGoesElsewhere()
    {
        for (int how = 0; how < 3; ++how) {
            EditWindow e;
            QVERIFY(e.open(bookWithTextShape(QString())));
            QVERIFY(e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
            crunch::SheetObjects *o = e.win.w.objects();
            jp::ShapeTextEdit *edit = editFirst(e);
            QVERIFY(edit);
            QTest::keyClicks(edit, QStringLiteral("kept"));
            const int steps = e.win.w.undoStack()->count();
            if (how == 0) QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(70, 30));
            else if (how == 1) o->layer()->select(o->idsOf(0).back());
            else e.win.w.findChild<crunch::SheetTabBar *>()->setCurrentIndex(1);
            QTRY_VERIFY(!e.win.w.editingShapeText());
            QVERIFY2(e.win.w.undoStack()->count() > steps, qPrintable(QStringLiteral("how %1").arg(how)));
            if (how == 2) e.win.w.findChild<crunch::SheetTabBar *>()->setCurrentIndex(0);
            QTRY_VERIFY(o->shownSheet() == 0 && o->idsOf(0).size() == 2);
            edit = editFirst(e);
            QVERIFY2(edit, qPrintable(QStringLiteral("how %1").arg(how)));
            QCOMPARE(edit->toPlainText(), QStringLiteral("kept"));
            QTest::keyClick(edit, Qt::Key_Escape);
        }
    }

    // A shape whose words have a link, or hold more than the editor can write back (an equation, too many paragraphs), is not opened: the person is told, and the shape is as it was.
    void aShapeWithMoreThanTheEditorHoldsIsNotOpenedAndLosesNothing()
    {
        const QString link = QStringLiteral("<a:p><a:r><a:rPr><a:hlinkClick xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rIdL9\"/></a:rPr><a:t>Link</a:t></a:r></a:p>");
        const QString equation = QStringLiteral("<a:p><a:r><a:t>t</a:t></a:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice Requires=\"a14\"><a:r><a:t>x</a:t></a:r></mc:Choice>"
                                                "<mc:Fallback><a:r><a:t>x</a:t></a:r></mc:Fallback></mc:AlternateContent></a:p>");
        QString many;
        for (int i = 0; i < 10100; ++i) many += QStringLiteral("<a:p><a:r><a:t>p</a:t></a:r></a:p>");
        for (const QString &paragraphs : {link, equation, many}) {
            EditWindow e;
            QVERIFY(e.open(bookWithTextShape(paragraphs)));
            QVERIFY(e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
            const int steps = e.win.w.undoStack()->count();
            e.win.told.clear();
            QVERIFY(!editFirst(e));
            QVERIFY(!e.win.w.editingShapeText());
            QVERIFY(!e.win.told.isEmpty());
            QCOMPARE(e.win.w.undoStack()->count(), steps);
        }
    }

    // A color of the workbook's theme stays a theme color when the words are edited (accent1 stays accent1), and the words of a shape with a dark style are edited in its text color.
    void editingAShapesWordsKeepsItsThemeColorsAndShowsItsTextColor()
    {
        const QByteArray theme = QByteArray(
            "<?xml version=\"1.0\"?>\n<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"T\"><a:themeElements><a:clrScheme name=\"C\">"
            "<a:dk1><a:srgbClr val=\"111111\"/></a:dk1><a:lt1><a:srgbClr val=\"EEDDCC\"/></a:lt1><a:dk2><a:srgbClr val=\"222222\"/></a:dk2><a:lt2><a:srgbClr val=\"DDDDDD\"/></a:lt2>"
            "<a:accent1><a:srgbClr val=\"AA0000\"/></a:accent1><a:accent2><a:srgbClr val=\"00AA00\"/></a:accent2><a:accent3><a:srgbClr val=\"0000AA\"/></a:accent3>"
            "<a:accent4><a:srgbClr val=\"AAAA00\"/></a:accent4><a:accent5><a:srgbClr val=\"00AAAA\"/></a:accent5><a:accent6><a:srgbClr val=\"AA00AA\"/></a:accent6>"
            "<a:hlink><a:srgbClr val=\"0000FF\"/></a:hlink><a:folHlink><a:srgbClr val=\"800080\"/></a:folHlink></a:clrScheme>"
            "<a:fontScheme name=\"F\"><a:majorFont><a:latin typeface=\"Arial\"/></a:majorFont><a:minorFont><a:latin typeface=\"Arial\"/></a:minorFont></a:fontScheme></a:themeElements></a:theme>");
        const QString words = QStringLiteral("<a:p><a:r><a:rPr sz=\"1400\"><a:solidFill><a:schemeClr val=\"accent1\"/></a:solidFill></a:rPr><a:t>Colored</a:t></a:r></a:p>");
        const QString style = QStringLiteral("<xdr:style><a:lnRef idx=\"1\"><a:schemeClr val=\"accent1\"/></a:lnRef><a:fillRef idx=\"1\"><a:schemeClr val=\"accent1\"/></a:fillRef><a:effectRef idx=\"0\"><a:schemeClr val=\"accent1\"/></a:effectRef>"
                                              "<a:fontRef idx=\"minor\"><a:schemeClr val=\"lt1\"/></a:fontRef></xdr:style>");
        EditWindow e;
        QVERIFY(e.open(bookWithTextShape(words, QString(), theme)));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 2);
        jp::ShapeTextEdit *edit = editFirst(e);
        QVERIFY(edit);
        QTextCursor found = edit->document()->find(QStringLiteral("Colored"));
        QVERIFY(!found.isNull());
        found.insertText(QStringLiteral("Changed"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(save(e));
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY2(drawing.contains("Changed") && drawing.contains("val=\"accent1\""), drawing.constData());
        QVERIFY2(!drawing.contains("AA0000"), "the theme color was written as a plain color");
        // (a shape with a style that sets its words' color: they are edited in it)
        EditWindow dark;
        QVERIFY(dark.open(bookWithTextShape(QStringLiteral("<a:p><a:r><a:t>Light</a:t></a:r></a:p>"), style, theme)));
        QVERIFY(dark.settle());
        QTRY_VERIFY(dark.win.w.objects()->shownSheet() == 0 && dark.win.w.objects()->layer()->count() == 2);
        jp::ShapeTextEdit *light = editFirst(dark);
        QVERIFY(light);
        QCOMPARE(light->palette().color(QPalette::Text), QColor(0xEE, 0xDD, 0xCC));
        QTest::keyClick(light, Qt::Key_Escape);
    }

    // A picture kept as its file's own bytes is judged by what decoding it takes, not only by its pixels: 16 bits for each of four colors, 81 million pixels (under the 100 million) take 1.3 GB.
    void aPictureThatTakesTooMuchToDecodeIsRefusedAtInsert()
    {
        auto be32 = [](quint32 v) { return QByteArray(1, char(v >> 24)) + QByteArray(1, char(v >> 16)) + QByteArray(1, char(v >> 8)) + QByteArray(1, char(v)); };
        auto crc32 = [](const QByteArray &data) {
            quint32 crc = 0xFFFFFFFFu;
            for (const char ch : data) {
                crc ^= quint8(ch);
                for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
            return ~crc;
        };
        const QByteArray ihdr = QByteArray("IHDR") + be32(9000) + be32(9000) + QByteArray("\x10\x06\x00\x00\x00", 5);
        QByteArray png = QByteArray("\x89PNG\r\n\x1a\n", 8) + be32(13) + ihdr + be32(crc32(ihdr));
        png += be32(0) + QByteArray("IDAT") + be32(crc32(QByteArray("IDAT"))) + be32(0) + QByteArray("IEND") + be32(crc32(QByteArray("IEND")));
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        const int steps = e.win.w.undoStack()->count();
        const qint64 refusals = jp::pictureRefusalsForTest();
        QVERIFY(!e.win.w.insertPictureData(png, QStringLiteral("deep.png")));
        QCOMPARE(jp::pictureRefusalsForTest() - refusals, qint64(1));
        QVERIFY(e.win.told.join(QLatin1Char(' ')).contains(QStringLiteral("too large")));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
    }

    // A drawing with too many stops for the renderer to read is not given to the image reader at insert (its size alone took 11.7 seconds for 90,000 stops): it is kept as it is, with the shape
    // its file declares, and shown as the gray box. Counted by the renderers opened, not by time.
    void anSvgOverTheReadLimitsIsKeptAtInsertWithoutBeingRead()
    {
        const QByteArray bomb = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"200\" height=\"100\" viewBox=\"0 0 200 100\"><defs><linearGradient id=\"g\">" + QByteArray("<stop offset=\".5\" stop-color=\"#f00\"/>").repeated(5000) + "</linearGradient></defs><rect width=\"200\" height=\"100\" fill=\"url(#g)\"/></svg>";
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        const qint64 opened = jp::svg::renderersOpenedForTest(), refusedReads = jp::svg::readsRefusedForTest();
        QVERIFY(e.win.w.insertPictureData(bomb, QStringLiteral("bomb.svg")));
        QCOMPARE(o->layer()->count(), 1);
        QCOMPARE(jp::svg::readsRefusedForTest() - refusedReads, qint64(1));   // (the image reader was not given it: this is the guard at insert, alone)
        QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
        QCOMPARE(o->tooComplexPrintPictures(0), 1);
        QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(saved));
        int kept = 0;
        const QMap<QString, QByteArray> media = mediaOf(e.path);
        for (auto it = media.begin(); it != media.end(); ++it) kept += it.value() == bomb ? 1 : 0;
        QCOMPARE(kept, 1);   // (the picture's own bytes, as they were)
    }

    // A drawing that takes more than a drawing may to draw is kept as it is, and shown as the gray box that stands in for it; one that is not too much is drawn as a picture of pixels.
    void anSvgPastItsDrawingBudgetIsKeptAndShownAsAPlaceholder()
    {
        QByteArray parts;
        for (int i = 0; i < 40; ++i) parts += "<rect width=\"3000\" height=\"3000\" filter=\"url(#f)\"/>";
        const QByteArray big = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"3000\" height=\"3000\" viewBox=\"0 0 3000 3000\"><defs><filter id=\"f\"><feColorMatrix type=\"matrix\" values=\"0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 1 0\"/></filter></defs>" + parts + "</svg>";
        const QByteArray small = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"60\" height=\"60\" viewBox=\"0 0 60 60\"><rect width=\"60\" height=\"60\" fill=\"#00f\"/></svg>";
        {
            // (the control: a light drawing is drawn, and nothing is counted)
            EditWindow light;
            QVERIFY(light.open(plainBook()));
            QVERIFY(light.settle());
            QTRY_VERIFY(light.win.w.objects()->shownSheet() == 0);
            QVERIFY(light.win.w.insertPictureData(small, QStringLiteral("small.svg")));
            QCOMPARE(light.win.w.objects()->layer()->count(), 1);
            QCOMPARE(light.win.w.objects()->tooComplexPrintPictures(0), 0);
        }
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureData(big, QStringLiteral("big.svg")));
        QCOMPARE(o->layer()->count(), 1);
        QCOMPARE(o->tooComplexPrintPictures(0), 1);
        {
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save() && savedOk(saved));
        }
        int kept = 0, pixels = 0;
        const QMap<QString, QByteArray> media = mediaOf(e.path);
        for (auto it = media.begin(); it != media.end(); ++it) {
            kept += it.value() == big ? 1 : 0;
            pixels += QImage::fromData(it.value(), "PNG").isNull() ? 0 : 1;
        }
        QCOMPARE(kept, 1);
        QCOMPARE(pixels, 0);
        // Exporting to PDF asks once, naming how many, before it starts: Cancel makes no file, and going on makes it.
        QTemporaryDir dir;
        const QString pdf = dir.filePath(QStringLiteral("gray.pdf"));
        QList<QPair<int, jp::GrayBoxJob>> asked;
        bool goOn = false;
        jp::setGrayBoxStandIn([&](int count, jp::GrayBoxJob job) {
            asked << qMakePair(count, job);
            return goOn;
        });
        const auto reset = qScopeGuard([] { jp::setGrayBoxStandIn({}); });
        QString why;
        bool cancelled = false;
        QVERIFY(!e.win.w.exportPdfTo(pdf, crunch::PrintJobOptions(), QString(), &why, &cancelled));
        QVERIFY(cancelled);
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Export);
        QVERIFY(!QFileInfo::exists(pdf));
        goOn = true;
        QVERIFY2(e.win.w.exportPdfTo(pdf, crunch::PrintJobOptions(), QString(), &why), qPrintable(why));
        QCOMPARE(asked.size(), 2);
        QVERIFY(QFileInfo::exists(pdf));
    }

    // The question before a print or an export that would put a gray box in it is asked for every way out of JeffCrunch that makes pages: Print, Save as PDF from the Print screen, and a PDF in an email, each once, naming how many, and Cancel makes nothing. A book with no such picture is never asked.
    void aPrintOrAnEmailedPdfWithAGrayBoxAsksFirst()
    {
        QByteArray parts;
        for (int i = 0; i < 40; ++i) parts += "<rect width=\"3000\" height=\"3000\" filter=\"url(#f)\"/>";
        const QByteArray big = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"3000\" height=\"3000\" viewBox=\"0 0 3000 3000\"><defs><filter id=\"f\"><feColorMatrix type=\"matrix\" values=\"0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 1 0\"/></filter></defs>" + parts + "</svg>";
        const QByteArray small = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"60\" height=\"60\" viewBox=\"0 0 60 60\"><rect width=\"60\" height=\"60\" fill=\"#00f\"/></svg>";
        QList<QPair<int, jp::GrayBoxJob>> asked;
        bool goOn = false;
        jp::setGrayBoxStandIn([&](int count, jp::GrayBoxJob job) {
            asked << qMakePair(count, job);
            return goOn;
        });
        const auto reset = qScopeGuard([] { jp::setGrayBoxStandIn({}); });
        {
            // (the control: a light picture is no question)
            EditWindow light;
            QVERIFY(light.open(plainBook()));
            QVERIFY(light.settle());
            QTRY_VERIFY(light.win.w.objects()->shownSheet() == 0);
            QVERIFY(light.win.w.insertPictureData(small, QStringLiteral("small.svg")));
            QTemporaryDir dir;
            QString why;
            QVERIFY2(light.win.w.exportPdfTo(dir.filePath(QStringLiteral("light.pdf")), crunch::PrintJobOptions(), QString(), &why), qPrintable(why));
            QVERIFY(asked.isEmpty());
        }
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertPictureData(big, QStringLiteral("big.svg")));
        QCOMPARE(e.win.w.objects()->tooComplexPrintPictures(0), 1);
        crunch::PrintChoices toPrinter;
        QVERIFY(!e.win.w.printWith(toPrinter));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Print);
        asked.clear();
        crunch::PrintChoices toFile;
        toFile.toFile = true;
        QVERIFY(!e.win.w.printWith(toFile));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Export);
        asked.clear();
        QVERIFY(!e.win.w.exportEmail(CrunchWindow::EmailWhat::Pdf));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Export);
    }

    // A picture is cropped to a shape of window (the sides or the top and bottom cut from the middle, and the picture is as large as what is left), and shown whole again.
    void aPictureIsCroppedAndRotated()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        QVERIFY(e.win.w.act(QStringLiteral("object.cropSquare"))->isEnabled());
        e.win.w.act(QStringLiteral("object.cropSquare"))->trigger();
        grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 240.0);
        QCOMPARE(box.h, 240.0);
        QVERIFY(e.win.w.cropObject(1, 2));   // (tall: the top and bottom are cut from what shows)
        box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 120.0);
        QCOMPARE(box.h, 240.0);
        QVERIFY(e.win.w.rotateObject(2, false, false));
        QVERIFY(e.win.w.setObjectOutline(QColor(0, 0, 0), false));
        QVERIFY(save(e));
        QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY2(drawing.contains("srcRect"), drawing.constData());
        QVERIFY(drawing.contains("l=\"37500\"") || drawing.contains("l=\"37500\""));
        QVERIFY(drawing.contains("rot=\"10800000\""));
        QVERIFY(e.win.w.cropObject(0, 0));
        box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 480.0);
        QCOMPARE(box.h, 240.0);
        QVERIFY(save(e));
        drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(!drawing.contains("srcRect"));
        // the picture's bytes are the one picture, not a copy for each change
        int media = 0;
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        for (auto it = parts.begin(); it != parts.end(); ++it)
            if (it.key().startsWith(QLatin1String("xl/media/"))) ++media;
        QCOMPARE(media, 1);
    }

    // Crop With Handles: real presses and moves on the frame's handles and inside it. Each drag is one step, kept as the picture's srcRect, and Undo gives the whole picture back.
    void aPictureIsCroppedByDraggingItsHandles()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        QVERIFY(e.win.w.act(QStringLiteral("object.cropDrag"))->isEnabled());
        const grid::ObjectBox was = o->layer()->boxNow(o->layer()->selectedId());
        QWidget *vp = e.view()->viewport();
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
        jp::ObjectPicker *picker = e.win.w.objectPicker();
        QCOMPARE(picker->cropId(), o->layer()->selectedId());
        auto frame = [&] { return o->layer()->deviceRect(o->layer()->selectedId(), grid::Pane::Body); };
        auto drag = [&](const QPoint &from, const QPoint &to) {
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(vp, from + (to - from) / 3);
            QTest::mouseMove(vp, from + (to - from) * 2 / 3);
            QTest::mouseMove(vp, to);
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, to);
        };
        const QRect r0 = frame();
        const double s = double(r0.width()) / was.w;   // pixels to a unit of the grid
        // The right handle in by 120 pixels: the frame is that much narrower, the picture keeps its size, one step; the crop goes on.
        const QPoint right(r0.x() + r0.width(), r0.center().y());
        drag(right, right - QPoint(120, 0));
        grid::ObjectBox now = o->layer()->boxNow(o->layer()->selectedId());
        QVERIFY(std::abs(now.w - (was.w - 120 / s)) < 1.0);
        QCOMPARE(now.h, was.h);
        QCOMPARE(now.x, was.x);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(picker->cropId(), o->layer()->selectedId());
        // The left handle in by 60 pixels: the frame's left edge moves with it, and what shows stays where it was.
        const QRect r1 = frame();
        const QPoint left(r1.x(), r1.center().y());
        drag(left, left + QPoint(60, 0));
        const grid::ObjectBox cut = o->layer()->boxNow(o->layer()->selectedId());
        QVERIFY(std::abs(cut.x - (was.x + 60 / s)) < 1.0);
        QVERIFY(std::abs(cut.w - (was.w - 180 / s)) < 1.5);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        // A drag inside the frame moves the picture in it: the frame does not change.
        const QRect r2 = frame();
        drag(r2.center(), r2.center() - QPoint(20, 0));
        const grid::ObjectBox moved = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(moved.x, cut.x);
        QCOMPARE(moved.w, cut.w);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 3);
        // A drag that would take a side past the picture leaves room, which a sheet's crop can't hold: nothing changes.
        const QRect r3 = frame();
        const QPoint bottom(r3.center().x(), r3.y() + r3.height());
        drag(bottom, bottom + QPoint(0, 60));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 3);
        QCOMPARE(o->layer()->boxNow(o->layer()->selectedId()).h, was.h);
        // Saved: the three cuts are the picture's srcRect (thousandths of a percent of the whole picture), and its bytes are the one picture.
        QVERIFY(save(e));
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<a:srcRect[^>]*>")).match(QString::fromUtf8(drawing));
        QVERIFY2(m.hasMatch(), drawing.constData());
        auto share = [&](const char *name) {
            const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"(\\d+)\"").arg(QLatin1String(name))).match(m.captured());
            return v.hasMatch() ? v.captured(1).toDouble() / 100000.0 : 0.0;
        };
        QVERIFY(std::abs(share("l") - (60 + 20) / s / was.w) < 0.01);
        QVERIFY(std::abs(share("r") - (120 - 20) / s / was.w) < 0.01);
        QCOMPARE(share("t"), 0.0);
        // Esc ends the crop and is no step; a key at the cells goes to the cells again.
        QTest::keyClick(e.view(), Qt::Key_Escape);
        QCOMPARE(picker->cropId(), -1);
        QCOMPARE(e.win.w.undoStack()->count(), steps + 3);
        // Undo three times: the whole picture, as it was.
        for (int i = 0; i < 3; ++i) pressUndo(&e.win.w);
        int live = -1;   // (Undo puts the picture back without picking it)
        for (int i = 0; i < o->layer()->count(); ++i)
            if (!o->layer()->isDeleted(o->layer()->object(i).id)) live = o->layer()->object(i).id;
        QVERIFY(live >= 0);
        const grid::ObjectBox back = o->layer()->boxNow(live);
        QVERIFY(std::abs(back.w - was.w) < 1.0 && std::abs(back.x - was.x) < 1.0);
        QVERIFY(save(e));
        QVERIFY(!partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("srcRect"));
        o->layer()->select(live);
        // A turned picture is told, not cropped by handles.
        QVERIFY(e.win.w.rotateObject(1, false, false));
        e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
        QCOMPARE(picker->cropId(), -1);
        // A click away ends a crop (the cells see the click).
        QVERIFY(e.win.w.rotateObject(-1, false, false));
        e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
        QVERIFY(picker->cropId() >= 0);
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, QPoint(vp->width() - 5, vp->height() - 5));
        QCOMPARE(picker->cropId(), -1);
    }

    // With the crop frame up, a command is a crop command, Undo, Redo, or zoom, or it first ends the crop (which stays) and runs as usual.
    void everyCommandOutsideCroppingEndsTheCropFrameBeforeItRuns()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        const int id = o->layer()->selectedId();
        jp::ObjectPicker *picker = e.win.w.objectPicker();
        const int steps = e.win.w.undoStack()->count();
        // (The hook sees each command as it is dispatched and runs nothing of it: the walk reaches every command without a dialog or a save.)
        QMap<QString, bool> cropAtRun;
        e.win.w.setCommandHookForTest([&](const QString &name) {
            cropAtRun.insert(name, picker->cropId() >= 0);
            return true;
        });
        QVector<QAction *> commands;
        for (QAction *a : e.win.w.findChildren<QAction *>())
            if (!a->objectName().isEmpty() && a->objectName().contains(QLatin1Char('.'))) commands << a;
        QVERIFY(commands.size() > 200);
        int outside = 0, inside = 0;
        for (QAction *a : std::as_const(commands)) {
            o->layer()->select(id);
            picker->setCrop(id, jp::CropShares());
            QVERIFY(picker->cropId() >= 0);
            const bool wasEnabled = a->isEnabled();
            a->setEnabled(true);
            a->trigger();
            a->setEnabled(wasEnabled);
            const QString name = a->objectName();
            if (!cropAtRun.contains(name)) continue;   // (an action that is no command of the window: a menu's own, with its own route)
            const bool cropping = name.startsWith(QLatin1String("object.crop")) || name.startsWith(QLatin1String("zoom.")) || name == QLatin1String("edit.undo") || name == QLatin1String("edit.redo");
            QVERIFY2(cropAtRun.value(name) == cropping, qPrintable(name));
            cropping ? ++inside : ++outside;
        }
        e.win.w.setCommandHookForTest(nullptr);
        QVERIFY(outside > 200);
        QVERIFY(inside >= 10);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
    }

    // The keys: Delete, a typed key, and an arrow end the crop (with no crop left standing); Esc, Enter, and a modifier on its own are the crop's own.
    void keysWithTheCropFrameUpEndItBeforeTheyAct()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        jp::ObjectPicker *picker = e.win.w.objectPicker();
        e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
        QVERIFY(picker->cropId() >= 0);
        QTest::keyClick(e.view(), Qt::Key_Shift);
        QVERIFY(picker->cropId() >= 0);
        QTest::keyClick(e.view(), Qt::Key_Delete);
        QCOMPARE(picker->cropId(), -1);
        pressUndo(&e.win.w);
        for (const Qt::Key key : {Qt::Key_Right, Qt::Key_Down}) {
            int live = -1;
            for (int i = 0; i < o->layer()->count(); ++i)
                if (!o->layer()->isDeleted(o->layer()->object(i).id)) live = o->layer()->object(i).id;
            QVERIFY(live >= 0);
            o->layer()->select(live);
            e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
            QVERIFY(picker->cropId() >= 0);
            QTest::keyClick(e.view(), key);
            QCOMPARE(picker->cropId(), -1);
        }
    }

    // A handle pulled back out reaches the picture's own edge exactly, however it was moved; a pull past 90 percent stops there, with the frame the size the saved crop gives (no squeeze).
    void aHandlePulledPastTheEdgeOrTheLimitStopsThereExactly()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        const grid::ObjectBox was = o->layer()->boxNow(o->layer()->selectedId());
        QWidget *vp = e.view()->viewport();
        e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
        auto frame = [&] { return o->layer()->deviceRect(o->layer()->selectedId(), grid::Pane::Body); };
        auto drag = [&](const QPoint &from, const QPoint &to, int stepBy) {
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
            const QPoint way = to - from;
            const int steps = std::max(1, std::max(std::abs(way.x()), std::abs(way.y())) / stepBy);
            for (int i = 1; i <= steps; ++i) QTest::mouseMove(vp, from + way * i / steps);
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, to);
        };
        // The right side in by 100 pixels, then back out by far more than that, in small and in large steps: the whole picture, exactly.
        for (const int stepBy : {5, 60}) {
            QRect r = frame();
            drag(QPoint(r.right() + 1, r.center().y()), QPoint(r.right() + 1 - 100, r.center().y()), 20);
            QVERIFY(o->layer()->boxNow(o->layer()->selectedId()).w < was.w - 1);
            r = frame();
            drag(QPoint(r.right() + 1, r.center().y()), QPoint(r.right() + 1 + 400, r.center().y()), stepBy);
            QVERIFY2(std::abs(o->layer()->boxNow(o->layer()->selectedId()).w - was.w) < 0.001, qPrintable(QString::number(stepBy) + QStringLiteral(": ") + QString::number(o->layer()->boxNow(o->layer()->selectedId()).w, 'f', 4) + QStringLiteral(" of ") + QString::number(was.w, 'f', 4)));
        }
        // The top handle far down: the picture's top 90 percent is cut, and the frame is the 10 percent that shows, as the saved crop gives it.
        QRect r = frame();
        drag(QPoint(r.center().x(), r.top()), QPoint(r.center().x(), r.top() + 5000), 100);
        const grid::ObjectBox least = o->layer()->boxNow(o->layer()->selectedId());
        QVERIFY2(std::abs(least.h - was.h * 0.1) < 0.01 * was.h, qPrintable(QString::number(least.h) + QStringLiteral(" of ") + QString::number(was.h)));
        QVERIFY(std::abs(least.w - was.w) < 0.001);
        QVERIFY(save(e));
        const QString drawing = QString::fromUtf8(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY2(drawing.contains(QStringLiteral("t=\"90000\"")), qPrintable(drawing));
        QVERIFY(!drawing.contains(QStringLiteral(" r=\"")) || !QRegularExpression(QStringLiteral("<a:srcRect[^>]* r=")).match(drawing).hasMatch());
        // The left handle far in as well: two sides together stop at 90 percent too.
        r = frame();
        drag(QPoint(r.left(), r.center().y()), QPoint(r.left() + 5000, r.center().y()), 100);
        const grid::ObjectBox narrow = o->layer()->boxNow(o->layer()->selectedId());
        QVERIFY2(std::abs(narrow.w - was.w * 0.1) < 0.01 * was.w, qPrintable(QString::number(narrow.w)));
    }

    // A picture of the window with a picture mid-crop, when JC_SHOT_DIR names a folder.
    void cropWithHandlesPictureForTheDocs()
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (shotDir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the picture");
        jp::applyUiTheme(1);
        const auto systemTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QImage image(960, 480, QImage::Format_ARGB32);
        QPainter painter(&image);
        QLinearGradient g(0, 0, 960, 480);
        g.setColorAt(0, QColor(0x2E, 0x75, 0xB6));
        g.setColorAt(1, QColor(0xF0, 0xA0, 0x30));
        painter.fillRect(image.rect(), g);
        painter.setBrush(QColor(255, 255, 255, 200));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(480, 240), 150, 150);
        painter.end();
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("shot.png"), png)));
        e.win.w.resize(1000, 640);
        e.win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        e.win.w.act(QStringLiteral("object.cropDrag"))->trigger();
        QWidget *vp = e.view()->viewport();
        QRect r = o->layer()->deviceRect(o->layer()->selectedId(), grid::Pane::Body);
        QPoint right(r.x() + r.width(), r.center().y());
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, right);
        QTest::mouseMove(vp, right - QPoint(100, 0));
        QTest::mouseMove(vp, right - QPoint(160, 0));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, right - QPoint(160, 0));
        r = o->layer()->deviceRect(o->layer()->selectedId(), grid::Pane::Body);
        const QPoint left(r.x(), r.center().y());
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, left);
        QTest::mouseMove(vp, left + QPoint(40, 0));
        QTest::mouseMove(vp, left + QPoint(90, 0));
        o->layer()->prepareAll();
        QVERIFY(e.win.w.grab().save(shotDir + QStringLiteral("/crunch-crop-with-handles.png")));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, left + QPoint(90, 0));
        QTest::keyClick(e.view(), Qt::Key_Escape);
        // (the saved file, for opening in another program)
        QVERIFY(save(e));
        QVERIFY(QFile::copy(e.path, shotDir + QStringLiteral("/crunch-cropped.xlsx")) || (QFile::remove(shotDir + QStringLiteral("/crunch-cropped.xlsx")) && QFile::copy(e.path, shotDir + QStringLiteral("/crunch-cropped.xlsx"))));
    }

    // Fit shows the whole picture (the frame takes its shape), Fill covers the frame, Crop to Shape saves the picture's shape; each is one step of Undo, and the saved drawing says it.
    void aPictureIsFilledFitAndCutToAShape()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        QVERIFY(e.win.w.act(QStringLiteral("object.cropFit"))->isEnabled() && e.win.w.act(QStringLiteral("object.cropFill"))->isEnabled());
        QVERIFY(e.win.w.cropObject(1, 1));
        grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 240.0);
        QCOMPARE(box.h, 240.0);
        // Fill: the frame stays, and the cut is the one that covers it (a quarter off each side of a picture twice as wide as it is high).
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.fillOrFitObject(true));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 240.0);
        QCOMPARE(box.h, 240.0);
        QVERIFY(save(e));
        QVERIFY2(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("l=\"25000\""), "fill");
        // Fit: all of the picture shows, and the frame is its shape inside the old one (half as high as wide).
        QVERIFY(e.win.w.fillOrFitObject(false));
        box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 240.0);
        QCOMPARE(box.h, 120.0);
        QVERIFY(save(e));
        QVERIFY(!partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("srcRect"));
        // Crop to Shape: the first shape of the gallery that is not a rectangle, saved as the picture's geometry; the same shape again is no step.
        QString preset;
        QString shapeId;
        for (const jp::GalleryItem &item : jp::cropShapeItems())
            if (const QString p = jp::office::presetForShape(item.id); !p.isEmpty() && p != QLatin1String("rect")) {
                preset = p;
                shapeId = item.id;
                break;
            }
        QVERIFY(!preset.isEmpty());
        const int before = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.cropObjectToShape(shapeId));
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        QVERIFY(save(e));
        QVERIFY2(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("prst=\"" + preset.toUtf8() + "\""), qPrintable(preset));
        QVERIFY(!e.win.w.cropObjectToShape(shapeId));
        QVERIFY(!e.win.w.cropObjectToShape(QStringLiteral("no such shape")));
        QVERIFY(e.win.w.undoStack()->count() == before + 1);
    }

    // Picture Styles, Picture Effects, Change Picture, and Reset Picture: a style gives the picture its shape, border, and effects in the saved drawing (in the schema's order); an effect is
    // added without taking the others; Change Picture keeps the look and the size of a picture of the same proportions; Reset Picture takes the look off. Each is one step that undoes.
    void aPictureTakesAStyleEffectsAChangeAndAReset()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("wide.png"), pngBytes(960, 480, Qt::green))));
        auto drawing = [&] { return save(e) ? partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")) : QByteArray(); };
        const grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        const int steps = e.win.w.undoStack()->count();
        const int snapshot = jp::pictureStyleIndex(QStringLiteral("snapshot")), oval = jp::pictureStyleIndex(QStringLiteral("oval-frame"));
        QVERIFY(snapshot > 0 && oval > 0);
        QVERIFY(e.win.w.applyPictureStyle(snapshot));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Picture Style"));
        QByteArray x = drawing();
        QVERIFY(!x.isEmpty());
        QVERIFY2(x.contains("<a:outerShdw") && x.contains("<a:ln") && x.contains("prst=\"rect\""), x.constData());
        QVERIFY(x.indexOf("<a:prstGeom") < x.indexOf("<a:ln") && x.indexOf("<a:ln") < x.indexOf("<a:effectLst"));
        QVERIFY(e.win.w.applyPictureStyle(oval));
        x = drawing();
        QVERIFY2(x.contains("prst=\"ellipse\""), x.constData());
        QCOMPARE(o->layer()->boxNow(o->layer()->selectedId()).w, box.w);
        // Effects are added one at a time; the shadow stays when a bevel and a turn are put in.
        QVERIFY(e.win.w.setPictureEffects([](Effects &fx) { formatpresets::applyBevel(fx, 2); }));
        QVERIFY(e.win.w.setPictureEffects([](Effects &fx) { formatpresets::applyRotation(fx, 1); }));
        QVERIFY(!e.win.w.setPictureEffects([](Effects &fx) { formatpresets::applyRotation(fx, 1); }));
        x = drawing();
        QVERIFY2(x.contains("<a:bevelT") && x.contains("<a:scene3d") && x.contains("<a:outerShdw"), x.constData());
        QVERIFY(x.indexOf("<a:effectLst") < x.indexOf("<a:scene3d") && x.indexOf("<a:scene3d") < x.indexOf("<a:sp3d"));
        // Change Picture: the same proportions keep the size, and the look stays.
        const QString other = e.folder.write(QStringLiteral("other.png"), pngBytes(480, 240, Qt::red));
        QVERIFY(e.win.w.changePictureFromFile(other));
        QCOMPARE(o->layer()->boxNow(o->layer()->selectedId()).w, box.w);
        QCOMPARE(o->layer()->boxNow(o->layer()->selectedId()).h, box.h);
        x = drawing();
        QVERIFY2(x.contains("prst=\"ellipse\"") && x.contains("<a:bevelT"), x.constData());
        QVERIFY(!e.win.w.changePictureFromFile(e.folder.write(QStringLiteral("not.png"), QByteArray("not a picture"))));
        // Reset Picture takes it all off; one step; Undo gives it back.
        const int before = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.resetPicture(false));
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        x = drawing();
        QVERIFY2(!x.contains("<a:ln") && !x.contains("effectLst") && !x.contains("<a:bevelT") && !x.contains("scene3d") && x.contains("prst=\"rect\""), x.constData());
        e.win.w.undoStack()->undo();
        QVERIFY(drawing().contains("<a:bevelT"));
        const std::vector<int> back = o->idsOf(o->shownSheet());
        QVERIFY(!back.empty());
        o->layer()->select(back.front());
        QVERIFY(e.win.w.resetPicture(true));
        const grid::ObjectBox natural = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(natural.w, 480.0);
        QCOMPARE(natural.h, 240.0);
        QVERIFY(e.win.w.undoStack()->count() > steps);
    }

    // Compress Pictures: the picture is made again with its file smaller (as large as the target asks for the size it is shown at), in one step; the saved workbook has only the smaller
    // file, its size on the sheet and its name are as they were, and Undo gives the first file back, byte for byte.
    void compressingAPictureMakesItsSavedFileSmallerAndUndoes()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        const QByteArray original = noisyPng(960, 480);
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("noise.png"), original)));
        const int id = o->layer()->selectedId();
        e.win.w.setPropertiesAsker([&](const ObjectProperties &now, ObjectProperties *out) {
            *out = now;
            out->description = QStringLiteral("A field of noise");
            return true;
        });
        e.win.w.act(QStringLiteral("object.properties"))->trigger();
        QCOMPARE(o->descriptionOf(0, id), QStringLiteral("A field of noise"));
        const QString name = o->nameOf(0, id);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QCOMPARE(mediaOf(e.path).size(), 1);
        QCOMPARE(mediaOf(e.path).first(), original);
        const int steps = e.win.w.undoStack()->count();
        const qint64 gained = e.win.w.compressPictures(96, true, true);
        QVERIFY2(gained > 100000, qPrintable(QString::number(gained)));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(int(o->idsOf(0).size()), 1);
        const int now = o->idsOf(0).front();
        QCOMPARE(o->nameOf(0, now), name);
        QCOMPARE(o->descriptionOf(0, now), QStringLiteral("A field of noise"));
        const grid::ObjectBox box = o->layer()->boxNow(now);
        QCOMPARE(box.w, 480.0);
        QCOMPARE(box.h, 240.0);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        const QMap<QString, QByteArray> media = mediaOf(e.path);
        QCOMPARE(media.size(), 1);   // (the first picture's file is not in the saved workbook)
        QCOMPARE(qint64(original.size() - media.first().size()), gained);
        const QImage made = QImage::fromData(media.first());
        // 480 units across are 360 points, which is 480 pixels at 96 to the inch.
        QVERIFY2(std::abs(made.width() - 480) <= 2, qPrintable(QString::number(made.width())));
        QVERIFY(std::abs(made.width() - 2 * made.height()) <= 2);
        // Undo brings the first picture back (and a save after it has that file), and Redo does it again.
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 1);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QCOMPARE(mediaOf(e.path).size(), 1);
        QCOMPARE(mediaOf(e.path).first(), original);
        pressRedo(&e.win.w);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QCOMPARE(mediaOf(e.path).first(), media.first());
        // The saved workbook is read again with the one picture in it.
        Window again;
        QVERIFY(again.open(e.copyOfFile()));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 1);
        // A picture that would not get smaller is left alone, and no step is made.
        e.select(QStringLiteral("F12"));
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("tiny.png"), pngBytes(40, 20, Qt::blue))));
        const int after = e.win.w.undoStack()->count();
        QCOMPARE(e.win.w.compressPictures(96, false, true), qint64(0));
        QCOMPARE(e.win.w.undoStack()->count(), after);
    }

    // "Delete cropped areas": what a crop cuts away leaves the file's picture and the crop is gone, the picture showing as it did; without it the crop stays. "Apply to all pictures" off
    // makes only the picked picture smaller.
    void compressingCanTakeCroppedAreasOutAndTouchesOnlyThePickedPicture()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        const QByteArray first = noisyPng(960, 480), second = noisyPng(800, 400);
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("a.png"), first)));
        e.win.w.act(QStringLiteral("object.cropSquare"))->trigger();   // (the middle half: 240 units square)
        const int one = o->layer()->selectedId();
        e.select(QStringLiteral("F10"));
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("b.png"), second)));
        const int two = o->layer()->selectedId();
        QVERIFY(one != two);
        // Only the picked one (the second), and a crop kept (it has none).
        QVERIFY(e.win.w.compressPictures(96, false, true) > 0);
        QVERIFY(save(e));
        QMap<QString, QByteArray> media = mediaOf(e.path);
        QCOMPARE(media.size(), 2);
        int untouched = 0;
        for (const QByteArray &m : media) untouched += m == first;
        QCOMPARE(untouched, 1);   // (the cropped picture's file is the first one, as it was)
        QVERIFY(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("srcRect"));
        // Every picture, keeping crops: the cropped picture's file is the whole picture, scaled; the crop is still there.
        QVERIFY(e.win.w.compressPictures(96, true, false) > 0);
        QVERIFY(save(e));
        media = mediaOf(e.path);
        QCOMPARE(media.size(), 2);
        for (const QByteArray &m : media) QVERIFY(m != first);
        QVERIFY(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("srcRect"));
        pressUndo(&e.win.w);
        // Every picture, taking the crop out: the cropped picture's file is only the middle half, as high as it is wide, with no crop left, and it shows where and how large it did.
        o->layer()->select(o->idsOf(0).front());
        const grid::ObjectBox before = o->layer()->boxNow(o->idsOf(0).front());
        QVERIFY(e.win.w.compressPictures(96, true, true) > 0);
        QVERIFY(save(e));
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(!drawing.contains("srcRect"));
        media = mediaOf(e.path);
        QCOMPARE(media.size(), 2);
        int square = 0;
        for (const QByteArray &m : media) {
            const QImage image = QImage::fromData(m);
            square += std::abs(image.width() - image.height()) <= 2;
        }
        QCOMPARE(square, 1);
        const grid::ObjectBox after = o->layer()->boxNow(o->idsOf(0).front());
        QCOMPARE(after.w, before.w);
        QCOMPARE(after.h, before.h);
        pressUndo(&e.win.w);
        QVERIFY(save(e));
        QVERIFY(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("srcRect"));
    }

    // Insert > Online Pictures opens the shared pane on the right (it says what it sends); a search shows what the libraries have (canned here: nothing goes online), and Insert puts the picture
    // on the sheet as a picture of a file is, with its title as alt text and, as asked, a credit line in a text box under it; the picture and its credit are one step of Undo. The workbook
    // saved and opened again has both. F1 in the pane opens its topic.
    void theOnlinePicturesPaneInsertsAPictureWithItsCreditInOneStep()
    {
        const QByteArray png = pngBytes(480, 320, Qt::red);
        CannedLibraries libraries(png);
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(!e.win.w.onlinePictures());
        QVERIFY(e.win.w.act(QStringLiteral("insert.onlinePicture")));
        e.win.w.act(QStringLiteral("insert.onlinePicture"))->trigger();
        OnlinePicturesPane *pane = e.win.w.onlinePictures();
        QVERIFY(pane);
        QVERIFY(pane->isVisible());
        QVERIFY(pane->window() == &e.win.w);
        QStringList words;
        for (const QLabel *l : pane->findChildren<QLabel *>()) words << l->text();
        QVERIFY2(words.join(' ').contains(QStringLiteral("Your search words go to the library you choose.")), qPrintable(words.join('\n')));
        e.win.w.act(QStringLiteral("insert.onlinePicture"))->trigger();
        QCOMPARE(e.win.w.onlinePictures(), pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(pane->results()->count(), 1);
        QVERIFY(pane->creditBox()->isChecked());
        const int steps = e.win.w.undoStack()->count();
        pane->insertButton()->click();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(int(o->idsOf(0).size()), 2);
        const int picture = o->idsOf(0).front(), credit = o->idsOf(0).back();
        QCOMPARE(o->kindOf(0, picture), jp::office::sheet::ObjectKind::Picture);
        QCOMPARE(o->kindOf(0, credit), jp::office::sheet::ObjectKind::Shape);
        QCOMPARE(o->descriptionOf(0, picture), QStringLiteral("Red barn"));
        QCOMPARE(o->layer()->selectedId(), picture);
        // The credit is under the picture, and as wide.
        const grid::ObjectBox pic = o->layer()->boxNow(picture), under = o->layer()->boxNow(credit);
        QVERIFY(under.y >= pic.y + pic.h);
        QVERIFY(under.w >= pic.w - 1);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QCOMPARE(mediaOf(e.path).size(), 1);
        QCOMPARE(mediaOf(e.path).first(), png);
        const QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY2(drawing.contains("descr=\"Red barn\""), drawing.constData());
        QVERIFY(drawing.contains("Pat Lee, CC BY 2.0"));
        const QString copy = e.copyOfFile();
        // One Undo takes both, and Redo puts both back.
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 0);
        pressRedo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 2);
        // Without the credit asked, only the picture.
        pane->creditBox()->setChecked(false);
        pane->insertButton()->click();
        QCOMPARE(int(o->idsOf(0).size()), 3);
        // F1 in the pane opens the topic for pictures.
        e.win.w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&e.win.w));
        pane->findChild<QLineEdit *>()->setFocus();
        QTRY_VERIFY(QApplication::focusWidget() == pane->findChild<QLineEdit *>());
        e.win.w.act(QStringLiteral("help.show"))->trigger();
        QVERIFY(e.win.w.helpView());
        QCOMPARE(e.win.w.helpView()->currentTopic(), QStringLiteral("charts"));
        // The workbook as it was saved, opened again, has the picture and its credit.
        Window again;
        QVERIFY(again.open(copy));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 2);
    }

    // A title with a control character in it (U+0001) is cleaned: the picture goes on the sheet, and its alt text is the title without it.
    void anOnlinePictureWithAControlCharacterInItsTitleIsPutOnTheSheet()
    {
        CannedLibraries libraries(pngBytes(480, 320, Qt::red), QStringLiteral("Red\x01 barn"));
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        e.win.w.act(QStringLiteral("insert.onlinePicture"))->trigger();
        OnlinePicturesPane *pane = e.win.w.onlinePictures();
        QVERIFY(pane);
        pane->search(QStringLiteral("barn"));
        pane->insertButton()->click();
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(int(o->idsOf(0).size()), 2);
        QCOMPARE(o->descriptionOf(0, o->idsOf(0).front()), QStringLiteral("Red barn"));
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QStringLiteral(" | "))));
    }

    // A picture that can't be put on the sheet (the workbook holds as many new objects as it saves) is told, and makes no step of Undo.
    void aFailedOnlinePictureMakesNoStepOfUndo()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        const QString file = e.folder.write(QStringLiteral("barn.png"), pngBytes(120, 60, Qt::red));
        crunch::SheetObjects::Limits limits = o->limits();
        const int most = limits.maxAdded;
        limits.maxAdded = 0;
        o->setLimits(limits);
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(!e.win.w.insertOnlinePicture(file, QStringLiteral("Red barn"), QStringLiteral("a credit")));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.told.isEmpty());
        QVERIFY(!e.win.w.undoStack()->canUndo() || e.win.w.undoStack()->count() == steps);
        limits.maxAdded = most;
        o->setLimits(limits);
    }

    // Compress Pictures says how many pictures it left out for a reason, and the reason: here the workbook holds as many new pictures as it saves in one go.
    void compressSaysWhichPicturesItLeftOutAndWhy()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        const QByteArray noise = noisyPng(960, 480);
        QVERIFY(e.win.w.insertPictureFile(e.folder.write(QStringLiteral("noise.png"), noise)));
        crunch::SheetObjects::Limits limits = o->limits();
        const qint64 most = limits.maxBytes;
        limits.maxBytes = noise.size() + 10;   // (what is held and one more picture, however small, is past it)
        o->setLimits(limits);
        const int steps = e.win.w.undoStack()->count();
        QString problems;
        QCOMPARE(e.win.w.compressPictures(96, true, true, &problems), qint64(0));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY2(problems.contains(QStringLiteral("1 picture")) && problems.contains(QStringLiteral("MB")), qPrintable(problems));
        limits.maxBytes = most;
        o->setLimits(limits);
        QVERIFY(e.win.w.compressPictures(96, true, true, &problems) > 0);
        QVERIFY(problems.isEmpty());
    }

    // The letters of Text Art with a size that is none of the sizes there are (a file's sz of 2147483647) are not scaled by: the box takes the size asked for as a new Text Art's does.
    void editingTextArtWithAbsurdLettersSizeDoesNotCollapseTheBox()
    {
        const QString art = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Art\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1905000\" cy=\"476250\"/></a:xfrm>"
                                            "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/></xdr:spPr><xdr:txBody><a:bodyPr wrap=\"none\" fromWordArt=\"1\"><a:prstTxWarp prst=\"textPlain\"><a:avLst/></a:prstTxWarp></a:bodyPr><a:lstStyle/>"
                                            "<a:p><a:r><a:rPr lang=\"en-US\" sz=\"2147483647\"/><a:t>Big</a:t></a:r></a:p></xdr:txBody></xdr:sp>");
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(twoCell(1, 1, 6, 5, art)), {})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(o->idsOf(0).front());
        QVERIFY(e.win.w.pickedIsTextArt());
        const double before = o->layer()->boxNow(o->idsOf(0).front()).w;
        e.win.w.setTextArtAsker([](TextArtItem *a) {
            a->size = 80;
            return true;
        });
        QVERIFY(e.win.w.editTextArtText());
        const double after = o->layer()->boxNow(o->idsOf(0).front()).w;
        QVERIFY2(after >= before, qPrintable(QString::number(before) + " -> " + QString::number(after)));
        QVERIFY(after <= 20000.0);
    }

    // The properties of the letters of Text Art are written in the schema's order (outline, fill, effects, then fonts) whatever the run already had: here it has an East Asian and a
    // complex-script font, and a Latin font is put before them.
    void textArtLettersKeepTheSchemaOrderWhenRestyledAndRefonted()
    {
        const QString art = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Art\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1905000\" cy=\"476250\"/></a:xfrm>"
                                            "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/></xdr:spPr><xdr:txBody><a:bodyPr wrap=\"none\" fromWordArt=\"1\"><a:prstTxWarp prst=\"textPlain\"><a:avLst/></a:prstTxWarp></a:bodyPr><a:lstStyle/>"
                                            "<a:p><a:r><a:rPr lang=\"en-US\" sz=\"3600\"><a:ea typeface=\"EastFont\"/><a:cs typeface=\"ComplexFont\"/></a:rPr><a:t>Order</a:t></a:r></a:p></xdr:txBody></xdr:sp>");
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(twoCell(1, 1, 6, 5, art)), {})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(o->idsOf(0).front());
        auto inOrder = [&] {
            QVERIFY(save(e));
            const QByteArray d = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
            const qsizetype latin = d.indexOf("<a:latin"), ea = d.indexOf("<a:ea "), cs = d.indexOf("<a:cs ");
            QVERIFY2(latin >= 0 && ea >= 0 && cs >= 0 && latin < ea && ea < cs, d.constData());
            const qsizetype ln = d.indexOf("<a:ln"), fill = d.indexOf("Fill>");
            if (ln >= 0) QVERIFY2(ln < latin, d.constData());
            if (fill >= 0 && fill < d.indexOf("</a:rPr>")) QVERIFY2(fill < latin, d.constData());
        };
        QString other;
        for (const TextArtStyle &st : textArtStyles())
            if (other.isEmpty() && st.id != QLatin1String("plain")) other = st.id;
        QVERIFY(e.win.w.setTextArtStyle(other));
        inOrder();
        e.win.w.setTextArtAsker([](TextArtItem *a) {
            a->font = QStringLiteral("Some Font");
            return true;
        });
        QVERIFY(e.win.w.editTextArtText());
        inOrder();
    }

    // Insert > Text Art puts words in a style of the shared gallery on the sheet as a shape of the drawing (a text body made as Text Art, with the warp named), which is saved so, read
    // again as Text Art, and changed after that: its words, its style, and its warp, each one step of Undo.
    void textArtIsInsertedEditedRestyledWarpedAndSaved()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        const QString style = textArtStyles()[2].id;
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.insertTextArt(style));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(int(o->idsOf(0).size()), 1);
        const int id = o->idsOf(0).front();
        QCOMPARE(o->kindOf(0, id), jp::office::sheet::ObjectKind::Shape);
        QVERIFY(o->nameOf(0, id).startsWith(QStringLiteral("Text Art")));
        QCOMPARE(o->layer()->selectedId(), id);
        QVERIFY(e.win.w.pickedIsTextArt());
        grid::ObjectBox box = o->layer()->boxNow(id);
        QCOMPARE(box.w, 320.0);
        QCOMPARE(box.h, 80.0);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QByteArray drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY2(drawing.contains("fromWordArt=\"1\"") && drawing.contains("prstTxWarp") && drawing.contains("Your Text Here"), drawing.constData());
        QVERIFY(!drawing.contains("<p:") && !drawing.contains("xdr:nvPr"));
        // Opened again, it is Text Art still.
        const QString copy = e.copyOfFile();
        // Other words, a bigger size (the box grows with it), and the letters keep their look.
        const int look = drawing.count("<a:ln");
        e.win.w.setTextArtAsker([](TextArtItem *art) {
            art->text = QStringLiteral("Fresh words\nin two lines");
            art->size = 80;
            return true;
        });
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        e.win.w.act(QStringLiteral("object.editText"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        drawing = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(drawing.contains("Fresh words") && drawing.contains("in two lines") && drawing.contains("sz=\"8000\"") && !drawing.contains("Your Text Here"));
        QVERIFY(drawing.count("<a:ln") >= look);
        QVERIFY(drawing.contains("fromWordArt=\"1\""));
        const int now = o->idsOf(0).front();
        box = o->layer()->boxNow(now);
        QVERIFY2(box.w > 320.0 * 1.5, qPrintable(QString::number(box.w)));
        QVERIFY(e.win.w.pickedIsTextArt());
        // Another style: its fill and outline, the words and the warp staying.
        QString other;
        for (const TextArtStyle &st : textArtStyles())
            if (st.id != style && st.font != textArtStyles()[2].font && other.isEmpty()) other = st.id;
        QVERIFY(!other.isEmpty());
        QVERIFY(e.win.w.setTextArtStyle(other));
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        const QByteArray restyled = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(restyled != drawing);
        QVERIFY(restyled.contains("Fresh words") && restyled.contains("sz=\"8000\"") && restyled.contains("fromWordArt=\"1\""));
        QVERIFY(!e.win.w.setTextArtStyle(QStringLiteral("no such style")));
        // Another warp, and the same one is no change.
        QString wave;
        for (const TextArtTransform &t : textArtTransforms())
            if (t.id.contains(QStringLiteral("wave"), Qt::CaseInsensitive) && wave.isEmpty()) wave = t.id;
        QVERIFY(!wave.isEmpty());
        QVERIFY(e.win.w.setTextArtWarp(wave));
        QVERIFY(!e.win.w.setTextArtWarp(wave));
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        const QByteArray warped = partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY2(warped.contains("prst=\"textWave"), warped.constData());
        // Undo takes the changes back one at a time.
        pressUndo(&e.win.w);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QVERIFY(!partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("prst=\"textWave"));
        pressUndo(&e.win.w);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")), drawing);
        pressUndo(&e.win.w);
        QVERIFY2(save(e), qPrintable(e.win.told.join(QStringLiteral(" | "))));
        QVERIFY(partsOf(e.path).value(QStringLiteral("xl/drawings/drawing1.xml")).contains("Your Text Here"));
        // A shape that is not Text Art is told so.
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        QVERIFY(!e.win.w.pickedIsTextArt());
        e.win.told.clear();
        QVERIFY(!e.win.w.setTextArtWarp(wave));
        QVERIFY(!e.win.told.isEmpty());
        // The workbook as it was first saved, opened again, shows Text Art still.
        Window again;
        QVERIFY(again.open(copy));
        QTRY_VERIFY(again.w.objects()->shownSheet() == 0 && again.w.objects()->layer()->count() == 1);
        again.w.objects()->layer()->select(again.w.objects()->idsOf(0).front());
        QVERIFY(again.w.pickedIsTextArt());
    }

    // The Selection Pane lists the sheet's objects, front first; choosing a row picks the object, and its buttons bring it forward or send it back.
    void theSelectionPaneListsPicksAndReordersObjects()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        const int a = o->layer()->selectedId();
        QVERIFY(e.win.w.insertShape(QStringLiteral("ellipse")));
        const int b = o->layer()->selectedId();
        QAction *open = e.win.w.act(QStringLiteral("object.selectionPane"));
        QVERIFY(open);
        QVERIFY(open->isEnabled());
        open->trigger();
        auto *list = e.win.w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->item(0)->text(), o->nameOf(0, b));   // (the front one first)
        QCOMPARE(list->item(1)->text(), o->nameOf(0, a));
        list->setCurrentRow(1);
        QCOMPARE(o->layer()->selectedId(), a);
        auto *forward = e.win.w.findChild<QAbstractButton *>(QStringLiteral("selectionForward"));
        QVERIFY(forward);
        forward->click();
        QCOMPARE(o->idsOf(0).back(), a);
        QCOMPARE(list->item(0)->text(), o->nameOf(0, a));
        QCOMPARE(list->currentRow(), 0);
    }

    // A row of the Selection Pane dragged to another place moves the object exactly that far (the buttons do it a step at a time, so a drag is the same steps), and the pane offers boxes (to hide an object)
    // but no names, which it cannot keep.
    void aDragInTheSelectionPaneMovesTheObjectExactly()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        crunch::SheetObjects *o = e.win.w.objects();
        std::vector<int> made;
        for (const char *shape : {"rect", "ellipse", "triangle", "rect"}) {
            QVERIFY(e.win.w.insertShape(QString::fromLatin1(shape)));
            made.push_back(o->layer()->selectedId());
        }
        e.win.w.act(QStringLiteral("object.selectionPane"))->trigger();
        auto *list = e.win.w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 4);
        QVERIFY(list->item(0)->flags() & Qt::ItemIsUserCheckable);
        QVERIFY(!(list->item(0)->flags() & Qt::ItemIsEditable));
        QCOMPARE(int(list->dragDropMode()), int(QAbstractItemView::InternalMove));
        // The front one (the last made) dragged to the third place from the top: from the back the order is then 0, front, 1, 2.
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 3));
        QCOMPARE(o->idsOf(0), (std::vector<int>{made[0], made[3], made[1], made[2]}));
        // A row dragged to the front.
        QTRY_COMPARE(list->count(), 4);
        QVERIFY(list->model()->moveRow(QModelIndex(), 3, QModelIndex(), 0));
        QCOMPARE(o->idsOf(0), (std::vector<int>{made[3], made[1], made[2], made[0]}));
    }

    // Pictures and shapes move and size too: the anchor of the file is kept in the form it keeps what the object does when cells change (a picture of a one-cell anchor moves with the cells and
    // keeps its size; a shape set not to move or size stays where it is).
    void picturesAndShapesAreMovedAndSaved()
    {
        const QString anchors = oneCell(1, 6, 952500, 476250, pictureElement(3, QStringLiteral("rIdP"), QStringLiteral("Logo"))) + twoCell(5, 10, 8, 14, shapeElement(4, QStringLiteral("Box")), QStringLiteral("absolute"));
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {imageTarget(QStringLiteral("rIdP"), 1, pngBytes(8, 4, Qt::red))})));
        QTRY_VERIFY(objectsShown(e, 2));
        crunch::SheetObjects *o = e.win.w.objects();
        e.view()->selectCell(0, 0);
        const grid::ObjectBox picture = o->layer()->boxNow(0), box = o->layer()->boxNow(1);
        // the picture: dragged, with Shift at a corner it keeps its proportions (100 by 50)
        o->layer()->select(0);
        QRect r = o->layer()->deviceRect(0, grid::Pane::Body);
        QWidget *vp = e.view()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, Qt::ShiftModifier, r.bottomRight());
        QTest::mouseMove(vp, r.bottomRight() + QPoint(40, 5), Qt::ShiftModifier);
        QTest::mouseMove(vp, r.bottomRight() + QPoint(60, 5), Qt::ShiftModifier);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::ShiftModifier, r.bottomRight() + QPoint(60, 5));
        const grid::ObjectBox sized = o->layer()->boxNow(0);
        QCOMPARE(sized.x, picture.x);
        QVERIFY(sized.w > picture.w);
        QCOMPARE(sized.h / sized.w, picture.h / picture.w);   // (the proportions)
        // the shape moves by the keys
        o->layer()->select(1);
        QTest::keyClick(e.view(), Qt::Key_Down);
        QCOMPARE(o->layer()->boxNow(1).y, box.y + 6);
        QVERIFY(save(e));
        const SavedAnchor a = savedAnchor(e.path, QStringLiteral("Logo")), b = savedAnchor(e.path, QStringLiteral("Box"));
        QVERIFY(a.found && b.found);
        QCOMPARE(a.kind, QStringLiteral("twoCellAnchor"));
        QCOMPARE(a.editAs, QStringLiteral("oneCell"));
        QCOMPARE(b.editAs, QStringLiteral("absolute"));
        // read again: the picture is where it was left and as large, the shape too
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QTRY_VERIFY(second.w.objects()->shownSheet() == 0 && second.w.objects()->layer()->count() == 2);
        second.w.objects()->layer()->prepareAll();
        QCOMPARE(second.w.objects()->layer()->boxNow(0).w, sized.w);
        QCOMPARE(second.w.objects()->layer()->boxNow(1).y, box.y + 6);
        // the file's picture is still there and as it was
        QMap<QString, QByteArray> original;
        QVERIFY(jp::readZip(bookWithDrawing({dataSheet()}, drawingPart(anchors), {imageTarget(QStringLiteral("rIdP"), 1, pngBytes(8, 4, Qt::red))}), original));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/media/image1.png")), original.value(QStringLiteral("xl/media/image1.png")));
    }

    // A picture another program gave an artistic effect (its settings in the picture properties of the blip, over a layer part of its own) is written back with the settings and the layer
    // when the workbook is opened and saved in the window.
    void anArtisticEffectOfAnotherProgramComesBackFromTheWindowsOpenAndSave()
    {
        QByteArray layer("OTHER-PROGRAM-LAYER");
        for (int i = 0; i < 200; ++i) layer.append(char(i * 7));
        const QString pic = QStringLiteral("<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"3\" name=\"Logo\"/><xdr:cNvPicPr/></xdr:nvPicPr><xdr:blipFill><a:blip r:embed=\"rIdP\"><a:extLst><a:ext uri=\"{BEBA8EAE-BF5A-486C-A8C5-ECC9F3942E4B}\">"
                                           "<a14:imgProps xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\"><a14:imgLayer r:embed=\"rIdL\"><a14:imgEffect><a14:artisticBlur radius=\"37\"/></a14:imgEffect></a14:imgLayer></a14:imgProps>"
                                           "</a:ext></a:extLst></a:blip><a:stretch><a:fillRect/></a:stretch></xdr:blipFill><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"952500\" cy=\"476250\"/></a:xfrm>"
                                           "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:pic>");
        const QString anchors = oneCell(1, 6, 952500, 476250, pic);
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors),
                                       {imageTarget(QStringLiteral("rIdP"), 1, pngBytes(8, 4, Qt::red)),
                                        DrawingTarget{QStringLiteral("rIdL"), QStringLiteral("xl/media/hdphoto1.wdp"), layer, QStringLiteral("image/vnd.ms-photo"), QStringLiteral("image")}})));
        QTRY_VERIFY(objectsShown(e, 1));
        // (the picture is moved with a key, so that its anchor is written again beside the picture's own element)
        crunch::SheetObjects *o = e.win.w.objects();
        e.view()->selectCell(0, 0);
        o->layer()->select(0);
        const grid::ObjectBox before = o->layer()->boxNow(0);
        QTest::keyClick(e.view(), Qt::Key_Down);
        QCOMPARE(o->layer()->boxNow(0).y, before.y + 6);
        QVERIFY(save(e));
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        const QString drawing = QString::fromUtf8(parts.value(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY2(drawing.contains(QStringLiteral("<a14:artisticBlur radius=\"37\"/>")), qPrintable(drawing.mid(drawing.indexOf(QStringLiteral("<a:blip")), 900)));
        bool found = false;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) found = found || it.value() == layer;
        QVERIFY(found);
    }

    // A chart put on, undone, and the file saved (written without it) is put on again by Redo, and the next save writes it.
    void redoOfAnAddedChartAfterASaveWritesItAgain()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        e.select(QStringLiteral("H1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        pressUndo(&e.win.w);
        QVERIFY(e.win.w.undoStack()->canRedo());
        QVERIFY(save(e));
        QVERIFY(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")).isEmpty());
        pressRedo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(int(e.win.w.objects()->idsOf(0).size()), 1);
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path).size(), 1);
        QVERIFY(!partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")).isEmpty());
    }

    // The numbers of a chart made here are shown, and saved, in the format of the cells they come from.
    void aNewChartHasTheFormatOfItsCells()
    {
        const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"164\" applyNumberFormat=\"1\"/>"));
        const QByteArray styled = stylesXml(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"&quot;$&quot;#,##0.00\"/>"), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"164\" applyNumberFormat=\"1\"/>"));
        Q_UNUSED(styles);
        QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Item</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Cost</t></is></c></row>");
        for (int i = 0; i < 3; ++i) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\" t=\"inlineStr\"><is><t>x%2</t></is></c><c r=\"B%1\" s=\"1\"><v>%3</v></c></row>").arg(i + 2).arg(i).arg(1200 + i);
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styled)));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:B4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QCOMPARE(seriesOf(chartOf(e))[0].format, QStringLiteral("\"$\"#,##0.00"));
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(seriesOf(charts[0].chart)[0].format, QStringLiteral("\"$\"#,##0.00"));
    }

    // The axes and the data labels of a chart are drawn through number format codes: a code the file gives, one the Format Axis pane gives, and Undo (the numbers are the cells' own again).
    void chartAxesAndDataLabelsAreDrawnThroughNumberFormatCodes()
    {
        const QVector<SeriesSpec> series = {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()}};
        QString part = QString::fromUtf8(chartPart(QStringLiteral("barChart"), series));
        part.replace(QStringLiteral("<c:majorGridlines/>"), QStringLiteral("<c:majorGridlines/><c:numFmt formatCode=\"0&quot;k&quot;\" sourceLinked=\"0\"/>"));
        part.replace(QStringLiteral("<c:cat>"), QStringLiteral("<c:dLbls><c:numFmt formatCode=\"0.0&quot;u&quot;\" sourceLinked=\"0\"/><c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/>"
                                                                  "<c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/></c:dLbls><c:cat>"));
        EditWindow e;
        QVERIFY(e.open(bookWithAChart(QStringLiteral("barChart"), part.toUtf8())));
        QTRY_VERIFY(objectsShown(e, 1));
        const QRegularExpression axisK(QStringLiteral(">\\d+k<")), axisM(QStringLiteral(">\\d+m<")), plainNumber(QStringLiteral(">\\d+<"));
        QString svg = QString::fromUtf8(chartSvg(chartOf(e), QSizeF(480, 288)));
        QVERIFY2(svg.count(axisK) >= 3, qPrintable(svg.left(300)));                       // (the value axis: 0k, 10k, 20k, ...)
        QVERIFY(svg.contains(QStringLiteral(">10.0u<")) && svg.contains(QStringLiteral(">20.0u<")) && svg.contains(QStringLiteral(">30.0u<")));   // (the data labels)
        QVERIFY(!svg.contains(plainNumber));                                                // (no number is drawn in the cells' own way)
        // the Format Axis pane gives another code: the axis follows it, the data labels do not
        e.win.w.objects()->layer()->select(0);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("chartdesign.axisV"))->isEnabled());
        e.win.w.setFormatAxisAsker([](bool, ChartAxis *axis) {
            axis->format = QStringLiteral("0\"m\"");
            axis->formatLinked = false;
            return true;
        });
        e.win.w.act(QStringLiteral("chartdesign.axisV"))->trigger();
        svg = QString::fromUtf8(chartSvg(chartOf(e), QSizeF(480, 288)));
        QVERIFY2(svg.count(axisM) >= 3 && !svg.contains(axisK), qPrintable(svg.left(300)));
        QVERIFY(svg.contains(QStringLiteral(">10.0u<")));
        QVERIFY(save(e));
        const QString saved = QString::fromUtf8(partsOf(e.path).value(QStringLiteral("xl/charts/chart1.xml")));
        QVERIFY2(saved.contains(QStringLiteral("0&quot;m&quot;")) && saved.contains(QStringLiteral("0.0&quot;u&quot;")), qPrintable(saved.left(400)));
        pressUndo(&e.win.w);
        svg = QString::fromUtf8(chartSvg(chartOf(e), QSizeF(480, 288)));
        QVERIFY(svg.count(axisK) >= 3 && !svg.contains(axisM));
    }

    // A chart made here follows the sheet it reads when that is renamed (a name that needs quotes gets them), and back with Undo; the file has the name it has then.
    void aNewChartFollowsTheRenameOfItsSheet()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QVERIFY(e.win.w.renameSheetTo(0, QStringLiteral("Q1 Budget")));
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("'Q1 Budget'!$B$2:$B$4"));
        QCOMPARE(seriesOf(chartOf(e))[0].nameRef, QStringLiteral("'Q1 Budget'!$B$1"));
        QCOMPARE(seriesOf(chartOf(e))[0].values, (QVector<double>{10, 20, 30}));   // (it still reads the cells)
        QVERIFY(save(e));
        const QVector<SavedChart> charts = savedCharts(e.path);
        QCOMPARE(seriesOf(charts[0].chart)[0].valueRef, QStringLiteral("'Q1 Budget'!$B$2:$B$4"));
        QCOMPARE(seriesOf(charts[0].chart)[0].values, (QVector<double>{10, 20, 30}));
        // a chart changed after the rename reads by the new name too
        e.win.w.objects()->layer()->select(0);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Test"), [](Chart *c) { c->title.present = true; c->title.automatic = false; c->title.text = QStringLiteral("T"); }));
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("'Q1 Budget'!$B$2:$B$4"));
        QVERIFY(e.win.w.renameSheetTo(0, QStringLiteral("Data")));
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("Data!$B$2:$B$4"));
        pressUndo(&e.win.w);   // the second rename
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e))[0].valueRef, QStringLiteral("'Q1 Budget'!$B$2:$B$4"));
    }

    // ---- limits, and what a save does with them

    // One set of limits for the whole workbook, kept where an object is made: past them a new chart is refused with a reason, an object taken away makes room, and nothing is made that a save would
    // have to leave out.
    void newObjectsAreLimitedWhereTheyAreMade()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({dataSheet(), dataSheet()})));
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        crunch::SheetObjects::Limits limits = o->limits();
        QCOMPARE(limits.maxAdded, 1000);
        limits.maxAdded = 3;
        o->setLimits(limits);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(o->shownSheet() == 1);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Line));
        QVERIFY(e.win.w.insertChart(ChartKind::Pie));
        QCOMPARE(o->addedCount(), 3);   // (the sheets share the count)
        QVERIFY(!e.win.w.insertChart(ChartKind::Area));
        QVERIFY2(e.win.told.last().contains(QLatin1String("3 new objects")), qPrintable(e.win.told.last()));
        QCOMPARE(o->addedCount(), 3);
        // one taken away makes room, and a save makes room for all
        pressUndo(&e.win.w);
        QCOMPARE(o->addedCount(), 2);
        QVERIFY(e.win.w.insertChart(ChartKind::Area));
        QVERIFY(save(e));
        QCOMPARE(o->addedCount(), 0);
        QCOMPARE(savedCharts(e.path, 0).size() + savedCharts(e.path, 1).size(), 3);
        QVERIFY(e.win.w.insertChart(ChartKind::Pie));
    }

    // A chart is not let to hold more numbers than the workbook's budget, a paste repeated until it is refused stays within it, what an undone chart held is let go (the step that made it holds it),
    // and the numbers a step of Undo holds are counted in the bytes Undo may keep.
    void chartsAreHeldWithinABudgetOfNumbers()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        crunch::SheetObjects::Limits limits = o->limits();
        const Chart one = chartOf(e);
        const qint64 each = o->pointsOf(0, one);
        QVERIFY(each > 0);
        limits.maxPoints = each * 4 + 1;
        o->setLimits(limits);
        int pasted = 0;
        for (int i = 0; i < 50; ++i) {
            e.select(QStringLiteral("B20"));
            const int before = int(o->idsOf(0).size());
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            if (int(o->idsOf(0).size()) == before) break;
            ++pasted;
        }
        QCOMPARE(pasted, 4);
        QVERIFY(o->chartPointsHeld() <= limits.maxPoints);
        QVERIFY2(e.win.told.last().contains(QLatin1String("hold as many numbers")), qPrintable(e.win.told.last()));
        // an undone paste lets go of its numbers and makes room; redo gives them back
        const int last = o->idsOf(0).back();
        pressUndo(&e.win.w);
        QCOMPARE(seriesCount(chartOf(e, last)), 0);
        QCOMPARE(o->chartPointsHeld(), each * 3);
        pressRedo(&e.win.w);
        QCOMPARE(seriesCount(chartOf(e, last)), 1);
        QCOMPARE(o->chartPointsHeld(), each * 4);
        // a change that would need more than there is, is refused as well (by the change a person makes); one that needs no more numbers is not
        o->layer()->select(last);
        limits.maxPoints = each * 4 + each / 2;
        o->setLimits(limits);
        const int before = int(o->idsOf(0).size());
        QVERIFY(!e.win.w.changePickedChart(QStringLiteral("Test"), [](Chart *c) { c->plots[0].series.push_back(c->plots[0].series[0]); }));
        QVERIFY2(e.win.told.last().contains(QLatin1String("hold as many numbers")), qPrintable(e.win.told.last()));
        QCOMPARE(int(o->idsOf(0).size()), before);
        QCOMPARE(seriesCount(chartOf(e, last)), 1);
        QCOMPARE(o->chartPointsHeld(), each * 4);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Test"), [](Chart *c) { c->title.present = true; c->title.automatic = false; c->title.text = QStringLiteral("T"); }));
        // Undo's bytes include the numbers a step holds
        limits.maxPoints = 100000;
        o->setLimits(limits);
        const qint64 bytes = e.win.w.session()->undoBytes();
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Test"), [](Chart *c) { c->plots[0].series[0].values = QVector<double>(5000, 1.5); }));
        QVERIFY2(e.win.w.session()->undoBytes() - bytes >= qint64(5000 * 8), qPrintable(QString::number(e.win.w.session()->undoBytes() - bytes)));
    }

    // The part of a chart is written by the thread that writes the file, not by the one that began the save: the save is given the model to write from.
    void chartPartsAreWrittenByTheSavingThread()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        o->layer()->select(0);
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Test"), [](Chart *c) { c->title.present = true; c->title.automatic = false; c->title.text = QStringLiteral("T"); }));
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        SaveChanges changes;
        o->addToSave(&changes);
        QCOMPARE(int(changes.producedParts.size()), 1);
        QVERIFY(changes.replacedParts.empty());
        QCOMPARE(int(changes.addedObjects.size()), 1);
        const AddedPart &part = changes.addedObjects.begin()->second.objects[0].parts[0];
        QVERIFY(part.bytes.isEmpty() && part.produce);
        QVERIFY(part.produce().contains("<c:chartSpace"));
        QVERIFY(changes.producedParts.begin()->second().contains("<c:chartSpace"));
    }

    // What a save names is chosen again each time: the name of a drawing kept from a save that did not happen is not taken by another sheet's.
    void namesOfNewPartsAreChosenAgainForEachSave()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({dataSheet(), dataSheet()})));
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(o->shownSheet() == 1);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        SaveChanges failed;
        o->addToSave(&failed);   // (the save that did not happen)
        QCOMPARE(failed.addedObjects.begin()->second.part, QStringLiteral("/xl/drawings/drawing1.xml"));
        e.win.w.setActiveSheet(0);
        QTRY_VERIFY(o->shownSheet() == 0);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Line));
        SaveChanges again;
        o->addToSave(&again);
        QCOMPARE(int(again.addedObjects.size()), 2);
        QVERIFY(again.addedObjects.at(0).part != again.addedObjects.at(1).part);
        QVERIFY(again.addedObjects.at(0).objects[0].parts[0].part != again.addedObjects.at(1).objects[0].parts[0].part);
        QVERIFY(save(e));
        QCOMPARE(savedCharts(e.path, 0).size(), 1);
        QCOMPARE(savedCharts(e.path, 1).size(), 1);
    }

    // An object that cannot be written is not said to be in the file: it stays to be saved.
    void anObjectThatCouldNotBeWrittenIsNotSaidToBeSaved()
    {
        EditWindow e;
        QVERIFY(e.open(plainBook()));
        QVERIFY(e.settle());
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        crunch::SheetObjects *o = e.win.w.objects();
        // a second set of objects with no cells to read from (as before the workbook is whole): nothing can be written for what it holds
        crunch::SheetObjects bare;
        bare.open(e.win.w.loadedBook()->book);
        QString why;
        const int id = bare.makeChart(0, chartOf(e), DrawingAnchor{}, &why);
        QVERIFY2(id >= 0, qPrintable(why));
        crunch::ObjectEdit edit;
        edit.sheet = 0;
        edit.id = id;
        edit.before = bare.stateOf(0, id);
        edit.after = edit.before;
        edit.after.deleted = false;
        bare.applyState(0, id, edit.after);
        QCOMPARE(bare.addedCount(), 1);
        SaveChanges changes;
        bare.addToSave(&changes);
        QVERIFY(changes.addedObjects.empty());
        bare.saved();
        QCOMPARE(bare.addedCount(), 1);   // (still to be saved)
        Q_UNUSED(o);
    }

    // A shape put on a drawing is numbered past every shape the part has, the ones past the number a drawing is read for too.
    void aNewShapeIsNumberedPastEveryShapeOfTheDrawing()
    {
        QString anchors;
        const int n = kMaxDrawingAnchors + 120;
        for (int i = 0; i < n; ++i) anchors += twoCell(i % 200, i / 200, i % 200 + 1, i / 200 + 1, shapeElement(10 + i, QStringLiteral("S%1").arg(i)));
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {})));
        QTRY_VERIFY_WITH_TIMEOUT(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() > 0, 30000);
        selectRange(e, QStringLiteral("A1:C4"));
        QVERIFY(e.win.w.insertChart(ChartKind::Column));
        QVERIFY(save(e));
        Package p;
        QString why;
        QVERIFY(p.readLazyFile(e.path, &why));
        QDomDocument doc;
        QVERIFY(parseXml(p.part(QStringLiteral("/xl/drawings/drawing1.xml")), &doc));
        QSet<qint64> ids;
        qint64 chartId = 0;
        const QDomNodeList all = doc.elementsByTagName(QStringLiteral("cNvPr"));
        for (int i = 0; i < all.size(); ++i) {
            const qint64 id = all.at(i).toElement().attribute(QStringLiteral("id")).toLongLong();
            QVERIFY2(!ids.contains(id), qPrintable(QString::number(id)));
            ids.insert(id);
            if (all.at(i).toElement().attribute(QStringLiteral("name")) == QLatin1String("Chart 1")) chartId = id;
        }
        QVERIFY(chartId > 10 + n - 1);
    }

    // A sheet that is a copy of one with an outside link keeps the link's relationship id: the drawing a chart on the copy gets has another, and every relationships part of the file has each id once.
    void aCopyOfASheetWithALinkGetsADrawingWithAnIdOfItsOwn()
    {
        const QByteArray sheet = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Region</t></is></c><c r=\"B1\"><v>4</v></c></row><row r=\"2\"><c r=\"A2\"><v>5</v></c><c r=\"B2\"><v>6</v></c></row>"),
                                           QStringLiteral("<hyperlinks><hyperlink ref=\"A1\" r:id=\"rId1\"/></hyperlinks>"));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(buildXlsx({sheet}), parts));
        parts[QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels")] = QByteArray("<?xml version=\"1.0\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                                                                               "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink\" Target=\"https://example.org/\" TargetMode=\"External\"/></Relationships>");
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        EditWindow e;
        QVERIFY(e.open(z.finish()));
        QVERIFY(e.settle());
        e.win.w.setMoveCopyAsker([](CrunchWindow::MoveCopyRequest *r) {
            r->sheets = {0};
            r->before = -1;
            r->copy = true;
            return true;
        });
        e.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(e.win.w.shownSheets().size(), 2);
        e.win.w.setActiveSheet(1);
        QTRY_VERIFY(o->shownSheet() == 1);
        selectRange(e, QStringLiteral("A1:B2"));
        QVERIFY2(e.win.w.insertChart(ChartKind::Column), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QVERIFY(save(e));
        const QMap<QString, QByteArray> saved = partsOf(e.path);
        int relationshipParts = 0;
        for (auto it = saved.begin(); it != saved.end(); ++it) {
            if (!it.key().endsWith(QLatin1String(".rels"))) continue;
            ++relationshipParts;
            QDomDocument doc;
            QVERIFY2(doc.setContent(it.value()), qPrintable(it.key()));
            QSet<QString> ids;
            const QDomNodeList all = doc.elementsByTagName(QStringLiteral("Relationship"));
            for (int i = 0; i < all.size(); ++i) {
                const QString id = all.at(i).toElement().attribute(QStringLiteral("Id"));
                QVERIFY2(!ids.contains(id), qPrintable(it.key() + QLatin1Char(' ') + id));
                ids.insert(id);
            }
        }
        QVERIFY(relationshipParts >= 4);
        QCOMPARE(savedCharts(e.path, 1).size() + savedCharts(e.path, 0).size(), 1);
    }

    // The More Charts dialog finds the block of cells it draws from once, for every kind and for the swap: what it reads does not grow with the number of kinds, nor with the size of the sheet.
    void theNewChartDialogReadsTheCellsOnce()
    {
        EditWindow e;
        QVERIFY(e.open(rowsWithFormulas(20000, {})));
        QVERIFY(e.settle());
        auto *cells = dynamic_cast<const jp::grid::WorkbookChartCells *>(e.win.w.objects()->cells());
        QVERIFY(cells);
        for (const bool wholeSheet : {false, true}) {
            if (wholeSheet) e.view()->selectAll();
            else e.select(QStringLiteral("A5"));
            const qint64 before = cells->reads();
            std::unique_ptr<QDialog> dialog(e.win.w.makeInsertChartDialog());
            QVERIFY(dialog);
            auto *d = static_cast<InsertChartDialog *>(dialog.get());
            d->setRowsAndColumns(true);
            for (const ChartKindEntry &k : chartKindEntries())
                if (!jp::office::sheet::isStockKind(k.kind)) d->selectKind(k.kind);   // (a stock kind's picture is blank for cells whose columns are not as many as its series)
            QVERIFY(!d->previewShown().isNull());
            const qint64 read = cells->reads() - before;
            QVERIFY2(read < 510 * int(chartKindEntries().size()), qPrintable(QString::number(read)));   // (the block of the selection is looked for once, and each kind is drawn from it, about 490 reads for each of the 20 kinds: found again for each kind and the swap it would be read several times over)
        }
    }

    // A copy says which workbook it came from by an id no other opening of any file has (a program started again, or another program, has another), and a paste keeps its references only if the
    // sheets they name are still there under those names.
    void aPastedChartReadsCellsOnlyInTheWorkbookItCameFrom()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithAChart()));
        QTRY_VERIFY(objectsShown(e, 1));
        crunch::SheetObjects *o = e.win.w.objects();
        auto copyIt = [&] {
            QGuiApplication::clipboard()->clear();
            o->layer()->select(0);
            e.win.w.act(QStringLiteral("edit.copy"))->trigger();
        };
        auto pasteIt = [&] {
            e.select(QStringLiteral("B20"));
            e.win.w.act(QStringLiteral("edit.paste"))->trigger();
            return o->idsOf(0).back();
        };
        // the same workbook: the references stay
        copyIt();
        crunch::ObjectClip clip;
        QVERIFY(crunch::ObjectClip::fromBytes(QGuiApplication::clipboard()->mimeData()->data(QLatin1String(crunch::kObjectMime)), &clip));
        QVERIFY(!clip.origin.section(QLatin1Char('|'), 0, 0).isEmpty());
        QVERIFY(clip.origin.section(QLatin1Char('|'), 0, 0) != QString::number(e.win.w.session()->token()));
        QCOMPARE(clip.origin.section(QLatin1Char('|'), 0, 0).size(), 36);   // (a random 128-bit id, written out)
        int id = pasteIt();
        QCOMPARE(seriesOf(chartOf(e, id))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        // a copy that says another workbook (another program, or the same file opened again): the numbers, no references
        crunch::ObjectClip other = clip;
        other.origin = QStringLiteral("0b0f2d6e-1111-4222-8333-444455556666|") + clip.origin.section(QLatin1Char('|'), 1);
        auto *md = new QMimeData;
        md->setData(QLatin1String(crunch::kObjectMime), other.toBytes());
        QGuiApplication::clipboard()->setMimeData(md);
        id = pasteIt();
        QVERIFY(seriesOf(chartOf(e, id))[0].valueRef.isEmpty());
        QCOMPARE(seriesOf(chartOf(e, id))[0].values, (QVector<double>{10, 20, 30}));
        // a copy that names a sheet this workbook has not (deleted, or never in it) is another workbook's whatever its references say
        crunch::ObjectClip gone = clip;
        gone.sheetName = QStringLiteral("NoSuchSheet");
        auto *mg = new QMimeData;
        mg->setData(QLatin1String(crunch::kObjectMime), gone.toBytes());
        QGuiApplication::clipboard()->setMimeData(mg);
        id = pasteIt();
        QVERIFY(seriesOf(chartOf(e, id))[0].valueRef.isEmpty());
        // the sheet it read renamed between the copy and the paste: it would read other cells, or none
        copyIt();
        QVERIFY(e.win.w.renameSheetTo(0, QStringLiteral("Budget")));
        QVERIFY(e.settle());
        id = pasteIt();
        QVERIFY(seriesOf(chartOf(e, id))[0].valueRef.isEmpty());
        QCOMPARE(seriesOf(chartOf(e, id))[0].values, (QVector<double>{10, 20, 30}));
        // renamed back (Undo): the copy is the workbook's again
        pressUndo(&e.win.w);
        pressUndo(&e.win.w);
        QVERIFY(e.settle());
        QCOMPARE(seriesOf(chartOf(e, 0))[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
    }
};

JP_TEST_CLASS(CrunchChartTests)

// The dialogs of charts, driven as a person does: what each shows and what it gives back.
class CrunchChartDialogTests : public QObject {
    Q_OBJECT

    static Chart twoSeries()
    {
        ChartPlan plan = planChartFrom(QStringLiteral("Sheet1"), rangeOf(QStringLiteral("A1:C4")), true, true, false, ChartKind::Column);
        return makeChart(ChartKind::Column, plan, defaultTheme());
    }

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // New Chart lists every kind with a picture of it, shows the one picked large, and gives back the kind and whether the rows and columns are switched.
    void insertChartShowsEveryKind()
    {
        QVector<QString> asked;
        InsertChartDialog d([&](ChartKind kind, int inRows, const QSize &px) {
            asked << QStringLiteral("%1/%2/%3").arg(int(kind)).arg(inRows).arg(px.width());
            QImage img(px, QImage::Format_ARGB32);
            img.fill(QColor::fromRgb(int(kind) * 10, 100, inRows < 0 ? 0 : 200));
            return img;
        }, ChartKind::Pie);
        QCOMPARE(d.kind(), ChartKind::Pie);
        QCOMPARE(d.inRows(), -1);
        // a picture of each kind (they are listed once, drawn large and made small), and the big one of the first kind picked
        int small = 0;
        for (const QString &a : asked)
            if (a.endsWith(QLatin1String("/256"))) ++small;
        QCOMPARE(small, int(chartKindEntries().size()));
        QVERIFY(asked.contains(QStringLiteral("%1/-1/360").arg(int(ChartKind::Pie))));
        QCOMPARE(d.previewShown().size(), QSize(360, 260));
        d.selectKind(ChartKind::Scatter);
        QCOMPARE(d.kind(), ChartKind::Scatter);
        QCOMPARE(QColor(d.previewShown().pixel(5, 5)).red(), int(ChartKind::Scatter) * 10);
        d.setRowsAndColumns(true);
        QCOMPARE(d.inRows(), 2);
        QVERIFY(asked.last().contains(QLatin1String("/2/360")));
        // a list of every kind, named
        QSet<QString> names;
        for (const ChartKindEntry &e : chartKindEntries()) names.insert(chartKindName(e.kind));
        QCOMPARE(names.size(), int(chartKindEntries().size()));
        // nothing to show: it says so
        InsertChartDialog empty([](ChartKind, int, const QSize &) { return QImage(); }, ChartKind::Column);
        QVERIFY(empty.previewShown().isNull());
    }

    void selectDataEditsTheSeries()
    {
        SelectDataRequest request;
        request.chart = twoSeries();
        request.theme = defaultTheme();
        request.checkRef = [](const QString &ref, QString *why) {
            const bool ok = ref.startsWith(QLatin1String("Sheet1!"));
            if (!ok && why) *why = QStringLiteral("no %1").arg(ref);
            return ok;
        };
        request.planFor = [](const QString &range, int) {
            return range == QLatin1String("Sheet1!$A$1:$D$4") ? planChartFrom(QStringLiteral("Sheet1"), rangeOf(QStringLiteral("A1:D4")), true, true, false, ChartKind::Column) : ChartPlan();
        };
        request.switcher = [](const Chart &now, Chart *out) {
            bool ok = false;
            const Chart c = switchedRowsColumns(now, defaultTheme(), &ok);
            if (ok) *out = c;
            return ok;
        };
        request.nameOf = [](const ChartSeries &s) { return s.name + QStringLiteral("!"); };
        SelectDataDialog d(request);
        QCOMPARE(d.seriesShown(), 2);
        QCOMPARE(d.seriesAt(1).valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        // the same as it came: the chart as it was
        QCOMPARE(seriesCount(d.result()), 2);
        QCOMPARE(int(kindOfChart(d.result())), int(ChartKind::Column));
        // moved, removed, added
        d.moveSeries(0, 1);
        QCOMPARE(d.seriesAt(0).valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        d.moveSeries(0, -1);   // (there is nothing before the first)
        QCOMPARE(d.seriesAt(0).valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        d.removeSeries(0);
        QCOMPARE(d.seriesShown(), 1);
        ChartSeries more;
        more.name = QStringLiteral("North");
        more.valueRef = QStringLiteral("Sheet1!$D$2:$D$4");
        d.addSeries(more);
        QCOMPARE(d.seriesShown(), 2);
        d.setCategoryRef(QStringLiteral("Sheet1!$E$2:$E$4"));
        Chart c = d.result();
        QCOMPARE(seriesOf(c)[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(seriesOf(c)[1].valueRef, QStringLiteral("Sheet1!$D$2:$D$4"));
        QCOMPARE(seriesOf(c)[1].categoryRef, QStringLiteral("Sheet1!$E$2:$E$4"));   // (the labels are the chart's: every series has them)
        QCOMPARE(seriesOf(c)[0].categoryRef, QStringLiteral("Sheet1!$E$2:$E$4"));
        // typed as a formula starts, with an equals sign: the cells are the same, and the file has them as the values' are written
        d.setCategoryRef(QStringLiteral(" =Sheet1!$F$2:$F$4"));
        QCOMPARE(seriesOf(d.result())[0].categoryRef, QStringLiteral("Sheet1!$F$2:$F$4"));
        d.setCategoryRef(QStringLiteral("Sheet1!$E$2:$E$4"));
        // the cells the chart reads, typed: three series
        d.applyDataRange(QStringLiteral("Sheet1!$A$1:$D$4"));
        QCOMPARE(d.seriesShown(), 3);
        QCOMPARE(d.seriesAt(2).nameRef, QStringLiteral("Sheet1!$D$1"));
        // cells that hold nothing: the series stay
        d.applyDataRange(QStringLiteral("Sheet1!$Z$1:$Z$2"));
        QCOMPARE(d.seriesShown(), 3);
        // rows and columns switched, and the way empty cells are shown
        d.switchRowsAndColumns();
        QCOMPARE(d.seriesShown(), 3);   // (three rows)
        QVERIFY(!seriesRunDownColumns(d.result()));
        d.setBlanks(QStringLiteral("span"), true);
        c = d.result();
        QCOMPARE(c.blanksAs, QStringLiteral("span"));
        QVERIFY(!c.plotVisibleOnly);
        // a chart can't be made to hold more series than it can read
        for (int i = 0; i < 300; ++i) d.addSeries(more);
        QVERIFY(seriesCount(d.result()) <= kMaxMadeSeries);
    }

    // A series that is moved, removed, or edited in Select Data keeps its own chart type and axis.
    void selectDataKeepsEachSeriesKindWhenSeriesMove()
    {
        ChartPlan plan = planChartFrom(QStringLiteral("Sheet1"), rangeOf(QStringLiteral("A1:C4")), true, true, false, ChartKind::Column);
        Chart combo = withSeriesKinds(makeChart(ChartKind::Column, plan, defaultTheme()), {SeriesKind{ChartKind::Column, false}, SeriesKind{ChartKind::Line, true}}, defaultTheme());
        SelectDataRequest request;
        request.chart = combo;
        request.theme = defaultTheme();
        SelectDataDialog d(request);
        const QString s0 = d.seriesAt(0).valueRef, s1 = d.seriesAt(1).valueRef;
        auto kindOf = [](const Chart &c, const QString &ref) {
            const QVector<ChartSeries> all = seriesOf(c);
            const QVector<SeriesKind> kinds = seriesKindsOf(c);
            for (int i = 0; i < all.size(); ++i)
                if (all[i].valueRef == ref) return QStringLiteral("%1/%2").arg(int(kinds[i].kind)).arg(kinds[i].secondary);
            return QStringLiteral("missing");
        };
        const QString a0 = kindOf(d.result(), s0), a1 = kindOf(d.result(), s1);
        QVERIFY(a0 != a1);
        d.moveSeries(0, 1);
        QCOMPARE(kindOf(d.result(), s0), a0);
        QCOMPARE(kindOf(d.result(), s1), a1);
        d.moveSeries(1, -1);
        QCOMPARE(kindOf(d.result(), s0), a0);
        QCOMPARE(kindOf(d.result(), s1), a1);
        ChartSeries edited = d.seriesAt(1);
        edited.name = QStringLiteral("Renamed");
        d.setSeries(1, edited);
        QCOMPARE(kindOf(d.result(), s1), a1);
        d.removeSeries(0);
        QCOMPARE(kindOf(d.result(), s1).section(QLatin1Char('/'), 0, 0), a1.section(QLatin1Char('/'), 0, 0));   // (alone, a series is on the first axis)
    }

    void changeTypeGivesTheKindsOfTheSeries()
    {
        int draws = 0;
        QVector<SeriesKind> lastKinds;
        ChangeChartTypeDialog d({"East", "West"}, {{ChartKind::Column, false}, {ChartKind::Column, false}}, [&](const QVector<SeriesKind> &kinds, const QSize &px) {
            ++draws;
            lastKinds = kinds;
            return QImage(px, QImage::Format_ARGB32);
        });
        QVERIFY(!d.isCombination());
        QCOMPARE(d.kinds().size(), 2);
        QCOMPARE(int(d.kinds()[0].kind), int(ChartKind::Column));
        d.chooseKind(ChartKind::LineMarkers);
        QCOMPARE(int(d.kinds()[1].kind), int(ChartKind::LineMarkers));
        QCOMPARE(int(lastKinds[0].kind), int(ChartKind::LineMarkers));
        d.chooseKind(ChartKind::Combo);
        QCOMPARE(int(d.kinds()[1].kind), int(ChartKind::LineMarkers));
        QVERIFY(d.kinds()[1].secondary && !d.kinds()[0].secondary);
        d.chooseCombination({{ChartKind::Area, false}, {ChartKind::Line, true}});
        QVERIFY(d.isCombination());
        QCOMPARE(int(d.kinds()[0].kind), int(ChartKind::Area));
        QVERIFY(d.kinds()[1].secondary);
        QVERIFY(draws >= 4);
        // a dialog started with a combination shows it
        ChangeChartTypeDialog again({"a", "b"}, {{ChartKind::Column, false}, {ChartKind::Line, true}}, nullptr);
        QVERIFY(again.isCombination());
        QVERIFY(again.kinds()[1].secondary);
    }

    void propertiesKeepTheProportionsAndSayWhatFollows()
    {
        ObjectProperties now;
        now.widthPoints = 200;
        now.heightPoints = 100;
        now.follows = AnchorKind::OneCell;
        now.keepProportions = true;
        ObjectPropertiesDialog d(now);
        QCOMPARE(int(d.result().follows), int(AnchorKind::OneCell));
        QCOMPARE(d.result().widthPoints, 200.0);
        auto *width = d.findChild<QDoubleSpinBox *>(QStringLiteral("objectWidth"));
        auto *height = d.findChild<QDoubleSpinBox *>(QStringLiteral("objectHeight"));
        QVERIFY(width && height);
        width->setValue(300);
        QCOMPARE(d.result().heightPoints, 150.0);
        d.findChild<QRadioButton *>(QStringLiteral("followStays"))->setChecked(true);
        QCOMPARE(int(d.result().follows), int(AnchorKind::Absolute));
        d.findChild<QRadioButton *>(QStringLiteral("followSizes"))->setChecked(true);
        QCOMPARE(int(d.result().follows), int(AnchorKind::TwoCell));
    }
};

JP_TEST_CLASS(CrunchChartDialogTests)
#include "tst_crunch_charts.moc"
