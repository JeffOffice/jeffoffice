#pragma once
// The reference run of Insert > Chart > From File: for the files a list names (JO_CHART_FILES_LIST, one path a line; files made by other programs, kept outside the repository), every chart of
// every file is taken in a window of the program, compared with what the file stores, saved in `ext`, opened again, and edited; one line a chart is written to JO_CHART_FILES_OUT. The test that
// calls it skips when the list is not set.
#include "app/chartedit.h"
#include "app/chartfromfile.h"
#include "chartfilehelpers.h"
#include "core/chartobject.h"
#include "core/items.h"
#include "office/chart_write.h"
#include "sheet/chartembed.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTextStream>
#include <cmath>

namespace jp::testing {

inline QString chartKindsOf(const office::Chart &c)
{
    QStringList kinds;
    for (const office::ChartPlot &p : c.plots) kinds << (p.type == office::ChartType::Other ? p.element : QString::number(int(p.type)));
    return kinds.join(QLatin1Char('+'));
}

// Whether two lists of numbers are the same, a blank (not a number) equal to a blank.
inline bool sameNumbers(const QVector<QVector<double>> &a, const QVector<QVector<double>> &b)
{
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) {
        if (a[i].size() != b[i].size()) return false;
        for (int k = 0; k < a[i].size(); ++k)
            if (!(a[i][k] == b[i][k] || (std::isnan(a[i][k]) && std::isnan(b[i][k])))) return false;
    }
    return true;
}

inline QVector<QVector<double>> valuesOf(const office::Chart &c)
{
    QVector<QVector<double>> out;
    for (const office::ChartPlot &p : c.plots)
        for (const office::ChartSeries &s : p.series) out << s.values;
    return out;
}

// Which of the grid's own checks (chartDataIsUsable) a chart's numbers fail, in short.
inline QString unusableCause(const office::Chart &c)
{
    office::sheet::ChartData d;
    QVector<office::ChartSeries> series;
    for (const office::ChartPlot &p : c.plots) series << p.series;
    if (series.isEmpty()) return QStringLiteral("no series");
    d.categories = series.first().categories;
    if (d.categories.isEmpty())
        for (double x : series.first().xValues) d.categories << office::sheet::chartNumberText(x);
    QStringList causes;
    if (d.categories.isEmpty()) causes << QStringLiteral("no categories");
    int nan = 0, mismatch = 0;
    for (const office::ChartSeries &s : series) {
        if (s.values.size() != d.categories.size()) ++mismatch;
        for (double v : s.values) nan += !std::isfinite(v);
    }
    if (nan) causes << QStringLiteral("%1 blank points").arg(nan);
    if (mismatch) causes << QStringLiteral("%1 series of another length than the categories").arg(mismatch);
    if (series.size() > office::sheet::kMostChartSeries) causes << QStringLiteral("%1 series").arg(series.size());
    if (d.categories.size() > office::sheet::kMostChartCategories) causes << QStringLiteral("%1 points").arg(d.categories.size());
    return causes.isEmpty() ? QStringLiteral("other") : causes.join(QStringLiteral("; "));
}

