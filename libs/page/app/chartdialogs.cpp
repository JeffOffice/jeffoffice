#include "app/chartdialogs.h"
#include "app/chartdesign.h"
#include "app/plaintext.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QIcon>
#include <QPainter>
#include <QCoreApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace jp {

using namespace jp::office;
using namespace jp::office::sheet;

namespace {

// Cells as a person types them, with the equals sign a formula starts with or without it: the reference itself ("Sheet1!$A$2:$A$7"), as the file writes every reference.
QString typedCells(const QString &text)
{
    const QString t = text.trimmed();
    return t.startsWith(QLatin1Char('=')) ? t.mid(1).trimmed() : t;
}

} // namespace

const QVector<ChartKindEntry> &chartKindEntries()
{
    static const QVector<ChartKindEntry> entries = {
        {ChartKind::Column, QT_TRANSLATE_NOOP("jp::ChartKinds", "Columns")},
        {ChartKind::ColumnStacked, QT_TRANSLATE_NOOP("jp::ChartKinds", "Stacked columns")},
        {ChartKind::ColumnPercent, QT_TRANSLATE_NOOP("jp::ChartKinds", "Columns to 100%")},
        {ChartKind::Bar, QT_TRANSLATE_NOOP("jp::ChartKinds", "Bars")},
        {ChartKind::BarStacked, QT_TRANSLATE_NOOP("jp::ChartKinds", "Stacked bars")},
        {ChartKind::BarPercent, QT_TRANSLATE_NOOP("jp::ChartKinds", "Bars to 100%")},
        {ChartKind::Line, QT_TRANSLATE_NOOP("jp::ChartKinds", "Line")},
        {ChartKind::LineMarkers, QT_TRANSLATE_NOOP("jp::ChartKinds", "Line with markers")},
        {ChartKind::LineStacked, QT_TRANSLATE_NOOP("jp::ChartKinds", "Stacked line")},
        {ChartKind::Pie, QT_TRANSLATE_NOOP("jp::ChartKinds", "Pie")},
        {ChartKind::Doughnut, QT_TRANSLATE_NOOP("jp::ChartKinds", "Doughnut")},
        {ChartKind::Area, QT_TRANSLATE_NOOP("jp::ChartKinds", "Area")},
        {ChartKind::AreaStacked, QT_TRANSLATE_NOOP("jp::ChartKinds", "Stacked area")},
        {ChartKind::Scatter, QT_TRANSLATE_NOOP("jp::ChartKinds", "Scatter, points")},
        {ChartKind::ScatterLines, QT_TRANSLATE_NOOP("jp::ChartKinds", "Scatter, joined points")},
        {ChartKind::ScatterSmooth, QT_TRANSLATE_NOOP("jp::ChartKinds", "Scatter, smooth lines")},
        {ChartKind::Combo, QT_TRANSLATE_NOOP("jp::ChartKinds", "Columns with a line")},
        {ChartKind::Radar, QT_TRANSLATE_NOOP("jp::ChartKinds", "Radar")},
        {ChartKind::RadarMarkers, QT_TRANSLATE_NOOP("jp::ChartKinds", "Radar with markers")},
        {ChartKind::RadarFilled, QT_TRANSLATE_NOOP("jp::ChartKinds", "Filled radar")},
        {ChartKind::StockHLC, QT_TRANSLATE_NOOP("jp::ChartKinds", "High-low-close")},
        {ChartKind::StockOHLC, QT_TRANSLATE_NOOP("jp::ChartKinds", "Open-high-low-close")},
        {ChartKind::StockVHLC, QT_TRANSLATE_NOOP("jp::ChartKinds", "Volume-high-low-close")},
        {ChartKind::StockVOHLC, QT_TRANSLATE_NOOP("jp::ChartKinds", "Volume-open-high-low-close")},
        {ChartKind::Bubble, QT_TRANSLATE_NOOP("jp::ChartKinds", "Bubble")},
        {ChartKind::Bubble3D, QT_TRANSLATE_NOOP("jp::ChartKinds", "Bubble with 3-D effect")},
    };
    return entries;
}

QString chartKindName(ChartKind kind)
{
    for (const ChartKindEntry &e : chartKindEntries())
        if (e.kind == kind) return QCoreApplication::translate("jp::ChartKinds", e.name);
    return QString();
}

namespace {

// Kinds a series may be drawn as in a combination (bars across are not among them: they do not mix).
const QVector<ChartKind> &comboKinds()
{
    static const QVector<ChartKind> k = {ChartKind::Column, ChartKind::ColumnStacked, ChartKind::Line, ChartKind::LineMarkers, ChartKind::Area, ChartKind::AreaStacked, ChartKind::Scatter};
    return k;
}

} // namespace

// ---- New Chart

InsertChartDialog::InsertChartDialog(const ChartPreviewFn &preview, ChartKind initial, QWidget *parent, const QVector<ChartKind> &only, const QString &title) : QDialog(parent), m_preview(preview)
{
    setWindowTitle(title.isEmpty() ? tr("New Chart") : title);
    setObjectName(QStringLiteral("insertChartDialog"));
    auto *outer = new QVBoxLayout(this);
    auto *row = new QHBoxLayout;
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("chartKinds"));
    m_list->setAccessibleName(tr("Kind of chart"));
    m_list->setIconSize(QSize(64, 44));
    m_list->setMinimumWidth(220);
    QVector<ChartKind> shown;
    if (only.isEmpty()) {
        for (const ChartKindEntry &e : chartKindEntries()) shown.append(e.kind);
    } else {
        shown = only;
    }
    for (const ChartKind kind : shown) {
        const ChartKindEntry e{kind, nullptr};
        auto *item = new QListWidgetItem(chartKindName(e.kind), m_list);
        item->setData(Qt::UserRole, int(e.kind));
        // (drawn large and made small: the words of a chart drawn at 64 pixels would be bigger than the chart)
        const QImage thumb = preview ? preview(e.kind, -1, QSize(256, 176)) : QImage();
        if (!thumb.isNull()) item->setIcon(QIcon(QPixmap::fromImage(thumb.scaled(QSize(64, 44), Qt::IgnoreAspectRatio, Qt::SmoothTransformation))));
    }
    m_big = new QLabel(this);
    m_big->setObjectName(QStringLiteral("chartPreview"));
    m_big->setAccessibleName(tr("Preview of the chart"));
    m_big->setMinimumSize(360, 260);
    m_big->setAlignment(Qt::AlignCenter);
    jp::softPanel(m_big);
    row->addWidget(m_list);
    row->addWidget(m_big, 1);
    outer->addLayout(row, 1);
    m_switch = new QCheckBox(tr("Swap rows and columns"), this);
    m_switch->setAccessibleName(tr("Swap rows and columns"));
    outer->addWidget(m_switch);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);
    connect(m_list, &QListWidget::currentRowChanged, this, [this] { refresh(); });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this] { accept(); });
    connect(m_switch, &QCheckBox::toggled, this, [this] { refresh(); });
    selectKind(initial);
    resize(640, 420);
}

ChartKind InsertChartDialog::kind() const
{
    const QListWidgetItem *item = m_list->currentItem();
    return item ? ChartKind(item->data(Qt::UserRole).toInt()) : ChartKind::Column;
}

int InsertChartDialog::inRows() const { return m_switch->isChecked() ? 2 : -1; }

void InsertChartDialog::selectKind(ChartKind kind)
{
    for (int i = 0; i < m_list->count(); ++i)
        if (ChartKind(m_list->item(i)->data(Qt::UserRole).toInt()) == kind) m_list->setCurrentRow(i);
    refresh();
}

void InsertChartDialog::setRowsAndColumns(bool switched) { m_switch->setChecked(switched); }

QImage InsertChartDialog::previewShown() const
{
    const QPixmap p = m_big->pixmap();
    return p.isNull() ? QImage() : p.toImage();
}

void InsertChartDialog::refresh()
{
    if (!m_preview) return;
    // (the switch asks for the other way from the one the shape of the cells says: the window decides which that is)
    const QImage image = m_preview(kind(), m_switch->isChecked() ? 2 : -1, QSize(360, 260));
    if (image.isNull()) {
        m_big->setPixmap(QPixmap());
        m_big->setText(tr("There is nothing to chart in the cells selected."));
    } else {
        m_big->setPixmap(QPixmap::fromImage(image));
    }
}

// ---- Chart Data

