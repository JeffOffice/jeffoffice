#include "app/stepseditor.h"

#include "app/getdata.h"
#include "app/icons.h"
#include "core/syslocale.h"
#include "app/plaintext.h"
#include "app/uistyle.h"

#include <QAbstractTableModel>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QTableView>
#include <QVBoxLayout>

using namespace jp::office::sheet;

namespace jp {

namespace {

QString shortText(const QString &text, int most)
{
    const QString visible = getDataVisibleText(text.left(most + 1));
    return text.size() > most ? visible.left(most) + QChar(0x2026) : visible;
}

// Text for a label or a list line: a way to break the line is put into every long run of characters with no space, so that one long name wraps inside the width it is given and never makes the window wider.
QString breakable(const QString &text)
{
    QString out;
    out.reserve(text.size() + text.size() / 16);
    int run = 0;
    for (const QChar c : text) {
        run = c.isSpace() ? 0 : run + 1;
        out += c;
        if (run == 28) {
            out += QChar(0x200B);
            run = 0;
        }
    }
    return out;
}

// A counted message with its number in the person's grouping (1,000): the %n form stays as it is for the plural forms, and the digits it printed are replaced.
QString groupedCount(QString text, int n)
{
    const QString plain = QString::number(n);
    const int at = text.indexOf(plain);
    if (at >= 0) text.replace(at, plain.size(), jp::systemLocale().locale.toString(n));
    return text;
}

QString inTitle(const QString &text) { return QCoreApplication::translate("jp::StepsEditor", text.toUtf8().constData()); }

// Asks what a new step needs besides its kind: the columns of a choice, the new name, what a filter compares with, or how a value is written.
class StepArgsDialog : public QDialog {
public:
    StepArgsDialog(DataStep *step, const QStringList &columns, QWidget *parent, bool editing = false, const QStringList &before = QStringList()) : QDialog(parent), m_step(step), m_editing(editing)
    {
        setObjectName(QStringLiteral("stepArgsDialog"));
        setWindowTitle(editing ? tr("Edit Step Settings") : tr("Add Step"));
        auto *layout = new QVBoxLayout(this);
        auto *form = new QFormLayout;
        layout->addLayout(form);
        const auto op = step->op;
        if (editing && op != DataStep::Op::Keep && op != DataStep::Op::Remove) {
            m_col = new QComboBox(this);
            m_col->setObjectName(QStringLiteral("stepColumn"));
            m_col->setAccessibleName(tr("Column"));
            for (const QString &c : before) m_col->addItem(shortText(c, 120), c);
            const int at = m_col->findData(step->col);
            if (at >= 0) m_col->setCurrentIndex(at);
            else if (!step->col.isEmpty()) {
                m_col->addItem(shortText(step->col, 120), step->col);
                m_col->setCurrentIndex(m_col->count() - 1);
            }
            form->addRow(tr("Column"), m_col);
        }
        if (op == DataStep::Op::Keep || op == DataStep::Op::Remove) {
            auto *about = new QLabel(op == DataStep::Op::Keep ? tr("Tick the columns to keep.") : tr("Tick the columns to take out."), this);
            about->setWordWrap(true);
            layout->insertWidget(0, about);
            m_columns = new QListWidget(this);
            m_columns->setObjectName(QStringLiteral("stepColumns"));
            m_columns->setAccessibleName(tr("Columns"));
            for (const QString &c : columns) {
                auto *item = new QListWidgetItem(shortText(c, 120), m_columns);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                item->setCheckState(editing ? (step->cols.contains(c) ? Qt::Checked : Qt::Unchecked) : (op == DataStep::Op::Keep || c.compare(step->col, Qt::CaseInsensitive) == 0 ? Qt::Checked : Qt::Unchecked));
                item->setData(Qt::UserRole, c);
            }
            layout->insertWidget(1, m_columns);
        } else if (op == DataStep::Op::Rename) {
            m_text = new QLineEdit(editing ? step->to : step->col, this);
            m_text->setObjectName(QStringLiteral("stepNewName"));
            m_text->setAccessibleName(tr("New name"));
            m_text->setMaxLength(kMaxDataStepChars);
            form->addRow(tr("New name"), m_text);
        } else if (op == DataStep::Op::Filter) {
            m_compare = new QComboBox(this);
            m_compare->setObjectName(QStringLiteral("stepCompare"));
            m_compare->setAccessibleName(tr("Keep rows where the value"));
            for (const auto &c : comparisons()) m_compare->addItem(c.second, c.first);
            m_text = new QLineEdit(this);
            m_text->setObjectName(QStringLiteral("stepValue"));
            m_text->setAccessibleName(tr("Value"));
            m_text->setMaxLength(kMaxDataStepChars);
            form->addRow(tr("Keep rows where %1").arg(shortText(step->col, 60)), m_compare);
            form->addRow(tr("Value"), m_text);
            connect(m_compare, &QComboBox::currentIndexChanged, this, [this] { m_text->setEnabled(m_compare->currentIndex() < 8); });
            if (editing) {
                m_compare->setCurrentIndex(std::max(0, m_compare->findData(step->cmp)));
                m_text->setText(step->value);
                m_text->setEnabled(m_compare->currentIndex() < 8);
            }
        } else if (op == DataStep::Op::Kind && step->kind == QLatin1String("date")) {
            m_order = new QComboBox(this);
            m_order->setObjectName(QStringLiteral("stepOrder"));
            m_order->setAccessibleName(tr("Order of the date"));
            m_order->addItem(tr("Month, day, year"), QStringLiteral("MDY"));
            m_order->addItem(tr("Day, month, year"), QStringLiteral("DMY"));
            m_order->addItem(tr("Year, month, day"), QStringLiteral("YMD"));
            if (editing) m_order->setCurrentIndex(std::max(0, m_order->findData(step->order)));
            form->addRow(tr("Dates are written"), m_order);
        } else if (op == DataStep::Op::Kind && step->kind == QLatin1String("number")) {
            m_decimal = new QComboBox(this);
            m_decimal->setObjectName(QStringLiteral("stepDecimal"));
            m_decimal->setAccessibleName(tr("Decimal mark"));
            m_decimal->addItem(tr("Period"), QStringLiteral("."));
            m_decimal->addItem(tr("Comma"), QStringLiteral(","));
            m_group = new QComboBox(this);
            m_group->setObjectName(QStringLiteral("stepGroup"));
            m_group->setAccessibleName(tr("Thousands mark"));
            m_group->addItem(tr("Comma"), QStringLiteral(","));
            m_group->addItem(tr("Period"), QStringLiteral("."));
            m_group->addItem(tr("Space"), QStringLiteral(" "));
            if (editing) {
                m_decimal->setCurrentIndex(std::max(0, m_decimal->findData(step->decimal.isEmpty() ? QStringLiteral(".") : step->decimal)));
                m_group->setCurrentIndex(std::max(0, m_group->findData(step->group.isEmpty() ? QStringLiteral(",") : step->group)));
            }
            form->addRow(tr("Decimal mark"), m_decimal);
            form->addRow(tr("Thousands mark"), m_group);
        }
        if (editing && op == DataStep::Op::Sort) {
            m_dir = new QComboBox(this);
            m_dir->setObjectName(QStringLiteral("stepDirection"));
            m_dir->setAccessibleName(tr("Order"));
            m_dir->addItem(tr("Smallest first"), false);
            m_dir->addItem(tr("Largest first"), true);
            m_dir->setCurrentIndex(step->descending ? 1 : 0);
            form->addRow(tr("Order"), m_dir);
        }
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        if (m_text) m_text->setFocus();
    }
    void accept() override
    {
        if (m_col && m_col->currentIndex() >= 0) m_step->col = m_col->currentData().toString();
        if (m_dir) m_step->descending = m_dir->currentData().toBool();
        if (m_columns) {
            m_step->cols.clear();
            for (int i = 0; i < m_columns->count(); ++i)
                if (m_columns->item(i)->checkState() == Qt::Checked) m_step->cols << m_columns->item(i)->data(Qt::UserRole).toString();
            if (m_step->cols.isEmpty()) return;
        } else if (m_step->op == DataStep::Op::Rename) {
            m_step->to = m_text->text().trimmed();
            if (m_step->to.isEmpty()) return;
        } else if (m_step->op == DataStep::Op::Filter) {
            m_step->cmp = m_compare->currentData().toString();
            m_step->value = m_compare->currentIndex() < 8 ? m_text->text() : QString();
        } else if (m_order) {
            m_step->order = m_order->currentData().toString();
        } else if (m_decimal) {
            const QString decimal = m_decimal->currentData().toString(), group = m_group->currentData().toString();
            if (decimal == group) return;
            m_step->decimal = decimal;
            m_step->group = group;
        }
        QDialog::accept();
    }

private:
    static QVector<QPair<QString, QString>> comparisons()
    {
        return {{QStringLiteral("eq"), inTitle("equals")},     {QStringLiteral("ne"), inTitle("does not equal")}, {QStringLiteral("contains"), inTitle("contains")}, {QStringLiteral("notcontains"), inTitle("does not contain")},
                {QStringLiteral("gt"), inTitle("is greater than")}, {QStringLiteral("ge"), inTitle("is at least")}, {QStringLiteral("lt"), inTitle("is less than")},   {QStringLiteral("le"), inTitle("is at most")},
                {QStringLiteral("blank"), inTitle("is blank")}, {QStringLiteral("notblank"), inTitle("is not blank")}};
    }
    DataStep *m_step;
    bool m_editing = false;
    QComboBox *m_col = nullptr, *m_dir = nullptr;
    QListWidget *m_columns = nullptr;
    QLineEdit *m_text = nullptr;
    QComboBox *m_compare = nullptr, *m_order = nullptr, *m_decimal = nullptr, *m_group = nullptr;
};

// The lines of the list of steps. A step that can't run shows its problem under it, indented, with the warning sign and its color; the steps after it are dimmed.
class StepLineDelegate : public QStyledItemDelegate {
public:
    enum { TitleRole = Qt::UserRole + 1, ProblemRole, DimRole, SubRole };
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem o = option;
        initStyleOption(&o, index);
        const QString title = index.data(TitleRole).toString(), problem = index.data(ProblemRole).toString();
        if (title.isEmpty()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        o.text.clear();
        o.widget->style()->drawControl(QStyle::CE_ItemViewItem, &o, painter, o.widget);
        const bool selected = option.state & QStyle::State_Selected;
        const QRect box = o.rect.adjusted(kPad, kPad / 2, -kPad, -kPad / 2);
        QColor ink = selected ? option.palette.color(QPalette::HighlightedText) : option.palette.color(QPalette::Text);
        if (!selected && index.data(DimRole).toBool()) ink = jp::uiMuted();
        painter->save();
        painter->setFont(o.font);
        painter->setPen(ink);
        const QRect titleBox = painter->fontMetrics().boundingRect(box, Qt::TextWordWrap, title);
        painter->drawText(box, Qt::TextWordWrap, title);
        if (!problem.isEmpty()) {
            const int pad = kIndent + kSign + 4;
            const QRect at(box.left() + kIndent, titleBox.bottom() + 3, box.width() - kIndent, 0);
            const QPixmap sign = jp::boxSign(QMessageBox::Warning, kSign, painter->device()->devicePixelRatioF());
            painter->drawPixmap(QRect(at.left(), at.top() + 1, kSign, kSign), sign);
            painter->setPen(selected ? ink : jp::uiDanger());
            painter->drawText(QRect(box.left() + pad, at.top(), box.width() - pad, o.rect.bottom() - at.top()), Qt::TextWordWrap, problem);
        }
        if (const QString sub = index.data(SubRole).toString(); !sub.isEmpty()) {
            painter->setPen(selected ? ink : jp::uiMuted());
            painter->drawText(QRect(box.left() + kIndent, titleBox.bottom() + 3, box.width() - kIndent, o.rect.bottom() - titleBox.bottom() - 3), Qt::TextWordWrap, sub);
        }
        painter->restore();
    }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QString title = index.data(TitleRole).toString(), problem = index.data(ProblemRole).toString();
        if (title.isEmpty()) return QStyledItemDelegate::sizeHint(option, index);
        const QFontMetrics fm(option.font);
        const int width = std::max(120, option.rect.width() - 2 * kPad);
        int h = fm.boundingRect(QRect(0, 0, width, 100000), Qt::TextWordWrap, title).height();
        if (!index.data(SubRole).toString().isEmpty()) h += 3 + fm.height();
        if (!problem.isEmpty()) h += 3 + std::max(kSign, fm.boundingRect(QRect(0, 0, width - kIndent - kSign - 4, 100000), Qt::TextWordWrap, problem).height());
        return QSize(width, h + kPad);
    }

private:
    static constexpr int kPad = 6, kIndent = 14, kSign = 16;
};

}   // namespace

