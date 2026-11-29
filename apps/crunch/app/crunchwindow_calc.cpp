// The Formulas tab, the parts about how the workbook calculates: by itself, when told, or by itself except for data tables; recalculating all of it or one sheet; going round circles of
// formulas that read themselves, and the notice when there are circles that are not gone round.
#include "app/crunchwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressDialog>
#include <QListWidget>
#include <QCheckBox>
#include <QSpinBox>
#include <QStatusBar>
#include <QVBoxLayout>
#include "app/plaintext.h"

namespace jp {

using jp::office::sheet::CalcMode;

void CrunchWindow::createCalcActions()
{
    // the note at the right of the status bar: formulas wait to be worked out, or some read themselves
    m_calcNote = plainLabel(new QLabel(this));
    m_calcNote->setObjectName(QStringLiteral("calcNote"));
    statusBar()->insertPermanentWidget(0, m_calcNote);
    // the reminder of a workbook worked out by hand (nothing is said in an automatic one); a click on it works the formulas out
    m_calcMode = plainLabel(new QLabel(this));
    m_calcMode->setObjectName(QStringLiteral("calcMode"));
    m_calcMode->setAccessibleName(tr("Calculation mode"));
    m_calcMode->installEventFilter(this);
    statusBar()->insertPermanentWidget(0, m_calcMode);
    auto *modes = new QActionGroup(this);
    modes->setExclusive(true);
    struct Mode {
        const char *id;
        CalcMode mode;
        QString text;
    };
    const Mode kinds[] = {{"formulas.calcAuto", CalcMode::Auto, tr("Automatic")},
                          {"formulas.calcNoTables", CalcMode::AutoNoTable, tr("Automatic Except Data Tables")},
                          {"formulas.calcManual", CalcMode::Manual, tr("Manual")}};
    for (const Mode &k : kinds) {
        QAction *a = mk(QString::fromLatin1(k.id), k.text, "", QKeySequence(), [this, mode = k.mode] { setCalculationMode(mode); }, true, false);
        modes->addAction(a);
        m_opsActions << QString::fromLatin1(k.id);
    }
    act("formulas.calcAuto")->setChecked(true);
    mk("formulas.iteration", tr("Go Round Circular Formulas…"), "refresh-ccw", QKeySequence(), [this] {
        if (!m_session || !m_loaded) return;
        crunch::CalcSettings s = m_session->calcSettings();
        if (m_iterationAsker) {
            if (!m_iterationAsker(&s)) return;
        } else {
            QDialog dialog(this);
            dialog.setWindowTitle(tr("Circular Formulas"));
            auto *layout = new QVBoxLayout(&dialog);
            auto *on = new QCheckBox(tr("Work out a formula that reads itself by going round it"));
            on->setChecked(s.iterate);
            layout->addWidget(on);
            auto *form = new QFormLayout;
            auto *count = new QSpinBox;
            count->setAccessibleName(tr("Most rounds"));
            count->setRange(1, jp::office::sheet::Calculation::kMaxIterations);
            count->setValue(s.count);
            form->addRow(tr("Most rounds"), count);
            auto *delta = new QDoubleSpinBox;
            delta->setAccessibleName(tr("Stop when no value changes by more than"));
            delta->setDecimals(6);
            delta->setRange(0, 1e9);
            delta->setValue(s.delta);
            form->addRow(tr("Stop when no value changes by more than"), delta);
            layout->addLayout(form);
            auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
            layout->addWidget(buttons);
            connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            auto sync = [=] {
                count->setEnabled(on->isChecked());
                delta->setEnabled(on->isChecked());
            };
            connect(on, &QCheckBox::toggled, &dialog, sync);
            sync();
            if (dialog.exec() != QDialog::Accepted) return;
            s.iterate = on->isChecked();
            s.count = count->value();
            s.delta = delta->value();
        }
        const crunch::EditSession::Outcome o = m_session->setCalcSettings(s);
        if (!o.ok) notice(tr("Circular Formulas"), o.problem);
    }, false, false);
    mk("formulas.precision", tr("Set Precision as Displayed"), "", QKeySequence(), [this] { setPrecisionAsShown(!m_session || !m_session->calcSettings().precisionAsShown); }, true, false);
    mk("formulas.options", tr("Calculation Options"), "settings-2", QKeySequence(), [] {}, false, false);
    mk("formulas.calcBeforeSave", tr("Calculate Before Save"), "", QKeySequence(), [this] {
        if (!m_session || !m_loaded) return;
        crunch::CalcSettings s = m_session->calcSettings();
        s.calcOnSave = !s.calcOnSave;
        const crunch::EditSession::Outcome o = m_session->setCalcSettings(s);
        if (!o.ok) notice(tr("Calculation"), o.problem);
        sendCalcSettings();
    }, true, false);
    mk("formulas.calculateSheet", tr("Recalculate This Sheet"), "calculator", QKeySequence(Qt::SHIFT | Qt::Key_F9), [this] {
        if (m_loading || !m_haveCalc || !m_loader.recalculateSheet(m_sheet)) return;
        m_calculating = true;
        setStatus(tr("Calculating…"));
    }, false, false);
    // (Recalculate All works everything out again, so these two keys do the same: the dependency list is built again with the workbook's own formulas each time)
    mk("formulas.calculateEverything", tr("Recalculate Everything"), "calculator", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_F9), [this] { act("formulas.calculate")->trigger(); }, false, false);
    mk("formulas.rebuildAndCalculate", tr("Rebuild Dependencies and Recalculate"), "calculator", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::ALT | Qt::Key_F9),
       [this] { act("formulas.calculate")->trigger(); }, false, false);
    mk("formulas.circular", tr("Circular References…"), "triangle-alert", QKeySequence(), [this] { showCircularReferences(); }, false, false);
    for (const char *id : {"formulas.iteration", "formulas.precision", "formulas.options", "formulas.calcBeforeSave", "formulas.calculateSheet", "formulas.circular", "formulas.calculateEverything", "formulas.rebuildAndCalculate"}) m_opsActions << QString::fromLatin1(id);
    updateEditActions();
}

