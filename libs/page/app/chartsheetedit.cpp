#include "app/chartsheetedit.h"

#include "app/plaintext.h"
#include "app/uistyle.h"
#include "grid/chartcells.h"
#include "sheet/chartdata.h"
#include "sheet/chartembed.h"
#include "sheet/xlsxsave.h"
#include "sheetedit/sheetpane.h"

#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QUndoStack>
#include <QVBoxLayout>

namespace jp {

ChartSheetEdit::ChartSheetEdit(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("chartSheetDialog"));
    setWindowTitle(tr("Edit Data"));
    setSizeGripEnabled(true);
    setMinimumSize(420, 300);
    resize(720, 460);
    auto *layout = new QVBoxLayout(this);
    auto *help = plainLabel(new QLabel(tr("These are the cells of the workbook kept with the chart. A number may be a formula, such as =SUM(B2:B5). The chart shows what the cells hold when you choose Done."), this));
    help->setObjectName(QStringLiteral("chartSheetHelp"));
    help->setWordWrap(true);
    layout->addWidget(help);
    m_pane = new crunch::SheetPane(this);
    m_pane->setObjectName(QStringLiteral("chartSheetPane"));
    m_pane->setTakesFocusOnOpen(true);
    layout->addWidget(m_pane, 1);
    m_notice = plainLabel(new QLabel(this));
    m_notice->setObjectName(QStringLiteral("chartSheetNotice"));
    m_notice->setWordWrap(true);
    m_notice->hide();
    layout->addWidget(m_notice);
    auto *buttons = new ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Done"));
    connect(buttons, &QDialogButtonBox::accepted, this, &ChartSheetEdit::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ChartSheetEdit::reject);
    layout->addWidget(buttons);
    // (a sentence is shown once: a new one replaces it, and a note that nothing is wrong clears it)
    connect(m_pane, &crunch::SheetPane::notice, this, [this](const QString &, const QString &words) { say(words); });
    connect(m_pane, &crunch::SheetPane::calculationNote, this, [this](const QString &words) { say(words); });
}

ChartSheetEdit::~ChartSheetEdit() = default;

void ChartSheetEdit::say(const QString &words)
{
    m_notice->setText(words);
    m_notice->setVisible(!words.isEmpty());
}

QString ChartSheetEdit::notice() const { return m_notice->isHidden() ? QString() : m_notice->text(); }

bool ChartSheetEdit::open(const office::Chart &chart, const QByteArray &book, QString *why)
{
    if (const QString problem = office::sheet::embeddedChartSheetProblem(chart); !problem.isEmpty()) {
        if (why) *why = problem;
        return false;
    }
    QString reason;
    if (!m_pane->openBytes(book, true, &reason) || !m_pane->session()) {
        if (why) *why = reason.isEmpty() ? tr("The workbook kept with this chart can't be opened here, so its numbers can't be changed here.") : reason;
        return false;
    }
    crunch::EditSession *session = m_pane->session();
    // (a copy of the page's workbook: nothing it holds is read from another file or fetched)
    session->setNeverFollowLinks(true);
    session->setNoFetchFunctions(true);
    const auto *calc = session->calculation();
    const auto *wb = session->workbook();
    if (!calc || !wb) {
        if (why) *why = tr("The workbook kept with this chart can't be opened here, so its numbers can't be changed here.");
        return false;
    }
    const auto &sheets = wb->info().sheets;
    m_sheets.clear();
    for (int i = 0; i < sheets.size(); ++i) m_sheets << (sheets[i].deleted ? QString() : sheets[i].name);
    // (the cells the chart reads must be there to be read: a workbook without its sheet is refused now, not when Done is chosen)
    office::Chart probe = chart;
    if (!putValues(probe, why)) return false;
    m_chart = chart;
    m_pane->setFocus(Qt::OtherFocusReason);
    return true;
}

bool ChartSheetEdit::changed() const
{
    const crunch::EditSession *s = m_pane->session();
    return s && s->isModified();
}