namespace {

class SeriesDialog : public QDialog {
public:
    SeriesDialog(const ChartSeries &series, bool scatter, bool bubble, const SelectDataRequest &request, QWidget *parent) : QDialog(parent), m_series(series), m_scatter(scatter), m_request(request)
    {
        setWindowTitle(tr("Edit Series"));
        auto *form = new QFormLayout(this);
        m_name = new QLineEdit(series.nameRef.isEmpty() ? series.name : series.nameRef, this);
        m_name->setAccessibleName(tr("Series name, a reference to a cell or the name itself"));
        m_values = new QLineEdit(series.valueRef, this);
        m_values->setAccessibleName(tr("Series values, a reference to cells"));
        form->addRow(tr("Name"), m_name);
        if (scatter) {
            m_x = new QLineEdit(series.xRef, this);
            m_x->setAccessibleName(tr("X values, a reference to cells"));
            form->addRow(tr("X values"), m_x);
        }
        form->addRow(scatter ? tr("Y values") : tr("Values"), m_values);
        if (bubble) {
            m_sizes = new QLineEdit(series.sizeRef, this);
            m_sizes->setAccessibleName(tr("Bubble sizes, a reference to cells"));
            form->addRow(tr("Bubble sizes"), m_sizes);
        }
        m_problem = plainLabel(new QLabel(this));
        m_problem->setWordWrap(true);
        form->addRow(m_problem);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            if (check()) accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        form->addRow(buttons);
    }
    ChartSeries result() const { return m_series; }

private:
    bool check()
    {
        QString why;
        auto ok = [&](const QString &ref) { return ref.isEmpty() || !m_request.checkRef || m_request.checkRef(ref, &why); };
        const QString values = typedCells(m_values->text()), x = m_x ? typedCells(m_x->text()) : QString(), sizes = m_sizes ? typedCells(m_sizes->text()) : QString();
        if (values.isEmpty() || !ok(values) || !ok(x) || !ok(sizes)) {
            m_problem->setText(why.isEmpty() ? tr("Type the cells the values are in.") : why);
            return false;
        }
        const QString name = m_name->text().trimmed();
        QString nameWhy;
        const bool isRef = name.contains(QLatin1Char('!')) && (!m_request.checkRef || m_request.checkRef(name, &nameWhy));
        m_series.nameRef = isRef ? name : QString();
        if (!isRef && !name.isEmpty()) m_series.name = name;
        m_series.valueRef = values;
        if (m_scatter) m_series.xRef = x;
        if (m_sizes) m_series.sizeRef = sizes;
        return true;
    }
    ChartSeries m_series;
    bool m_scatter;
    SelectDataRequest m_request;
    QLineEdit *m_name = nullptr, *m_values = nullptr, *m_x = nullptr, *m_sizes = nullptr;
    QLabel *m_problem = nullptr;
};

} // namespace

SelectDataDialog::SelectDataDialog(const SelectDataRequest &request, QWidget *parent) : QDialog(parent), m_request(request), m_chart(request.chart)
{
    setWindowTitle(tr("Chart Data"));
    setObjectName(QStringLiteral("selectDataDialog"));
    m_series = seriesOf(m_chart);
    m_kinds = seriesKindsOf(m_chart);
    auto *outer = new QVBoxLayout(this);
    auto *rangeRow = new QHBoxLayout;
    m_range = new QLineEdit(this);
    m_range->setObjectName(QStringLiteral("dataRange"));
    m_range->setAccessibleName(tr("Cells the chart reads"));
    m_range->setPlaceholderText(tr("For example Sheet1!$A$1:$D$8"));
    auto *useRange = new QPushButton(tr("Use These Cells"), this);
    auto *switchButton = new QPushButton(tr("Swap Rows and Columns"), this);
    rangeRow->addWidget(new QLabel(tr("Cells the chart reads"), this));
    rangeRow->addWidget(m_range, 1);
    rangeRow->addWidget(useRange);
    outer->addLayout(rangeRow);
    auto *body = new QHBoxLayout;
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("seriesList"));
    m_list->setAccessibleName(tr("Series of the chart"));
    body->addWidget(m_list, 1);
    auto *column = new QVBoxLayout;
    auto *add = new QPushButton(tr("Add…"), this);
    auto *edit = new QPushButton(tr("Edit…"), this);
    auto *remove = new QPushButton(tr("Remove"), this);
    auto *up = new QPushButton(tr("Move Up"), this);
    auto *down = new QPushButton(tr("Move Down"), this);
    for (QPushButton *b : {add, edit, remove, up, down}) column->addWidget(b);
    column->addStretch(1);
    column->addWidget(switchButton);
    body->addLayout(column);
    outer->addLayout(body, 1);
    auto *form = new QFormLayout;
    m_categories = new QLineEdit(this);
    m_categories->setObjectName(QStringLiteral("categoryRef"));
    m_categories->setAccessibleName(tr("Cells with the category labels"));
    form->addRow(tr("Category labels"), m_categories);
    m_blanks = new QComboBox(this);
    m_blanks->setObjectName(QStringLiteral("blanksAs"));
    m_blanks->setAccessibleName(tr("Empty cells are drawn as"));
    m_blanks->addItem(tr("Gaps"), QStringLiteral("gap"));
    m_blanks->addItem(tr("Zero"), QStringLiteral("zero"));
    m_blanks->addItem(tr("Connect the points with a line"), QStringLiteral("span"));
    form->addRow(tr("Empty cells are drawn as"), m_blanks);
    m_hidden = new QCheckBox(tr("Include hidden rows and columns"), this);
    m_hidden->setAccessibleName(tr("Include hidden rows and columns"));
    form->addRow(m_hidden);
    outer->addLayout(form);
    m_problem = plainLabel(new QLabel(this));
    m_problem->setWordWrap(true);
    outer->addWidget(m_problem);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);
    // the cells now: the block all the series read, if they read one
    QString first;
    for (const ChartSeries &s : m_series) {
        if (first.isEmpty()) first = s.valueRef;
    }
    m_categories->setText(m_series.isEmpty() ? QString() : (m_chart.type() == ChartType::Scatter ? m_series.first().xRef : m_series.first().categoryRef));
    m_range->setText(chartDataRange(m_chart));
    const int blanksAt = m_blanks->findData(m_chart.blanksAs);
    m_blanks->setCurrentIndex(blanksAt < 0 ? 0 : blanksAt);
    m_hidden->setChecked(!m_chart.plotVisibleOnly);
    rebuildList();
    connect(add, &QPushButton::clicked, this, [this] {
        ChartSeries s;
        s.name = tr("Series%1").arg(m_series.size() + 1);
        s.color = m_chart.palette.value(int(m_series.size()) % std::max<int>(1, m_chart.palette.size()), QColor(0x44, 0x72, 0xC4));
        s.colorFromFile = true;
        if (m_chart.type() == ChartType::Scatter && !m_series.isEmpty()) s.xRef = m_series.first().xRef;
        else if (!m_series.isEmpty()) s.categoryRef = m_series.first().categoryRef;
        m_series.push_back(s);
        m_kinds.push_back(m_kinds.isEmpty() ? SeriesKind() : m_kinds.last());
        if (!editSeries(int(m_series.size()) - 1)) {
            m_series.removeLast();
            m_kinds.removeLast();
        }
        rebuildList();
    });
    connect(edit, &QPushButton::clicked, this, [this] {
        if (m_list->currentRow() >= 0 && editSeries(m_list->currentRow())) rebuildList();
    });
    connect(remove, &QPushButton::clicked, this, [this] { removeSeries(m_list->currentRow()); });
    connect(up, &QPushButton::clicked, this, [this] { moveSeries(m_list->currentRow(), -1); });
    connect(down, &QPushButton::clicked, this, [this] { moveSeries(m_list->currentRow(), 1); });
    connect(switchButton, &QPushButton::clicked, this, [this] { switchRowsAndColumns(); });
    connect(useRange, &QPushButton::clicked, this, [this] { applyDataRange(typedCells(m_range->text())); });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this] {
        if (m_list->currentRow() >= 0 && editSeries(m_list->currentRow())) rebuildList();
    });
    resize(560, 460);
}

void SelectDataDialog::rebuildList()
{
    const int row = m_list->currentRow();
    m_list->clear();
    for (const ChartSeries &s : std::as_const(m_series)) {
        const QString name = m_request.nameOf ? m_request.nameOf(s) : s.name;
        m_list->addItem(name.isEmpty() ? s.name : name);
    }
    if (!m_series.isEmpty()) m_list->setCurrentRow(std::clamp(row, 0, int(m_series.size()) - 1));
}

bool SelectDataDialog::editSeries(int index)
{
    if (index < 0 || index >= m_series.size()) return false;
    SeriesDialog d(m_series[index], m_chart.type() == ChartType::Scatter, !m_chart.plots.isEmpty() && m_chart.plots.first().bubbles, m_request, this);
    if (d.exec() != QDialog::Accepted) return false;
    m_series[index] = d.result();
    return true;
}

int SelectDataDialog::seriesShown() const { return int(m_series.size()); }

void SelectDataDialog::addSeries(const ChartSeries &series)
{
    m_series.push_back(series);
    m_kinds.push_back(m_kinds.isEmpty() ? SeriesKind() : m_kinds.last());
    rebuildList();
}

void SelectDataDialog::removeSeries(int index)
{
    if (index < 0 || index >= m_series.size()) return;
    m_series.removeAt(index);
    m_kinds.removeAt(index);
    rebuildList();
}

void SelectDataDialog::moveSeries(int index, int delta)
{
    const int to = index + delta;
    if (index < 0 || to < 0 || index >= m_series.size() || to >= m_series.size()) return;
    std::swap(m_series[index], m_series[to]);
    std::swap(m_kinds[index], m_kinds[to]);
    m_list->setCurrentRow(to);
    rebuildList();
    m_list->setCurrentRow(to);
}

void SelectDataDialog::setSeries(int index, const ChartSeries &series)
{
    if (index < 0 || index >= m_series.size()) return;
    m_series[index] = series;
    rebuildList();
}

ChartSeries SelectDataDialog::seriesAt(int index) const { return index >= 0 && index < m_series.size() ? m_series[index] : ChartSeries(); }

void SelectDataDialog::setCategoryRef(const QString &ref) { m_categories->setText(ref); }