// "Set Precision as Displayed": on, after a warning, every number is rounded to what its cell shows (a plan looks at the cells a slice at a time under a note with Cancel, which changes nothing; the
// rounding is then put in as one step); off, the numbers are kept with all their digits from then on, and the ones rounded stay so.
void CrunchWindow::setPrecisionAsShown(bool on)
{
    if (!m_session || !m_loaded) return;
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) {
        sendCalcSettings();
        return;
    }
    if (!editingAllowed()) {
        sendCalcSettings();
        return;
    }
    if (!on) {
        const crunch::EditSession::Outcome o = m_session->setPrecisionAsShown(false);
        if (!o.ok) notice(tr("Set Precision as Displayed"), o.problem);
        sendCalcSettings();
        return;
    }
    if (!confirm(tr("Set Precision as Displayed"),
                 tr("The numbers in the cells will be rounded to the digits the cells show, and the digits that are hidden are lost. From then on, every number you type and every result of a formula is rounded the same way. "
                    "Undo brings the numbers back, but turning this setting off later does not. Choose Cancel to keep everything as it is."))) {
        sendCalcSettings();
        return;
    }
    QString why;
    const auto plan = m_session->planPrecisionAsShown(&why);
    if (!plan) {
        notice(tr("Set Precision as Displayed"), why);
        sendCalcSettings();
        return;
    }
    auto cancelled = std::make_shared<bool>(false);
    auto prepared = std::make_shared<bool>(false);
    auto *progress = new QProgressDialog(tr("Rounding the numbers…"), tr("Cancel"), 0, 100, this);
    progress->setObjectName(QStringLiteral("precisionProgress"));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    connect(progress, &QProgressDialog::canceled, this, [cancelled, prepared] {
        if (!*prepared) *cancelled = true;
    });
    const QPointer<QProgressDialog> note(progress);
    progress->show();
    setStatus(tr("Rounding the numbers…"));
    const qint64 before = m_loader.changesMade();
    runApply(
        3,
        [this, plan, cancelled, prepared, note](qint64 budget) {
            crunch::EditSession::Outcome o;
            if (!*prepared) {
                if (*cancelled) {
                    o.ok = false;   // (nothing was changed: the plan is dropped)
                    return o;
                }
                *prepared = m_session->preparePrecision(*plan, budget);
                if (note) note->setValue(int(std::min<qint64>(99, crunch::EditSession::precisionLooked(*plan) * 100 / std::max<qint64>(1, crunch::EditSession::precisionTotal(*plan)))));
                if (!*prepared) {
                    o.pending = true;
                    return o;
                }
                if (note) note->setCancelButtonText(QString());   // (from here the rounding is put in, and can be undone but not cancelled)
            }
            return m_session->applyPrecision(*plan, budget);
        },
        [this, plan, note, before](const crunch::EditSession::Outcome &o) {
            if (note) note->close();
            if (!o.ok && !o.problem.isEmpty()) notice(tr("Set Precision as Displayed"), o.problem);
            if (o.ok) {
                if (m_loader.changesMade() != before) m_calculating = true;
                setStatus(crunch::EditSession::precisionChanges(*plan) == 0 ? tr("The numbers were all as the cells show them.") : tr("The numbers are rounded to what the cells show."));
            } else if (!m_calculating && !m_loading) {
                setStatus(tr("Ready"));
            }
            sendCalcSettings();
        });
}

