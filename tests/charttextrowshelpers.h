#pragma once
// The tests of Format Chart Text and of Add Series, Remove Series, and Swap Rows and Columns on a chart whose numbers are in a workbook kept with it, the same in JeffWrite, JeffDeck, and JeffPub
// (a side A as in tests/chartgrowthhelpers.h, which also has changeChart(fn), the chart changed as one step outside any dialog, and refreshed(), the window's commands brought up to date).

#include "app/chartdesign.h"
#include "app/chartdialogs.h"
#include "sheet/chartedit.h"
#include "sheet/chartembed.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "io/zip.h"
#include "withdialog.h"

#include "app/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QKeyEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QScopeGuard>
#include <QtTest>

namespace jp::testing {

template <class A>
struct ChartTextRowsScenarios {
    using Part = office::sheet::ChartTextPart;

    static office::ChartFont look(A &a, Part part) { return office::sheet::textLookOf(a.chart(), part); }

    // The chart with every element that has text on show: a title, a title for each axis, the legend, and the labels of the points.
    static void showEveryElement(A &a)
    {
        QVERIFY(a.changeChart([](office::Chart *c) {
            office::sheet::setChartTitle(c, office::sheet::TitleMode::Above);
            office::sheet::setChartTitleText(c, QStringLiteral("Sales"));
            office::sheet::setAxisTitleText(c, true, QStringLiteral("Months"));
            office::sheet::setAxisTitleText(c, false, QStringLiteral("Amount"));
            office::sheet::setLegend(c, QStringLiteral("r"));
            office::sheet::setDataLabels(c, true);
        }));
        QVERIFY(a.refreshed());
    }

    static int indexOf(QDialog *d, Part part)
    {
        auto *dialog = static_cast<FormatChartTextDialog *>(d);
        for (int i = 0; i < dialog->partsShown(); ++i)
            if (dialog->partAt(i) == int(part)) return i;
        return -1;
    }