void SelectDataDialog::applyDataRange(const QString &range)
{
    m_problem->clear();
    if (!m_request.planFor) return;
    const ChartPlan plan = m_request.planFor(range.trimmed(), -1);
    if (plan.series.isEmpty()) {
        m_problem->setText(!plan.problem.isEmpty() ? plan.problem : tr("JeffCrunch can't find numbers to chart in those cells."));
        return;
    }
    QVector<ChartSeries> fresh;
    for (int i = 0; i < plan.series.size(); ++i) {
        ChartSeries s = i < m_series.size() ? m_series[i] : ChartSeries();
        if (i >= m_series.size()) {
            s.name = tr("Series%1").arg(i + 1);
            s.color = m_chart.palette.value(i % std::max<int>(1, m_chart.palette.size()), QColor(0x44, 0x72, 0xC4));
            s.colorFromFile = true;
        }
        s.nameRef = plan.series[i].nameRef;
        s.categoryRef = plan.series[i].categoryRef;
        s.valueRef = plan.series[i].valueRef;
        s.xRef = plan.series[i].xRef;
        s.sizeRef = plan.series[i].sizeRef;
        fresh << s;
    }
    m_series = fresh;
    while (m_kinds.size() < m_series.size()) m_kinds.push_back(m_kinds.isEmpty() ? SeriesKind() : m_kinds.last());
    m_kinds.resize(m_series.size());
    m_categories->setText(m_series.first().categoryRef.isEmpty() ? m_series.first().xRef : m_series.first().categoryRef);
    rebuildList();
}

void SelectDataDialog::switchRowsAndColumns()
{
    m_problem->clear();
    Chart now = result();
    Chart switched;
    if (!m_request.switcher || !m_request.switcher(now, &switched)) {
        m_problem->setText(tr("The series don't read one block of cells that can be turned the other way."));
        return;
    }
    m_chart = switched;
    m_series = seriesOf(switched);
    m_kinds = seriesKindsOf(switched);
    m_categories->setText(m_series.isEmpty() ? QString() : (switched.type() == ChartType::Scatter ? m_series.first().xRef : m_series.first().categoryRef));
    rebuildList();
}

void SelectDataDialog::setBlanks(const QString &how, bool plotHidden)
{
    const int at = m_blanks->findData(how);
    if (at >= 0) m_blanks->setCurrentIndex(at);
    m_hidden->setChecked(plotHidden);
}

Chart SelectDataDialog::result() const
{
    QVector<ChartSeries> series = m_series;
    const QString cats = typedCells(m_categories->text());
    const bool scatter = m_chart.type() == ChartType::Scatter;
    for (ChartSeries &s : series)
        if (!scatter && cats != s.categoryRef) {
            s.categoryRef = cats;
            if (cats.isEmpty()) s.categories.clear();
        } else if (scatter && cats != s.xRef) {
            s.xRef = cats;
        }
    Chart c = withSeries(m_chart, series, m_kinds, m_request.theme);
    c.blanksAs = m_blanks->currentData().toString();
    c.plotVisibleOnly = !m_hidden->isChecked();
    return c;
}

// ---- Chart Kind

// ---- Select Data for a chart that holds its own numbers

SelectChartDataDialog::SelectChartDataDialog(const ChartData &data, QWidget *parent) : QDialog(parent), m_data(data)
{
    setWindowTitle(tr("Chart Data"));
    setObjectName(QStringLiteral("selectChartDataDialog"));
    auto *outer = new QVBoxLayout(this);
    auto *help = plainLabel(new QLabel(tr("Check the series the chart draws. Change their names and their order here."), this));
    help->setWordWrap(true);
    outer->addWidget(help);
    auto *row = new QHBoxLayout;
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("chartSeriesList"));
    m_list->setAccessibleName(tr("Series of the chart"));
    m_list->setMinimumSize(260, 180);
    row->addWidget(m_list, 1);
    auto *side = new QVBoxLayout;
    auto *up = new QPushButton(tr("Move Up"), this);
    auto *down = new QPushButton(tr("Move Down"), this);
    auto *flip = new QPushButton(tr("Swap Rows and Columns"), this);
    up->setObjectName(QStringLiteral("seriesUp"));
    down->setObjectName(QStringLiteral("seriesDown"));
    flip->setObjectName(QStringLiteral("seriesSwitch"));
    for (QPushButton *b : {up, down, flip}) side->addWidget(b);
    side->addStretch(1);
    row->addLayout(side);
    outer->addLayout(row, 1);
    m_problem = plainLabel(new QLabel(this));
    m_problem->setWordWrap(true);
    outer->addWidget(m_problem);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        const ChartData made = fromList();
        if (!office::sheet::chartDataIsUsable(made)) {
            m_problem->setText(tr("A chart needs at least one series. Check one first."));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);
    connect(up, &QPushButton::clicked, this, [this] { moveSeries(m_list->currentRow(), -1); });
    connect(down, &QPushButton::clicked, this, [this] { moveSeries(m_list->currentRow(), 1); });
    connect(flip, &QPushButton::clicked, this, [this] { switchRowsAndColumns(); });
    fill();
    resize(460, 320);
}

void SelectChartDataDialog::fill()
{
    m_list->clear();
    for (int i = 0; i < m_data.seriesNames.size(); ++i) {
        auto *item = new QListWidgetItem(m_data.seriesNames[i].isEmpty() ? tr("Series %1").arg(i + 1) : m_data.seriesNames[i], m_list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);
        item->setCheckState(Qt::Checked);
        item->setData(Qt::UserRole, i);
    }
    if (m_list->count() > 0) m_list->setCurrentRow(0);
}

ChartData SelectChartDataDialog::fromList() const
{
    ChartData out;
    out.categories = m_data.categories;
    for (int r = 0; r < m_list->count(); ++r) {
        const QListWidgetItem *item = m_list->item(r);
        if (item->checkState() != Qt::Checked) continue;
        const int at = item->data(Qt::UserRole).toInt();
        // (a name nobody typed stays empty, as the list shows it with a number)
        const bool numbered = m_data.seriesNames.value(at).isEmpty() && item->text() == tr("Series %1").arg(at + 1);
        out.seriesNames << (numbered ? QString() : item->text());
        out.values << m_data.values.value(at);
    }
    return out;
}

ChartData SelectChartDataDialog::result() const { return fromList(); }

int SelectChartDataDialog::seriesShown() const { return m_list->count(); }

QString SelectChartDataDialog::seriesName(int index) const { return m_list->item(index) ? m_list->item(index)->text() : QString(); }

bool SelectChartDataDialog::seriesChecked(int index) const { return m_list->item(index) && m_list->item(index)->checkState() == Qt::Checked; }

void SelectChartDataDialog::setSeriesChecked(int index, bool on)
{
    if (QListWidgetItem *item = m_list->item(index)) item->setCheckState(on ? Qt::Checked : Qt::Unchecked);
}

void SelectChartDataDialog::moveSeries(int index, int delta)
{
    const int to = index + delta;
    if (index < 0 || index >= m_list->count() || to < 0 || to >= m_list->count()) return;
    QListWidgetItem *item = m_list->takeItem(index);
    m_list->insertItem(to, item);
    m_list->setCurrentRow(to);
}

void SelectChartDataDialog::switchRowsAndColumns()
{
    // (what the list holds is kept: the names and order made so far are the data that is switched)
    ChartData now = m_data;
    ChartData asListed;
    asListed.categories = now.categories;
    for (int r = 0; r < m_list->count(); ++r) {
        // (a series left unchecked is left out; one nobody named stays unnamed, as Swap Rows and Columns does it)
        const QListWidgetItem *item = m_list->item(r);
        if (item->checkState() != Qt::Checked) continue;
        const int at = item->data(Qt::UserRole).toInt();
        const bool numbered = now.seriesNames.value(at).isEmpty() && item->text() == tr("Series %1").arg(at + 1);
        asListed.seriesNames << (numbered ? QString() : item->text());
        asListed.values << now.values.value(at);
    }
    ChartData made;
    if (!switchedChartData(asListed, &made)) {
        m_problem->setText(tr("The rows and columns of this chart can't be turned the other way."));
        return;
    }
    m_problem->clear();
    m_data = made;
    fill();
}

// ---- Format Chart Part

namespace {

QIcon swatchOf(const QColor &color)
{
    QPixmap pm(28, 14);
    pm.fill(color.isValid() ? color : Qt::transparent);
    QPainter p(&pm);
    p.setPen(Qt::gray);
    p.drawRect(pm.rect().adjusted(0, 0, -1, -1));
    return QIcon(pm);
}

const ChartMarker::Symbol kMarkers[] = {ChartMarker::Auto, ChartMarker::None, ChartMarker::Circle, ChartMarker::Square, ChartMarker::Diamond, ChartMarker::Triangle, ChartMarker::X, ChartMarker::Star, ChartMarker::Plus, ChartMarker::Dash, ChartMarker::Dot};

} // namespace

QStringList chartPartNames(const Chart &chart)
{
    QStringList names = {QCoreApplication::translate("jp::FormatChartPartDialog", "Chart Area"), QCoreApplication::translate("jp::FormatChartPartDialog", "Plot Area")};
    const QVector<ChartSeries> series = seriesOf(chart);
    for (int i = 0; i < series.size(); ++i) names << (series[i].name.isEmpty() ? QCoreApplication::translate("jp::FormatChartPartDialog", "Series %1").arg(i + 1) : series[i].name);
    return names;
}