void CrunchWindow::calculateThisWorkbook()
{
    if (m_loading || !m_haveCalc || !m_loader.recalculate()) return;
    m_calculating = true;
    setStatus(tr("Calculating…"));
}

void CrunchWindow::calculateAllWorkbooks()
{
    calculateThisWorkbook();
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *other = qobject_cast<CrunchWindow *>(top); other && other != this) other->calculateThisWorkbook();
}

void CrunchWindow::setCalculationMode(CalcMode mode)
{
    if (!m_session || !m_loaded) return;
    crunch::CalcSettings s = m_session->calcSettings();
    s.mode = mode;
    const crunch::EditSession::Outcome o = m_session->setCalcSettings(s);
    if (!o.ok) {
        notice(tr("Calculation"), o.problem);
        sendCalcSettings();   // (the buttons show what it is)
    }
}

// How the workbook calculates is as the session says: the worker is told whether to work by hand, and the buttons show it.
void CrunchWindow::sendCalcSettings()
{
    if (!m_session) return;
    const crunch::CalcSettings s = m_session->calcSettings();
    const bool manual = s.mode == CalcMode::Manual;
    m_loader.setManual(manual);
    m_loader.setTablesAutomatic(s.mode == CalcMode::Auto);   // (data tables are worked out with the formulas only in a workbook worked out by itself, tables included)
    // (back to automatic: what waited for the key, being worked out by the next change, is worked out now)
    if (m_manualNow && !manual && m_loader.recalculate()) m_calculating = true;
    m_manualNow = manual;
    if (s.mode != CalcMode::Manual) m_calcDue = false;
    const char *id = s.mode == CalcMode::Manual ? "formulas.calcManual" : s.mode == CalcMode::AutoNoTable ? "formulas.calcNoTables" : "formulas.calcAuto";
    if (QAction *a = act(QString::fromLatin1(id))) a->setChecked(true);
    if (QAction *a = act(QStringLiteral("formulas.calcBeforeSave"))) a->setChecked(s.calcOnSave);
    if (QAction *a = act(QStringLiteral("formulas.precision"))) {
        a->setChecked(s.precisionAsShown);
        a->setToolTip(s.precisionAsShown ? tr("The numbers are kept as the cells show them") : tr("The numbers are kept with all their digits"));
    }
    if (QAction *a = act(QStringLiteral("formulas.iteration"))) a->setToolTip(s.iterate ? tr("Circular formulas are worked out by going round them") : tr("Circular formulas are not worked out"));
    updateCalcStatus();
}

void CrunchWindow::updateCalcStatus()
{
    if (!m_calcNote) return;
    const bool manual = m_session && m_session->calcSettings().mode == CalcMode::Manual;
    const bool waiting = manual && m_calcDue;
    m_calcMode->setText(waiting ? tr("Manual calculation: results waiting") : tr("Manual calculation"));
    m_calcMode->setCursor(waiting ? Qt::PointingHandCursor : Qt::ArrowCursor);
    m_calcMode->setToolTip(waiting ? tr("Some formulas are out of date. Click, or press F9, to calculate.") : tr("Formulas are worked out only when you ask. Press F9 to calculate."));
    m_calcMode->setVisible(manual);
    QString text;
    if (m_circular > 0) {
        const int shown = int(std::min<qint64>(m_circular, 1000000));
        text = tr("Circular references: %n cell(s)", nullptr, shown);
    }
    m_calcNote->setText(text);
    m_calcNote->setVisible(!text.isEmpty());
    if (QAction *a = act(QStringLiteral("formulas.circular"))) a->setEnabled(m_circular > 0 && m_loaded);
}

