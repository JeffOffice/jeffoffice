#include "sheetedit/sheetpane.h"

#include "app/sheettabs.h"
#include "sheet/entry.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QVBoxLayout>

namespace jp::crunch {

SheetPane::SheetPane(QWidget *parent)
    : SheetPane(new WorkbookLoader, new grid::ValueStore, parent, true)
{
}

SheetPane::SheetPane(WorkbookLoader *loader, grid::ValueStore *values, QWidget *parent)
    : SheetPane(loader, values, parent, false)
{
}

SheetPane::~SheetPane()
{
    m_controller.setSession(nullptr, nullptr, false);
    if (!m_own) return;
    // (the session goes before the loader it reads from, and the loader's worker is ended before either is let go of)
    m_loader->cancelAndWait();
    m_ownSession.reset();
    delete m_loader;
    delete m_values;
}

bool SheetPane::openBytes(const QByteArray &bytes, bool inThread, QString *why)
{
    if (!m_own) return false;
    m_loader->setManualAllowed(false);
    if (inThread && !m_loader->setInThread(true)) {
        if (why) *why = QCoreApplication::translate("SheetPane", "This workbook can't be opened here.");
        return false;
    }
    connect(m_loader, &WorkbookLoader::finished, this, [this](bool good, const QString &reason) {
        if (good) {
            // (the session is made in the same turn as the news, so that no batch that comes after it can be handled before it is there)
            m_ownSession = std::make_unique<EditSession>(m_loader, m_loader->result(), m_values, nullptr);
            setSession(m_ownSession.get());
        }
        m_lastWhy = good ? QString() : reason;
        Q_EMIT opened(good, reason);
    }, Qt::SingleShotConnection);
    QString problem;
    if (!m_loader->startBytes(bytes, &problem)) {
        if (why) *why = problem;
        return false;
    }
    if (inThread && !isOpen()) {
        if (why) *why = m_lastWhy.isEmpty() ? QCoreApplication::translate("SheetPane", "This workbook can't be opened here.") : m_lastWhy;
        return false;
    }
    return true;
}

SheetPane::SheetPane(WorkbookLoader *loader, grid::ValueStore *values, QWidget *parent, bool own)
    : QWidget(parent)
    , m_loader(loader)
    , m_values(values)
    , m_own(own)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto *formulaRow = new QWidget(this);
    auto *row = new QHBoxLayout(formulaRow);
    row->setContentsMargins(6, 4, 6, 4);
    row->setSpacing(6);
    m_nameBox = new QLineEdit(formulaRow);
    m_nameBox->setObjectName(QStringLiteral("nameBox"));
    m_nameBox->setFixedWidth(110);
    m_nameBox->setAccessibleName(QCoreApplication::translate("jp::CrunchWindow", "Name box"));
    m_formulaBar = new QLineEdit(formulaRow);
    m_formulaBar->setObjectName(QStringLiteral("formulaBar"));
    m_formulaBar->setMaxLength(jp::office::sheet::kMaxCellChars);
    m_formulaBar->setAccessibleName(QCoreApplication::translate("jp::CrunchWindow", "Formula bar"));
    row->addWidget(m_nameBox);
    row->addWidget(m_formulaBar, 1);
    v->addWidget(formulaRow);
    m_view = new grid::GridView(this);
    v->addWidget(m_view, 1);
    m_editor = new CellEditor(m_view->viewport());
    m_editor->setMaxLength(jp::office::sheet::kMaxCellChars);   // (a cell holds no more, and a paste of megabytes into a line is slow)
    m_editor->hide();
    m_editor->setAccessibleName(QCoreApplication::translate("jp::CrunchWindow", "Cell editor"));
    m_tabRow = new QWidget(this);
    auto *tabLayout = new QHBoxLayout(m_tabRow);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);
    m_tabs = new SheetTabBar(m_tabRow);
    tabLayout->addWidget(m_tabs, 1);
    v->addWidget(m_tabRow);
    m_tabRow->hide();
    m_controller.setParent(this);
    SheetController::Parts parts;
    parts.view = m_view;
    parts.editor = m_editor;
    parts.formulaBar = m_formulaBar;
    parts.nameBox = m_nameBox;
    parts.tabs = m_tabs;
    m_controller.attach(parts, m_values);
    m_controller.wireHosted();
    connect(&m_controller, &SheetController::refused, this, &SheetPane::notice);
    connect(&m_controller, &SheetController::calculationNoteChanged, this, &SheetPane::calculationNote);
    connect(&m_controller, &SheetController::tabsRefilled, this, &SheetPane::updateTabsRow);
}

void SheetPane::setSession(EditSession *session)
{
    m_controller.setSession(session, m_loader, session != nullptr);
    if (!session) return;
    m_controller.fillTabs();
    const QVector<int> &shown = m_controller.tabSheets();
    m_controller.showSheet(shown.isEmpty() ? 0 : shown.first());
    m_controller.fillTabs();   // (marks the sheet in view)
    m_controller.tellCalculationNote();
    if (m_takesFocus) m_view->setFocus(Qt::OtherFocusReason);   // (the cells are what a person works in: not the name box, which would be the first in the tab order)
}

bool SheetPane::tabsShown() const
{
    return !m_tabRow->isHidden();
}

void SheetPane::updateTabsRow()
{
    m_tabRow->setVisible(m_tabs->count() > 1);
}

} // namespace jp::crunch
