#include "app/chartsheetedit.h"

#include "app/plaintext.h"
#include "app/uistyle.h"
#include "grid/chartcells.h"
#include "sheet/chartops.h"
#include "sheet/chartdata.h"
#include "sheet/chartembed.h"
#include "sheet/xlsxsave.h"
#include "sheetedit/formularefs.h"
#include "sheetedit/loader.h"
#include "sheetedit/sheetcontroller.h"
#include "sheetedit/sheetpane.h"
#include "grid/gridview.h"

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
    setMinimumSize(440, 380);
    resize(720, 480);
    auto *layout = new QVBoxLayout(this);
    auto *help = plainLabel(new QLabel(tr("The cells the chart reads are marked in color, and a number may be a formula, such as =SUM(B2:B5). To add a series, fill the column just right of the last one, with its name on top. To add a point, fill the row just below the last one. Choose Done to see the chart change."), this));
    help->setObjectName(QStringLiteral("chartSheetHelp"));
    help->setWordWrap(true);
    layout->addWidget(help);
    m_reads = plainLabel(new QLabel(this));
    m_reads->setObjectName(QStringLiteral("chartSheetReads"));
    m_reads->setWordWrap(true);
    layout->addWidget(m_reads);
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

bool ChartSheetEdit::open(const office::Chart &chart, const QByteArray &book, QString *why, bool ours)
{
    if (const QString problem = office::sheet::embeddedChartSheetProblem(chart); !problem.isEmpty()) {
        if (why) *why = problem;
        return false;
    }
    QString reason;
    // (a copy of the page's workbook: nothing it holds is read from another file or fetched, not even while it is loaded)
    m_pane->loader()->setNeverFollowLinks(true);
    if (!m_pane->openBytes(book, true, &reason) || !m_pane->session()) {
        if (why) *why = reason.isEmpty() ? tr("The workbook kept with this chart can't be opened here, so its numbers can't be changed here.") : reason;
        return false;
    }
    crunch::EditSession *session = m_pane->session();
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
    m_ours = ours;
    m_marked = office::sheet::chartBookIsMarked(book);
    office::Chart probe = chart;
    QStringList cutAtOpen;
    if (!putValues(probe, why, &cutAtOpen)) return false;
    for (const QString &word : std::as_const(cutAtOpen)) ++m_cutBefore[word];
    m_chart = chart;
    connect(m_pane->controller(), &crunch::SheetController::sheetShown, this, [this] { showMarks(); });
    connect(session, &crunch::EditSession::cellsMoved, this, [this] { showMarks(); });
    widenColumns();
    showMarks();
    m_pane->setFocus(Qt::OtherFocusReason);
    return true;
}

QStringList ChartSheetEdit::readRanges() const
{
    QStringList out;
    const crunch::EditSession *s = m_pane->session();
    const auto &book = m_pane->loader()->result();
    const auto *calc = s ? s->calculation() : nullptr;
    if (!calc || !book || !book->book) return out;
    const grid::WorkbookChartCells cells(calc, m_pane->values(), &book->book->styles(), book->book->info().dateSystem);
    office::Chart moved = m_chart;
    if (!s->structureEdits().empty()) {
        QStringList names;
        for (const auto &sh : book->book->info().sheets) names << sh.name;
        office::sheet::moveChartRefs(&moved, names, s->structureEdits(), 0);
    }
    for (const office::sheet::ChartBlock &b : office::sheet::chartReads(moved, 0, cells)) {
        const QString text = crunch::referenceText(b.range.row1 == b.range.row2 && b.range.col1 == b.range.col2 ? crunch::FormulaRef::Kind::Cell : crunch::FormulaRef::Kind::Range, b.range.row1, b.range.col1, b.range.row2, b.range.col2);
        if (!out.contains(text)) out << text;
    }
    return out;
}