// The rows shown. A cell is shown with anything that could fake what is read (a line break, a direction override) as a visible code, and no more than the first part of a long value.
class StepsPreviewModel : public QAbstractTableModel {
public:
    explicit StepsPreviewModel(QObject *parent) : QAbstractTableModel(parent) {}
    void set(const DataRows &rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }
    int rowCount(const QModelIndex &parent = QModelIndex()) const override { return parent.isValid() ? 0 : int(m_rows.rows.size()); }
    int columnCount(const QModelIndex &parent = QModelIndex()) const override { return parent.isValid() ? 0 : int(m_rows.header.size()); }
    QString text(int row, int column) const { return shortText(m_rows.rows.value(row).value(column).text, 200); }
    QString header(int column) const { return shortText(m_rows.header.value(column), 120); }
    QStringList names() const { return m_rows.header; }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid()) return QVariant();
        if (role == Qt::DisplayRole) return text(index.row(), index.column());
        if (role == Qt::TextAlignmentRole) return int(m_rows.rows.value(index.row()).value(index.column()).kind == 'n' ? (Qt::AlignRight | Qt::AlignVCenter) : (Qt::AlignLeft | Qt::AlignVCenter));
        return QVariant();
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole) return QVariant();
        return orientation == Qt::Horizontal ? QVariant(header(section)) : QVariant(section + 1);
    }