FormatChartPartDialog::FormatChartPartDialog(const Chart &chart, int part, QWidget *parent, int point) : QDialog(parent), m_chart(chart)
{
    setWindowTitle(point >= 0 ? tr("Format Data Point") : tr("Format Chart Part"));
    setObjectName(QStringLiteral("formatChartPartDialog"));
    auto *form = new QFormLayout(this);
    m_parts = new QComboBox(this);
    m_parts->setObjectName(QStringLiteral("chartPartChoice"));
    m_parts->setAccessibleName(tr("Part of the chart"));
    m_parts->addItems(chartPartNames(chart));
    m_looks.resize(m_parts->count());
    for (int i = 0; i < m_looks.size(); ++i) m_looks[i] = partLookOf(chart, i == 0 ? ChartPart::Area : i == 1 ? ChartPart::Plot : ChartPart::Series, i - 2);
    form->addRow(tr("Part"), m_parts);
    m_pointChoice = new QSpinBox(this);
    m_pointChoice->setObjectName(QStringLiteral("chartPointChoice"));
    m_pointChoice->setAccessibleName(tr("Point of the series"));
    m_pointChoice->setSpecialValueText(tr("Whole series"));
    m_pointChoice->setKeyboardTracking(false);
    form->addRow(tr("Point"), m_pointChoice);
    m_pullOut = new QDoubleSpinBox(this);
    m_pullOut->setObjectName(QStringLiteral("chartPointPullOut"));
    m_pullOut->setAccessibleName(tr("How far the slice is pulled out, in percent of the radius"));
    m_pullOut->setRange(0, 400);
    m_pullOut->setDecimals(0);
    m_pullOut->setSuffix(tr(" %"));
    m_noFill = new QCheckBox(tr("No fill"), this);
    m_noFill->setObjectName(QStringLiteral("chartPartNoFill"));
    m_fillButton = new QPushButton(tr("Choose a Color…"), this);
    m_fillButton->setObjectName(QStringLiteral("chartPartFill"));
    form->addRow(tr("Fill"), m_fillButton);
    form->addRow(QString(), m_noFill);
    m_fillRows = {m_fillButton, m_noFill};
    m_noLine = new QCheckBox(tr("No line"), this);
    m_noLine->setObjectName(QStringLiteral("chartPartNoLine"));
    m_lineButton = new QPushButton(tr("Choose a Color…"), this);
    m_lineButton->setObjectName(QStringLiteral("chartPartLine"));
    m_width = new QDoubleSpinBox(this);
    m_width->setObjectName(QStringLiteral("chartPartWidth"));
    m_width->setAccessibleName(tr("Width of the line in points"));
    m_width->setRange(0, 20);
    m_width->setSingleStep(0.25);
    m_width->setSuffix(tr(" pt"));
    form->addRow(tr("Line"), m_lineButton);
    form->addRow(tr("Line width"), m_width);
    form->addRow(QString(), m_noLine);
    m_lineRows = {m_lineButton, m_width, m_noLine};
    m_smooth = new QCheckBox(tr("Smooth line"), this);
    m_smooth->setObjectName(QStringLiteral("chartPartSmooth"));
    m_marker = new QComboBox(this);
    m_marker->setObjectName(QStringLiteral("chartPartMarker"));
    m_marker->setAccessibleName(tr("Mark at each point"));
    const QStringList markerNames = {tr("Automatic"), tr("None"), tr("Circle"), tr("Square"), tr("Diamond"), tr("Triangle"), tr("Cross"), tr("Star"), tr("Plus"), tr("Dash"), tr("Dot")};
    for (const QString &n : markerNames) m_marker->addItem(n);
    form->addRow(QString(), m_smooth);
    form->addRow(tr("Mark"), m_marker);
    form->addRow(tr("Pull-out"), m_pullOut);
    m_pointReset = new QPushButton(tr("Reset to Match Style"), this);
    m_pointReset->setObjectName(QStringLiteral("chartPointReset"));
    m_pointReset->setAutoDefault(false);
    connect(m_pointReset, &QPushButton::clicked, this, &FormatChartPartDialog::resetPoint);
    form->addRow(QString(), m_pointReset);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);
    connect(m_fillButton, &QPushButton::clicked, this, [this] { pickColor(true); });
    connect(m_lineButton, &QPushButton::clicked, this, [this] { pickColor(false); });
    connect(m_parts, &QComboBox::currentIndexChanged, this, [this](int i) {
        store();
        m_point = -1;
        load(i);
    });
    connect(m_pointChoice, &QSpinBox::valueChanged, this, [this](int i) {
        if (m_pointChoice->signalsBlocked()) return;
        store();
        m_point = i - 1;
        load(m_part);
    });
    m_point = part >= 2 && point >= 0 && point < chartPointCount(chart, part - 2) ? point : -1;
    load(std::clamp(part, 0, int(m_looks.size()) - 1));
    const QSignalBlocker block(m_parts);   // (the list starts where the part is: that is not a change of part)
    m_parts->setCurrentIndex(m_part);
}

void FormatChartPartDialog::showPointRows()
{
    // (a number box for the point, 0 for the whole series, up to the true number of points: a long series needs no long list)
    const QSignalBlocker block(m_pointChoice);
    const int count = m_part >= 2 ? chartPointCount(m_chart, m_part - 2) : 0;
    m_pointChoice->setRange(0, count);
    m_pointChoice->setValue(std::clamp(m_point + 1, 0, count));
    const ChartPointParts parts = m_part >= 2 ? chartPointParts(m_chart, m_part - 2) : ChartPointParts();
    const bool any = parts.fill || parts.marker || parts.pullOut;   // (a kind of chart that draws nothing of a point's own has no point to choose)
    if (auto *form = qobject_cast<QFormLayout *>(layout())) form->setRowVisible(m_pointChoice, m_part >= 2 && count > 0 && any);
}

int FormatChartPartDialog::currentPoint() const { return m_point; }

void FormatChartPartDialog::choosePoint(int point) { m_pointChoice->setValue(point + 1); }

void FormatChartPartDialog::setPullOut(double percent) { m_pullOut->setValue(percent); }

ChartPointFormat FormatChartPartDialog::pointNow(const QPair<int, int> &key) const
{
    if (m_points.contains(key)) return m_points.value(key);
    if (!m_resets.contains(key)) return pointFormatOf(m_chart, key.first, key.second);
    Chart reset = m_chart;
    resetPointFormat(&reset, key.first, key.second);
    return pointFormatOf(reset, key.first, key.second);
}

bool FormatChartPartDialog::pointResetEnabled() const
{
    if (m_part < 2 || m_point < 0) return false;
    return !m_resets.contains(QPair<int, int>(m_part - 2, m_point)) && pointHasOwnLook(m_chart, m_part - 2, m_point);
}

void FormatChartPartDialog::resetPoint()
{
    if (!pointResetEnabled()) return;
    const QPair<int, int> key(m_part - 2, m_point);
    m_points.remove(key);
    m_resets.insert(key);
    load(m_part);
}

void FormatChartPartDialog::pickColor(bool fill)
{
    const QColor chosen = QColorDialog::getColor(fill ? m_fill : m_line, this, fill ? tr("Fill") : tr("Line"));
    if (!chosen.isValid()) return;
    if (fill) setFill(chosen);
    else setLineColor(chosen);
}

void FormatChartPartDialog::load(int index)
{
    m_part = index;
    showPointRows();
    const bool series = index >= 2;
    const bool onPoint = series && m_point >= 0;
    ChartPartLook look = m_looks[index];
    double pullOut = 0;
    ChartPointParts parts;
    if (onPoint) {
        const ChartPointFormat f = pointNow(QPair<int, int>(index - 2, m_point));
        look = f.look;
        pullOut = f.explosion;
        parts = chartPointParts(m_chart, index - 2);
    }
    setWindowTitle(onPoint ? tr("Format Data Point") : tr("Format Chart Part"));
    m_fill = look.fill;
    m_line = look.line.color;
    m_noFill->setChecked(look.noFill);
    m_noLine->setChecked(look.line.none);
    m_width->setValue(look.line.width);
    m_fillButton->setIcon(swatchOf(m_fill));
    m_lineButton->setIcon(swatchOf(m_line));
    m_smooth->setChecked(look.smooth);
    m_pullOut->setValue(pullOut);
    if (auto *form = qobject_cast<QFormLayout *>(layout())) {
        // (a point shows only what its kind of chart draws for it)
        for (QWidget *w : m_fillRows) form->setRowVisible(w, !onPoint || parts.fill);
        for (QWidget *w : m_lineRows) form->setRowVisible(w, !onPoint || parts.border);
        form->setRowVisible(m_smooth, series && !onPoint);
        form->setRowVisible(m_marker, series && (!onPoint || parts.marker));
        form->setRowVisible(m_pullOut, onPoint && parts.pullOut);
        form->setRowVisible(m_pointReset, onPoint);
    }
    m_pointReset->setEnabled(pointResetEnabled());
    for (int i = 0; i < int(std::size(kMarkers)); ++i)
        if (kMarkers[i] == look.marker) m_marker->setCurrentIndex(i);
}

