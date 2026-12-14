// Size and Position for a picture, shape, or text box that is set at a place: the Position tab of its window (where it is measured from across and down, as a word or an offset, and
// the switches of its anchor). The work on the drawing is core/pictureops.h's picturePositionAt and setPicturePosition.

#include "app/writewindow.h"

#include "app/pageview.h"
#include "app/uistyle.h"
#include "core/pictureops.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>

namespace jp {

namespace {

struct Choice {
    const char *name;   // the file's word
    const char *text;
};

// What a place is measured from, across and down, and the words an object is aligned to; the names are the file's, and each choice's words are the person's.
const QVector<QPair<QString, QString>> &fromChoices(bool across)
{
    static const QVector<QPair<QString, QString>> h = {
        {QStringLiteral("margin"), WriteWindow::tr("Margin")},          {QStringLiteral("page"), WriteWindow::tr("Page")},
        {QStringLiteral("column"), WriteWindow::tr("Column")},          {QStringLiteral("character"), WriteWindow::tr("Character")},
        {QStringLiteral("leftMargin"), WriteWindow::tr("Left Margin")}, {QStringLiteral("rightMargin"), WriteWindow::tr("Right Margin")},
        {QStringLiteral("insideMargin"), WriteWindow::tr("Inside Margin")}, {QStringLiteral("outsideMargin"), WriteWindow::tr("Outside Margin")}};
    static const QVector<QPair<QString, QString>> v = {
        {QStringLiteral("margin"), WriteWindow::tr("Margin")},          {QStringLiteral("page"), WriteWindow::tr("Page")},
        {QStringLiteral("paragraph"), WriteWindow::tr("Paragraph")},    {QStringLiteral("line"), WriteWindow::tr("Line")},
        {QStringLiteral("topMargin"), WriteWindow::tr("Top Margin")},   {QStringLiteral("bottomMargin"), WriteWindow::tr("Bottom Margin")},
        {QStringLiteral("insideMargin"), WriteWindow::tr("Inside Margin")}, {QStringLiteral("outsideMargin"), WriteWindow::tr("Outside Margin")}};
    return across ? h : v;
}

const QVector<QPair<QString, QString>> &alignChoices(bool across)
{
    static const QVector<QPair<QString, QString>> h = {{QStringLiteral("left"), WriteWindow::tr("Left")},       {QStringLiteral("center"), WriteWindow::tr("Centered")},
                                                       {QStringLiteral("right"), WriteWindow::tr("Right")},     {QStringLiteral("inside"), WriteWindow::tr("Inside")},
                                                       {QStringLiteral("outside"), WriteWindow::tr("Outside")}};
    static const QVector<QPair<QString, QString>> v = {{QStringLiteral("top"), WriteWindow::tr("Top")},         {QStringLiteral("center"), WriteWindow::tr("Centered")},
                                                       {QStringLiteral("bottom"), WriteWindow::tr("Bottom")},   {QStringLiteral("inside"), WriteWindow::tr("Inside")},
                                                       {QStringLiteral("outside"), WriteWindow::tr("Outside")}};
    return across ? h : v;
}

// One direction of the tab: Alignment (a word, measured from the choice below) or Absolute position (an offset from it).
struct AxisBox {
    QRadioButton *byWord = nullptr, *byOffset = nullptr;
    QComboBox *word = nullptr, *from = nullptr;
    QDoubleSpinBox *offset = nullptr;
};

AxisBox buildAxis(QDialog *dlg, QGridLayout *grid, bool across, const QString &fromName, const QString &align, double offset)
{
    AxisBox a;
    const QString p = across ? QStringLiteral("h") : QStringLiteral("v");
    a.byWord = new QRadioButton(WriteWindow::tr("Alignment"), dlg);
    a.byWord->setObjectName(p + QStringLiteral("ByWord"));
    a.word = new QComboBox(dlg);
    a.word->setObjectName(p + QStringLiteral("Word"));
    for (const auto &c : alignChoices(across)) a.word->addItem(c.second, c.first);
    a.byOffset = new QRadioButton(WriteWindow::tr("Absolute position"), dlg);
    a.byOffset->setObjectName(p + QStringLiteral("ByOffset"));
    a.offset = new QDoubleSpinBox(dlg);
    a.offset->setObjectName(p + QStringLiteral("Offset"));
    a.offset->setAccessibleName(across ? WriteWindow::tr("Horizontal absolute position") : WriteWindow::tr("Vertical absolute position"));
    a.offset->setRange(-write::kMostPictureOffset, write::kMostPictureOffset);
    a.offset->setDecimals(1);
    a.offset->setSuffix(WriteWindow::tr(" pt"));
    a.from = new QComboBox(dlg);
    a.from->setObjectName(p + QStringLiteral("From"));
    a.from->setAccessibleName(across ? WriteWindow::tr("Horizontal relative to") : WriteWindow::tr("Vertical relative to"));
    for (const auto &c : fromChoices(across)) a.from->addItem(c.second, c.first);
    // (A place the file measures from something this list does not name is kept, and shown by the file's own word.)
    if (a.from->findData(fromName) < 0) a.from->addItem(fromName, fromName);
    a.from->setCurrentIndex(a.from->findData(fromName));
    const int at = a.word->findData(align);
    if (!align.isEmpty() && at < 0) a.word->addItem(align, align);
    a.word->setCurrentIndex(std::max(0, a.word->findData(align)));
    a.offset->setValue(std::round(offset * 10.0) / 10.0);
    (align.isEmpty() ? a.byOffset : a.byWord)->setChecked(true);
    const int row = grid->rowCount();
    grid->addWidget(a.byWord, row, 0);
    grid->addWidget(a.word, row, 1);
    grid->addWidget(a.byOffset, row + 1, 0);
    grid->addWidget(a.offset, row + 1, 1);
    grid->addWidget(new QLabel(WriteWindow::tr("Relative to"), dlg), row + 2, 0);
    grid->addWidget(a.from, row + 2, 1);
    auto sync = [a] {
        a.word->setEnabled(a.byWord->isChecked());
        a.offset->setEnabled(a.byOffset->isChecked());
    };
    QObject::connect(a.byWord, &QRadioButton::toggled, dlg, sync);
    sync();
    return a;
}

}

// Size and Position: the Position tab for the picked picture, shape, or text box. OK is one step that undoes.
void WriteWindow::sizePositionDialog()
{
    const int at = m_view->selectedPicture();
    if (!m_doc || at < 0) return;
    write::PicturePosition now;
    if (!write::picturePositionAt(*m_doc, m_doc->story(), at, &now)) return;
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("sizePositionDialog"));
    dlg.setWindowTitle(tr("Size and Position"));
    auto *layout = new QVBoxLayout(&dlg);
    auto *tabs = new QTabWidget(&dlg);
    tabs->setObjectName(QStringLiteral("sizePositionTabs"));
    auto *page = new QWidget(tabs);
    auto *pageLayout = new QVBoxLayout(page);
    auto *across = new QWidget(page);
    auto *acrossGrid = new QGridLayout(across);
    acrossGrid->addWidget(new QLabel(tr("Horizontal"), page), 0, 0, 1, 2);
    const AxisBox h = buildAxis(&dlg, acrossGrid, true, now.hFrom, now.hAlign, now.hOffset);
    auto *down = new QWidget(page);
    auto *downGrid = new QGridLayout(down);
    downGrid->addWidget(new QLabel(tr("Vertical"), page), 0, 0, 1, 2);
    const AxisBox v = buildAxis(&dlg, downGrid, false, now.vFrom, now.vAlign, now.vOffset);
    auto *options = new QWidget(page);
    auto *optionsLayout = new QVBoxLayout(options);
    optionsLayout->addWidget(new QLabel(tr("Options"), page));
    auto box = [&](const char *name, const QString &text, bool on) {
        auto *c = new QCheckBox(text, &dlg);
        c->setObjectName(QLatin1String(name));
        c->setChecked(on);
        optionsLayout->addWidget(c);
        return c;
    };
    QCheckBox *moves = box("moveWithText", tr("Move object with text"), now.movesWithText());
    QCheckBox *lock = box("lockAnchor", tr("Lock anchor"), now.lockAnchor);
    QCheckBox *overlap = box("allowOverlap", tr("Allow overlap"), now.allowOverlap);
    QCheckBox *inCell = box("layoutInCell", tr("Layout in table cell"), now.layoutInCell);
    // Moving with the text is measuring from the paragraph or the line: the box and the choice of what the place is measured from say the same thing.
    auto fromMoves = [v] { const QString name = v.from->currentData().toString(); return name == QLatin1String("paragraph") || name == QLatin1String("line"); };
    QObject::connect(v.from, &QComboBox::currentIndexChanged, &dlg, [=] { QSignalBlocker block(moves); moves->setChecked(fromMoves()); });
    QObject::connect(moves, &QCheckBox::toggled, &dlg, [=](bool on) {
        if (on == fromMoves()) return;
        v.from->setCurrentIndex(v.from->findData(on ? QStringLiteral("paragraph") : QStringLiteral("page")));
    });
    pageLayout->addWidget(across);
    pageLayout->addWidget(down);
    pageLayout->addWidget(options);
    tabs->addTab(page, tr("Position"));
    layout->addWidget(tabs);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted) return;
    write::PicturePosition made = now;
    made.hFrom = h.from->currentData().toString();
    made.hAlign = h.byWord->isChecked() ? h.word->currentData().toString() : QString();
    made.hOffset = h.byOffset->isChecked() ? h.offset->value() : now.hOffset;
    made.vFrom = v.from->currentData().toString();
    made.vAlign = v.byWord->isChecked() ? v.word->currentData().toString() : QString();
    made.vOffset = v.byOffset->isChecked() ? v.offset->value() : now.vOffset;
    made.lockAnchor = lock->isChecked();
    made.allowOverlap = overlap->isChecked();
    made.layoutInCell = inCell->isChecked();
    m_view->changeSelectedPicture([made](write::WriteDoc &d, int position) { return write::setPicturePosition(d, position, made); });
    m_view->setFocus(Qt::OtherFocusReason);
}

} // namespace jp
