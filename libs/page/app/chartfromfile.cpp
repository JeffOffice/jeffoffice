#include "app/chartfromfile.h"

#include "app/plaintext.h"
#include "app/uistyle.h"
#include "core/chartobject.h"
#include "core/items.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QRegularExpression>
#include <QVBoxLayout>

#include <algorithm>

namespace jp {

namespace {

ChartFromFileSeam g_seam;

// The number a new chart's frame can take in a presentation file: above the numbers the page's items and its kept charts' frames have.
qint64 freeFrameNumber(const PageBase &page)
{
    qint64 highest = 1;
    walkItems(page.items, [&](const ItemPtr &it) { highest = std::max<qint64>(highest, it->sourceId); });
    static const QRegularExpression number(QStringLiteral("<\\w+:cNvPr\\b[^>]*?\\bid=\"(\\d+)\""));
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray()) {
        const QRegularExpressionMatch m = number.match(v.toObject().value(QStringLiteral("frameXml")).toString());
        if (m.hasMatch()) highest = std::max(highest, m.captured(1).toLongLong());
    }
    return std::min<qint64>(highest + 1, 2000000000);
}

// What a chart that has gone in is told when its numbers can't be changed in the data grid (empty when they can).
QString readOnlyNotice(const Document &doc, const PictureItem &pic)
{
    const office::sheet::ChartInfo info = chartInfoOfPicture(doc, pic);
    if (!info.valid || info.dataEditable) return QString();
    office::Chart chart;
    if (!readChartOf(doc, pic, &chart)) return QString();
    return chartShownAsItIsText(chart, chart.externalDataId.isEmpty() ? QByteArray() : chartWorkbookOf(doc, pic));
}

class ChartListDialog : public QDialog {
public:
    ChartListDialog(const ChartFile &file, QWidget *parent) : QDialog(parent)
    {
        setObjectName(QStringLiteral("chartFromFileList"));
        setWindowTitle(QCoreApplication::translate("jp::ChartFile", "Insert Chart from File"));
        auto *outer = new QVBoxLayout(this);
        outer->addWidget(new QLabel(QCoreApplication::translate("jp::ChartFile", "Choose the chart to insert."), this));
        m_list = new QListWidget(this);
        m_list->setObjectName(QStringLiteral("chartFromFileRows"));
        m_list->setAccessibleName(QCoreApplication::translate("jp::ChartFile", "Charts in the file"));
        for (const ListedChart &c : file.charts) m_list->addItem(QCoreApplication::translate("jp::ChartFile", "%1, %2").arg(c.name, c.where));
        m_list->setCurrentRow(0);
        outer->addWidget(m_list, 1);
        const QString cut = chartListCutNote(file);
        if (!cut.isEmpty()) {
            auto *more = new QLabel(cut, this);
            more->setObjectName(QStringLiteral("chartFromFileCut"));
            more->setTextFormat(Qt::PlainText);
            more->setWordWrap(true);
            outer->addWidget(more);
        }
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(m_list, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
        outer->addWidget(buttons);
        resize(420, 320);
    }
    int row() const { return m_list->currentRow(); }

private:
    QListWidget *m_list;
};

void refuse(QWidget *window, const QString &text) { refuseChartFromFile(window, text); }

} // namespace

void refuseChartFromFile(QWidget *window, const QString &text)
{
    if (g_seam.refuse) {
        g_seam.refuse(text);
        return;
    }
    plainWarning(window, QCoreApplication::translate("jp::ChartFile", "Insert Chart from File"), text);
}

QString chartListCutNote(const ChartFile &file)
{
    // (Each line is said when its cause is true: the list was cut at its most charts, or the file holds more than is looked through.)
    QStringList cut;
    if (file.more && file.charts.size() >= kMostChartsListed) cut << QCoreApplication::translate("jp::ChartFile", "Only the first %1 charts are listed.").arg(kMostChartsListed);
    if (file.tooLarge) cut << QCoreApplication::translate("jp::ChartFile", "Only the charts in the first part of the file are listed.");
    return cut.join(QLatin1Char(' '));
}

void setChartFromFileSeamForTest(const ChartFromFileSeam &seam) { g_seam = seam; }

QString insertChartFromFile(Editor *ed, const ChartFile &file, int index, QString *problem, QStringList *told)
{
    if (!ed || !ed->doc() || ed->readOnly()) return QString();
    if (chartObjectsIn(*ed->doc()) >= office::sheet::kMostChartsInFile) {
        *problem = QCoreApplication::translate("jp::ChartDialogs", "This file already holds the most charts it can (%1), so no chart was added.").arg(office::sheet::kMostChartsInFile);
        return QString();
    }
    ed->endTextEdit();
    const QSizeF page = ed->surfaceSize();
    const double w = std::min(360.0, page.width() * 0.8), h = std::min(216.0, page.height() * 0.8);
    const QRectF rect((page.width() - w) / 2, (page.height() - h) / 2, w, h);
    ChartFromFile made;
    if (!chartFromFile(*ed->doc(), file, index, rect, freeFrameNumber(*ed->surface()), &made)) {
        *problem = made.problem;
        return QString();
    }
    const QString id = made.picture->id;
    ed->beginChange(QCoreApplication::translate("jp::ChartFile", "Insert Chart from File"));
    ed->surfaceItems().push_back(made.picture);
    if (!made.entry.isEmpty()) {
        // The kept parts go on the page as a pasted chart's do: as far as the document keeps them; a chart that names a workbook it does not get has the name taken out.
        const int left = putKeptChartEntries(*ed->doc(), *ed->surface(), QJsonArray{made.entry}, QHash<QString, QString>{{id, id}});
        if (left > 0) made.told << Editor::workbooksLeftText(left);
    }
    ed->endChange();
    ed->select(id);
    // (A chart whose numbers the grid can't change is told, once, with the grid's own reason: Edit Data would say the same.)
    if (const QString text = readOnlyNotice(*ed->doc(), *made.picture); !text.isEmpty()) made.told << text;
    *told = made.told;
    return id;
}

bool askForChartFromFile(QWidget *window, ChartFile *file, int *index)
{
    const QString path = g_seam.pickFile ? g_seam.pickFile()
                                         : QFileDialog::getOpenFileName(window, QCoreApplication::translate("jp::ChartFile", "Insert Chart from File"), QString(),
                                                                         QCoreApplication::translate("jp::ChartFile", "Presentations, documents, and workbooks (*.pptx *.pptm *.potx *.docx *.docm *.dotx *.xlsx *.xlsm *.xltx);;All Files (*)"));
    if (path.isEmpty()) return false;
    *file = openChartFile(path);
    if (!file->ok()) {
        refuse(window, file->problem);
        return false;
    }
    *index = 0;
    if (file->charts.size() > 1) {
        if (g_seam.pickChart) {
            *index = g_seam.pickChart(*file);
        } else {
            ChartListDialog dialog(*file, window);
            *index = dialog.exec() == QDialog::Accepted ? dialog.row() : -1;
        }
    }
    return *index >= 0 && *index < file->charts.size();
}

QString insertChartFromFileCommand(Editor *ed, QWidget *window, const std::function<void(const QString &)> &notice)
{
    if (!ed || !ed->doc() || ed->readOnly()) return QString();
    ChartFile file;
    int index = 0;
    if (!askForChartFromFile(window, &file, &index)) return QString();
    QString problem;
    QStringList told;
    const QString id = insertChartFromFile(ed, file, index, &problem, &told);
    if (id.isEmpty()) {
        if (!problem.isEmpty()) refuse(window, problem);
        return QString();
    }
    if (notice && !told.isEmpty()) notice(told.join(QLatin1Char(' ')));
    return id;
}

} // namespace jp