void FormatChartPartDialog::store()
{
    if (m_part < 0 || m_part >= m_looks.size()) return;
    if (m_part >= 2 && m_point >= 0) {
        // a point: its own format (only if the person changed it from what it showed)
        ChartPointFormat f;
        f.look.fill = m_fill;
        f.look.noFill = m_noFill->isChecked();
        f.look.line.color = m_line;
        f.look.line.none = m_noLine->isChecked();
        f.look.line.width = m_width->value();
        f.look.line.set = m_line.isValid() || f.look.line.none || f.look.line.width > 0;
        f.look.marker = kMarkers[std::clamp(m_marker->currentIndex(), 0, int(std::size(kMarkers)) - 1)];
        f.explosion = m_pullOut->value();
        const QPair<int, int> key(m_part - 2, m_point);
        const ChartPointFormat was = pointNow(key);
        if (was.look.fill != f.look.fill || was.look.noFill != f.look.noFill || was.look.line.color != f.look.line.color || was.look.line.none != f.look.line.none || was.look.line.width != f.look.line.width
            || was.look.marker != f.look.marker || was.explosion != f.explosion)
            m_points.insert(key, f);
        return;
    }
    ChartPartLook &look = m_looks[m_part];
    look.fill = m_fill;
    look.noFill = m_noFill->isChecked();
    look.line.color = m_line;
    look.line.none = m_noLine->isChecked();
    look.line.width = m_width->value();
    look.line.set = m_line.isValid() || look.line.none || look.line.width > 0;
    look.smooth = m_smooth->isChecked();
    look.marker = kMarkers[std::clamp(m_marker->currentIndex(), 0, int(std::size(kMarkers)) - 1)];
}

Chart FormatChartPartDialog::result() const
{
    const_cast<FormatChartPartDialog *>(this)->store();
    Chart out = m_chart;
    for (int i = 0; i < m_looks.size(); ++i) {
        const ChartPart part = i == 0 ? ChartPart::Area : i == 1 ? ChartPart::Plot : ChartPart::Series;
        // (a part the person left alone is not set again: the file's own look for it stays)
        const ChartPartLook now = partLookOf(m_chart, part, i - 2);
        const ChartPartLook &look = m_looks[i];
        if (now.fill == look.fill && now.noFill == look.noFill && now.line.color == look.line.color && now.line.none == look.line.none && now.line.width == look.line.width && now.smooth == look.smooth && now.marker == look.marker) continue;
        setPartLook(&out, part, i - 2, look);
    }
    for (const QPair<int, int> &key : m_resets) resetPointFormat(&out, key.first, key.second);
    for (auto it = m_points.cbegin(); it != m_points.cend(); ++it) setPointFormat(&out, it.key().first, it.key().second, it.value());
    return out;
}

int FormatChartPartDialog::partsShown() const { return m_parts->count(); }

int FormatChartPartDialog::currentPart() const { return m_parts->currentIndex(); }

void FormatChartPartDialog::choosePart(int index) { m_parts->setCurrentIndex(index); }

void FormatChartPartDialog::setFill(const QColor &color)
{
    m_fill = color;
    m_noFill->setChecked(false);
    m_fillButton->setIcon(swatchOf(color));
}

void FormatChartPartDialog::setNoFill(bool on) { m_noFill->setChecked(on); }

void FormatChartPartDialog::setLineColor(const QColor &color)
{
    m_line = color;
    m_noLine->setChecked(false);
    m_lineButton->setIcon(swatchOf(color));
}

void FormatChartPartDialog::setLineWidth(double points) { m_width->setValue(points); }

void FormatChartPartDialog::setSmooth(bool on) { m_smooth->setChecked(on); }

ChangeChartTypeDialog::ChangeChartTypeDialog(const QStringList &seriesNames, const QVector<SeriesKind> &now, const KindsPreviewFn &preview, QWidget *parent)
    : QDialog(parent), m_names(seriesNames), m_preview(preview)
{
    setWindowTitle(tr("Chart Kind"));
    setObjectName(QStringLiteral("changeTypeDialog"));
    auto *outer = new QVBoxLayout(this);
    auto *row = new QHBoxLayout;
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("chartKinds"));
    m_list->setAccessibleName(tr("Kind of chart"));
    m_list->setMinimumWidth(200);
    for (const ChartKindEntry &e : chartKindEntries()) {
        auto *item = new QListWidgetItem(chartKindName(e.kind), m_list);
        item->setData(Qt::UserRole, int(e.kind));
    }
    auto *combination = new QListWidgetItem(tr("Combination, series by series"), m_list);
    combination->setData(Qt::UserRole, -1);
    auto *right = new QVBoxLayout;
    m_big = new QLabel(this);
    m_big->setObjectName(QStringLiteral("chartPreview"));
    m_big->setAccessibleName(tr("Preview of the chart"));
    m_big->setMinimumSize(320, 220);
    m_big->setAlignment(Qt::AlignCenter);
    jp::softPanel(m_big);
    right->addWidget(m_big, 1);
    m_table = new QTableWidget(int(m_names.size()), 3, this);
    m_table->setObjectName(QStringLiteral("seriesKinds"));
    m_table->setAccessibleName(tr("Kind of each series"));
    m_table->setHorizontalHeaderLabels({tr("Series"), tr("Drawn as"), tr("Second axis")});
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setMaximumHeight(150);
    for (int i = 0; i < m_names.size(); ++i) {
        auto *name = new QTableWidgetItem(m_names[i]);
        name->setFlags(name->flags() & ~Qt::ItemIsEditable);
        m_table->setItem(i, 0, name);
        auto *box = new QComboBox(m_table);
        for (const ChartKind k : comboKinds()) box->addItem(chartKindName(k), int(k));
        m_table->setCellWidget(i, 1, box);
        auto *second = new QCheckBox(m_table);
        m_table->setCellWidget(i, 2, second);
        connect(box, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        connect(second, &QCheckBox::toggled, this, [this] { refresh(); });
    }
    right->addWidget(m_table);
    row->addWidget(m_list);
    row->addLayout(right, 1);
    outer->addLayout(row, 1);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        // a stock kind needs its series in a number and an order: a chart of other series is told so, not changed
        const QListWidgetItem *item = m_list->currentItem();
        const QString why = item && item->data(Qt::UserRole).toInt() >= 0 ? jp::office::sheet::stockProblem(ChartKind(item->data(Qt::UserRole).toInt()), int(m_names.size())) : QString();
        if (!why.isEmpty()) {
            jp::plainWarning(this, windowTitle(), why);
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);
    connect(m_list, &QListWidget::currentRowChanged, this, [this] { refresh(); });
    // what the chart is now: one kind for all, or a combination
    bool same = !now.isEmpty();
    for (const SeriesKind &k : now) same = same && k.kind == now.first().kind && !k.secondary;
    // (a stock chart is one kind: with a volume, a column first and the prices after it)
    ChartKind stock = now.isEmpty() ? ChartKind::Column : now.first().kind;
    bool isStock = !now.isEmpty() && jp::office::sheet::isStockKind(stock);
    for (const SeriesKind &k : now) isStock = isStock && (jp::office::sheet::isStockKind(k.kind) || k.kind == ChartKind::Column);
    if (now.size() > 1 && now.first().kind == ChartKind::Column && jp::office::sheet::isStockKind(now.value(1).kind)) {
        stock = now.value(1).kind == ChartKind::StockOHLC ? ChartKind::StockVOHLC : ChartKind::StockVHLC;
        isStock = true;
        for (int i = 1; i < now.size(); ++i) isStock = isStock && jp::office::sheet::isStockKind(now[i].kind);
    }
    if (isStock) chooseKind(stock);
    else if (same) chooseKind(now.first().kind);
    else chooseCombination(now);
    resize(640, 460);
}

bool ChangeChartTypeDialog::isCombination() const
{
    const QListWidgetItem *item = m_list->currentItem();
    return item && item->data(Qt::UserRole).toInt() < 0;
}

void ChangeChartTypeDialog::chooseKind(ChartKind kind)
{
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toInt() == int(kind)) m_list->setCurrentRow(i);
    refresh();
}

void ChangeChartTypeDialog::chooseCombination(const QVector<SeriesKind> &kinds)
{
    m_loading = true;
    for (int i = 0; i < m_names.size(); ++i) {
        const SeriesKind k = kinds.value(i);
        auto *box = qobject_cast<QComboBox *>(m_table->cellWidget(i, 1));
        auto *second = qobject_cast<QCheckBox *>(m_table->cellWidget(i, 2));
        int at = box->findData(int(k.kind));
        if (at < 0) at = 0;   // (a kind that does not mix is shown as columns)
        box->setCurrentIndex(at);
        second->setChecked(k.secondary);
    }
    m_loading = false;
    m_list->setCurrentRow(m_list->count() - 1);
    refresh();
}

QVector<SeriesKind> ChangeChartTypeDialog::kinds() const
{
    QVector<SeriesKind> out;
    const QListWidgetItem *item = m_list->currentItem();
    const int chosen = item ? item->data(Qt::UserRole).toInt() : 0;
    for (int i = 0; i < m_names.size(); ++i) {
        if (chosen >= 0) {
            const ChartKind k = ChartKind(chosen);
            // (the combination of the list: columns, and the last series a line against the second axes)
            out << (k == ChartKind::Combo && m_names.size() >= 2 ? (i == m_names.size() - 1 ? SeriesKind{ChartKind::LineMarkers, true} : SeriesKind{ChartKind::Column, false})
                                                                  : SeriesKind{k == ChartKind::Combo ? ChartKind::Column : k, false});
            continue;
        }
        SeriesKind s;
        s.kind = ChartKind(qobject_cast<QComboBox *>(m_table->cellWidget(i, 1))->currentData().toInt());
        s.secondary = qobject_cast<QCheckBox *>(m_table->cellWidget(i, 2))->isChecked();
        out << s;
    }
    return out;
}