QString ChartSheetEdit::structureProblem() const
{
    const crunch::EditSession *s = m_pane->session();
    const auto *wb = s ? s->workbook() : nullptr;
    if (!wb) return tr("The workbook can't be read now, so nothing was changed.");
    const auto &sheets = wb->info().sheets;
    bool same = sheets.size() == m_sheets.size();
    for (int i = 0; same && i < sheets.size(); ++i) same = (sheets[i].deleted ? QString() : sheets[i].name) == m_sheets[i];
    return same ? QString() : tr("A sheet was added, taken away, renamed, or moved, and the chart would read the wrong cells. Undo it, or choose Cancel.");
}

void ChartSheetEdit::accept()
{
    crunch::EditSession *session = m_pane->session();
    if (!session) {
        QDialog::reject();
        return;
    }
    if (!session->isModified()) {
        // (nothing was changed: nothing is made, as for Cancel)
        m_result.clear();
        QDialog::reject();
        return;
    }
    if (const QString why = structureProblem(); !why.isEmpty()) {
        say(why);
        return;
    }
    office::Chart probe = m_chart;
    QString why;
    if (!putValues(probe, &why)) {
        say(why);
        return;
    }
    crunch::EditSession::Snapshot snap;
    QByteArray bytes;
    if (!session->takeSnapshot(&snap, &why)) {
        say(why.isEmpty() ? tr("The workbook can't be saved, so nothing was changed.") : why);
        return;
    }
    snap.changes.fullCalcOnLoad = true;   // (the workbook asks to be worked out again whenever another program opens it)
    if (!office::sheet::saveXlsx(*m_pane->loader()->result()->book, snap.changes, &bytes, &why) || bytes.isEmpty() || bytes.size() > office::sheet::kMostEmbeddedWorkbookBytes) {
        say(tr("The workbook can't be saved, so nothing was changed."));
        return;
    }
    m_result = bytes;
    QDialog::accept();
}

void ChartSheetEdit::done(int result)
{
    if (result != Accepted) m_result.clear();
    QDialog::done(result);
}

bool ChartSheetEdit::putValues(office::Chart &chart, QString *why) const
{
    const crunch::EditSession *s = m_pane->session();
    const auto *calc = s ? s->calculation() : nullptr;
    const auto &book = m_pane->loader()->result();
    if (!calc || !book || !book->book) {
        if (why) *why = tr("The workbook can't be read now, so nothing was changed.");
        return false;
    }
    int series = 0;
    for (const office::ChartPlot &p : std::as_const(chart.plots)) series += int(p.series.size());
    const grid::WorkbookChartCells cells(calc, m_pane->values(), &book->book->styles(), book->book->info().dateSystem);
    office::Chart made = chart;
    // (rows and columns added or taken away in the sheet move the cells the chart reads: its references follow them, as a chart of JeffCrunch's does; a chart left with cells it can't follow is refused)
    if (!s->structureEdits().empty()) {
        QStringList names;
        for (const auto &sh : book->book->info().sheets) names << sh.name;
        office::sheet::moveChartRefs(&made, names, s->structureEdits(), 0);
        if (!office::sheet::embeddedChartSheetProblem(made).isEmpty()) {
            if (why) *why = tr("A row or column that the chart reads was taken away, so the chart can't read its numbers from these cells. Undo it, or choose Cancel.");
            return false;
        }
    }
    if (office::sheet::applyChartCells(&made, 0, cells) != series) {
        if (why) *why = tr("The chart can't read its numbers from these cells, so nothing was changed.");
        return false;
    }
    chart = made;
    return true;
}

void ChartSheetEdit::keyPressEvent(QKeyEvent *e)
{
    // (Enter ends the entry of a cell, not the visit: only the Done button ends it)
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        e->accept();
        return;
    }
    QDialog::keyPressEvent(e);
}

} // namespace jp
