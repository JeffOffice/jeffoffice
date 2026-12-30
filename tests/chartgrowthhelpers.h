#pragma once
// Scenarios of Edit Data on a chart made here, once its sheet has been visited, run through each app's own window (the same libs/page code behind JeffDeck and JeffPub, JeffWrite's own chart code).
// A is the app's side: made() (Insert > Chart > Column: three categories, two series, selected), visit(fill, accept) (Edit Data: `fill` is run on the sheet's dialog, then Done, or Cancel), chart() (the chart
// as its part names its cells, with the numbers it stores), info(), act(id), undo(), redo(), steps() (the steps of Undo), book() (the workbook's bytes), reopen() (save, open the file again in the same window).
#include "chartsheethelpers.h"
#include "office/package.h"
#include "sheet/xlsxsave.h"
#include "withdialog.h"
#include "app/theme.h"
#include "office/chart.h"
#include "sheet/chartembed.h"
#include "sheet/chartops.h"
#include "grid/gridview.h"
#include "app/chartactions.h"
#include "app/chartedit.h"
#include "core/chartobject.h"
#include "core/items.h"
#include <QAction>
#include <QClipboard>
#include <QFile>
#include <QMimeData>
#include <QRegularExpression>
#include <QDir>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLayout>
#include <QTableWidget>
#include <QStatusBar>
#include <QTemporaryDir>
#include <functional>
#include <memory>
#include <QtTest>