void ChartSheetEdit::showMarks()
{
    const crunch::EditSession *s = m_pane->session();
    const auto &book = m_pane->loader()->result();
    const auto *calc = s ? s->calculation() : nullptr;
    if (!calc || !book || !book->book) return;
    const grid::WorkbookChartCells cells(calc, m_pane->values(), &book->book->styles(), book->book->info().dateSystem);
    office::Chart moved = m_chart;
    if (!s->structureEdits().empty()) {
        QStringList names;
        for (const auto &sh : book->book->info().sheets) names << sh.name;
        office::sheet::moveChartRefs(&moved, names, s->structureEdits(), 0);
    }
    const QVector<quint32> colors = crunch::referenceColors();
    std::vector<grid::PointMark> marks;
    int series = 0, widest = 0;
    QString words;
    QMap<quint32, int> columnChars;
    auto mark = [&](const QString &ref, int index) {
        QVector<office::sheet::ChartBlock> blocks;
        if (ref.isEmpty() || !office::sheet::chartBlocks(ref, 0, cells, &blocks)) return;
        for (const auto &b : std::as_const(blocks)) {
            if (b.sheet != m_pane->controller()->sheet()) continue;
            marks.push_back({grid::GridRange{qint64(b.range.row1), qint64(b.range.col1), qint64(b.range.row2), qint64(b.range.col2)}, QColor::fromRgba(colors[index % colors.size()]), index});
        }
    };
    for (const office::ChartPlot &p : std::as_const(moved.plots))
        for (const office::ChartSeries &sr : p.series) {
            mark(sr.nameRef, series);
            mark(sr.valueRef, series);
            mark(sr.sizeRef, series);
            if (words.isEmpty()) words = p.type == office::ChartType::Scatter ? sr.xRef : sr.categoryRef;
            ++series;
        }
    mark(words, series);   // (the words under the points have the color after the last series')
    Q_UNUSED(widest);
    Q_UNUSED(columnChars);
    m_pane->view()->setPointMarks(std::move(marks));
    const QStringList ranges = readRanges();
    m_reads->setText(ranges.isEmpty() ? QString() : tr("The chart reads %1.").arg(ranges.join(QStringLiteral(", "))));
}

