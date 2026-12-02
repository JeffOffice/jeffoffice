#pragma once
// For the tests of a chart made here and the small workbook behind it (sheet/chartbook.h): every kind of chart Insert offers, each with every case of data a person can type (the same list in the
// three apps' tests), and the check that the cells a chart's references name hold what the chart stores beside them, read back with the workbook reader.

#include "office/chart.h"
#include "office/package.h"
#include "sheet/cellref.h"
#include "sheet/chartops.h"
#include "sheet/sheetreader.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <QPair>
#include <QVector>

#include <cmath>
#include <functional>
#include <optional>

namespace jp::testing {

using jp::office::sheet::ChartData;
using jp::office::sheet::ChartForm;

inline bool ownFormIsXy(ChartForm form) { return form == ChartForm::Scatter || form == ChartForm::Bubble || form == ChartForm::Bubble3D; }
inline bool ownFormIsBubble(ChartForm form) { return form == ChartForm::Bubble || form == ChartForm::Bubble3D; }
inline bool ownFormIsStock(ChartForm form)
{
    return form == ChartForm::StockHighLowClose || form == ChartForm::StockOpenHighLowClose || form == ChartForm::StockVolumeHighLowClose || form == ChartForm::StockVolumeOpenHighLowClose;
}

// The cases of data, by name (the loop runs each of them for each kind of chart).
inline QStringList ownCaseNames()
{
    return {QStringLiteral("typical"),        QStringLiteral("emptyCells"),   QStringLiteral("negatives"),      QStringLiteral("dates"),           QStringLiteral("numbersAsText"),
            QStringLiteral("formulaText"),    QStringLiteral("newline"),      QStringLiteral("long600"),        QStringLiteral("controls"),        QStringLiteral("duplicateNames"),
            QStringLiteral("emptyNames"),     QStringLiteral("oneSeries"),    QStringLiteral("wide24x200"),     QStringLiteral("paddedAndMarkup")};
}

// The data of the case for the kind: what a person types into the grid after Insert. `applies` is false for a case the kind cannot hold (a stock chart's series are fixed in number, a scatter's and
// a bubble chart's words are numbers).
inline ChartData ownCaseData(ChartForm form, const QString &name, bool *applies)
{
    *applies = true;
    ChartData d = jp::office::sheet::sampleChartData(form);
    const bool xy = ownFormIsXy(form), bubble = ownFormIsBubble(form), stock = ownFormIsStock(form);
    // (the names of the series, as the grid lists them: a bubble chart's list of sizes between them has no name of its own)
    auto eachName = [&](const std::function<QString(int)> &make) {
        for (int i = 0; i < d.seriesNames.size(); ++i)
            if (!bubble || i % 2 == 0) d.seriesNames[i] = make(bubble ? i / 2 : i);
    };
    if (name == QLatin1String("typical")) return d;
    if (name == QLatin1String("emptyCells")) {
        if (xy) {
            *applies = false;
            return d;
        }
        d.categories[1] = QString();
        d.seriesNames[0] = QString();
        return d;
    }
    if (name == QLatin1String("negatives")) {
        for (int s = 0; s < d.values.size(); ++s)
            for (int i = 0; i < d.values[s].size(); ++i) d.values[s][i] = (i % 2 ? 1 : -1) * (0.5 + s + i * 1e-7) * (i == 2 ? 123456789.123 : 1);
        if (xy) {
            const QStringList xs = {QStringLiteral("-2"), QStringLiteral("-0.5"), QStringLiteral("0"), QStringLiteral("3.25")};
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = xs[i % xs.size()];
        }
        return d;
    }
    if (name == QLatin1String("dates")) {
        if (xy) {
            const QStringList xs = {QStringLiteral("46027"), QStringLiteral("46058"), QStringLiteral("46086"), QStringLiteral("46117")};
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = xs[i % xs.size()];
            return d;
        }
        for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = QStringLiteral("2026-%1-05").arg(i + 1, 2, 10, QLatin1Char('0'));
        return d;
    }
    if (name == QLatin1String("numbersAsText")) {
        eachName([](int i) { return QStringList{QStringLiteral("0012"), QStringLiteral("3.0"), QStringLiteral("1e3"), QStringLiteral("-7")}[i % 4]; });
        if (!xy)
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = QStringList{QStringLiteral("007"), QStringLiteral("1e3"), QStringLiteral("12.50"), QStringLiteral("0x1F")}[i % 4];
        return d;
    }
    if (name == QLatin1String("formulaText")) {
        eachName([](int i) { return i == 0 ? QStringLiteral("=1+1") : QStringLiteral("+SUM(A1:A2)"); });
        if (!xy)
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = QStringList{QStringLiteral("=1+1"), QStringLiteral("-5+1"), QStringLiteral("@x"), QStringLiteral("=HYPERLINK(\"x\")")}[i % 4];
        return d;
    }
    if (name == QLatin1String("newline")) {
        eachName([](int i) { return QStringLiteral("first%1\nsecond").arg(i); });
        if (!xy)
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = QStringLiteral("line%1\r\nnext\rlast").arg(i);
        return d;
    }
    if (name == QLatin1String("long600")) {
        eachName([](int i) { return QString(600, QChar(QLatin1Char('a' + i % 20))); });
        if (!xy)
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = QString(600, QChar(QLatin1Char('A' + i % 20)));
        return d;
    }
    if (name == QLatin1String("controls")) {
        QString odd = QStringLiteral("a");
        odd += QChar(0x01);
        odd += QStringLiteral("b");
        odd += QChar(0x0b);
        odd += QChar(0x1f);
        odd += QChar(0xFFFE);
        odd += QChar(0xD800);   // (a lone surrogate)
        odd += QStringLiteral("\tz");
        eachName([&](int i) { return odd + QString::number(i); });
        if (!xy)
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = odd + QString::number(i);
        return d;
    }
    if (name == QLatin1String("duplicateNames")) {
        eachName([](int) { return QStringLiteral("Same"); });
        return d;
    }
    if (name == QLatin1String("emptyNames")) {
        eachName([](int) { return QString(); });
        return d;
    }
    // (a bubble chart's lists come in pairs that the grid does not change in number: its one-series and 24-series charts are tested on the chart itself)
    if (name == QLatin1String("oneSeries")) {
        if (stock || bubble) {
            *applies = false;
            return d;
        }
        const int keep = bubble ? 2 : 1;
        d.values.resize(keep);
        d.seriesNames.resize(keep);
        return d;
    }
    if (name == QLatin1String("wide24x200")) {
        if (stock || bubble) {
            *applies = false;
            return d;
        }
        d.categories.clear();
        for (int i = 0; i < 200; ++i) d.categories << (xy ? QString::number(i * 0.5 - 20) : QStringLiteral("p%1").arg(i));
        d.values.clear();
        d.seriesNames.clear();
        for (int s = 0; s < jp::office::sheet::kMostChartSeries; ++s) {
            QVector<double> v;
            for (int i = 0; i < 200; ++i) v << (bubble && s % 2 ? 1 + (i % 7) : std::sin(i * 0.1 + s) * 100 + s);
            d.values << v;
            d.seriesNames << QStringLiteral("S%1").arg(s);
        }
        return d;
    }
    if (name == QLatin1String("paddedAndMarkup")) {
        eachName([](int i) { return i == 0 ? QStringLiteral("  padded  ") : QStringLiteral("<b>&amp;\"'</b>"); });
        if (!xy)
            for (int i = 0; i < d.categories.size(); ++i) d.categories[i] = i == 0 ? QStringLiteral(" lead") : QStringLiteral("trail ");
        return d;
    }
    Q_UNREACHABLE();
}

// The words of a name as a chart made here keeps them (cells and caches alike): cleaned, at most a label long, and a name that is empty is the one the chart reader gives.
inline QString ownNameKept(const QString &name, int series) { return name.isEmpty() ? QCoreApplication::translate("Chart", "Series%1").arg(series + 1) : jp::office::sheet::cleanChartText(name, jp::office::kChartMaxLabel); }
inline QString ownWordKept(const QString &word) { return jp::office::sheet::cleanChartText(word, jp::office::kChartMaxLabel); }

// What the cells of a workbook hold, for reading back what a chart's references name.
class OwnBookCells {
public:
    explicit OwnBookCells(const QByteArray &bytes)
    {
        jp::office::sheet::Limits limits;
        m_ok = m_package.readLazy(bytes) && m_book.open(m_package, nullptr, limits) && m_book.readSheet(0, &m_sheet) && m_sheet.error.isEmpty();
    }
    bool ok() const { return m_ok; }
    // The words of a cell: false for a cell that holds a formula or is not words; an empty cell has empty words.
    bool text(quint32 row, quint32 col, QString *out) const
    {
        *out = QString();
        const std::optional<jp::office::sheet::Cell> cell = m_sheet.cells.find(row, col);
        if (!cell) return true;
        if (cell->hasFormula()) return false;
        if (cell->type == jp::office::sheet::CellType::Empty) return true;
        if (cell->type != jp::office::sheet::CellType::SharedString && cell->type != jp::office::sheet::CellType::InlineString) return false;
        *out = m_sheet.text(*cell, m_book.sharedStrings());
        return true;
    }
    bool number(quint32 row, quint32 col, double *out) const
    {
        const std::optional<jp::office::sheet::Cell> cell = m_sheet.cells.find(row, col);
        if (!cell || cell->hasFormula() || cell->type != jp::office::sheet::CellType::Number) return false;
        *out = cell->number;
        return true;
    }
    // Whether any cell of the sheet holds a formula.
    bool anyFormula() const
    {
        bool any = false;
        m_sheet.cells.forEach([&](quint32, quint32, const jp::office::sheet::Cell &c) { any = any || c.hasFormula(); });
        return any;
    }

private:
    bool m_ok = false;
    jp::office::Package m_package;
    jp::office::sheet::Workbook m_book;
    jp::office::sheet::Sheet m_sheet;
};

// The cells of a reference in order ("Sheet1!$B$2:$B$4"); false for one that is not one block of the sheet.
inline bool ownCellsOf(const QString &ref, QVector<QPair<quint32, quint32>> *cells)
{
    const int bang = ref.indexOf(QLatin1Char('!'));
    if (bang <= 0 || ref.left(bang) != QLatin1String("Sheet1")) return false;
    jp::office::sheet::CellRange range;
    if (!jp::office::sheet::parseRangeRef(ref.mid(bang + 1), &range) || !range.valid || (range.col1 != range.col2 && range.row1 != range.row2)) return false;
    for (quint32 r = range.row1; r <= range.row2; ++r)
        for (quint32 c = range.col1; c <= range.col2; ++c) cells->append({r, c});
    return true;
}

// What is wrong, in a sentence, with the way a chart's references and the caches beside them (what the chart stores) agree with the cells of its workbook; empty when every referenced cell holds
// what the chart stores of it and no cell of the workbook is a formula.
inline QString ownBookDisagreesWithChart(const jp::office::Chart &chart, const QByteArray &book)
{
    OwnBookCells cells(book);
    if (!cells.ok()) return QStringLiteral("the workbook cannot be read");
    if (cells.anyFormula()) return QStringLiteral("a cell of the workbook holds a formula");
    int serial = 0;
    for (const jp::office::ChartPlot &plot : chart.plots)
        for (const jp::office::ChartSeries &s : plot.series) {
            const QString at = QStringLiteral("series %1: ").arg(serial++);
            QVector<QPair<quint32, quint32>> list;
            if (s.nameRef.isEmpty()) return at + QStringLiteral("no name cell");
            if (!ownCellsOf(s.nameRef, &list) || list.size() != 1) return at + QStringLiteral("name reference ") + s.nameRef;
            QString text;
            if (!cells.text(list[0].first, list[0].second, &text) || text != s.name) return at + QStringLiteral("name cell holds \"%1\" and the chart \"%2\"").arg(text.left(40), s.name.left(40));
            auto numbers = [&](const QString &ref, const QVector<double> &stored, const char *what) -> QString {
                QVector<QPair<quint32, quint32>> block;
                if (!ownCellsOf(ref, &block)) return at + QStringLiteral("%1 reference %2").arg(QLatin1String(what), ref);
                if (block.size() != stored.size()) return at + QStringLiteral("%1 cells %2 and numbers %3").arg(QLatin1String(what)).arg(block.size()).arg(stored.size());
                for (int i = 0; i < block.size(); ++i) {
                    double v = 0;
                    if (!cells.number(block[i].first, block[i].second, &v) || v != stored[i]) return at + QStringLiteral("%1 cell %2 differs from the chart's number").arg(QLatin1String(what)).arg(i);
                }
                return QString();
            };
            if (const QString why = numbers(s.valueRef, s.values, "value"); !why.isEmpty()) return why;
            if (!s.xRef.isEmpty())
                if (const QString why = numbers(s.xRef, s.xValues, "x"); !why.isEmpty()) return why;
            if (!s.sizeRef.isEmpty())
                if (const QString why = numbers(s.sizeRef, s.sizes, "size"); !why.isEmpty()) return why;
            if (!s.categoryRef.isEmpty()) {
                QVector<QPair<quint32, quint32>> block;
                if (!ownCellsOf(s.categoryRef, &block)) return at + QStringLiteral("category reference ") + s.categoryRef;
                if (s.categoryRefNumeric) {
                    if (const QString why = numbers(s.categoryRef, s.categoryNumbers, "category number"); !why.isEmpty()) return why;
                } else {
                    if (block.size() != s.categories.size()) return at + QStringLiteral("category cells %1 and words %2").arg(block.size()).arg(s.categories.size());
                    for (int i = 0; i < block.size(); ++i) {
                        QString word;
                        if (!cells.text(block[i].first, block[i].second, &word) || word != s.categories[i]) return at + QStringLiteral("category cell %1 holds \"%2\" and the chart \"%3\"").arg(i).arg(word.left(40), s.categories[i].left(40));
                    }
                }
            }
        }
    return QString();
}

} // namespace jp::testing