namespace jp::testing {

inline int chartSeriesCount(const office::Chart &c)
{
    int n = 0;
    for (const office::ChartPlot &p : c.plots) n += int(p.series.size());
    return n;
}

inline const office::ChartSeries &chartSeriesAt(const office::Chart &c, int i)
{
    int at = 0;
    for (const office::ChartPlot &p : c.plots)
        for (const office::ChartSeries &s : p.series)
            if (at++ == i) return s;
    static const office::ChartSeries none;
    return none;
}

// A workbook with a part of `extra` zero bytes added: a small file that inflates to more than a chart's workbook may.
inline QByteArray paddedBook(const QByteArray &book, qint64 extra)
{
    office::Package in;
    if (!in.readLazy(book)) return QByteArray();
    office::PackageWriter w;
    QStringList sources{QStringLiteral("/")};
    for (const QString &name : in.partNames()) {
        w.addPart(name, in.part(name), in.contentType(name));
        sources << name;
    }
    w.addPart(QStringLiteral("/docProps/padding.bin"), QByteArray(int(extra), '\0'), QStringLiteral("application/octet-stream"));
    for (const QString &source : std::as_const(sources))
        for (const office::Relationship &r : in.relationships(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
    return w.finish();
}

// The file `in` written to `out` with each chart part (a part named .../charts/chartN.xml) put through `change`: the file as another program that opens and saves it writes it.
inline bool saveWithChartsChanged(const QString &in, const QString &out, const std::function<QByteArray(const QByteArray &)> &change)
{
    QFile file(in);
    if (!file.open(QIODevice::ReadOnly)) return false;
    office::Package p;
    if (!p.readLazy(file.readAll())) return false;
    office::PackageWriter w;
    QStringList sources{QStringLiteral("/")};
    for (const QString &name : p.partNames()) {
        QByteArray bytes = p.part(name);
        if (name.contains(QStringLiteral("/charts/chart")) && name.endsWith(QStringLiteral(".xml")) && bytes.contains("chartSpace")) bytes = change(bytes);
        w.addPart(name, bytes, p.contentType(name));
        sources << name;
    }
    for (const QString &source : std::as_const(sources))
        for (const office::Relationship &r : p.relationships(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
    QFile made(out);
    if (!made.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return made.write(w.finish()) > 0;
}

// The side of JeffDeck and JeffPub (the window type W: editor(), chartActions(), act(), saveTo(), openFile()), whose chart objects are the page code's.
// (E::ext() is the ending of the file: .pptx for JeffDeck, .jpub for JeffPub)
template <class W, class E>
struct PageChartSide {
    std::unique_ptr<W> win{new W};
    QTemporaryDir dir;
    int opened = 0;
    jp::Editor *ed() { return win->editor(); }
    static jp::PictureItem *chartOn(jp::Editor *e)
    {
        for (const jp::ItemPtr &it : e->doc()->pages[e->currentPage()]->items)
            if (it->type() == jp::ItemType::Picture && !static_cast<jp::PictureItem *>(it.get())->chartXml.isEmpty()) return static_cast<jp::PictureItem *>(it.get());
        return nullptr;
    }
    void select()
    {
        ed()->setCurrentPage(0);
        ed()->select(chartOn(ed())->id);
        refresh();
    }
    void made()
    {
        win->act(QStringLiteral("insert.chart.column"))->trigger();
        refresh();
    }
    void refresh() { win->chartActions()->refresh(); }
    // (the workbook the sheet opens, put in the chart as it is, and what the window said last)
    QByteArray sheetBook()
    {
        QByteArray b;
        jp::chartSheetSourceOf(*ed()->doc(), *jp::selectedChart(ed()), nullptr, &b);
        return b;
    }
    bool putBook(const QByteArray &b)
    {
        const bool ok = jp::changeChartWorkbookOf(*ed()->doc(), *jp::selectedChart(ed()), b, [](office::Chart &) { return true; });
        refresh();
        return ok;
    }
    QString statusText() { return win->statusBar()->currentMessage(); }
    void copyChart()
    {
        select();
        ed()->copy();
    }
    int chartCount()
    {
        int n = 0;
        for (const auto &page : ed()->doc()->pages)
            for (const jp::ItemPtr &it : page->items) n += it->type() == jp::ItemType::Picture && !static_cast<jp::PictureItem *>(it.get())->chartXml.isEmpty() ? 1 : 0;
        return n;
    }
    void pasteChart()
    {
        ed()->setCurrentPage(0);
        ed()->paste();
        QCoreApplication::processEvents();
        if (jp::PictureItem *c = chartOn(ed())) ed()->select(c->id);
        refresh();
    }
    void madeFresh() { made(); }   // (the chart as inserted, nothing changed yet)
    void visit(const std::function<void(const SheetCells &)> &fill, bool accept = true)
    {
        withDialog([&] { win->act(QStringLiteral("chartdesign.editData"))->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            const SheetCells cells(d);
            QVERIFY(cells.session());
            fill(cells);
        }, accept);
    }
    office::Chart chart()
    {
        office::Chart c;
        jp::readChartOf(*ed()->doc(), *jp::selectedChart(ed()), &c);
        return c;
    }
    office::sheet::ChartInfo info() { return jp::selectedChartInfo(ed()); }
    // The chart changed as one step, outside any dialog; the window's commands brought up to date after a change.
    bool changeChart(const std::function<void(office::Chart *)> &edit)
    {
        const bool ok = jp::changeSelectedChart(ed(), QStringLiteral("Test change"), [&edit](office::Chart &c) {
            edit(&c);
            return true;
        });
        refresh();
        return ok;
    }
    bool refreshed()
    {
        refresh();
        return true;
    }
    QAction *act(const char *id) { return win->act(QString::fromLatin1(id)); }
    bool enabled(const char *id, bool want)
    {
        refresh();
        return act(id)->isEnabled() == want;
    }
    void undo() { ed()->undo(); }
    void redo() { ed()->redo(); }
    int steps() { return ed()->undoStack()->count(); }
    QByteArray book() { return jp::chartWorkbookOf(*ed()->doc(), *jp::selectedChart(ed())); }
    QString ending() const { return E::ext(); }
    bool saveTo(const QString &path) { return win->saveTo(path); }
    // Saved, the chart parts put through `change` (as another program writes them), and opened again in a new window.
    void reopenChanged(const std::function<QByteArray(const QByteArray &)> &change)
    {
        const QString file = dir.filePath(QStringLiteral("saved%1").arg(++opened) + E::ext()), other = dir.filePath(QStringLiteral("other%1").arg(opened) + E::ext());
        QVERIFY(win->saveTo(file));
        if (E::ext() == QLatin1String(".pptx")) {
            QVERIFY(saveWithChartsChanged(file, other, change));
        } else {
            // (a file of JeffPub's own kind keeps the part of a chart as the file it came from wrote it: the part is put through `change` in the document, and saved again)
            for (const jp::ItemPtr &it : win->editor()->doc()->pages[0]->items)
                if (it->type() == jp::ItemType::Picture && !static_cast<jp::PictureItem *>(it.get())->chartXml.isEmpty()) {
                    auto *pic = static_cast<jp::PictureItem *>(it.get());
                    pic->chartXml = change(pic->chartXml);
                }
            QVERIFY(win->saveTo(other));
        }
        std::unique_ptr<W> back(new W);
        QVERIFY(back->openFile(other));
        win = std::move(back);
        select();
    }
    // Saved as the file kind `ending` names (".odp"), and opened again in a new window.
    void reopenAs(const QString &ending)
    {
        const QString file = dir.filePath(QStringLiteral("other%1").arg(++opened) + ending);
        QVERIFY(win->saveTo(file));
        std::unique_ptr<W> back(new W);
        QVERIFY(back->openFile(file));
        win = std::move(back);
        if (chartOn(ed())) select();
    }
    void reopen()
    {
        const QString file = dir.filePath(QStringLiteral("again%1").arg(++opened) + E::ext());
        QVERIFY(win->saveTo(file));
        std::unique_ptr<W> back(new W);
        QVERIFY(back->openFile(file));
        win = std::move(back);
        select();
    }
};

template <class A>
struct ChartSheetScenarios {
    using Cells = SheetCells;
    static void type(const Cells &t, int row, int col, const QString &text) { t.item(row, col)->setText(text); }

    // A chart as it was inserted, with no change yet: Edit Data is the sheet at once, the chart reads a workbook kept with it, and a visit that changes nothing leaves no step.
    static void aFreshChartOpensTheSheetAtOnce(A &a)
    {
        a.madeFresh();
        QVERIFY(a.info().dataInSheet);
        QVERIFY(a.enabled("chartdesign.editData", true));
        QVERIFY(!a.chart().externalDataId.isEmpty());
        const int steps = a.steps();
        int shown = 0;
        a.visit([&shown](const Cells &t) {
            ++shown;
            QCOMPARE(t.text(0, 1), QStringLiteral("Series 1"));
            QCOMPARE(t.text(1, 0), QStringLiteral("Category 1"));
        }, false);
        QCOMPARE(shown, 1);   // (the sheet opened, not the grid of numbers)
        QCOMPARE(a.steps(), steps);
    }

    // A chart whose part says its dates are counted from 1904 shows the days of that count, and still does after our own save (#645).
    static void datesCountedFrom1904AreShownAndKept(A &a)
    {
        a.made();
        int changed = 0;
        a.reopenChanged([&changed](const QByteArray &part) {
            QString out = QString::fromUtf8(part);
            changed += int(out.count(QStringLiteral("<c:date1904 val=\"0\"/>")));
            out.replace(QStringLiteral("<c:date1904 val=\"0\"/>"), QStringLiteral("<c:date1904 val=\"1\"/>"));
            static const QRegularExpression words(QStringLiteral("<c:cat>.*?</c:cat>"), QRegularExpression::DotMatchesEverythingOption);
            out.replace(words, QStringLiteral("<c:cat><c:numLit><c:formatCode>yyyy-mm-dd</c:formatCode><c:ptCount val=\"3\"/><c:pt idx=\"0\"><c:v>43904</c:v></c:pt><c:pt idx=\"1\"><c:v>43905</c:v></c:pt>"
                                              "<c:pt idx=\"2\"><c:v>43906</c:v></c:pt></c:numLit></c:cat>"));
            out.replace(QStringLiteral("sourceLinked=\"0\""), QStringLiteral("sourceLinked=\"1\""));
            return out.toUtf8();
        });
        QVERIFY(changed > 0);
        const QStringList days = {QStringLiteral("2024-03-15"), QStringLiteral("2024-03-16"), QStringLiteral("2024-03-17")};
        QCOMPARE(a.info().data.categories, days);
        a.reopen();
        QCOMPARE(a.info().data.categories, days);
    }

    // A workbook that is small as a file and inflates to more than a chart's workbook may is refused in words: no sheet and no grid opens, and the chart, its workbook, and the steps of Undo are as they were.
    static void aWorkbookOverTheInflatedLimitIsRefusedInWords(A &a)
    {
        a.made();
        const QByteArray good = a.sheetBook();
        QVERIFY(!good.isEmpty());
        const QByteArray bomb = paddedBook(good, office::sheet::kMostEmbeddedInflatedBytes + (1 << 20));
        QVERIFY(!bomb.isEmpty() && bomb.size() < (4 << 20));
        QVERIFY(a.putBook(bomb));
        const office::Chart before = a.chart();
        const int steps = a.steps();
        QCOMPARE(a.sheetBook(), bomb);
        {
            NoModal none;
            a.act("chartdesign.editData")->trigger();
            QCoreApplication::processEvents();
            QCOMPARE(none.seen(), 0);
        }
        QVERIFY2(a.statusText().contains(QStringLiteral("too much")), qPrintable(a.statusText()));   // (the package reader's own words: the file would take more memory than is allowed)
        QCOMPARE(a.steps(), steps);
        QCOMPARE(a.sheetBook(), bomb);
        QCOMPARE(chartSeriesCount(a.chart()), chartSeriesCount(before));
        QCOMPARE(chartSeriesAt(a.chart(), 0).values, chartSeriesAt(before, 0).values);
    }

    // A chart with data labels, a number that is a formula, and a series added in the sheet, saved by another program (an empty effect list in the labels' shape properties, which says nothing): Edit Data
    // opens the sheet with the formula, as before, and so does it after our own save (Dec 5: it fell back to the grid of numbers).
    static void aChartWithLabelsSavedByAnotherProgramStillOpensTheSheet(A &a)
    {
        a.made();
        if (!a.info().dataLabels) {
            a.act("chart.dataLabels")->trigger();
            a.refresh();
        }
        QVERIFY(a.info().dataLabels);
        QString result;
        a.visit([&](const Cells &t) {
            type(t, 3, 1, QStringLiteral("=SUM(B2:B3)*10"));
            type(t, 0, 3, QStringLiteral("Extra"));
            type(t, 1, 3, QStringLiteral("9"));
            type(t, 2, 3, QStringLiteral("8"));
            type(t, 3, 3, QStringLiteral("7"));
            result = t.text(3, 1);
        });
        QCOMPARE(chartSeriesCount(a.chart()), 3);
        QVERIFY(a.info().dataInSheet && a.info().dataLabels);
        int labelsSet = 0;
        a.reopenChanged([&labelsSet](const QByteArray &part) {
            QByteArray out = part;
            labelsSet += int(out.count("<c:dLbls>"));
            return out.replace("<c:dLbls>", "<c:dLbls><c:spPr><a:noFill/><a:ln><a:noFill/></a:ln><a:effectLst/></c:spPr>");
        });
        QVERIFY(labelsSet > 0);
        QVERIFY(a.info().dataInSheet && a.info().dataLabels);
        QVERIFY(a.enabled("chartdesign.editData", true));
        int shown = 0;
        a.visit([&](const Cells &t) {
            ++shown;
            QCOMPARE(t.text(3, 1), result);
            QCOMPARE(t.text(0, 3), QStringLiteral("Extra"));
            type(t, 1, 1, QStringLiteral("6"));
        });
        QCOMPARE(shown, 1);
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(0), 6.0);
        QVERIFY(bookPart(a.sheetBook()).contains("SUM(B2:B3)*10"));
        a.reopen();
        QVERIFY(a.info().dataInSheet && a.info().dataLabels);
        QCOMPARE(chartSeriesCount(a.chart()), 3);
        QVERIFY(bookPart(a.sheetBook()).contains("SUM(B2:B3)*10"));
    }

    // The pair of files for the lead's last check: a chart made here with data labels on, one number a formula, grown by one series, saved through the program's own path into `folder` as chart-labels<ending>;
    // what the chart then holds is written in values.txt there (one line for each kind of file).
    static void referenceFileOfAChartWithLabels(A &a, const QString &folder)
    {
        a.made();
        if (!a.info().dataLabels) {
            a.act("chart.dataLabels")->trigger();
            a.refresh();
        }
        a.visit([](const Cells &t) {
            type(t, 3, 1, QStringLiteral("=SUM(B2:B3)*10"));
            type(t, 0, 3, QStringLiteral("Extra"));
            type(t, 1, 3, QStringLiteral("9"));
            type(t, 2, 3, QStringLiteral("8"));
            type(t, 3, 3, QStringLiteral("7"));
        });
        QVERIFY(a.info().dataInSheet && a.info().dataLabels);
        QCOMPARE(chartSeriesCount(a.chart()), 3);
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(a.saveTo(QDir(folder).filePath(QStringLiteral("chart-labels") + a.ending())));
        QStringList lines;
        const office::Chart c = a.chart();
        const QString mine = a.ending().mid(1) + QLatin1Char(':');
        QFile f(QDir(folder).filePath(QStringLiteral("values.txt")));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                if (!line.isEmpty() && !line.startsWith(mine)) lines << line;
            }
        f.close();
        QStringList per;
        for (int i = 0; i < chartSeriesCount(c); ++i) {
            QStringList v;
            for (double n : chartSeriesAt(c, i).values) v << QString::number(n, 'g', 15);
            per << chartSeriesAt(c, i).name + QStringLiteral(" = ") + v.join(QLatin1Char(','));
        }
        lines << mine + QStringLiteral(" data labels on; B4 is =SUM(B2:B3)*10; series: ") + per.join(QStringLiteral("; "));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        f.write(lines.join(QLatin1Char('\n')).toUtf8() + "\n");
    }

    // A chart whose numbers are formulas and that has a part we would lose (a shadow on the labels, saved by another program) can't open in the sheet: Edit Data shows the grid of numbers read-only, with one
    // sentence saying why and only a Close button, and nothing of the chart, its workbook, or Undo changes (the grid used to take numbers it could not keep).
    static void aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnly(A &a)
    {
        a.made();
        if (!a.info().dataLabels) {
            a.act("chart.dataLabels")->trigger();
            a.refresh();
        }
        a.visit([](const Cells &t) { type(t, 3, 1, QStringLiteral("=SUM(B2:B3)*10")); });
        a.reopenChanged([](const QByteArray &part) {
            return QByteArray(part).replace("<c:dLbls>", "<c:dLbls><c:spPr><a:effectLst><a:outerShdw blurRad=\"50800\"/></a:effectLst></c:spPr>");
        });
        QVERIFY(!a.info().dataInSheet);
        const QByteArray book = a.book();
        QVERIFY(bookPart(book).contains("SUM(B2:B3)*10"));
        const office::Chart chart = a.chart();
        const int steps = a.steps();
        QVERIFY(a.enabled("chartdesign.editData", true));
        int seen = 0;
        withDialog([&] { a.act("chartdesign.editData")->trigger(); }, QStringLiteral("chartDataDialog"), [&](QDialog *d) {
            ++seen;
            auto *table = d->findChild<QTableWidget *>(QStringLiteral("chartDataTable"));
            QVERIFY(table);
            QCOMPARE(table->editTriggers(), QAbstractItemView::NoEditTriggers);
            int cells = 0;
            for (int r = 0; r < table->rowCount(); ++r)
                for (int c = 0; c < table->columnCount(); ++c)
                    if (QTableWidgetItem *item = table->item(r, c)) {
                        QVERIFY(!(item->flags() & Qt::ItemIsEditable));
                        ++cells;
                    }
            QVERIFY(cells > 6);
            bool said = false;
            for (const QLabel *l : d->findChildren<QLabel *>()) said = said || l->text().contains(QStringLiteral("its numbers come from formulas"));
            QVERIFY(said);
            const auto *buttons = d->findChild<QDialogButtonBox *>();
            QVERIFY(buttons && buttons->button(QDialogButtonBox::Close) && !buttons->button(QDialogButtonBox::Ok));
        });
        QCOMPARE(seen, 1);
        QCOMPARE(a.steps(), steps);
        QCOMPARE(a.book(), book);
        QCOMPARE(chartSeriesAt(a.chart(), 0).values, chartSeriesAt(chart, 0).values);
    }


    // A number that is a formula reading another sheet of the chart's workbook: the chart takes its value, a change in that other sheet (made while the sheet is open) moves it, the formula is kept in the
    // saved file, and Edit Data opens the sheet again with the formula and its value.
    static void aFormulaThatReadsAnotherSheetOfTheWorkbookWorks(A &a)
    {
        a.made();
        QByteArray two;
        {
            crunch::SheetPane pane;
            QString why;
            QVERIFY2(pane.openBytes(a.sheetBook(), true, &why), qPrintable(why));
            crunch::EditSession *s = pane.session();
            QVERIFY(s);
            int made = -1;
            QVERIFY(s->insertSheet(1, QStringLiteral("Rates"), &made).ok);
            QVERIFY(made >= 1);
            QVERIFY(s->type(made, 0, 0, QStringLiteral("10")).ok);
            crunch::EditSession::Snapshot snap;
            QVERIFY2(s->takeSnapshot(&snap, &why), qPrintable(why));
            QVERIFY2(office::sheet::saveXlsx(*pane.loader()->result()->book, snap.changes, &two, &why), qPrintable(why));
        }
        QVERIFY(a.putBook(two));
        QVERIFY(a.info().dataInSheet);
        a.visit([&](const Cells &t) {
            type(t, 1, 1, QStringLiteral("=Rates!A1*2"));
            QCOMPARE(t.text(1, 1), QStringLiteral("20"));
            QVERIFY(t.session()->type(1, 0, 0, QStringLiteral("7")).ok);   // (the other sheet, while the sheet is open)
            QCOMPARE(t.text(1, 1), QStringLiteral("14"));
        });
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(0), 14.0);
        QVERIFY(bookPart(a.sheetBook()).contains("Rates!A1*2"));
        a.reopen();
        QVERIFY(a.info().dataInSheet);
        int shown = 0;
        a.visit([&shown](const Cells &t) {
            ++shown;
            QCOMPARE(t.text(1, 1), QStringLiteral("14"));
        }, false);
        QCOMPARE(shown, 1);
    }

    // The panel at the least size it is given: what its layout needs fits, the help and the buttons are whole, and the three categories and their numbers are all in view.
    static void thePanelAtItsLeastSizeShowsEverythingItNeeds(A &a)
    {
        a.made();
        int shown = 0;
        a.visit([&shown](const Cells &t) {
            ++shown;
            QDialog *d = t.dialog();
            d->resize(d->minimumSize());
            QCoreApplication::processEvents();
            QCOMPARE(d->size(), d->minimumSize());
            QVERIFY2(d->layout()->minimumSize().width() <= d->width() && d->layout()->minimumSize().height() <= d->height(),
                     qPrintable(QStringLiteral("the layout needs %1 x %2").arg(d->layout()->minimumSize().width()).arg(d->layout()->minimumSize().height())));
            const auto *help = d->findChild<QLabel *>(QStringLiteral("chartSheetHelp"));
            QVERIFY(help);
            QVERIFY(help->height() >= help->heightForWidth(help->width()));
            const auto *buttons = d->findChild<QDialogButtonBox *>();
            QVERIFY(buttons && d->rect().contains(buttons->geometry()));
            QVERIFY(buttons->height() >= buttons->minimumSizeHint().height());
            auto *view = t.dialog()->pane()->view();
            const QRect port = view->viewport()->rect();
            for (int row = 0; row <= 3; ++row)
                for (int col = 0; col <= 2; ++col) QVERIFY2(port.contains(view->cellRect(row, col)), qPrintable(QStringLiteral("cell %1,%2 is out of view").arg(row).arg(col)));
        }, false);
        QCOMPARE(shown, 1);
    }

    // A picture of the panel, to the folder JO_SHOT_DIR names: at the least size and at a normal one, with a formula typed in (the caller has set the theme).
    static void pictureOfThePanel(A &a, const QString &app, const QString &theme)
    {
        a.made();
        for (const bool small : {true, false}) {
            const QString name = QStringLiteral("%1-chart-sheet-%2-%3.png").arg(app, theme, small ? QStringLiteral("min") : QStringLiteral("normal"));
            a.visit([&](const Cells &t) {
                type(t, 3, 1, QStringLiteral("=SUM(B2:B3)*10"));
                t.dialog()->resize(small ? t.dialog()->minimumSize() : QSize(720, 460));
                QCoreApplication::processEvents();
                QVERIFY(t.dialog()->grab().save(QDir(qEnvironmentVariable("JO_SHOT_DIR")).filePath(name)));
            }, false);
        }
    }

    // The first visit: a number changed. The workbook is then not the one that was made, and the chart is still one made here.
    static void firstVisit(A &a)
    {
        a.made();
        a.visit([](const Cells &t) { type(t, 1, 1, QStringLiteral("5")); });
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(0), 5.0);
    }

    // A series is added by a name over a filled column just right of the last, a point by a filled row just below the last; a gap is not taken; a column and a row emptied at the edge go.
    static void aSeriesAndAPointBesideTheBlockAreTakenIn(A &a)
    {
        firstVisit(a);
        QCOMPARE(chartSeriesCount(a.chart()), 2);
        QCOMPARE(int(chartSeriesAt(a.chart(), 0).values.size()), 3);
        const int steps = a.steps();
        a.visit([](const Cells &t) {
            type(t, 0, 3, QStringLiteral("Extra"));
            type(t, 1, 3, QStringLiteral("9"));
            type(t, 2, 3, QStringLiteral("8"));
            type(t, 3, 3, QStringLiteral("7"));
            type(t, 4, 0, QStringLiteral("Q4"));
            type(t, 4, 1, QStringLiteral("4"));
            type(t, 4, 2, QStringLiteral("3"));
            type(t, 4, 3, QStringLiteral("6"));
        });
        QVERIFY(a.steps() > steps);
        office::Chart c = a.chart();
        QCOMPARE(chartSeriesCount(c), 3);
        QCOMPARE(chartSeriesAt(c, 2).name, QStringLiteral("Extra"));
        QCOMPARE(chartSeriesAt(c, 2).values, (QVector<double>{9, 8, 7, 6}));
        QCOMPARE(int(chartSeriesAt(c, 0).values.size()), 4);
        QCOMPARE(chartSeriesAt(c, 0).values.value(3), 4.0);
        QCOMPARE(chartSeriesAt(c, 1).values.value(3), 3.0);
        QCOMPARE(chartSeriesAt(c, 0).categories.value(3), QStringLiteral("Q4"));
        QVERIFY(chartSeriesAt(c, 2).valueRef.contains(QStringLiteral("$D$2:$D$5")));
        QVERIFY(a.enabled("chartdesign.selectData", true));
        // (drawn: the picture has a series more, its legend names it)
        QVERIFY(a.info().data.seriesNames.contains(QStringLiteral("Extra")));
        // One step of Undo takes it all back, Redo gives it again.
        a.undo();
        QCOMPARE(chartSeriesCount(a.chart()), 2);
        QCOMPARE(int(chartSeriesAt(a.chart(), 0).values.size()), 3);
        a.redo();
        QCOMPARE(chartSeriesCount(a.chart()), 3);
        // Saved and opened again it is the same chart, and it grows on from there.
        a.reopen();
        c = a.chart();
        QCOMPARE(chartSeriesCount(c), 3);
        QCOMPARE(chartSeriesAt(c, 2).values, (QVector<double>{9, 8, 7, 6}));
        // A gap column (F, with E empty) and a gap row (7, with 6 empty) are not taken.
        a.visit([](const Cells &t) {
            type(t, 0, 5, QStringLiteral("Gap"));
            type(t, 1, 5, QStringLiteral("1"));
            type(t, 6, 0, QStringLiteral("Q6"));
            type(t, 6, 1, QStringLiteral("1"));
        });
        QCOMPARE(chartSeriesCount(a.chart()), 3);
        QCOMPARE(int(chartSeriesAt(a.chart(), 0).values.size()), 4);
        // The last column and the last row taken away in the sheet are taken away from the chart (as Remove Column and Remove Row were).
        a.visit([](const Cells &t) {
            QVERIFY(t.session()->deleteColumns(0, 3, 1).ok);
            QVERIFY(t.session()->deleteRows(0, 4, 1).ok);
        });
        c = a.chart();
        QCOMPARE(chartSeriesCount(c), 2);
        QCOMPARE(int(chartSeriesAt(c, 0).values.size()), 3);
        QVERIFY(a.enabled("chartdesign.selectData", true));
    }

    // A change of kind keeps Edit Data (the sheet), Select Data, and Swap, and the formulas of the sheet, after any number of visits.
    static void aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulas(A &a)
    {
        firstVisit(a);
        a.visit([](const Cells &t) { type(t, 3, 1, QStringLiteral("=SUM(B2:B3)")); });
        QVERIFY(a.enabled("chart.type.line", true));
        a.act("chart.type.line")->trigger();
        a.refresh();
        QVERIFY(a.info().dataInSheet);
        for (const char *id : {"chartdesign.editData", "chartdesign.selectData", "chartdesign.switch"}) QVERIFY2(a.enabled(id, true), id);
        QVERIFY(bookPart(a.book()).contains("SUM(B2:B3)"));
        a.visit([](const Cells &t) { type(t, 2, 1, QStringLiteral("7")); });
        QCOMPARE(chartSeriesAt(a.chart(), 0).values, (QVector<double>{5, 7, 12}));
        QVERIFY(a.enabled("chart.type.bar", true));
        a.act("chart.type.bar")->trigger();
        a.refresh();
        QVERIFY(a.enabled("chartdesign.editData", true));
        QVERIFY(bookPart(a.book()).contains("SUM(B2:B3)"));
    }

    // Swap Rows and Columns and Select Data work for it: the workbook is made again from the numbers (a formula becomes its result), and Undo gives the formula back.
    static void swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBack(A &a)
    {
        firstVisit(a);
        a.visit([](const Cells &t) { type(t, 3, 1, QStringLiteral("=SUM(B2:B3)")); });
        const QByteArray withFormula = a.book();
        const office::Chart before = a.chart();
        QVERIFY(bookPart(withFormula).contains("SUM(B2:B3)"));
        NoModal guard;
        QVERIFY(a.enabled("chartdesign.switch", true));
        a.act("chartdesign.switch")->trigger();
        QCOMPARE(guard.seen(), 0);
        QCOMPARE(chartSeriesCount(a.chart()), 3);   // (the three categories are the series now)
        QVERIFY(!bookPart(a.book()).contains("SUM(B2:B3)"));
        QVERIFY(a.info().dataInSheet);
        a.undo();
        QCOMPARE(a.book(), withFormula);
        QCOMPARE(chartSeriesCount(a.chart()), chartSeriesCount(before));
    }

    // A visit that leaves the block (a column put in between the series) is said before it is accepted; going back leaves everything as it was; accepting it leaves a chart that is read-only for its shape.
    static void leavingTheBlockIsSaidBeforeItIsAccepted(A &a)
    {
        firstVisit(a);
        const QByteArray book = a.book();
        const int steps = a.steps();
        a.visit([&](const Cells &t) {
            QVERIFY(t.session()->insertColumns(0, 2, 1).ok);
            auto *dlg = t.dialog();
            dlg->accept();
            QVERIFY(dlg->isVisible());
            QVERIFY2(dlg->notice().contains(QStringLiteral("Select Data")), qPrintable(dlg->notice()));
            QCOMPARE(a.steps(), steps);
            // (going back: Undo in the sheet, and nothing is left to accept)
            for (int i = 0; i < 5 && t.session()->isModified(); ++i) t.session()->undoStack()->undo();   // (the insert may be more than one step of the sheet)
            QVERIFY2(!t.session()->isModified(), "undo takes the insert back");
            dlg->accept();
            QVERIFY(!dlg->isVisible());
        }, false);
        QCOMPARE(a.book(), book);
        QCOMPARE(a.steps(), steps);
        a.visit([&](const Cells &t) {
            QVERIFY(t.session()->insertColumns(0, 2, 1).ok);
            auto *dlg = t.dialog();
            dlg->accept();
            QVERIFY(dlg->isVisible());
            dlg->accept();
            QVERIFY(!dlg->isVisible());
        }, false);
        QVERIFY(a.steps() > steps);
        a.refresh();
        QVERIFY(a.enabled("chartdesign.editData", true));
        QVERIFY(a.enabled("chartdesign.selectData", false));
        QVERIFY(a.enabled("chartdesign.switch", false));
    }

    // A word under the points the chart would keep shorter or on one line (past 256 characters, or with a line break) is told when Done is chosen, before it is accepted, and what the chart keeps after save
    // and open is what was told; one of exactly 256 is not told and is kept whole; a word told once and kept is not told again by a visit that changes something else. (A series' name is a column's
    // name in the sheet, which refuses more than 255 characters in its own words.)
    static void aLabelTheChartWouldCutIsToldBeforeItIsKept(A &a)
    {
        firstVisit(a);
        const QString exact(256, QLatin1Char('e')), longer(300, QLatin1Char('l')), broken = QStringLiteral("first\nsecond");
        auto firstWord = [&a] { return chartSeriesAt(a.chart(), 0).categories.value(0); };
        // exactly the limit: accepted at the first Done, nothing said, all kept
        a.visit([&](const Cells &t) { type(t, 1, 0, exact); });
        QCOMPARE(firstWord(), exact);
        a.reopen();
        QCOMPARE(firstWord(), exact);
        // longer: told at the first Done (the sheet stays), accepted at the second; the chart keeps its first 256 characters
        const int steps = a.steps();
        a.visit([&](const Cells &t) {
            type(t, 1, 0, longer);
            auto *dlg = t.dialog();
            dlg->accept();
            QTRY_VERIFY(dlg->isVisible());
            QTRY_VERIFY2(dlg->notice().contains(QStringLiteral("longer than 256 characters")), qPrintable(dlg->notice()));
            QCOMPARE(a.steps(), steps);
        });
        QVERIFY(a.steps() > steps);
        QCOMPARE(firstWord(), longer.left(256));
        a.reopen();
        QCOMPARE(firstWord(), longer.left(256));
        // a word with a line break: told, then kept on one line
        a.visit([&](const Cells &t) {
            type(t, 2, 0, broken);
            auto *dlg = t.dialog();
            dlg->accept();
            QTRY_VERIFY(dlg->isVisible());
            QTRY_VERIFY2(dlg->notice().contains(QStringLiteral("line break")), qPrintable(dlg->notice()));
        });
        auto secondWord = [&a] { return chartSeriesAt(a.chart(), 0).categories.value(1); };
        QCOMPARE(secondWord(), QStringLiteral("first second"));
        a.reopen();
        QCOMPARE(secondWord(), QStringLiteral("first second"));
        QCOMPARE(firstWord(), longer.left(256));
        // the words told once are not told again by a visit that changes only a number
        a.visit([](const Cells &t) { type(t, 2, 1, QStringLiteral("7")); });
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(1), 7.0);
    }


    // A label is told when it is newly cut, whatever the number of cut labels is: one that was cut when the sheet was opened is not told again; shortening it while cutting another is told; a visit
    // that changes only a number says nothing.
    static void aLabelNewlyCutIsToldByTheLabelAndNotByTheCount(A &a)
    {
        firstVisit(a);
        const QString first(300, QLatin1Char('f')), second(300, QLatin1Char('s'));
        auto told = [&](const Cells &t) {
            auto *dlg = t.dialog();
            dlg->accept();
            QTRY_VERIFY(dlg->isVisible());
            QTRY_VERIFY2(dlg->notice().contains(QStringLiteral("longer than 256 characters")), qPrintable(dlg->notice()));
        };
        // one cut word, told and kept
        a.visit([&](const Cells &t) { type(t, 1, 0, first); told(t); });
        // the sheet opens with that word cut: another visit that changes a number says nothing, and keeps it
        a.visit([&](const Cells &t) {
            type(t, 2, 1, QStringLiteral("7"));
            t.dialog()->accept();
            QVERIFY(!t.dialog()->isVisible());   // (Done was accepted at once)
        });
        // that word made short and another made long in the same visit: the count of cut words is the same, the new one is told
        const int before = a.steps();
        a.visit([&](const Cells &t) {
            type(t, 1, 0, QStringLiteral("short"));
            type(t, 2, 0, second);
            told(t);
            QCOMPARE(a.steps(), before);
        });
        QCOMPARE(chartSeriesAt(a.chart(), 0).categories.value(0), QStringLiteral("short"));
        QCOMPARE(chartSeriesAt(a.chart(), 0).categories.value(1), second.left(256));
        // and the word kept cut is not told again by a visit that makes another one short
        a.visit([&](const Cells &t) {
            type(t, 1, 0, QStringLiteral("shorter"));
            t.dialog()->accept();
            QVERIFY(!t.dialog()->isVisible());
        });
    }

    // Cancel and Esc after edits change nothing; Undo, Redo, Undo again is the same chart each time.
    static void cancelEscAndUndoRedoUndo(A &a)
    {
        firstVisit(a);
        const QByteArray book = a.book();
        const int steps = a.steps();
        a.visit([](const Cells &t) { type(t, 2, 1, QStringLiteral("99")); }, false);
        a.visit([](const Cells &t) {
            type(t, 2, 1, QStringLiteral("99"));
            QTest::keyClick(t.dialog(), Qt::Key_Escape);
            QVERIFY(!t.dialog()->isVisible());
        });
        QCOMPARE(a.book(), book);
        QCOMPARE(a.steps(), steps);
        const double was = chartSeriesAt(a.chart(), 0).values.value(1);
        a.visit([](const Cells &t) { type(t, 2, 1, QStringLiteral("=B2*3")); });
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(1), 15.0);
        a.undo();
        QCOMPARE(a.book(), book);
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(1), was);
        a.redo();
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(1), 15.0);
        a.undo();
        QCOMPARE(a.book(), book);
        QCOMPARE(chartSeriesAt(a.chart(), 0).values.value(1), was);
    }

    // For the check on the reference machine (only when JO_REF_DIR names a folder): the file of a chart whose number is a formula, grown by one series, saved by the app, with the Edit Data's step of it.
    static void aGrownChartWithAFormulaIsSavedForTheReferenceCheck(A &a)
    {
        const QString dir = qEnvironmentVariable("JO_REF_DIR");
        if (dir.isEmpty()) QSKIP("set JO_REF_DIR for the reference files");
        firstVisit(a);
        a.visit([](const Cells &t) {
            type(t, 3, 1, QStringLiteral("=SUM(B2:B3)"));
            type(t, 0, 3, QStringLiteral("Total"));
            type(t, 1, 3, QStringLiteral("=B2+C2"));
            type(t, 2, 3, QStringLiteral("=B3+C3"));
            type(t, 3, 3, QStringLiteral("=B4+C4"));
            type(t, 4, 0, QStringLiteral("Q4"));   // (and one category more)
            type(t, 4, 1, QStringLiteral("4"));
            type(t, 4, 2, QStringLiteral("3"));
            type(t, 4, 3, QStringLiteral("=B5+C5"));
        });
        QCOMPARE(chartSeriesCount(a.chart()), 3);
        QCOMPARE(int(chartSeriesAt(a.chart(), 0).values.size()), 4);
        QVERIFY(a.saveTo(dir + QStringLiteral("/chart-grown") + a.ending()));
    }

    // The panel marks the cells the chart reads, names them in a sentence, and the first column is wide enough for its words.
    static void thePanelMarksTheCellsAndTheFirstColumnHoldsItsWords(A &a)
    {
        a.made();
        // (the first visit changes a number and is accepted: what the panel shows next is what the saved workbook holds)
        a.visit([](const Cells &t) { type(t, 1, 1, QStringLiteral("5")); });
        a.visit([](const Cells &t) {
            auto *dlg = t.dialog();
            QStringList ranges = dlg->readRanges();
            ranges.sort();
            QCOMPARE(ranges, (QStringList{QStringLiteral("A2:A4"), QStringLiteral("B1"), QStringLiteral("B2:B4"), QStringLiteral("C1"), QStringLiteral("C2:C4")}));
            const QLabel *sentence = dlg->findChild<QLabel *>(QStringLiteral("chartSheetReads"));
            QVERIFY(sentence);
            QVERIFY2(sentence->text().contains(QStringLiteral("B2:B4")) && sentence->text().contains(QStringLiteral("A2:A4")), qPrintable(sentence->text()));
            QVERIFY(dlg->pane()->view()->pointMarks().size() >= 5);
            // (the width the sheet keeps for the first column, in characters, is more than its widest words, "Category 1", have)
            const auto *view = dlg->pane()->view();
            Q_UNUSED(view);
            const auto runs = t.session()->calculation()->columnRuns(0, 0, 0);
            QVERIFY(!runs.empty());
            QVERIFY2(runs.front().width >= QStringLiteral("Category 1").size() + 2, qPrintable(QString::number(runs.front().width)));
        }, false);
    }
};