private:
    DataRows m_rows;
};

StepsEditor::StepsEditor(const DataConnection &conn, const DataRows &source, bool moreRows, QWidget *parent)
    : QDialog(parent), m_conn(conn), m_source(source), m_more(moreRows), m_steps(conn.steps), m_original(conn.steps)
{
    // (the same limits as the reads of a file: what is held, and what the steps run on, is counted here before any step runs)
    if (m_source.rows.size() > kPreviewRows) {
        m_source.rows.resize(kPreviewRows);
        m_more = true;
    }
    m_wide = m_source.header.size() > DataLimits().maxCols;
    setObjectName(QStringLiteral("stepsEditor"));
    setWindowTitle(tr("Edit Query"));
    setMinimumSize(520, 380);
    resize(980, 560);
    auto *layout = new QVBoxLayout(this);
    auto *split = new QSplitter(Qt::Horizontal, this);
    split->setChildrenCollapsible(false);
    layout->addWidget(split, 1);

    auto *left = new QWidget(split);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    auto *stepsHead = new QLabel(tr("Applied Steps"), left);
    leftLayout->addWidget(stepsHead);
    m_list = new QListWidget(left);
    m_list->setObjectName(QStringLiteral("stepsList"));
    m_list->setAccessibleName(tr("Applied steps"));
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->setWordWrap(true);
    m_list->setItemDelegate(new StepLineDelegate(m_list));
    m_list->setUniformItemSizes(false);
    m_list->setMinimumWidth(240);
    m_list->setMinimumHeight(150);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    stepsHead->setBuddy(m_list);
    leftLayout->addWidget(m_list, 1);
    auto *buttons1 = new QHBoxLayout;
    m_rename = new QPushButton(tr("Rename Step…"), left);
    m_rename->setObjectName(QStringLiteral("stepRename"));
    m_edit = new QPushButton(tr("Edit Step Settings…"), left);
    m_edit->setObjectName(QStringLiteral("stepEdit"));
    m_delete = new QPushButton(tr("Delete Step"), left);
    m_delete->setObjectName(QStringLiteral("stepDelete"));
    buttons1->addWidget(m_rename);
    buttons1->addWidget(m_delete);
    leftLayout->addLayout(buttons1);
    leftLayout->addWidget(m_edit);
    auto *buttons2 = new QHBoxLayout;
    m_up = new QPushButton(tr("Move Up"), left);
    m_up->setObjectName(QStringLiteral("stepUp"));
    m_down = new QPushButton(tr("Move Down"), left);
    m_down->setObjectName(QStringLiteral("stepDown"));
    buttons2->addWidget(m_up);
    buttons2->addWidget(m_down);
    leftLayout->addLayout(buttons2);
    m_add = new QPushButton(tr("Add Step"), left);
    m_add->setObjectName(QStringLiteral("stepAdd"));
    m_add->setAccessibleName(tr("Add a step for the chosen column"));
    leftLayout->addWidget(m_add);
    // (the message has all the height its lines need, inside an area of a few lines that scrolls: lines are never cut off)
    auto *noteArea = new QScrollArea(left);
    noteArea->setObjectName(QStringLiteral("stepsNoteArea"));
    noteArea->setAccessibleName(tr("Message"));
    noteArea->setFrameShape(QFrame::NoFrame);
    noteArea->setWidgetResizable(true);
    noteArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    noteArea->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    noteArea->setMinimumWidth(0);
    noteArea->setFixedHeight(noteArea->fontMetrics().lineSpacing() * 5 + 4);
    noteArea->viewport()->setAutoFillBackground(false);
    m_note = plainLabel(new QLabel);
    m_note->setObjectName(QStringLiteral("stepsNote"));
    m_note->setWordWrap(true);
    m_note->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_note->setAccessibleName(tr("Message"));
    m_note->setMinimumWidth(0);
    noteArea->setWidget(m_note);
    leftLayout->addWidget(noteArea);

    auto *right = new QWidget(split);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    m_head = plainLabel(new QLabel(right));
    m_head->setObjectName(QStringLiteral("stepsPreviewHead"));
    m_head->setWordWrap(true);
    m_head->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    rightLayout->addWidget(m_head);
    m_model = new StepsPreviewModel(this);
    m_view = new QTableView(right);
    m_view->setObjectName(QStringLiteral("stepsPreview"));
    m_view->setAccessibleName(tr("Rows after the chosen step"));
    m_view->setModel(m_model);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->horizontalHeader()->setDefaultSectionSize(120);
    m_view->horizontalHeader()->setMaximumSectionSize(320);
    m_view->horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setTextElideMode(Qt::ElideRight);
    rightLayout->addWidget(m_view, 1);
    split->addWidget(left);
    split->addWidget(right);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setSizes({300, 680});

    auto *box = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_load = box->button(QDialogButtonBox::Ok);
    m_load->setText(tr("Close && Load"));
    m_load->setObjectName(QStringLiteral("stepsLoad"));
    layout->addWidget(box);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_building || row < 0) return;
        showStep(row - 1);
        updateButtons();
    });
    connect(m_rename, &QPushButton::clicked, this, [this] { askRename(); });
    connect(m_edit, &QPushButton::clicked, this, [this] { editStepSettings(currentStep()); });
    connect(m_delete, &QPushButton::clicked, this, [this] { removeStep(currentStep()); });
    connect(m_up, &QPushButton::clicked, this, [this] { moveStep(currentStep(), -1); });
    connect(m_down, &QPushButton::clicked, this, [this] { moveStep(currentStep(), 1); });
    connect(m_add, &QPushButton::clicked, this, [this] {
        const QModelIndex at = m_view->currentIndex();
        QMenu *menu = makeColumnMenu(at.isValid() ? at.column() : 0, this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->popup(m_add->mapToGlobal(QPoint(0, m_add->height())));
    });
    auto popupFor = [this](const QPoint &where, int column) {
        QMenu *menu = makeColumnMenu(column, this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->popup(m_view->viewport()->mapToGlobal(where));
    };
    connect(m_view->horizontalHeader(), &QWidget::customContextMenuRequested, this, [this, popupFor](const QPoint &p) {
        const int column = m_view->horizontalHeader()->logicalIndexAt(p);
        if (column >= 0) popupFor(QPoint(p.x(), 0), column);
    });
    connect(m_view->horizontalHeader(), &QHeaderView::sectionClicked, this, [this, popupFor](int column) { popupFor(QPoint(m_view->horizontalHeader()->sectionViewportPosition(column), 0), column); });
    connect(m_view, &QWidget::customContextMenuRequested, this, [this, popupFor](const QPoint &p) {
        const QModelIndex at = m_view->indexAt(p).isValid() ? m_view->indexAt(p) : m_view->currentIndex();
        if (at.isValid()) popupFor(p, at.column());
    });
    m_rename->setAccessibleName(tr("Rename the chosen step"));
    m_edit->setAccessibleName(tr("Change the settings of the chosen step"));
    m_delete->setAccessibleName(tr("Delete the chosen step"));
    m_up->setAccessibleName(tr("Move the chosen step up"));
    m_down->setAccessibleName(tr("Move the chosen step down"));
    m_load->setAccessibleName(tr("Close and load the rows"));
    box->button(QDialogButtonBox::Cancel)->setAccessibleName(tr("Cancel and keep the query as it was"));
    // (the keyboard goes through the list first, then the step buttons, the rows, and the two closing buttons)
    setTabOrder(m_list, m_rename);
    setTabOrder(m_rename, m_edit);
    setTabOrder(m_edit, m_delete);
    setTabOrder(m_delete, m_up);
    setTabOrder(m_up, m_down);
    setTabOrder(m_down, m_add);
    setTabOrder(m_add, m_note->parentWidget()->parentWidget());
    setTabOrder(m_note->parentWidget()->parentWidget(), m_view);
    setTabOrder(m_view, box->button(QDialogButtonBox::Cancel));
    setTabOrder(box->button(QDialogButtonBox::Cancel), m_load);
    rebuild(m_steps.isEmpty() ? -1 : int(m_steps.size()) - 1);
}

StepsEditor::~StepsEditor() = default;

// Cancel and Escape: with steps changed, asked once whether to throw the changes away.
void StepsEditor::reject()
{
    if (changed()) {
        const bool discard = m_discardAsker ? m_discardAsker()
                                            : plainQuestion(this, tr("Edit Query"), tr("Discard the changes to this query's steps?"), QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Discard;
        if (!discard) return;
    }
    QDialog::reject();
}

bool StepsEditor::changed() const { return !(m_steps == m_original); }
QString StepsEditor::message() const { return m_message; }
int StepsEditor::previewRows() const { return m_model->rowCount(); }
int StepsEditor::previewColumns() const { return m_model->columnCount(); }
QString StepsEditor::previewHeader(int column) const { return m_model->header(column); }
QString StepsEditor::previewCell(int row, int column) const { return m_model->text(row, column); }
int StepsEditor::sourceRows() const { return int(m_source.rows.size()); }
int StepsEditor::currentStep() const { return m_list->currentRow() - 1; }

void StepsEditor::selectStep(int step)
{
    if (step >= -1 && step < m_steps.size()) m_list->setCurrentRow(step + 1);
}

QString StepsEditor::stepTitle(int step) const { return step < 0 || step >= m_steps.size() ? QString() : dataStepTitle(m_steps[step]); }

QString StepsEditor::stepText(int step) const
{
    const QListWidgetItem *item = m_list->item(step + 1);
    return item ? item->text() : QString();
}

// Runs every step on a copy of the rows of the file: which one fails (if any) and why.
void StepsEditor::runAll()
{
    m_failed = -1;
    m_why.clear();
    m_noRows = !m_wide && m_steps.isEmpty() && m_source.rows.isEmpty() && !m_more;
    if (m_wide || m_steps.isEmpty()) return;
    DataRows rows = m_source;
    ++m_runs;
    const DataStepsRun run = applyDataSteps(m_steps, &rows, nullptr);
    if (!run.ok) {
        m_failed = run.failedStep;
        m_why = run.why;
    } else {
        // (certain only when the preview holds every row of the file: with more rows past it, the rest may still give some)
        m_noRows = rows.rows.isEmpty() && !m_more;
    }
}

// The rows after `step` (-1: as the file has them); a step that failed, and the ones after it, show the rows after the last step that ran.
void StepsEditor::showStep(int step)
{
    if (m_wide) {
        m_shown = -1;
        m_model->set(DataRows());
        m_head->setText(tr("The rows of the file can't be shown"));
        setNote(tooWideText());
        m_load->setEnabled(false);
        return;
    }
    int last = std::min<int>(step, int(m_steps.size()) - 1);
    if (m_failed >= 0 && last >= m_failed) last = m_failed - 1;
    DataRows rows = m_source;
    if (last >= 0) {
        QVector<DataStep> some = m_steps.mid(0, last + 1);
        ++m_runs;
        applyDataSteps(some, &rows, nullptr);
    }
    m_shown = last;
    m_model->set(rows);
    const int shown = int(rows.rows.size());
    QString head = last < 0 ? tr("The rows of the file, as they are read") : tr("The rows after step %1").arg(last + 1);
    head += QStringLiteral(", ") + groupedCount(tr("%n row(s) in the preview", nullptr, shown), shown) + QStringLiteral(", ") + groupedCount(tr("%n column(s)", nullptr, int(rows.header.size())), int(rows.header.size()));
    if (m_more) head += QStringLiteral(". ") + tr("The preview uses the first %1 rows of the file. Close & Load reads them all.").arg(jp::systemLocale().locale.toString(kPreviewRows));
    m_head->setText(head);
    QString note = m_message;
    if (m_failed >= 0) {
        note = m_why;
        if (step >= m_failed) note += QLatin1Char(' ') + (last >= 0 ? tr("The rows shown are after step %1, the last one that could run.").arg(last + 1) : tr("The rows shown are the rows of the file."));
    }
    if (m_failed < 0 && rows.rows.isEmpty()) {
        const QString none = last < 0 ? tr("The file has no rows.") : tr("No rows are left after this step.");
        note = note.isEmpty() ? none : note + QLatin1Char(' ') + none;
    }
    setNote(note);
    m_load->setEnabled(m_failed < 0 && !m_noRows);
}

// The message under the list: wrapped inside the width the window has, and cut at a length that fits a few lines; the whole text is in the tooltip and the accessible description.
void StepsEditor::setNote(const QString &text)
{
    m_note->setText(breakable(shortText(text, 260)));
    m_note->setToolTip(jp::plainToolTip(getDataVisibleText(text)));
    m_note->setAccessibleDescription(getDataVisibleText(text));
}

void StepsEditor::rebuild(int select)
{
    m_building = true;
    m_list->clear();
    auto *source = new QListWidgetItem(tr("Source: %1").arg(shortText(QFileInfo(m_conn.path).fileName(), 120)), m_list);
    source->setToolTip(jp::plainToolTip(getDataVisibleText(m_conn.path)));
    runAll();
    for (int i = 0; i < m_steps.size(); ++i) {
        const QString title = QStringLiteral("%1. ").arg(i + 1) + shortText(dataStepTitle(m_steps[i]), 150);
        QString text = title, problem;
        const bool dim = m_failed >= 0 && i > m_failed;
        if (m_failed >= 0 && i == m_failed) problem = tr("Can't run: %1").arg(shortText(m_why, 200));
        else if (dim) problem = tr("Not run");
        if (!problem.isEmpty()) text += QLatin1Char('\n') + problem;
        auto *item = new QListWidgetItem(text, m_list);
        item->setData(StepLineDelegate::TitleRole, breakable(title));
        if (i == m_failed) item->setData(StepLineDelegate::ProblemRole, breakable(problem));
        else if (dim) item->setData(StepLineDelegate::SubRole, problem);
        item->setData(StepLineDelegate::DimRole, dim);
        item->setToolTip(jp::plainToolTip(getDataVisibleText(dataStepTitle(m_steps[i]) + (problem.isEmpty() ? QString() : QStringLiteral("\n") + problem))));
        item->setData(Qt::AccessibleTextRole, text);
    }
    m_building = false;
    m_list->setCurrentRow(std::min<int>(select + 1, int(m_steps.size())));
    showStep(currentStep());
    updateButtons();
}

void StepsEditor::updateButtons()
{
    const int at = currentStep();
    const bool step = at >= 0;
    m_rename->setEnabled(step);
    m_edit->setEnabled(step);
    m_delete->setEnabled(step);
    m_up->setEnabled(step && at > 0);
    m_down->setEnabled(step && at + 1 < m_steps.size());
}

// A list of steps replaces the one held, unless it would make the steps fail where they did not (`refuseNewFailure`); the reason then is the message and nothing changes.
bool StepsEditor::tryList(const QVector<DataStep> &steps, int select, bool refuseNewFailure)
{
    // (the saved form of the steps has a limit of its own: a list that would be too long to be read back is refused, never saved)
    if (steps.size() > m_steps.size() || (!steps.isEmpty() && steps != m_steps)) {
        if (dataStepsToJson(steps).size() > kMaxDataStepsJsonChars && dataStepsToJson(steps).size() > dataStepsToJson(m_steps).size()) {
            m_message = tr("These steps are too long to be saved with the query. Shorten the names or take out a step.");
            setNote(m_message);
            return false;
        }
    }
    if (refuseNewFailure && !m_wide && m_failed < 0 && !steps.isEmpty()) {
        DataRows rows = m_source;
        ++m_runs;
        const DataStepsRun run = applyDataSteps(steps, &rows, nullptr);
        if (!run.ok) {
            m_message = run.why;
            setNote(m_message);
            return false;
        }
    }
    m_message.clear();
    m_steps = steps;
    rebuild(select);
    return true;
}

QString StepsEditor::tooWideText() const
{
    return tr("This file has %1 columns, and the steps can work on no more than %2, so its steps can't be edited here.").arg(jp::systemLocale().locale.toString(qlonglong(m_source.header.size())), jp::systemLocale().locale.toString(DataLimits().maxCols));
}

bool StepsEditor::addStep(const DataStep &step)
{
    if (m_wide) {
        m_message = tooWideText();
        setNote(m_message);
        return false;
    }
    if (m_steps.size() >= kMaxDataSteps) {
        m_message = tr("A query can have no more than %1 steps.").arg(kMaxDataSteps);
        setNote(m_message);
        return false;
    }
    QVector<DataStep> now = m_steps;
    const int at = std::min<int>(currentStep() + 1, int(now.size()));
    now.insert(at, step);
    if (!tryList(now, at, true)) {
        m_message += QLatin1Char(' ') + tr("The step was not added.");
        setNote(m_message);
        return false;
    }
    return true;
}

bool StepsEditor::removeStep(int step)
{
    if (step < 0 || step >= m_steps.size()) return false;
    QVector<DataStep> now = m_steps;
    now.removeAt(step);
    return tryList(now, std::min<int>(step, int(now.size()) - 1), false);
}

bool StepsEditor::moveStep(int step, int by)
{
    const int to = step + by;
    if (step < 0 || step >= m_steps.size() || to < 0 || to >= m_steps.size() || (by != -1 && by != 1)) return false;
    QVector<DataStep> now = m_steps;
    std::swap(now[step], now[to]);
    if (!tryList(now, to, true)) {
        m_message += QLatin1Char(' ') + tr("The step was not moved.");
        setNote(m_message);
        return false;
    }
    return true;
}

bool StepsEditor::setStepLabel(int step, const QString &label)
{
    if (step < 0 || step >= m_steps.size()) return false;
    const QString cleaned = label.trimmed().left(kMaxDataStepChars);
    QVector<DataStep> now = m_steps;
    now[step].label = cleaned;
    return tryList(now, step, false);
}

// The columns the step at `step` is given (the names after the steps before it).
QStringList StepsEditor::columnsBefore(int step) const
{
    if (step <= 0 || m_wide) return m_source.header;
    DataRows rows = m_source;
    rows.rows.clear();   // (the names are what is wanted: the steps run on no rows)
    QVector<DataStep> some = m_steps.mid(0, step);
    applyDataSteps(some, &rows, nullptr);
    return rows.header;
}

// Changes the settings of the step in the list: asked in the same small window as Add Step, filled in. A change that would make a later step fail is refused, with the reason.
bool StepsEditor::editStepSettings(int step)
{
    if (step < 0 || step >= m_steps.size()) return false;
    DataStep now = m_steps[step];
    const QStringList columns = columnsBefore(step);
    if (m_stepAsker) {
        if (!m_stepAsker(&now, columns)) return false;
    } else {
        StepArgsDialog dialog(&now, columns, this, true, columns);
        if (dialog.exec() != QDialog::Accepted) return false;
    }
    if (now == m_steps[step]) return false;
    QVector<DataStep> list = m_steps;
    list[step] = now;
    if (!tryList(list, step, true)) {
        m_message += QLatin1Char(' ') + tr("The step was not changed.");
        setNote(m_message);
        return false;
    }
    return true;
}

void StepsEditor::askRename()
{
    const int at = currentStep();
    if (at < 0) return;
    QString label = m_steps[at].label.isEmpty() ? dataStepTitle(m_steps[at]) : m_steps[at].label;
    if (m_labelAsker) {
        if (!m_labelAsker(&label)) return;
    } else {
        bool ok = false;
        label = QInputDialog::getText(this, tr("Rename Step"), tr("Name of the step"), QLineEdit::Normal, label, &ok);
        if (!ok) return;
    }
    // (a name left as the step's own description is no name)
    DataStep plain = m_steps[at];
    plain.label.clear();
    if (label.trimmed() == dataStepTitle(plain)) label.clear();
    setStepLabel(at, label);
}

QStringList StepsEditor::columnsAt(int) const { return m_model->names(); }

QStringList StepsEditor::columnMenuTexts(int column) const
{
    QMenu *menu = makeColumnMenu(column, nullptr);
    QStringList out;
    for (QAction *a : menu->actions()) {
        if (a->menu()) {
            for (QAction *b : a->menu()->actions()) out << b->text();
        } else if (!a->isSeparator()) out << a->text();
    }
    delete menu;
    return out;
}

bool StepsEditor::doColumnCommand(int column, const QString &text)
{
    QMenu *menu = makeColumnMenu(column, nullptr);
    QAction *found = nullptr;
    for (QAction *a : menu->actions()) {
        if (a->menu()) {
            for (QAction *b : a->menu()->actions())
                if (b->text() == text) found = b;
        } else if (a->text() == text) found = a;
    }
    const bool done = found && found->isEnabled();
    const int before = int(m_steps.size());
    const QString was = dataStepsToJson(m_steps);
    if (done) found->trigger();
    delete menu;
    return done && (int(m_steps.size()) != before || dataStepsToJson(m_steps) != was);
}

// The menu of one column of the preview: each command adds a step after the chosen line, for this column.
QMenu *StepsEditor::makeColumnMenu(int column, QWidget *parent) const
{
    auto *menu = new QMenu(parent);
    menu->setObjectName(QStringLiteral("stepsColumnMenu"));
    const QStringList names = columnsAt(m_shown);
    const QString name = names.value(column);
    auto *self = const_cast<StepsEditor *>(this);
    const bool any = column >= 0 && column < names.size();
    auto add = [&](QMenu *where, const QString &text, DataStep::Op op, bool ask, const std::function<void(DataStep *)> &fill) {
        QAction *a = where->addAction(text);
        a->setEnabled(any);
        connect(a, &QAction::triggered, self, [self, op, ask, fill, name] {
            DataStep step;
            step.op = op;
            step.col = name;
            if (fill) fill(&step);
            if (ask) {
                const QStringList columns = self->m_model->names();
                if (self->m_stepAsker) {
                    if (!self->m_stepAsker(&step, columns)) return;
                } else {
                    StepArgsDialog dialog(&step, columns, self);
                    if (dialog.exec() != QDialog::Accepted) return;
                }
            }
            if (step.op == DataStep::Op::Remove && step.cols.isEmpty()) step.cols << name;
            self->addStep(step);
        });
        return a;
    };
    add(menu, tr("Remove This Column"), DataStep::Op::Remove, false, [name](DataStep *s) { s->cols << name; });
    add(menu, tr("Choose Columns…"), DataStep::Op::Keep, true, nullptr);
    add(menu, tr("Remove Columns…"), DataStep::Op::Remove, true, nullptr);
    add(menu, tr("Rename Column…"), DataStep::Op::Rename, true, nullptr);
    menu->addSeparator();
    add(menu, tr("Filter Rows…"), DataStep::Op::Filter, true, nullptr);
    add(menu, tr("Sort Smallest First"), DataStep::Op::Sort, false, nullptr);
    add(menu, tr("Sort Largest First"), DataStep::Op::Sort, false, [](DataStep *s) { s->descending = true; });
    menu->addSeparator();
    QMenu *type = menu->addMenu(tr("Change Type"));
    add(type, tr("Text"), DataStep::Op::Kind, false, [](DataStep *s) { s->kind = QStringLiteral("text"); });
    add(type, tr("Number…"), DataStep::Op::Kind, true, [](DataStep *s) { s->kind = QStringLiteral("number"); });
    add(type, tr("Date…"), DataStep::Op::Kind, true, [](DataStep *s) { s->kind = QStringLiteral("date"); });
    return menu;
}

}   // namespace jp