// What a last batch says: whether formulas wait (a workbook worked out by hand), and how many formulas are in circles.
void CrunchWindow::followCalcBatch(const crunch::CalcBatch &batch)
{
    if (batch.stopped) return;
    m_calcDue = batch.due && m_session && m_session->calcSettings().mode == CalcMode::Manual;
    const qint64 was = m_circular;
    m_circular = m_session && m_session->calcSettings().iterate ? 0 : batch.circular;
    m_circleCells = m_circular > 0 ? batch.circleCells : std::vector<jp::office::sheet::Calculation::CircularCell>();
    if (m_circular == 0) m_circularNoticed = false;
    updateCalcStatus();
    if (m_circular > 0 && (!m_circularNoticed || was == 0)) announceCircles();
    else if (m_circular != was) refreshCheckMarks();
}

// The circles are told once when they begin (not at every edit while they stay): the cells in them are named, and outlined on the sheet.
void CrunchWindow::announceCircles()
{
    if (m_circularNoticed || m_circular <= 0 || !m_session) return;
    m_circularNoticed = true;
    ++m_circularNotices;
    const std::vector<jp::office::sheet::Calculation::CircularCell> cells(m_circleCells.begin(), m_circleCells.begin() + std::min<size_t>(8, m_circleCells.size()));
    QStringList names;
    for (const auto &c : cells)
        names << (c.sheet == m_sheet ? QString() : m_loaded->book->info().sheets[c.sheet].name + QLatin1Char('!')) + jp::office::sheet::cellName(c.row, c.col);
    QString text = tr("A formula reads its own result, directly or through other cells, so it can't be worked out. The cells keep the values they had.");
    text += QStringLiteral("\n\n") + tr("Cells: %1").arg(names.join(tr(", ")));
    if (m_circular > qint64(cells.size())) {
        const int more = int(std::min<qint64>(m_circular - qint64(cells.size()), 1000000));
        text += tr(" and %n more", nullptr, more);
    }
    text += QStringLiteral("\n\n") + tr("To see them all, click Circular References on the Formulas tab. To go round them, turn on Go Round Circular Formulas.");
    refreshCheckMarks();
    notice(tr("Circular reference"), text);
}

bool CrunchWindow::showCircularReferences()
{
    if (!m_session || !m_loaded) return false;
    if (m_circular <= 0) {
        notice(tr("Circular References"), tr("No formula reads its own result."));
        return false;
    }
    const std::vector<jp::office::sheet::Calculation::CircularCell> cells(m_circleCells.begin(), m_circleCells.begin() + std::min<size_t>(200, m_circleCells.size()));
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Circular References"));
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(tr("These cells read their own result")));
    auto *list = new QListWidget;
    list->setObjectName(QStringLiteral("circularList"));
    list->setAccessibleName(tr("Cells in circles"));
    for (const auto &c : cells) {
        auto *item = new QListWidgetItem(m_loaded->book->info().sheets[c.sheet].name + QLatin1Char('!') + jp::office::sheet::cellName(c.row, c.col));
        item->setData(Qt::UserRole, c.sheet);
        item->setData(Qt::UserRole + 1, c.row);
        item->setData(Qt::UserRole + 2, c.col);
        list->addItem(item);
    }
    layout->addWidget(list, 1);
    if (m_circular > qint64(cells.size())) layout->addWidget(new QLabel(tr("The first %n cell(s) are listed.", nullptr, int(cells.size()))));
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Close);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(list, &QListWidget::itemDoubleClicked, &dialog, [this, &dialog](QListWidgetItem *item) {
        const int sheet = item->data(Qt::UserRole).toInt();
        if (sheet != m_sheet) setActiveSheet(sheet);
        if (sheet != m_sheet) return;
        m_view->selectCell(item->data(Qt::UserRole + 1).toLongLong(), item->data(Qt::UserRole + 2).toLongLong());
        m_view->ensureVisible(item->data(Qt::UserRole + 1).toLongLong(), item->data(Qt::UserRole + 2).toLongLong());
        dialog.accept();
    });
    dialog.exec();
    return true;
}

} // namespace jp