    // Each element's text look is set on its own in one dialog and one step: the others keep what they had, Undo and Redo move them together, and the saved file reads back the same looks.
    static void eachElementsTextLookIsSetOnItsOwn(A &a)
    {
        a.madeFresh();
        showEveryElement(a);
        const office::ChartFont before = look(a, Part::Legend);
        QVERIFY(a.enabled("chartdesign.formatText", true));
        const int steps = a.steps();
        // (a visit that changes nothing is no step)
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            QCOMPARE(static_cast<FormatChartTextDialog *>(d)->partsShown(), office::sheet::kChartTextParts);
        });
        QCOMPARE(a.steps(), steps);
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            QCOMPARE(dialog->partsShown(), office::sheet::kChartTextParts);
            dialog->choosePart(indexOf(d, Part::Title));
            dialog->setSize(22);
            dialog->setBold(1);
            dialog->setFamily(QStringLiteral("Courier New"));
            dialog->choosePart(indexOf(d, Part::AxisTitleH));
            dialog->setItalic(1);
            dialog->setSize(13);
            dialog->choosePart(indexOf(d, Part::AxisTitleV));
            dialog->setColor(QColor(0x20, 0x40, 0xC0));
            dialog->choosePart(indexOf(d, Part::AxisLabelsH));
            dialog->setSize(9);
            dialog->choosePart(indexOf(d, Part::AxisLabelsV));
            dialog->setSize(11);
            dialog->setBold(1);
            dialog->choosePart(indexOf(d, Part::Legend));
            dialog->setItalic(1);
            dialog->setSize(8);
            dialog->choosePart(indexOf(d, Part::DataLabels));
            dialog->setColor(QColor(0x00, 0x80, 0x30));
            dialog->setSize(7);
            // (what was set shows when the element is chosen again)
            dialog->choosePart(indexOf(d, Part::Title));
            QCOMPARE(dialog->look().size, 22.0);
            QCOMPARE(dialog->look().bold, 1);
        });
        QCOMPARE(a.steps(), steps + 1);
        auto checkAll = [&a](const QString &when) {
            const office::ChartFont title = look(a, Part::Title), titleH = look(a, Part::AxisTitleH), titleV = look(a, Part::AxisTitleV), labelsH = look(a, Part::AxisLabelsH),
                                    labelsV = look(a, Part::AxisLabelsV), legend = look(a, Part::Legend), labels = look(a, Part::DataLabels);
            QVERIFY2(title.size == 22 && title.bold == 1 && title.family == QLatin1String("Courier New") && title.italic < 0 && !title.color.isValid(), qPrintable(when + QStringLiteral(": title")));
            QVERIFY2(titleH.size == 13 && titleH.italic == 1 && titleH.bold < 0 && titleH.family.isEmpty(), qPrintable(when + QStringLiteral(": horizontal axis title")));
            QVERIFY2(titleV.color == QColor(0x20, 0x40, 0xC0) && titleV.size == 0 && titleV.italic < 0, qPrintable(when + QStringLiteral(": vertical axis title")));
            QVERIFY2(labelsH.size == 9 && labelsH.bold < 0 && !labelsH.color.isValid(), qPrintable(when + QStringLiteral(": horizontal axis labels")));
            QVERIFY2(labelsV.size == 11 && labelsV.bold == 1, qPrintable(when + QStringLiteral(": vertical axis labels")));
            QVERIFY2(legend.size == 8 && legend.italic == 1 && legend.bold < 0, qPrintable(when + QStringLiteral(": legend")));
            QVERIFY2(labels.color == QColor(0x00, 0x80, 0x30) && labels.size == 7 && labels.bold < 0, qPrintable(when + QStringLiteral(": data labels")));
        };
        checkAll(QStringLiteral("after the dialog"));
        // (With JO_SHOT_DIR set: the file as saved, for the other suite to open, and the dialog in the dark look.)
        if (const QString shots = qEnvironmentVariable("JO_SHOT_DIR"); !shots.isEmpty()) {
            QVERIFY(a.saveTo(shots + QStringLiteral("/chart-text-looks") + a.ending()));
            for (const bool dark : {false, true}) {
                jp::applyUiTheme(dark ? 2 : 1);
                const auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
                withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
                    static_cast<FormatChartTextDialog *>(d)->choosePart(indexOf(d, Part::Legend));
                    QApplication::processEvents();
                    QVERIFY(d->grab().save(shots + (dark ? QStringLiteral("/chart-text-dialog-dark") : QStringLiteral("/chart-text-dialog-light")) + a.ending() + QStringLiteral(".png")));
                }, false);
            }
        }
        QCOMPARE(a.chart().title.text, QStringLiteral("Sales"));   // (the words are as they were)
        a.undo();
        QCOMPARE(look(a, Part::Legend).size, before.size);
        QCOMPARE(look(a, Part::Title).size, 0.0);
        a.redo();
        checkAll(QStringLiteral("after redo"));
        a.reopen();
        checkAll(QStringLiteral("after save and open"));
        // the same dialog on the opened file shows what was kept
        QVERIFY(a.enabled("chartdesign.formatText", true));
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            dialog->choosePart(indexOf(d, Part::AxisLabelsV));
            QCOMPARE(dialog->look().size, 11.0);
            QCOMPARE(dialog->look().bold, 1);
        }, false);
    }

    // Issue 400: the look of an axis's title or labels set alone (no other element changed) is applied as one step, Undo takes it back, and the dialog opened again shows it.
    static void anAxisElementsTextLookSetAloneIsApplied(A &a)
    {
        a.madeFresh();
        showEveryElement(a);
        QVERIFY(a.enabled("chartdesign.formatText", true));
        const int steps = a.steps();
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            dialog->choosePart(indexOf(d, Part::AxisTitleH));
            dialog->setSize(7);
        });
        QCOMPARE(a.steps(), steps + 1);
        QCOMPARE(look(a, Part::AxisTitleH).size, 7.0);
        QVERIFY(a.refreshed());
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            dialog->choosePart(indexOf(d, Part::AxisTitleH));
            QCOMPARE(dialog->look().size, 7.0);
            dialog->choosePart(indexOf(d, Part::AxisLabelsV));
            dialog->setBold(1);
        });
        QCOMPARE(a.steps(), steps + 2);
        QCOMPARE(look(a, Part::AxisLabelsV).bold, 1);
        QCOMPARE(look(a, Part::AxisTitleH).size, 7.0);
        a.undo();
        QCOMPARE(look(a, Part::AxisLabelsV).bold, -1);
        QCOMPARE(look(a, Part::AxisTitleH).size, 7.0);
        a.undo();
        QCOMPARE(look(a, Part::AxisTitleH).size, 0.0);
    }

    // Issue 435: Bold and Italic show what is drawn (two states), for every element the window lists: a table of the elements against the resolver the drawing uses, with the title and the axis
    // titles drawn bold by default, a legend that is not, a title whose text properties say bold off (read back from a saved file), and a chart whose own text is bold. Switching the element refreshes.
    static QCheckBox *box(QDialog *d, const char *name) { return d->findChild<QCheckBox *>(QString::fromLatin1(name)); }

    static void checkBoxesAgainstResolver(const office::Chart &chart, const QString &when)
    {
        FormatChartTextDialog dialog(chart, int(Part::Title));
        QVERIFY(dialog.partsShown() >= 5);
        for (int i = 0; i < dialog.partsShown(); ++i) {
            const Part part = Part(dialog.partAt(i));
            dialog.choosePart(i);
            QCheckBox *bold = box(&dialog, "chartTextBold"), *italic = box(&dialog, "chartTextItalic");
            QVERIFY(bold && italic);
            QVERIFY2(!bold->isTristate() && !italic->isTristate(), qPrintable(when));
            const QString what = when + QStringLiteral(": ") + FormatChartTextDialog::partName(int(part));
            QVERIFY2(bold->isChecked() == office::sheet::textPartDrawnBold(chart, part), qPrintable(what + QStringLiteral(" bold")));
            QVERIFY2(italic->isChecked() == office::sheet::textPartDrawnItalic(chart, part), qPrintable(what + QStringLiteral(" italic")));
        }
    }

    static void theBoxesShowWhatTheChartDraws(A &a)
    {
        a.madeFresh();
        showEveryElement(a);
        office::Chart chart = a.chart();
        checkBoxesAgainstResolver(chart, QStringLiteral("as made"));
        {
            // (what the table must come to, from the rules themselves: titles bold, the rest not)
            FormatChartTextDialog dialog(chart, int(Part::Title));
            for (int i = 0; i < dialog.partsShown(); ++i) {
                dialog.choosePart(i);
                const Part part = Part(dialog.partAt(i));
                const bool titled = part == Part::Title || part == Part::AxisTitleH || part == Part::AxisTitleV;
                QCOMPARE(box(&dialog, "chartTextBold")->isChecked(), titled);
                QVERIFY(!box(&dialog, "chartTextItalic")->isChecked());
                // (switching back and forth shows the same)
                dialog.choosePart((i + 1) % dialog.partsShown());
                dialog.choosePart(i);
                QCOMPARE(box(&dialog, "chartTextBold")->isChecked(), titled);
            }
            // (each element's own setting shows when it is chosen)
            dialog.choosePart(indexOf(&dialog, Part::Title));
            box(&dialog, "chartTextBold")->click();
            QVERIFY(!box(&dialog, "chartTextBold")->isChecked());
            dialog.choosePart(indexOf(&dialog, Part::Legend));
            QVERIFY(!box(&dialog, "chartTextBold")->isChecked());
            box(&dialog, "chartTextItalic")->click();
            dialog.choosePart(indexOf(&dialog, Part::Title));
            QVERIFY(!box(&dialog, "chartTextBold")->isChecked());
            QVERIFY(!box(&dialog, "chartTextItalic")->isChecked());
            dialog.choosePart(indexOf(&dialog, Part::Legend));
            QVERIFY(box(&dialog, "chartTextItalic")->isChecked());
        }
        // A look from a file that says bold off (on a title that is drawn bold otherwise), and one that says bold on.
        QVERIFY(a.changeChart([](office::Chart *c) {
            office::ChartFont off, on;
            off.bold = 0;
            on.bold = 1;
            on.italic = 1;
            office::sheet::setTextLook(c, Part::AxisTitleH, off);
            office::sheet::setTextLook(c, Part::AxisLabelsV, on);
        }));
        QVERIFY(a.refreshed());
        a.reopen();
        chart = a.chart();
        QCOMPARE(look(a, Part::AxisTitleH).bold, 0);
        checkBoxesAgainstResolver(chart, QStringLiteral("opened from a file"));
        {
            FormatChartTextDialog dialog(chart, int(Part::AxisTitleH));
            QVERIFY(!box(&dialog, "chartTextBold")->isChecked());
            dialog.choosePart(indexOf(&dialog, Part::AxisLabelsV));
            QVERIFY(box(&dialog, "chartTextBold")->isChecked() && box(&dialog, "chartTextItalic")->isChecked());
        }
        // The chart's own text bold and italic: every element not saying otherwise shows both.
        chart.font.bold = 1;
        chart.font.italic = 1;
        checkBoxesAgainstResolver(chart, QStringLiteral("the chart's text bold"));
        FormatChartTextDialog dialog(chart, int(Part::Legend));
        QVERIFY(box(&dialog, "chartTextBold")->isChecked() && box(&dialog, "chartTextItalic")->isChecked());
        dialog.choosePart(indexOf(&dialog, Part::AxisTitleH));
        QVERIFY(!box(&dialog, "chartTextBold")->isChecked());   // (its own look says off)
    }

    static QMap<QString, QByteArray> chartPartsSaved(A &a, const QString &name)
    {
        QTemporaryDir out;
        QMap<QString, QByteArray> chartParts;
        const QString path = out.filePath(name + a.ending());
        if (!a.saveTo(path)) return chartParts;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return chartParts;
        QMap<QString, QByteArray> parts;
        if (!readZip(file.readAll(), parts)) return chartParts;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it)
            if (it.key().contains(QStringLiteral("charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) chartParts.insert(it.key(), it.value());
        if (!chartParts.isEmpty()) return chartParts;
        // A file of JeffPub's own kind keeps the chart inside its page: every part of the file then. Each save writes the time it was made (props.modified, to the second) into
        // document.json, so two saves of one untouched document differ by that one field when a second ticks between them; it is the only thing left out, and everything else compares.
        const QByteArray content = parts.value(QStringLiteral("document.json"));
        QJsonObject root = QJsonDocument::fromJson(content).object();
        if (root.contains(QLatin1String("props"))) {
            QJsonObject props = root.value(QLatin1String("props")).toObject();
            props.remove(QLatin1String("modified"));
            root.insert(QLatin1String("props"), props);
            parts.insert(QStringLiteral("document.json"), QJsonDocument(root).toJson(QJsonDocument::Compact));
        }
        return parts;
    }

    // One click turns a drawn-bold title off and a not-bold legend on, each as one step; Undo and Redo move the boxes of the window opened again; the window opened and closed with OK and nothing
    // touched changes nothing, not the chart and not the file.
    static void oneClickChangesBoldAndAVisitThatTouchesNothingChangesNothing(A &a)
    {
        a.madeFresh();
        showEveryElement(a);
        QVERIFY(a.enabled("chartdesign.formatText", true));
        const office::Chart before = a.chart();
        const QMap<QString, QByteArray> fileBefore = chartPartsSaved(a, QStringLiteral("before"));
        QVERIFY(!fileBefore.isEmpty());
        int steps = a.steps();
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            for (int i = 0; i < dialog->partsShown(); ++i) {   // (looked at, not changed)
                dialog->choosePart(i);
                QVERIFY(box(d, "chartTextBold") && box(d, "chartTextItalic"));
            }
        });
        QCOMPARE(a.steps(), steps);
        QVERIFY(office::writeChartPart(a.chart()) == office::writeChartPart(before));   // (the model as the chart part writes it)
        QCOMPARE(chartPartsSaved(a, QStringLiteral("after")), fileBefore);
        QCOMPARE(look(a, Part::Title).bold, -1);
        // One click on the checked Bold of the title.
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            dialog->choosePart(indexOf(d, Part::Title));
            QVERIFY(box(d, "chartTextBold")->isChecked());
            box(d, "chartTextBold")->click();
            QVERIFY(!box(d, "chartTextBold")->isChecked());
        });
        QCOMPARE(a.steps(), steps + 1);
        QCOMPARE(look(a, Part::Title).bold, 0);
        QCOMPARE(look(a, Part::Legend).bold, -1);
        // One click on the unchecked Bold of the legend.
        withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
            auto *dialog = static_cast<FormatChartTextDialog *>(d);
            dialog->choosePart(indexOf(d, Part::Title));
            QVERIFY(!box(d, "chartTextBold")->isChecked());   // (the window shows what the step made)
            dialog->choosePart(indexOf(d, Part::Legend));
            QVERIFY(!box(d, "chartTextBold")->isChecked());
            box(d, "chartTextBold")->click();
            QVERIFY(box(d, "chartTextBold")->isChecked());
        });
        QCOMPARE(a.steps(), steps + 2);
        QCOMPARE(look(a, Part::Legend).bold, 1);
        QCOMPARE(look(a, Part::Title).bold, 0);
        auto boxesAre = [&](bool title, bool legend, const QString &when) {
            withDialog([&] { a.act("chartdesign.formatText")->trigger(); }, QStringLiteral("formatChartTextDialog"), [&](QDialog *d) {
                auto *dialog = static_cast<FormatChartTextDialog *>(d);
                dialog->choosePart(indexOf(d, Part::Title));
                QVERIFY2(box(d, "chartTextBold")->isChecked() == title, qPrintable(when + QStringLiteral(": title")));
                dialog->choosePart(indexOf(d, Part::Legend));
                QVERIFY2(box(d, "chartTextBold")->isChecked() == legend, qPrintable(when + QStringLiteral(": legend")));
            });
        };
        boxesAre(false, true, QStringLiteral("after both clicks"));
        a.undo();
        QVERIFY(a.refreshed());
        boxesAre(false, false, QStringLiteral("after one Undo"));
        a.undo();
        QVERIFY(a.refreshed());
        boxesAre(true, false, QStringLiteral("after two Undos"));
        QVERIFY(office::writeChartPart(a.chart()) == office::writeChartPart(before));
        a.redo();
        QVERIFY(a.refreshed());
        boxesAre(false, false, QStringLiteral("after one Redo"));
        a.redo();
        QVERIFY(a.refreshed());
        boxesAre(false, true, QStringLiteral("after two Redos"));
        QCOMPARE(a.steps(), steps + 2);
    }

    // The look set on each element is kept by a save in the OpenDocument kind of the program (.odt or .odp) and read back: every element's look, as set.
    static void eachElementsTextLookSurvivesTheOpenDocumentFile(A &a, const QString &ending)
    {
        a.madeFresh();
        showEveryElement(a);
        office::ChartFont f;
        f.size = 18;
        f.bold = 1;
        f.italic = 1;
        f.color = QColor(0x20, 0x40, 0xC0);
        f.family = QStringLiteral("Courier New");
        QVERIFY(a.changeChart([&f](office::Chart *c) {
            for (int i = 0; i < office::sheet::kChartTextParts; ++i) office::sheet::setTextLook(c, Part(i), f);
        }));
        QVERIFY(a.refreshed());
        a.reopenAs(ending);
        // (the opened file's chart as its own kind of file saves it again: the chart of any file is read the same way)
        QTemporaryDir out;
        const QString path = out.filePath(QStringLiteral("again") + a.ending());
        QVERIFY(a.saveTo(path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(file.readAll(), parts));
        office::Chart chart;
        bool found = false;
        for (auto it = parts.cbegin(); it != parts.cend() && !found; ++it)
            if (it.key().contains(QStringLiteral("charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) found = office::readChart(it.value(), office::Theme(), office::ColorMap(), &chart);
        QVERIFY2(found, qPrintable(ending + QStringLiteral(": no chart in the file saved again")));
        QStringList lost;
        for (int i = 0; i < office::sheet::kChartTextParts; ++i) {
            const office::ChartFont g = office::sheet::textLookOf(chart, Part(i));
            if (!(g.size == 18 && g.bold == 1 && g.italic == 1 && g.color == f.color && g.family == f.family))
                lost << QStringLiteral("element %1: size %2 bold %3 italic %4 color %5 family %6").arg(i).arg(g.size).arg(g.bold).arg(g.italic).arg(g.color.name(), g.family);
        }
        QVERIFY2(lost.isEmpty(), qPrintable(ending + QStringLiteral(" lost: ") + lost.join(QStringLiteral("; "))));
    }

    // The numbers the chart stores and the cells of its workbook hold: the same.
    static void storedValuesAgreeWithTheWorkbook(A &a, const QString &when)
    {
        const office::Chart c = a.chart();
        office::sheet::ChartData cells;
        const QString why = office::sheet::embeddedChartProblem(c, a.book(), &cells);
        QVERIFY2(why.isEmpty(), qPrintable(when + QStringLiteral(": ") + why));
        const QVector<office::ChartSeries> series = office::sheet::chartAllSeries(c);
        QCOMPARE(int(series.size()), int(cells.values.size()));
        for (int k = 0; k < series.size(); ++k) {
            QVERIFY2(series[k].values == cells.values[k], qPrintable(when + QStringLiteral(": values of series %1").arg(k)));
            QCOMPARE(series[k].name, cells.seriesNames[k]);
            QCOMPARE(series[k].categories, cells.categories);
        }
    }

    // (With JO_SHOT_DIR set: the file as saved, for another program to open and read the same numbers from.)
    static void saveForOtherSuite(A &a, const QString &name)
    {
        if (const QString shots = qEnvironmentVariable("JO_SHOT_DIR"); !shots.isEmpty()) QVERIFY(a.saveTo(shots + QLatin1Char('/') + name + a.ending()));
    }

    static int seriesCount(A &a) { return int(a.info().data.seriesNames.size()); }

    // Add, remove, and swap on a chart that reads a workbook: one step each, the cells and the chart's stored values change together, and Undo gives both back.
    static void rowsOfAWorkbookChartAreAddedRemovedAndSwapped(A &a)
    {
        a.made();
        showEveryElement(a);
        QVERIFY(!a.chart().externalDataId.isEmpty());
        const QByteArray book0 = a.book();
        const int points = int(a.info().data.categories.size());
        QCOMPARE(seriesCount(a), 2);
        QVERIFY(a.enabled("chartdesign.addSeries", true));
        QVERIFY(a.enabled("chartdesign.removeSeries", true));
        QVERIFY(a.enabled("chartdesign.switch", true));
        // Add Series
        int steps = a.steps();
        a.act("chartdesign.addSeries")->trigger();
        QVERIFY(a.refreshed());
        QCOMPARE(a.steps(), steps + 1);
        QCOMPARE(seriesCount(a), 3);
        QCOMPARE(a.info().data.seriesNames.last(), QStringLiteral("Series 3"));
        QCOMPARE(a.info().data.values.last(), QVector<double>(points, 0.0));
        QVERIFY(a.book() != book0);
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after add"));
        saveForOtherSuite(a, QStringLiteral("rows-after-add"));
        QCOMPARE(office::sheet::chartBookIsMarked(a.book()), office::sheet::chartBookIsMarked(book0));
        a.undo();
        QCOMPARE(seriesCount(a), 2);
        QCOMPARE(a.book(), book0);
        a.redo();
        QCOMPARE(seriesCount(a), 3);
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after redo of add"));
        // Remove Series: the first one goes, the later ones move over, and the last one's cells are empty
        const office::sheet::ChartData withThree = a.info().data;
        steps = a.steps();
        withDialog([&] { a.act("chartdesign.removeSeries")->trigger(); }, QStringLiteral("removeSeriesDialog"), [](QDialog *d) {
            auto *list = d->findChild<QComboBox *>(QStringLiteral("removeSeriesChoice"));
            QVERIFY(list);
            QCOMPARE(list->count(), 3);
            list->setCurrentIndex(0);
        });
        QVERIFY(a.refreshed());
        QCOMPARE(a.steps(), steps + 1);
        QCOMPARE(seriesCount(a), 2);
        QCOMPARE(a.info().data.seriesNames, QStringList() << withThree.seriesNames[1] << withThree.seriesNames[2]);
        QCOMPARE(a.info().data.values, QVector<QVector<double>>() << withThree.values[1] << withThree.values[2]);
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after remove"));
        saveForOtherSuite(a, QStringLiteral("rows-after-remove"));
        a.undo();
        QCOMPARE(seriesCount(a), 3);
        QCOMPARE(a.info().data.values, withThree.values);
        a.redo();
        // Swap Rows and Columns: the cells stay as they are, the references turn
        const QByteArray bookBeforeSwap = a.book();
        const office::sheet::ChartData before = a.info().data;
        steps = a.steps();
        a.act("chartdesign.switch")->trigger();
        QVERIFY(a.refreshed());
        QCOMPARE(a.steps(), steps + 1);
        QCOMPARE(a.book(), bookBeforeSwap);
        QCOMPARE(a.info().data.seriesNames, before.categories);
        QCOMPARE(a.info().data.categories, before.seriesNames);
        QCOMPARE(int(a.info().data.values.size()), points);
        for (int k = 0; k < points; ++k)
            for (int l = 0; l < before.values.size(); ++l) QCOMPARE(a.info().data.values[k].value(l), before.values[l].value(k));
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after swap"));
        saveForOtherSuite(a, QStringLiteral("rows-after-swap"));
        a.undo();
        QCOMPARE(a.info().data.seriesNames, before.seriesNames);
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after undo of swap"));
        a.redo();
        a.reopen();
        QCOMPARE(a.info().data.seriesNames, before.categories);
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after save and open"));
        // (the cells the last series had are given up empty: a series added after a removal goes into them)
        a.made();
        showEveryElement(a);
        withDialog([&] { a.act("chartdesign.removeSeries")->trigger(); }, QStringLiteral("removeSeriesDialog"), [](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("removeSeriesChoice"))->setCurrentIndex(0);
        });
        QVERIFY(a.refreshed());
        QCOMPARE(seriesCount(a), 1);
        a.act("chartdesign.addSeries")->trigger();
        QVERIFY(a.refreshed());
        QCOMPARE(seriesCount(a), 2);
        QCOMPARE(a.info().data.values.last(), QVector<double>(points, 0.0));
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("after remove then add"));
    }

    // The limits are told: no series past the most a chart holds, and the last series stays.
    static void rowsStopAtTheLimitsAndSayWhy(A &a)
    {
        a.made();
        showEveryElement(a);
        while (seriesCount(a) < office::sheet::kMostChartSeries) {
            const int before = seriesCount(a);
            QVERIFY(a.enabled("chartdesign.addSeries", true));
            a.act("chartdesign.addSeries")->trigger();
            QVERIFY(a.refreshed());
            QCOMPARE(seriesCount(a), before + 1);
        }
        QVERIFY(a.enabled("chartdesign.addSeries", false));
        QVERIFY2(a.act("chartdesign.addSeries")->toolTip().contains(QString::number(office::sheet::kMostChartSeries)), qPrintable(a.act("chartdesign.addSeries")->toolTip()));
        QCOMPARE(seriesCount(a), office::sheet::kMostChartSeries);
        storedValuesAgreeWithTheWorkbook(a, QStringLiteral("at the most"));
        // (a chart of one series can't lose it)
        a.madeFresh();
        while (seriesCount(a) > 1) {
            QVERIFY(a.enabled("chartdesign.removeSeries", true));
            withDialog([&] { a.act("chartdesign.removeSeries")->trigger(); }, QStringLiteral("removeSeriesDialog"), [](QDialog *) {});
            QVERIFY(a.refreshed());
        }
        QVERIFY(a.enabled("chartdesign.removeSeries", false));
        QVERIFY(a.act("chartdesign.removeSeries")->toolTip().contains(QStringLiteral("at least one")));
    }

    // A chart that has no workbook behind it (its numbers are its own, as in a file another program made that keeps them in the chart) is added to, taken from, and swapped the same way. The window's
    // charts all keep a workbook, so the commands are asked of the shared code with a chart held by the test.
    static void rowsOfAFreshChartGoTheSameWay(A &)
    {
        struct Host : ChartDesignHost {
            office::Chart chart;
            int steps = 0;
            QString notice;
            QWidget *chartParent() override { return nullptr; }
            bool chartNow(office::Chart *out) override
            {
                *out = chart;
                return true;
            }
            office::Theme chartTheme() override { return office::Theme(); }
            bool changeChart(const QString &, const std::function<void(office::Chart *)> &edit) override
            {
                edit(&chart);
                ++steps;
                return true;
            }
            void chartNotice(const QString &, const QString &text, bool) override { notice = text; }
        } host;
        const office::sheet::ChartData first = office::sheet::sampleChartData();
        host.chart = office::sheet::chartOfData(office::sheet::ChartForm::Column, first, office::Theme());
        ChartDesign design(&host);
        auto dataNow = [&host] {
            office::sheet::ChartData d;
            const QString why = office::sheet::chartDataProblem(host.chart, &d);
            return why.isEmpty() ? d : office::sheet::ChartData();
        };
        QVERIFY(host.chart.externalDataId.isEmpty());
        QVERIFY(design.rowsProblem(office::sheet::ChartRowsEdit::AddSeries).isEmpty());
        QVERIFY(design.addSeries());
        QCOMPARE(host.steps, 1);
        office::sheet::ChartData d = dataNow();
        QCOMPARE(int(d.seriesNames.size()), int(first.seriesNames.size()) + 1);
        QCOMPARE(d.values.last(), QVector<double>(first.categories.size(), 0.0));
        QCOMPARE(d.values.mid(0, first.values.size()), first.values);
        QVERIFY(design.removeSeries(0));
        QCOMPARE(host.steps, 2);
        d = dataNow();
        QCOMPARE(d.seriesNames, (first.seriesNames + QStringList(d.seriesNames.last())).mid(1));
        QCOMPARE(d.values.first(), first.values.value(1));
        QVERIFY(design.switchRowsAndColumns());
        QCOMPARE(host.steps, 3);
        QCOMPARE(dataNow().seriesNames, first.categories);
        // (the limits are told here too)
        while (int(dataNow().values.size()) > 1) QVERIFY(design.removeSeries(0));
        QVERIFY(design.rowsProblem(office::sheet::ChartRowsEdit::RemoveSeries).contains(QStringLiteral("at least one")));
        const int steps = host.steps;
        QVERIFY(!design.removeSeries(0));
        QCOMPARE(host.steps, steps);
        QVERIFY(host.notice.contains(QStringLiteral("at least one")));
    }
    // One data point of a series is chosen (after the series), formatted on its own in the pane, moved with the keys, and reset, each as one step; the series and the other points keep their looks. The
    // chart is held by the test (the shared editor is the same in every app).
    static void aSingleDataPointIsChosenFormattedAndReset(A &)
    {
        struct Host : ChartDesignHost {
            office::Chart chart;
            int steps = 0;
            QWidget *chartParent() override { return nullptr; }
            bool chartNow(office::Chart *out) override
            {
                *out = chart;
                return true;
            }
            office::Theme chartTheme() override { return office::Theme(); }
            bool changeChart(const QString &, const std::function<void(office::Chart *)> &edit) override
            {
                office::Chart before = chart;
                edit(&chart);
                const bool same = office::writeChartPart(before) == office::writeChartPart(chart);
                if (!same) ++steps;
                return !same;
            }
            void chartNotice(const QString &, const QString &, bool) override {}
        } host;
        host.chart = office::sheet::chartOfData(office::sheet::ChartForm::Column, office::sheet::sampleChartData(), office::Theme());
        ChartDesign design(&host);
        design.refreshParts();
        // the chart area: no point to choose
        design.selectPoint(1);
        QCOMPARE(design.currentPoint(), -1);
        design.selectPart(2);
        QVERIFY(design.pointCount() > 2);
        design.selectPoint(1);
        QCOMPARE(design.currentPoint(), 1);
        QVERIFY(design.formatTitle() != QStringLiteral("Format Chart Part"));
        QVERIFY(design.selectionName().contains(QStringLiteral("2")));
        // the arrow keys move between points and stop at the ends; Esc goes back to the series
        QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier), left(QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier), esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QVERIFY(design.handleKey(&right));
        QCOMPARE(design.currentPoint(), 2);
        for (int i = 0; i < 50; ++i) design.handleKey(&right);
        QCOMPARE(design.currentPoint(), design.pointCount() - 1);
        for (int i = 0; i < 50; ++i) design.handleKey(&left);
        QCOMPARE(design.currentPoint(), 0);
        QVERIFY(design.handleKey(&esc));
        QCOMPARE(design.currentPoint(), -1);
        QVERIFY(!design.handleKey(&right));   // (no point chosen: the key is not used)
        // format the point in the pane: its own fill and line only
        design.selectPoint(1);
        const office::Chart before = host.chart;
        withDialog([&] { design.formatSelection(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 2);
            QCOMPARE(dialog->currentPoint(), 1);
            QVERIFY(dialog->windowTitle() != QStringLiteral("Format Chart Part"));
            dialog->setFill(QColor(0x11, 0x22, 0x33));
            dialog->setLineColor(QColor(0x44, 0x55, 0x66));
            dialog->setLineWidth(2);
        });
        QCOMPARE(host.steps, 1);
        const office::sheet::ChartPointFormat now = office::sheet::pointFormatOf(host.chart, 0, 1);
        QVERIFY(now.overridden);
        QCOMPARE(now.look.fill.name(), QStringLiteral("#112233"));
        QCOMPARE(now.look.line.color.name(), QStringLiteral("#445566"));
        QVERIFY(!office::sheet::pointFormatOf(host.chart, 0, 0).overridden);
        QVERIFY(!office::sheet::pointFormatOf(host.chart, 0, 2).overridden);
        QCOMPARE(office::sheet::partLookOf(host.chart, office::sheet::ChartPart::Series, 0).fill, office::sheet::partLookOf(before, office::sheet::ChartPart::Series, 0).fill);
        // saved and read again, the point keeps it
        office::Chart back;
        QString why;
        QVERIFY2(office::readChart(office::writeChartPart(host.chart), office::defaultTheme(), office::ColorMap(), &back, &why), qPrintable(why));
        QCOMPARE(office::sheet::pointFormatOf(back, 0, 1).look.fill.name(), QStringLiteral("#112233"));
        // Reset to Match Style on the point: one step, the point follows its series again, and a second reset is no step
        QCOMPARE(design.currentPoint(), 1);
        QVERIFY(design.resetSelectionToStyle());
        QCOMPARE(host.steps, 2);
        QVERIFY(!office::sheet::pointFormatOf(host.chart, 0, 1).overridden);
        QVERIFY(!design.resetSelectionToStyle());
        QCOMPARE(host.steps, 2);
        // a point past the series' points is not chosen
        design.selectPoint(design.pointCount() + 5);
        QCOMPARE(design.currentPoint(), design.pointCount() - 1);
    }
};

} // namespace jp::testing