// `W` is the program's window (MainWindow or DeckWindow). Returns the number of charts that failed a check (a chart that is refused in words, as a kind not drawn, is not a failure).
template <class W>
int referenceChartsFromFiles(const QString &ext, QStringList *lines)
{
    const QString list = qEnvironmentVariable("JO_CHART_FILES_LIST");
    QFile f(list);
    if (!f.open(QIODevice::ReadOnly)) return -1;
    int failed = 0;
    QTemporaryDir dir;
    for (const QString &path : QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        // (A file that is no readable package is skipped, not counted: there is no chart to take.)
        office::Package readable;
        if (!readable.readLazyFile(path)) {
            *lines << QStringLiteral("%1\t-\t-\t-\tskipped: no readable package").arg(QFileInfo(path).fileName());
            continue;
        }
        const ChartFile file = openChartFile(path);
        if (!file.ok()) {
            *lines << QStringLiteral("%1\t-\t-\t-\tlist refused: %2").arg(QFileInfo(path).fileName(), file.problem);
            ++failed;
            continue;
        }
        for (int i = 0; i < file.charts.size() && i < 6; ++i) {
            const ListedChart &lc = file.charts[i];
            office::Chart source;
            const QByteArray sourcePart = file.package->part(lc.part);
            const bool sourceReads = office::readChart(sourcePart, office::defaultTheme(), office::ColorMap(), &source);
            QByteArray sourceBook;
            for (const office::Relationship &r : file.package->relationships(lc.part))
                if (!r.external && (r.type.endsWith(QLatin1String("/package")) || r.type.endsWith(QLatin1String("/oleObject")))) sourceBook = file.package->part(r.target);
            QStringList refused;
            ChartFileAnswers ask(path, i);
            QString result = QStringLiteral("ok");
            const QString saved = dir.filePath(QStringLiteral("saved.") + ext);
            bool inserted = false;
            {
                W w;
                Editor *ed = w.editor();
                w.act(QStringLiteral("insert.chart.fromFile"))->trigger();
                refused = ask.refused;
                PictureItem *pic = selectedChart(ed);
                if (!pic) {
                    result = refused.isEmpty() ? QStringLiteral("FAILED: nothing inserted, nothing said") : QStringLiteral("refused: ") + refused.join(QLatin1Char(' '));
                    if (refused.isEmpty()) ++failed;
                } else {
                    inserted = true;
                    office::Chart got;
                    if (!readChartOf(*ed->doc(), *pic, &got) || !sourceReads || !sameNumbers(valuesOf(got), valuesOf(source))) result = QStringLiteral("FAILED: numbers differ");
                    const QByteArray book = chartWorkbookOf(*ed->doc(), *pic);
                    if (file.kind != ChartFileKind::Workbook && book != sourceBook) result = QStringLiteral("FAILED: workbook differs (%1 of %2 bytes)").arg(book.size()).arg(sourceBook.size());
                    if (file.kind == ChartFileKind::Workbook && !book.isEmpty()) result = QStringLiteral("FAILED: a workbook was kept");
                    const bool editable = chartInfoOfPicture(*ed->doc(), *pic).dataEditable;
                    // The edit: the first number of the first series up by one, through the same call the data grid makes.
                    if (editable) {
                        office::sheet::ChartData data = chartInfoOfPicture(*ed->doc(), *pic).data;
                        if (!data.values.isEmpty() && !data.values[0].isEmpty()) {
                            data.values[0][0] += 1;
                            const bool kept = !book.isEmpty();
                            const bool done = kept ? changeSelectedChartData(ed, QStringLiteral("Edit"), data)
                                                   : changeSelectedChart(ed, QStringLiteral("Edit"), [&](office::Chart &c) { return office::sheet::chartSetData(c, data, chartThemeOf(*ed->doc())); });
                            if (!done) result = QStringLiteral("FAILED: the edit was not made");
                        }
                    } else {
                        QString why;
                        if (office::chartIsFullyModeled(pic->chartXml, &why)) why = office::sheet::chartDataProblem(got, nullptr, book);
                        else why = QStringLiteral("not fully modeled: ") + why;
                        if (why.startsWith(QLatin1String("This chart has more than"))) why = QStringLiteral("grid refuses the numbers: ") + unusableCause(got);
                        result += QStringLiteral(" (numbers read-only: %1)").arg(why.left(110));
                    }
                    if (!w.saveTo(saved)) result = QStringLiteral("FAILED: save");
                }
            }
            if (inserted && !result.startsWith(QLatin1String("FAILED"))) {
                W back;
                if (!back.openFile(saved)) {
                    result = QStringLiteral("FAILED: reopen");
                } else {
                    PictureItem *again = nullptr;
                    for (const ItemPtr &it : back.editor()->doc()->pages[back.editor()->currentPage()]->items)
                        if (it->type() == ItemType::Picture && !static_cast<PictureItem *>(it.get())->chartXml.isEmpty()) again = static_cast<PictureItem *>(it.get());
                    if (!again) result = QStringLiteral("FAILED: no chart after reopen");
                    else if (!sourceBook.isEmpty() && file.kind != ChartFileKind::Workbook && chartWorkbookOf(*back.editor()->doc(), *again).isEmpty()) result = QStringLiteral("FAILED: workbook lost on reopen");
                }
            }
            if (result.startsWith(QLatin1String("FAILED"))) ++failed;
            lines->append(QStringLiteral("%1\t%2\t%3\t%4\t%5").arg(QFileInfo(path).fileName(), lc.name, lc.where, sourceReads ? chartKindsOf(source) : QStringLiteral("unread"), result));
        }
    }
    return failed;
}

} // namespace jp::testing