void ChangeChartTypeDialog::refresh()
{
    if (m_loading) return;
    m_table->setEnabled(isCombination());
    if (!m_preview) return;
    const QImage image = m_preview(kinds(), QSize(320, 220));
    if (image.isNull()) m_big->setPixmap(QPixmap());
    else m_big->setPixmap(QPixmap::fromImage(image));
}

// ---- Properties

ObjectPropertiesDialog::ObjectPropertiesDialog(const ObjectProperties &now, QWidget *parent) : QDialog(parent), m_now(now)
{
    setWindowTitle(tr("Properties"));
    setObjectName(QStringLiteral("objectPropertiesDialog"));
    auto *outer = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_width = new QDoubleSpinBox(this);
    m_width->setObjectName(QStringLiteral("objectWidth"));
    m_width->setAccessibleName(tr("Width in points"));
    m_height = new QDoubleSpinBox(this);
    m_height->setObjectName(QStringLiteral("objectHeight"));
    m_height->setAccessibleName(tr("Height in points"));
    for (QDoubleSpinBox *b : {m_width, m_height}) {
        b->setRange(3, 3000);
        b->setDecimals(1);
        b->setSuffix(tr(" pt"));
    }
    m_width->setValue(now.widthPoints);
    m_height->setValue(now.heightPoints);
    m_ratioOf = now.heightPoints > 0 ? now.widthPoints / now.heightPoints : 1;
    m_name = new QLineEdit(now.name, this);
    m_name->setObjectName(QStringLiteral("objectName"));
    m_name->setAccessibleName(tr("Name"));
    form->addRow(tr("Name"), m_name);
    m_alt = new QPlainTextEdit(now.description, this);
    m_alt->setObjectName(QStringLiteral("objectAltText"));
    m_alt->setAccessibleName(tr("Alt text"));
    m_alt->setMaximumHeight(64);
    m_alt->setTabChangesFocus(true);
    form->addRow(tr("Alt text"), m_alt);
    form->addRow(tr("Width"), m_width);
    form->addRow(tr("Height"), m_height);
    m_ratio = new QCheckBox(tr("Keep the proportions"), this);
    m_ratio->setAccessibleName(tr("Keep the proportions"));
    m_ratio->setChecked(now.keepProportions);
    form->addRow(m_ratio);
    outer->addLayout(form);
    auto *group = new jp::Section(tr("When cells change"), this);
    auto *g = new QVBoxLayout(group);
    m_sizes = new QRadioButton(tr("Moves and stretches with its cells"), group);
    m_moves = new QRadioButton(tr("Moves with its cells, keeps its size"), group);
    m_stays = new QRadioButton(tr("Stay where it is"), group);
    m_sizes->setObjectName(QStringLiteral("followSizes"));
    m_moves->setObjectName(QStringLiteral("followMoves"));
    m_stays->setObjectName(QStringLiteral("followStays"));
    g->addWidget(m_sizes);
    g->addWidget(m_moves);
    g->addWidget(m_stays);
    (now.follows == AnchorKind::OneCell ? m_moves : now.follows == AnchorKind::Absolute ? m_stays : m_sizes)->setChecked(true);
    outer->addWidget(group);
    m_prints = new QCheckBox(tr("Print this object"), this);
    m_prints->setObjectName(QStringLiteral("objectPrints"));
    m_prints->setChecked(now.prints);
    outer->addWidget(m_prints);
    m_locked = new QCheckBox(tr("Locked"), this);
    m_locked->setObjectName(QStringLiteral("objectLocked"));
    m_locked->setToolTip(jp::plainToolTip(tr("When the sheet is protected, a locked object can't be moved, resized, changed, or deleted.")));
    m_locked->setChecked(now.locked);
    outer->addWidget(m_locked);
    connect(m_width, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (m_ratio->isChecked() && m_ratioOf > 0 && !m_height->hasFocus()) m_height->setValue(v / m_ratioOf);
    });
    connect(m_height, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (m_ratio->isChecked() && m_ratioOf > 0 && !m_width->hasFocus()) m_width->setValue(v * m_ratioOf);
    });
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);
}

ObjectProperties ObjectPropertiesDialog::result() const
{
    ObjectProperties p = m_now;
    p.name = m_name->text().trimmed().isEmpty() ? m_now.name : m_name->text().trimmed();
    p.description = m_alt->toPlainText().trimmed();
    p.widthPoints = m_width->value();
    p.heightPoints = m_height->value();
    p.follows = m_moves->isChecked() ? AnchorKind::OneCell : m_stays->isChecked() ? AnchorKind::Absolute : AnchorKind::TwoCell;
    p.keepProportions = m_ratio->isChecked();
    p.prints = m_prints->isChecked();
    p.locked = m_locked->isChecked();
    return p;
}

namespace {

// A number of an axis: as many decimals as it has, and no zeros after them (0.5, not 0.5000).
class AxisNumberBox : public QDoubleSpinBox {
public:
    explicit AxisNumberBox(QWidget *parent) : QDoubleSpinBox(parent)
    {
        setRange(-1e15, 1e15);
        setDecimals(10);
    }
    QString textFromValue(double v) const override
    {
        QLocale l = locale();
        l.setNumberOptions(QLocale::OmitGroupSeparator);
        return m_blank ? QString() : l.toString(v == 0 ? 0.0 : v, 'f', QLocale::FloatingPointShortest);   // (never "-0")
    }
    // The number the axis has. The box rounds it to its decimals and its range; one that is still what the box made of it is given back as it was.
    void give(double number)
    {
        setValue(number);
        m_given = number;
        m_shown = value();
    }
    double kept() const { return value() == m_shown ? m_given : value(); }
    // Shows nothing (an automatic unit where the scale has none).
    void setBlank(bool blank)
    {
        if (blank == m_blank) return;
        m_blank = blank;
        setSuffix(suffix());   // (makes the text again)
    }

private:
    double m_given = 0, m_shown = 0;
    bool m_blank = false;
};

double keptNumber(const QDoubleSpinBox *box) { return static_cast<const AxisNumberBox *>(box)->kept(); }

} // namespace

AxisScaleFn axisScaleOf(const jp::office::Chart &chart, const QSizeF &points, bool horizontal)
{
    // (a chart too big for its picture is drawn from fewer points, and the highest may not be one of them: asked once, since it takes a drawing)
    const int level = jp::office::chartDrawnLevel(chart, points);
    return [chart, points, horizontal, level](const jp::office::ChartAxis &axis) -> std::optional<jp::office::ChartAxisScale> {
        jp::office::Chart probe = chart;
        jp::office::sheet::setAxisFormat(&probe, horizontal, false, axis);
        return jp::office::chartAxisScale(probe, points, axis.id, level);
    };
}