// A chart made in the program A, grown in its sheet with a formula, copied, and pasted into the program B: what arrives is a chart with the same workbook (the formula and the grown block) whose Edit Data
// is the sheet, and what the paste said.
// What the clipboard holds, put in a folder and taken out again (a copy made in one program's test run and pasted in another's: each run has a clipboard of its own).
inline void clipboardToFolder(const QString &dir)
{
    const QMimeData *m = QApplication::clipboard()->mimeData();
    QStringList formats;
    if (m) formats = m->formats();
    QFile list(QDir(dir).filePath(QStringLiteral("formats.txt")));
    QVERIFY(list.open(QIODevice::WriteOnly | QIODevice::Truncate));
    list.write(formats.join(QLatin1Char('\n')).toUtf8());
    for (int i = 0; i < formats.size(); ++i) {
        QFile f(QDir(dir).filePath(QStringLiteral("format%1.bin").arg(i)));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(m->data(formats[i]));
    }
}

inline void clipboardFromFolder(const QString &dir)
{
    QFile list(QDir(dir).filePath(QStringLiteral("formats.txt")));
    QVERIFY(list.open(QIODevice::ReadOnly));
    const QStringList formats = QString::fromUtf8(list.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    auto *m = new QMimeData;
    for (int i = 0; i < formats.size(); ++i) {
        QFile f(QDir(dir).filePath(QStringLiteral("format%1.bin").arg(i)));
        QVERIFY(f.open(QIODevice::ReadOnly));
        m->setData(formats[i], f.readAll());
    }
    QApplication::clipboard()->setMimeData(m);
}

// A chart made in the program A, grown in its sheet with a formula, copied, and pasted into the program B: what arrives is a chart with the same workbook (the formula and the grown block) whose Edit Data
// is the sheet.
template <class A>
struct ChartPasteScenarios {
    using Cells = SheetCells;
    // A chart made, then grown by a formula, a series, and a point; returns the workbook it keeps.
    static QByteArray grown(A &a)
    {
        a.made();
        a.visit([](const Cells &t) {
            t.item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)"));
            t.item(0, 3)->setText(QStringLiteral("Extra"));
            t.item(1, 3)->setText(QStringLiteral("9"));
            t.item(2, 3)->setText(QStringLiteral("8"));
            t.item(3, 3)->setText(QStringLiteral("7"));
            t.item(4, 0)->setText(QStringLiteral("Q4"));
            t.item(4, 1)->setText(QStringLiteral("4"));
            t.item(4, 2)->setText(QStringLiteral("3"));
            t.item(4, 3)->setText(QStringLiteral("6"));
        });
        return a.sheetBook();
    }
    // What the pasted chart is, in the program that has it.
    template <class B>
    static void arrived(B &b, const QByteArray &fromBook)
    {
        QCOMPARE(b.chartCount(), 1);
        QVERIFY2(b.info().valid, "the pasted chart is a chart");
        const office::Chart now = b.chart();
        QCOMPARE(chartSeriesCount(now), 3);
        QCOMPARE(chartSeriesAt(now, 2).name, QStringLiteral("Extra"));
        QCOMPARE(chartSeriesAt(now, 2).values, (QVector<double>{9, 8, 7, 6}));
        QCOMPARE(b.sheetBook(), fromBook);
        QVERIFY(bookPart(b.sheetBook()).contains("SUM(B2:B3)"));
        QVERIFY(b.info().dataInSheet);
        int shown = 0;
        b.visit([&shown](const Cells &t) {
            ++shown;
            QCOMPARE(t.text(0, 3), QStringLiteral("Extra"));
            QCOMPARE(t.text(4, 0), QStringLiteral("Q4"));
        }, false);
        QCOMPARE(shown, 1);
    }
    static void inAnotherWindowOfTheSameProgram(A &a, A &b)
    {
        const QByteArray book = grown(a);
        QVERIFY(bookPart(book).contains("SUM(B2:B3)"));
        QCOMPARE(b.chartCount(), 0);
        a.copyChart();
        b.pasteChart();
        arrived(b, book);
    }
    // The copy side of a pair of programs (the folder holds the clipboard and the workbook), and the paste side.
    static void copyOut(A &a, const QString &dir)
    {
        const QByteArray book = grown(a);
        a.copyChart();
        clipboardToFolder(dir);
        QFile f(QDir(dir).filePath(QStringLiteral("book.xlsx")));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(book);
    }
    static void pasteIn(A &b, const QString &dir)
    {
        clipboardFromFolder(dir);
        QFile f(QDir(dir).filePath(QStringLiteral("book.xlsx")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray book = f.readAll();
        QCOMPARE(b.chartCount(), 0);
        b.pasteChart();
        arrived(b, book);
    }
};

} // namespace jp::testing