void ChartSheetEdit::widenColumns()
{
    crunch::EditSession *s = m_pane->session();
    const auto &book = m_pane->loader()->result();
    const auto *calc = s ? s->calculation() : nullptr;
    if (!calc || !book || !book->book) return;
    const grid::WorkbookChartCells cells(calc, m_pane->values(), &book->book->styles(), book->book->info().dateSystem);
    // (the columns the chart reads are wide enough for the words and numbers in them: "Category 1" is not cut off)
    std::map<quint32, int> chars;
    for (const office::sheet::ChartBlock &b : office::sheet::chartReads(m_chart, 0, cells)) {
        if (b.sheet != 0) continue;
        for (quint32 col = b.range.col1; col <= b.range.col2 && col < b.range.col1 + 64; ++col)
            for (quint32 row = b.range.row1; row <= b.range.row2 && row < b.range.row1 + 256; ++row) chars[col] = std::max(chars[col], int(cells.text(b.sheet, row, col).size()));
    }
    bool any = false;
    for (const auto &[col, n] : chars) {
        const auto runs = calc->columnRuns(0, col, col);
        const double now = runs.empty() || runs.front().width < 0 ? 8.43 : runs.front().width;
        const double wanted = n + 3.0;
        if (wanted <= now) continue;
        crunch::EditSession::SizeChange change;
        change.setSize = true;
        change.size = wanted;
        any = s->resizeColumns(0, col, col, change, QString()).ok || any;
    }
    if (!any) return;
    s->undoStack()->setClean();   // (the width is for the eyes: a visit with no other change is still a visit with none)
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
    QStringList cut;
    if (!putValues(probe, &why, &cut)) {
        say(why);
        return;
    }
    // (a name, a title, or a word under the points that the cells give longer than the chart keeps, or with a line break, is told before it is accepted; the cells keep what was typed)
    if (newlyCut(cut) && m_cutAsked != session->undoStack()->index()) {
        m_cutAsked = session->undoStack()->index();
        say(tr("A name or word the chart reads from these cells is longer than %1 characters or has a line break. The chart shows it as one line of at most %1 characters; the cells keep what you typed. Choose Done again to go on.").arg(office::kChartMaxLabel));
        return;
    }
    // (a chart made here that the cells no longer lay out in the block keeps its numbers, but Select Data and Swap Rows and Columns are off for it: that is told before it is accepted, with the way back)
    if (m_ours && !office::sheet::chartReadsBlock(probe) && m_leaveAsked != session->undoStack()->index()) {
        m_leaveAsked = session->undoStack()->index();
        say(tr("The cells the chart reads are no longer in rows and columns side by side, so Select Data and Swap Rows and Columns will not work for this chart. Choose Done again to keep it that way, or choose Cancel, or Undo, to go back."));
        return;
    }
    crunch::EditSession::Snapshot snap;
    QByteArray bytes;
    if (!session->takeSnapshot(&snap, &why)) {
        say(why.isEmpty() ? tr("The workbook can't be saved, so nothing was changed.") : why);
        return;
    }
    if (m_ours && !m_marked) {
        // (the mark that tells a workbook made here once its cells are no longer the ones that were made)
        office::sheet::NameChange mark;
        mark.name = office::sheet::chartBookMarkName();
        mark.text = QStringLiteral("1");
        mark.hidden = true;
        snap.changes.nameChanges.push_back(mark);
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

// Whether one of the labels is cut that was not cut as the sheet was opened (a label is the same label while its words are the same).
bool ChartSheetEdit::newlyCut(const QStringList &now) const
{
    QHash<QString, int> left = m_cutBefore;
    for (const QString &word : now)
        if (--left[word] < 0) return true;
    return false;
}

bool ChartSheetEdit::putValues(office::Chart &chart, QString *why, QStringList *labelsCut) const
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
        if (m_ours) {
            // (the column of a series taken away in the sheet takes the series away from the chart, as Remove Column did; never the last one)
            int left = 0;
            for (const office::ChartPlot &p : std::as_const(made.plots))
                for (const office::ChartSeries &sr : p.series) left += sr.valueRef.contains(QLatin1String("#REF!")) ? 0 : 1;
            if (left > 0)
                for (office::ChartPlot &p : made.plots)
                    for (int i = int(p.series.size()) - 1; i >= 0; --i)
                        if (p.series[i].valueRef.contains(QLatin1String("#REF!"))) p.series.removeAt(i);
            for (int i = int(made.plots.size()) - 1; i >= 0 && made.plots.size() > 1; --i)
                if (made.plots[i].series.isEmpty()) made.plots.removeAt(i);
            series = 0;
            for (const office::ChartPlot &p : std::as_const(made.plots)) series += int(p.series.size());
        }
        if (!office::sheet::embeddedChartSheetProblem(made).isEmpty()) {
            if (why) *why = tr("A row or column that the chart reads was taken away, so the chart can't read its numbers from these cells. Undo it, or choose Cancel.");
            return false;
        }
    }
    if (m_ours) {
        // (a column filled just right of the last series, or a row just below the last point, is taken in; one emptied at the edge is dropped)
        if (office::sheet::chartGrowToCells(&made, cells)) {
            series = 0;
            for (const office::ChartPlot &p : std::as_const(made.plots)) series += int(p.series.size());
        }
        if (!office::sheet::embeddedChartSheetProblem(made).isEmpty()) {
            if (why) *why = tr("The chart can't read its numbers from these cells, so nothing was changed.");
            return false;
        }
    }
    if (office::sheet::applyChartCells(&made, 0, cells, labelsCut) != series) {
        if (why) *why = tr("The chart can't read its numbers from these cells, so nothing was changed.");
        return false;
    }
    // (a name or a word the cells give with a line break is kept on one line, as the chart's own workbook keeps it)
    for (office::ChartPlot &p : made.plots)
        for (office::ChartSeries &sr : p.series) {
            if (office::sheet::chartLabelIsCut(sr.name, office::kChartMaxLabel)) sr.name = office::sheet::cleanChartText(sr.name, office::kChartMaxLabel);
            for (QString &word : sr.categories)
                if (office::sheet::chartLabelIsCut(word, office::kChartMaxLabel)) word = office::sheet::cleanChartText(word, office::kChartMaxLabel);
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