FormatAxisDialog::FormatAxisDialog(const jp::office::ChartAxis &axis, const QString &title, QWidget *parent, const AxisScaleFn &scale)
    : QDialog(parent), m_axis(axis), m_scale(scale)
{
    setWindowTitle(title);
    setObjectName(QStringLiteral("formatAxisDialog"));
    auto *form = new QFormLayout(this);
    const bool numbers = axis.kind == jp::office::ChartAxis::Value;
    auto spin = [this](double value) {
        auto *box = new AxisNumberBox(this);
        box->give(value);
        return box;
    };
    // a number that is automatic or set: a box to turn the automatic on, and the number beside it
    auto row = [&](const QString &label, const QString &objectName, bool automatic, double value, QCheckBox **autoBox, QDoubleSpinBox **number) {
        auto *line = new QWidget(this);
        auto *h = new QHBoxLayout(line);
        h->setContentsMargins(0, 0, 0, 0);
        *autoBox = new QCheckBox(tr("Automatic"), line);
        (*autoBox)->setObjectName(objectName + QStringLiteral("Auto"));
        (*autoBox)->setChecked(automatic);
        *number = spin(value);
        (*number)->setObjectName(objectName);
        (*number)->setEnabled(!automatic);
        connect(*autoBox, &QCheckBox::toggled, *number, [n = *number](bool on) { n->setEnabled(!on); });
        h->addWidget(*autoBox);
        h->addWidget(*number);
        form->addRow(label, line);
        line->setEnabled(numbers);
    };
    row(tr("Lowest value:"), QStringLiteral("axisMin"), axis.autoMin, axis.min, &m_autoMin, &m_min);
    row(tr("Highest value:"), QStringLiteral("axisMax"), axis.autoMax, axis.max, &m_autoMax, &m_max);
    row(tr("Major unit:"), QStringLiteral("axisMajor"), axis.majorUnit == 0, axis.majorUnit, &m_autoMajor, &m_major);
    row(tr("Minor unit:"), QStringLiteral("axisMinor"), axis.minorUnit == 0, axis.minorUnit, &m_autoMinor, &m_minor);
    m_reversed = new QCheckBox(tr("Values in reverse order"), this);
    m_reversed->setChecked(axis.reversed);
    form->addRow(m_reversed);
    m_log = new QCheckBox(tr("Logarithmic scale, base"), this);
    m_log->setObjectName(QStringLiteral("axisLog"));
    m_log->setChecked(axis.logBase >= 2);
    auto *base = new AxisNumberBox(this);
    m_logBase = base;
    m_logBase->setDecimals(0);
    m_logBase->setObjectName(QStringLiteral("axisLogBase"));
    m_logBase->setAccessibleName(tr("Logarithmic scale, base"));
    m_logBase->setRange(2, 1000);
    base->give(axis.logBase >= 2 ? axis.logBase : 10);
    m_logBase->setEnabled(axis.logBase >= 2);
    connect(m_log, &QCheckBox::toggled, m_logBase, &QWidget::setEnabled);
    if (axis.kind == jp::office::ChartAxis::Value) form->addRow(m_log, m_logBase);
    // display units: the labels show the numbers divided (a custom unit the file holds stays as it is until another is chosen)
    m_units = new QComboBox(this);
    m_units->setObjectName(QStringLiteral("axisDisplayUnits"));
    m_units->setAccessibleDescription(tr("Display units"));
    m_units->addItem(tr("None"), QString());
    const struct { const char *code; const char *name; } units[] = {
        {"hundreds", QT_TR_NOOP("Hundreds")}, {"thousands", QT_TR_NOOP("Thousands")}, {"tenThousands", QT_TR_NOOP("Ten Thousands")}, {"hundredThousands", QT_TR_NOOP("Hundred Thousands")},
        {"millions", QT_TR_NOOP("Millions")}, {"tenMillions", QT_TR_NOOP("Ten Millions")}, {"hundredMillions", QT_TR_NOOP("Hundred Millions")}, {"billions", QT_TR_NOOP("Billions")},
        {"trillions", QT_TR_NOOP("Trillions")}};
    for (const auto &u : units) m_units->addItem(tr(u.name), QString::fromLatin1(u.code));
    if (axis.dispUnit == QLatin1String("custom")) m_units->addItem(tr("Custom (%1)").arg(axis.dispUnitCustom), QStringLiteral("custom"));
    m_units->setCurrentIndex(std::max(0, m_units->findData(axis.dispUnit)));
    if (axis.kind == jp::office::ChartAxis::Value) form->addRow(tr("Display units"), m_units);
    m_unitLabel = new QCheckBox(tr("Show the units' name on the chart"), this);
    m_unitLabel->setObjectName(QStringLiteral("axisDisplayUnitsLabel"));
    m_unitLabel->setChecked(axis.dispUnitShowLabel);
    if (axis.kind == jp::office::ChartAxis::Value) form->addRow(m_unitLabel);
    m_crosses = new QComboBox(this);
    m_crosses->setObjectName(QStringLiteral("axisCrosses"));
    m_crosses->addItem(tr("Automatic"), QStringLiteral("autoZero"));
    m_crosses->addItem(tr("At the lowest value"), QStringLiteral("min"));
    m_crosses->addItem(tr("At the highest value"), QStringLiteral("max"));
    m_crosses->addItem(tr("At this value:"), QStringLiteral("at"));
    m_crossAt = spin(axis.crossesAt);
    m_crossAt->setAccessibleName(jp::fieldName(tr("At this value:")));
    m_crosses->setCurrentIndex(axis.hasCrossesAt ? 3 : std::max(0, m_crosses->findData(axis.crosses)));
    m_crossAt->setEnabled(m_crosses->currentIndex() == 3);
    connect(m_crosses, &QComboBox::currentIndexChanged, m_crossAt, [this](int i) { m_crossAt->setEnabled(i == 3); });
    form->addRow(tr("The other axis crosses"), m_crosses);
    form->addRow(QString(), m_crossAt);
    m_linked = new QCheckBox(tr("Numbers as the cells show them"), this);
    m_linked->setChecked(axis.formatLinked);
    m_format = new QLineEdit(axis.format, this);
    m_format->setEnabled(!axis.formatLinked);
    connect(m_linked, &QCheckBox::toggled, m_format, [this](bool on) { m_format->setEnabled(!on); });
    form->addRow(m_linked);
    form->addRow(tr("Number format"), m_format);
    auto ticks = [&](const QString &label, const QString &now, QComboBox **box) {
        *box = new QComboBox(this);
        (*box)->addItem(tr("None"), QStringLiteral("none"));
        (*box)->addItem(tr("Outside"), QStringLiteral("out"));
        (*box)->addItem(tr("Inside"), QStringLiteral("in"));
        (*box)->addItem(tr("Across"), QStringLiteral("cross"));
        (*box)->setCurrentIndex(std::max(0, (*box)->findData(now)));
        form->addRow(label, *box);
    };
    ticks(tr("Major tick marks:"), axis.majorTick, &m_majorTick);
    ticks(tr("Minor tick marks:"), axis.minorTick, &m_minorTick);
    m_labels = new QComboBox(this);
    m_labels->setObjectName(QStringLiteral("axisLabels"));
    m_labels->addItem(tr("Next to the axis"), QStringLiteral("nextTo"));
    m_labels->addItem(tr("At the low end"), QStringLiteral("low"));
    m_labels->addItem(tr("At the high end"), QStringLiteral("high"));
    m_labels->addItem(tr("None"), QStringLiteral("none"));
    m_labels->setCurrentIndex(std::max(0, m_labels->findData(axis.labelPosition)));
    form->addRow(tr("Labels"), m_labels);
    m_rotate = new QCheckBox(tr("Turn the labels"), this);
    m_rotate->setChecked(axis.hasRotation);
    m_angle = spin(axis.labelRotation);
    m_angle->setAccessibleName(tr("Turn the labels"));
    m_angle->setRange(-90, 90);
    static_cast<AxisNumberBox *>(m_angle)->give(axis.labelRotation);   // (as the range has it)
    m_angle->setSuffix(QString::fromUtf8("\xC2\xB0"));
    m_angle->setEnabled(axis.hasRotation);
    connect(m_rotate, &QCheckBox::toggled, m_angle, &QWidget::setEnabled);
    form->addRow(m_rotate, m_angle);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);
    // The automatic numbers follow the ones that are set, and the kind of scale.
    for (const QCheckBox *box : {m_autoMin, m_autoMax, m_autoMajor, m_autoMinor, m_log}) connect(box, &QCheckBox::toggled, this, &FormatAxisDialog::showAutomatic);
    for (const QDoubleSpinBox *box : {m_min, m_max, m_major, m_minor, m_logBase}) connect(box, &QDoubleSpinBox::valueChanged, this, &FormatAxisDialog::showAutomatic);
    showAutomatic();
    m_first = result();
}

bool FormatAxisDialog::changed() const { return !jp::office::sheet::sameAxisFormat(result(), m_first); }

// Puts in the box of each automatic number what the chart uses for it.
void FormatAxisDialog::showAutomatic()
{
    if (!m_scale || m_axis.kind != jp::office::ChartAxis::Value) return;
    const std::optional<jp::office::ChartAxisScale> now = m_scale(result());
    if (!now) return;
    auto show = [](const QCheckBox *automatic, QDoubleSpinBox *box, double value) {
        if (!automatic->isChecked()) return;
        const QSignalBlocker quiet(box);
        box->setValue(value);
    };
    show(m_autoMin, m_min, now->min);
    show(m_autoMax, m_max, now->max);
    show(m_autoMajor, m_major, now->major);
    show(m_autoMinor, m_minor, now->minor);
    // (the marks of a logarithmic scale are at the powers of its base: it has no unit to show. One that is set is shown, and is used once the scale is not logarithmic)
    static_cast<AxisNumberBox *>(m_major)->setBlank(now->logarithmic && m_autoMajor->isChecked());
    static_cast<AxisNumberBox *>(m_minor)->setBlank(now->logarithmic && m_autoMinor->isChecked());
}

QString FormatAxisDialog::problem() const
{
    if (m_axis.kind == jp::office::ChartAxis::Value) {
        if (!m_autoMajor->isChecked() && keptNumber(m_major) <= 0) return tr("The major unit has to be more than 0, or Automatic.");
        if (!m_autoMinor->isChecked() && keptNumber(m_minor) <= 0) return tr("The minor unit has to be more than 0, or Automatic.");
    }
    return jp::office::sheet::axisFormatProblem(result());
}

void FormatAxisDialog::accept()
{
    if (const QString why = problem(); !why.isEmpty()) {
        jp::plainWarning(this, windowTitle(), why);
        return;
    }
    QDialog::accept();
}

jp::office::ChartAxis FormatAxisDialog::result() const
{
    jp::office::ChartAxis a = m_axis;
    if (a.kind == jp::office::ChartAxis::Value) {
        a.autoMin = m_autoMin->isChecked();
        a.autoMax = m_autoMax->isChecked();
        if (!a.autoMin) a.min = keptNumber(m_min);   // (an automatic box shows the chart's number, which is not the axis' own)
        if (!a.autoMax) a.max = keptNumber(m_max);
        a.majorUnit = m_autoMajor->isChecked() ? 0 : keptNumber(m_major);
        a.minorUnit = m_autoMinor->isChecked() ? 0 : keptNumber(m_minor);
        a.logBase = m_log->isChecked() ? keptNumber(m_logBase) : 0;
        a.dispUnit = m_units->currentData().toString();
        a.dispUnitShowLabel = m_unitLabel->isChecked();
    }
    a.reversed = m_reversed->isChecked();
    const QString crosses = m_crosses->currentData().toString();
    a.hasCrossesAt = crosses == QLatin1String("at");
    if (a.hasCrossesAt) a.crossesAt = keptNumber(m_crossAt);
    else a.crosses = crosses;
    a.formatLinked = m_linked->isChecked();
    if (!a.formatLinked) a.format = m_format->text().isEmpty() ? QStringLiteral("General") : m_format->text();
    a.majorTick = m_majorTick->currentData().toString();
    a.minorTick = m_minorTick->currentData().toString();
    a.labelPosition = m_labels->currentData().toString();
    a.hasRotation = m_rotate->isChecked();
    if (a.hasRotation) a.labelRotation = keptNumber(m_angle);
    return a;
}

