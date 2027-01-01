#pragma once
// The dialogs of charts: New Chart (a kind of chart, shown on the cells selected), Chart Data (the series a chart reads, their names, values, and categories, and what to do with empty and
// hidden cells), Chart Kind (the kind of the chart, and of each series), and the Properties of an object over the cells (its size, and whether it follows the cells when they change).
// Each is given what it shows as plain data and gives back what the person chose; the window turns that into a step of Undo.

#include "core/export.h"
#include <QMap>
#include <QSet>
#include <QPair>
#include "office/chart.h"
#include "sheet/chartedit.h"
#include "sheet/chartmake.h"
#include "sheet/chartops.h"
#include "sheet/drawing.h"

#include <QDialog>
#include <QVector>
#include <QImage>
#include <QSet>
#include <QSize>

#include <functional>
#include <optional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QLineEdit;
class QPlainTextEdit;
class QListWidget;
class QRadioButton;
class QSpinBox;
class QTableWidget;

namespace jp {

// The kinds a person picks from, in the order they are listed, with the words for each.
struct ChartKindEntry {
    jp::office::sheet::ChartKind kind;
    const char *name;
};
const QVector<ChartKindEntry> &chartKindEntries();
QString chartKindName(jp::office::sheet::ChartKind kind);

// A picture of a chart for a kind and a way of reading the cells (-1 as the shape of the selection says, 0 series down columns, 1 along rows), at a size in pixels; null if there is nothing to chart.
using ChartPreviewFn = std::function<QImage(jp::office::sheet::ChartKind kind, int inRows, const QSize &pixels)>;

class JO_COMMON_EXPORT InsertChartDialog : public QDialog {
    Q_OBJECT
public:
    // `only`, when it has kinds, lists those in that order (Recommended Charts), under `title`.
    InsertChartDialog(const ChartPreviewFn &preview, jp::office::sheet::ChartKind initial, QWidget *parent = nullptr, const QVector<jp::office::sheet::ChartKind> &only = {}, const QString &title = QString());
    jp::office::sheet::ChartKind kind() const;
    // -1 as the cells say, 0 the series are columns, 1 they are rows.
    int inRows() const;
    void selectKind(jp::office::sheet::ChartKind kind);
    void setRowsAndColumns(bool switched);
    // The picture in the big preview now (for tests).
    QImage previewShown() const;

private:
    void refresh();
    ChartPreviewFn m_preview;
    QListWidget *m_list = nullptr;
    QLabel *m_big = nullptr;
    QCheckBox *m_switch = nullptr;
};

// What Chart Data starts from and gives back.
struct SelectDataRequest {
    jp::office::Chart chart;
    jp::office::Theme theme;
    // Whether a reference names cells that can be read (and why not); unset: any reference that looks like one.
    std::function<bool(const QString &ref, QString *why)> checkRef;
    // The series a block of cells makes (the data range typed in), with the way they run (-1 as the shape says); empty if there is none.
    std::function<jp::office::sheet::ChartPlan(const QString &range, int inRows)> planFor;
    // The chart with its series run the other way, if that can be done.
    std::function<bool(const jp::office::Chart &now, jp::office::Chart *switched)> switcher;
    // The name a series has now, from the cells (for the list).
    std::function<QString(const jp::office::ChartSeries &)> nameOf;
};

class JO_COMMON_EXPORT SelectDataDialog : public QDialog {
    Q_OBJECT
public:
    explicit SelectDataDialog(const SelectDataRequest &request, QWidget *parent = nullptr);
    // The chart as the person left it.
    jp::office::Chart result() const;
    // For tests and the window: the list and its commands.
    int seriesShown() const;
    void addSeries(const jp::office::ChartSeries &series);
    void removeSeries(int index);
    void moveSeries(int index, int delta);
    void setSeries(int index, const jp::office::ChartSeries &series);
    jp::office::ChartSeries seriesAt(int index) const;
    void setCategoryRef(const QString &ref);
    void applyDataRange(const QString &range);
    void switchRowsAndColumns();
    void setBlanks(const QString &how, bool plotHidden);

private:
    void rebuildList();
    bool editSeries(int index);
    SelectDataRequest m_request;
    QVector<jp::office::ChartSeries> m_series;
    QVector<jp::office::sheet::SeriesKind> m_kinds;
    jp::office::Chart m_chart;
    QListWidget *m_list = nullptr;
    QLineEdit *m_categories = nullptr, *m_range = nullptr;
    QComboBox *m_blanks = nullptr;
    QCheckBox *m_hidden = nullptr;
    QLabel *m_problem = nullptr;
};

class JO_COMMON_EXPORT ChangeChartTypeDialog : public QDialog {
    Q_OBJECT
public:
    // `preview` draws the chart with each series as the kinds say, at a size.
    using KindsPreviewFn = std::function<QImage(const QVector<jp::office::sheet::SeriesKind> &kinds, const QSize &pixels)>;
    ChangeChartTypeDialog(const QStringList &seriesNames, const QVector<jp::office::sheet::SeriesKind> &now, const KindsPreviewFn &preview, QWidget *parent = nullptr);
    // What each series is drawn as.
    QVector<jp::office::sheet::SeriesKind> kinds() const;
    // The whole chart as one kind (every series), or a combination series by series.
    void chooseKind(jp::office::sheet::ChartKind kind);
    void chooseCombination(const QVector<jp::office::sheet::SeriesKind> &kinds);
    bool isCombination() const;

private:
    void refresh();
    QStringList m_names;
    KindsPreviewFn m_preview;
    QListWidget *m_list = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_big = nullptr;
    bool m_loading = false;
};

// Select Data for a chart that holds its own numbers: the series it plots (a check box to draw each, its name, its place in the order), and Switch Row/Column, which makes the series the
// categories and the categories the series. It is given the data and gives back the data as the person left it.
class JO_COMMON_EXPORT SelectChartDataDialog : public QDialog {
    Q_OBJECT
public:
    SelectChartDataDialog(const jp::office::sheet::ChartData &data, QWidget *parent = nullptr);
    jp::office::sheet::ChartData result() const;
    // For tests and the window: the list and its commands.
    int seriesShown() const;
    QString seriesName(int index) const;
    bool seriesChecked(int index) const;
    void setSeriesChecked(int index, bool on);
    void moveSeries(int index, int delta);
    void switchRowsAndColumns();

private:
    void fill();
    // The data with the changes of the list made (names, checks, order); the series the list left out are gone.
    jp::office::sheet::ChartData fromList() const;
    jp::office::sheet::ChartData m_data;
    QListWidget *m_list = nullptr;
    QLabel *m_problem = nullptr;
};

// Format Chart Part: the look of the chart area, the plot area, or one series, set one part at a time: its fill (a color, or none), its line (a color, a width, or none), and for a series whether its line is
// smooth and what mark stands at each point. It is given the chart and gives the chart back with the looks the person set; the parts left alone are as they were.
// The parts of the chart a look can be set on, in the order of the list: the chart area, the plot area, then each series (by its name, or "Series 1" and so on). The same list is Current
// Selection's.
JO_COMMON_EXPORT QStringList chartPartNames(const jp::office::Chart &chart);

class JO_COMMON_EXPORT FormatChartPartDialog : public QDialog {
    Q_OBJECT
public:
    // `part` is the place in the list: 0 the chart area, 1 the plot area, 2 and on the series in order.
    // `point`: for a series, the data point to start on (0 for the first), or -1 for the whole series; a point is formatted on its own (its fill, line, and where the chart has them, marker and pull-out),
    // and what it leaves as the series has it is no override.
    FormatChartPartDialog(const jp::office::Chart &chart, int part, QWidget *parent = nullptr, int point = -1);
    jp::office::Chart result() const;
    // The point chosen now (-1: the whole series).
    int currentPoint() const;
    void choosePoint(int point);
    void setPullOut(double percent);
    // Reset to Match Style for the point chosen: on only for a point that has a look of its own; it takes that look away when OK is chosen.
    bool pointResetEnabled() const;
    void resetPoint();
    // For tests and the window.
    int partsShown() const;
    int currentPart() const;
    void choosePart(int index);
    void setFill(const QColor &color);
    void setNoFill(bool on);
    void setLineColor(const QColor &color);
    void setLineWidth(double points);
    void setSmooth(bool on);

private:
    void load(int index);
    void store();
    void pickColor(bool fill);
    void showPointRows();
    jp::office::sheet::ChartPointFormat pointNow(const QPair<int, int> &key) const;
    jp::office::Chart m_chart;
    int m_point = -1;
    QMap<QPair<int, int>, jp::office::sheet::ChartPointFormat> m_points;   // the points the person looked at, by series and place
    QSpinBox *m_pointChoice = nullptr;
    QVector<QWidget *> m_fillRows, m_lineRows;   // (the rows that a point of some charts does not have)
    QDoubleSpinBox *m_pullOut = nullptr;
    QPushButton *m_pointReset = nullptr;
    QSet<QPair<int, int>> m_resets;   // the points the person reset: the look of each is taken away in the result
    QVector<jp::office::sheet::ChartPartLook> m_looks;
    int m_part = -1;
    QComboBox *m_parts = nullptr, *m_marker = nullptr;
    QCheckBox *m_noFill = nullptr, *m_noLine = nullptr, *m_smooth = nullptr;
    QDoubleSpinBox *m_width = nullptr;
    QPushButton *m_fillButton = nullptr, *m_lineButton = nullptr;
    QColor m_fill, m_line;
};

// Format Chart Text: the look of the words of one element of the chart at a time (its title, the title of each axis, the labels along each axis, the legend, or the data labels): font, size, bold,
// italic, and color, each either "as the chart" or set. It lists only the elements the chart shows, is given the chart, and gives it back with the looks the person set; elements left alone are as
// they were. A picture of the chart shows the looks as they are chosen.
class JO_COMMON_EXPORT FormatChartTextDialog : public QDialog {
    Q_OBJECT
public:
    // `part` is a jp::office::sheet::ChartTextPart as a number; the first element shown when the chart does not show it.
    FormatChartTextDialog(const jp::office::Chart &chart, int part, QWidget *parent = nullptr);
    jp::office::Chart result() const;
    // For tests and the window: the elements shown (in the order of ChartTextPart), the one chosen, and what is set on it.
    int partsShown() const;
    int partAt(int index) const;
    int currentIndex() const;
    void choosePart(int index);
    void setFamily(const QString &family);   // empty: the chart's own font
    void setSize(double points);             // 0: the chart's size
    void setBold(int state);                 // -1 as the chart has it (the box shows what is drawn), 0 off, 1 on
    void setItalic(int state);
    void setColor(const QColor &color);      // invalid: the chart's color
    jp::office::ChartFont look() const;
    // The picture of the chart as it is now with the looks chosen (for tests).
    QImage previewShown() const;
    // The names of the elements, as the box lists them.
    static QString partName(int part);

private:
    void load(int index);
    void store();
    void refresh();
    void pickColor();
    jp::office::Chart m_chart;
    QVector<int> m_parts;
    QVector<jp::office::ChartFont> m_looks, m_first;   // the looks as set so far, and as the chart had them
    QSet<int> m_boldSet, m_italicSet;                  // the elements (by place) whose Bold or Italic the person has changed
    int m_index = -1;
    QComboBox *m_choice = nullptr, *m_family = nullptr;
    QDoubleSpinBox *m_size = nullptr;
    QCheckBox *m_bold = nullptr, *m_italic = nullptr, *m_autoColor = nullptr;
    QPushButton *m_colorButton = nullptr;
    QLabel *m_preview = nullptr;
    QColor m_color;
    bool m_loading = false;
};

// Format Axis: the bounds and units (automatic or a number), the order, where the other axis crosses, the labels' number format, turn, and place, and the tick marks of one axis. It is given the
// axis as it is and gives it back with those parts as the person set them.
// The scale the chart is drawn with once its axis is as given (empty when the axis has none).
using AxisScaleFn = std::function<std::optional<jp::office::ChartAxisScale>(const jp::office::ChartAxis &axis)>;
// That, for the axis across the chart or up it, in a chart of that size in points. The chart is given as the program draws it (drawTrendlines set where it draws them: their names make the legend wider).
AxisScaleFn axisScaleOf(const jp::office::Chart &chart, const QSizeF &points, bool horizontal);

class JO_COMMON_EXPORT FormatAxisDialog : public QDialog {
    Q_OBJECT
public:
    // `scale` says what the automatic numbers come to, so that their boxes show it; without it they show 0.
    FormatAxisDialog(const jp::office::ChartAxis &axis, const QString &title, QWidget *parent = nullptr, const AxisScaleFn &scale = {});
    jp::office::ChartAxis result() const;
    // Whether what is set differs from what the box showed at first. What the axis has that the box has no choice for is not a change, though the result does not have it.
    bool changed() const;
    // Why what is set can't be used (a sentence), or empty: the lowest value not under the highest, a unit that is not more than 0 when it is not automatic.
    QString problem() const;
    void accept() override;

private:
    void showAutomatic();
    jp::office::ChartAxis m_axis, m_first;   // the axis as it was given, and the result before anything is set
    AxisScaleFn m_scale;
    QCheckBox *m_autoMin = nullptr, *m_autoMax = nullptr, *m_autoMajor = nullptr, *m_autoMinor = nullptr, *m_reversed = nullptr, *m_log = nullptr, *m_linked = nullptr, *m_rotate = nullptr, *m_unitLabel = nullptr;
    QDoubleSpinBox *m_min = nullptr, *m_max = nullptr, *m_major = nullptr, *m_minor = nullptr, *m_crossAt = nullptr, *m_angle = nullptr, *m_logBase = nullptr;
    QComboBox *m_crosses = nullptr, *m_majorTick = nullptr, *m_minorTick = nullptr, *m_labels = nullptr, *m_units = nullptr;
    QLineEdit *m_format = nullptr;
};

// The size of an object, and whether it follows the cells when they are moved or made larger or smaller.
struct ObjectProperties {
    double widthPoints = 0, heightPoints = 0;
    jp::office::sheet::AnchorKind follows = jp::office::sheet::AnchorKind::TwoCell;   // two cells: moves and sizes with them; one: moves; absolute: neither
    QString name;
    QString description;   // its alternative text, for people who cannot see it
    bool keepProportions = false;
    bool prints = true;   // on the printed pages
    bool locked = true;   // a protected sheet keeps it as it is
};

class JO_COMMON_EXPORT ObjectPropertiesDialog : public QDialog {
    Q_OBJECT
public:
    explicit ObjectPropertiesDialog(const ObjectProperties &now, QWidget *parent = nullptr);
    ObjectProperties result() const;

private:
    QDoubleSpinBox *m_width = nullptr, *m_height = nullptr;
    QRadioButton *m_sizes = nullptr, *m_moves = nullptr, *m_stays = nullptr;
    QCheckBox *m_ratio = nullptr, *m_prints = nullptr, *m_locked = nullptr;
    QLineEdit *m_name = nullptr;
    QPlainTextEdit *m_alt = nullptr;
    double m_ratioOf = 1;
    ObjectProperties m_now;
};

} // namespace jp