// ---- Format Chart Text

QString FormatChartTextDialog::partName(int part)
{
    switch (ChartTextPart(part)) {
    case ChartTextPart::Title: return tr("Chart title");
    case ChartTextPart::AxisTitleH: return tr("Horizontal axis title");
    case ChartTextPart::AxisTitleV: return tr("Vertical axis title");
    case ChartTextPart::AxisLabelsH: return tr("Horizontal axis labels");
    case ChartTextPart::AxisLabelsV: return tr("Vertical axis labels");
    case ChartTextPart::Legend: return tr("Legend");
    case ChartTextPart::DataLabels: return tr("Data labels");
    }
    return QString();
}

FormatChartTextDialog::FormatChartTextDialog(const Chart &chart, int part, QWidget *parent) : QDialog(parent), m_chart(chart)
{
    setWindowTitle(tr("Format Chart Text"));
    setObjectName(QStringLiteral("formatChartTextDialog"));
    auto *form = new QFormLayout(this);
    m_choice = new QComboBox(this);
    m_choice->setObjectName(QStringLiteral("chartTextChoice"));
    m_choice->setAccessibleName(tr("Text of the chart"));
    for (int i = 0; i < kChartTextParts; ++i) {
        if (!chartTextPartApplies(chart, ChartTextPart(i))) continue;
        m_parts << i;
        m_looks << textLookOf(chart, ChartTextPart(i));
        m_first << m_looks.last();
        m_choice->addItem(partName(i));
    }
    form->addRow(tr("Text"), m_choice);
    m_family = new QComboBox(this);
    m_family->setObjectName(QStringLiteral("chartTextFamily"));
    m_family->setAccessibleName(tr("Font"));
    m_family->addItem(tr("Same as the chart"));
    m_family->addItems(QFontDatabase::families());
    m_family->setMaxVisibleItems(16);
    form->addRow(tr("Font"), m_family);
    m_size = new QDoubleSpinBox(this);
    m_size->setObjectName(QStringLiteral("chartTextSize"));
    m_size->setAccessibleName(tr("Size in points"));
    m_size->setRange(0, 400);
    m_size->setDecimals(1);
    m_size->setSingleStep(1);
    m_size->setSpecialValueText(tr("Automatic"));
    m_size->setSuffix(tr(" pt"));
    form->addRow(tr("Size"), m_size);
    m_bold = new QCheckBox(tr("Bold"), this);
    m_bold->setObjectName(QStringLiteral("chartTextBold"));
    m_italic = new QCheckBox(tr("Italic"), this);
    m_italic->setObjectName(QStringLiteral("chartTextItalic"));
    form->addRow(QString(), m_bold);
    form->addRow(QString(), m_italic);
    m_colorButton = new QPushButton(tr("Choose a Color…"), this);
    m_colorButton->setObjectName(QStringLiteral("chartTextColor"));
    m_autoColor = new QCheckBox(tr("Automatic color"), this);
    m_autoColor->setObjectName(QStringLiteral("chartTextAutoColor"));
    form->addRow(tr("Color"), m_colorButton);
    form->addRow(QString(), m_autoColor);
    m_preview = new QLabel(this);
    m_preview->setObjectName(QStringLiteral("chartTextPreview"));
    m_preview->setFixedSize(300, 190);
    m_preview->setAccessibleName(tr("The chart with this text"));
    form->addRow(m_preview);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);
    auto changed = [this] {
        if (m_loading) return;
        store();
        refresh();
    };
    connect(m_family, &QComboBox::currentIndexChanged, this, changed);
    connect(m_size, &QDoubleSpinBox::valueChanged, this, changed);
    connect(m_bold, &QCheckBox::checkStateChanged, this, [this, changed] {
        if (!m_loading) m_boldSet.insert(m_index);
        changed();
    });
    connect(m_italic, &QCheckBox::checkStateChanged, this, [this, changed] {
        if (!m_loading) m_italicSet.insert(m_index);
        changed();
    });
    connect(m_autoColor, &QCheckBox::toggled, this, [this, changed](bool on) {
        if (!m_loading && !on && !m_color.isValid()) m_color = m_chart.textColor.isValid() ? m_chart.textColor : QColor(Qt::black);
        m_colorButton->setEnabled(!on);
        changed();
    });
    connect(m_colorButton, &QPushButton::clicked, this, [this] { pickColor(); });
    connect(m_choice, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading) return;
        store();
        load(i);
        refresh();
    });
    int start = 0;
    for (int i = 0; i < m_parts.size(); ++i)
        if (m_parts[i] == part) start = i;
    m_index = -1;
    if (!m_parts.isEmpty()) {
        m_loading = true;
        m_choice->setCurrentIndex(start);
        m_loading = false;
        load(start);
    }
    m_choice->setEnabled(!m_parts.isEmpty());
    refresh();
}

int FormatChartTextDialog::partsShown() const { return int(m_parts.size()); }
int FormatChartTextDialog::partAt(int index) const { return m_parts.value(index, -1); }
int FormatChartTextDialog::currentIndex() const { return m_index; }

void FormatChartTextDialog::choosePart(int index)
{
    if (index >= 0 && index < m_parts.size()) m_choice->setCurrentIndex(index);
}

void FormatChartTextDialog::load(int index)
{
    m_loading = true;
    m_index = index;
    const ChartFont &f = m_looks.value(index);
    const int at = f.family.isEmpty() ? 0 : m_family->findText(f.family, Qt::MatchFixedString);
    if (!f.family.isEmpty() && at < 0) m_family->addItem(f.family);   // (a font this machine lacks stays what it is)
    m_family->setCurrentIndex(f.family.isEmpty() ? 0 : m_family->findText(f.family, Qt::MatchFixedString));
    m_size->setValue(f.size);
    // (the boxes show what is drawn; a part's bold and italic stay as the chart has them until the person changes the box)
    const ChartTextPart part = ChartTextPart(m_parts.value(index));
    m_bold->setChecked(chartTextBold(m_chart, f, textPartDefaultBold(part)));
    m_italic->setChecked(chartTextItalic(m_chart, f));
    m_color = f.color;
    m_autoColor->setChecked(!f.color.isValid());
    m_colorButton->setIcon(swatchOf(m_color));
    m_colorButton->setEnabled(f.color.isValid());
    m_loading = false;
}

ChartFont FormatChartTextDialog::look() const
{
    ChartFont f;
    f.family = m_family->currentIndex() <= 0 ? QString() : m_family->currentText();
    f.size = m_size->value();
    f.bold = m_boldSet.contains(m_index) || m_index < 0 ? (m_bold->isChecked() ? 1 : 0) : m_first.value(m_index).bold;
    f.italic = m_italicSet.contains(m_index) || m_index < 0 ? (m_italic->isChecked() ? 1 : 0) : m_first.value(m_index).italic;
    f.color = m_autoColor->isChecked() ? QColor() : m_color;
    return f;
}

void FormatChartTextDialog::store()
{
    if (m_index >= 0 && m_index < m_looks.size()) m_looks[m_index] = look();
}

Chart FormatChartTextDialog::result() const
{
    Chart out = m_chart;
    QVector<ChartFont> looks = m_looks;
    if (m_index >= 0 && m_index < looks.size()) looks[m_index] = look();
    for (int i = 0; i < m_parts.size(); ++i) setTextLook(&out, ChartTextPart(m_parts[i]), looks[i]);
    return out;
}

void FormatChartTextDialog::refresh()
{
    m_preview->setPixmap(QPixmap::fromImage(previewShown()));
}

QImage FormatChartTextDialog::previewShown() const { return chartPicture(result(), QSize(300, 190)); }

void FormatChartTextDialog::pickColor()
{
    const QColor chosen = QColorDialog::getColor(m_color, this, tr("Color of the text"));
    if (chosen.isValid()) setColor(chosen);
}

void FormatChartTextDialog::setFamily(const QString &family)
{
    if (family.isEmpty()) {
        m_family->setCurrentIndex(0);
        return;
    }
    int at = m_family->findText(family, Qt::MatchFixedString);
    if (at < 0) {
        m_family->addItem(family);
        at = m_family->count() - 1;
    }
    m_family->setCurrentIndex(at);
}

void FormatChartTextDialog::setSize(double points) { m_size->setValue(points); }
void FormatChartTextDialog::setBold(int state)
{
    if (m_index < 0) return;
    if (state < 0) {
        m_boldSet.remove(m_index);
        m_looks[m_index].bold = m_first.value(m_index).bold;
        load(m_index);
        refresh();
        return;
    }
    m_boldSet.insert(m_index);   // (even when the box already showed it: the part is then set)
    m_bold->setChecked(state);
    store();
    refresh();
}
void FormatChartTextDialog::setItalic(int state)
{
    if (m_index < 0) return;
    if (state < 0) {
        m_italicSet.remove(m_index);
        m_looks[m_index].italic = m_first.value(m_index).italic;
        load(m_index);
        refresh();
        return;
    }
    m_italicSet.insert(m_index);
    m_italic->setChecked(state);
    store();
    refresh();
}

void FormatChartTextDialog::setColor(const QColor &color)
{
    m_color = color;
    m_colorButton->setIcon(swatchOf(color));
    m_autoColor->setChecked(!color.isValid());
}

} // namespace jp
