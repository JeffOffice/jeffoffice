// The Format pane of the window: Format Shape and Format Picture open it, docked on the right like the other side panes, and it follows the selected object.
#include "app/pageview.h"
#include "app/paneframe.h"
#include "app/writeformatpane.h"
#include "app/writewindow.h"
#include "core/pictureops.h"

#include <QAction>
#include <QDockWidget>

namespace jp {

namespace {

// Whether the pane is for the object (a picture, shape, text box, or line the program can change; not a group, a chart, or a diagram).
bool takesFormat(const write::PictureInfo &info) { return info.valid && info.editable && !info.keptModel && info.kind != write::DrawnKind::Chart && info.kind != write::DrawnKind::Diagram; }

} // namespace

void WriteWindow::showFormatPane(bool show)
{
    if (show && !m_formatPane) {
        WriteFormatPane::Host host;
        host.info = [this] {
            const int at = m_doc ? m_view->selectedPictureForCommands() : -1;
            if (at < 0) return write::PictureInfo();
            write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
            // (A group is one object: its parts take no fill or line through it.)
            if (info.valid && !m_view->inHeaderFooter() && write::isGroupAt(*m_doc, at)) return write::PictureInfo();
            return info;
        };
        host.colors = [this] { return m_doc ? write::shapeLookColors(*m_doc) : ColorScheme(); };
        host.change = [this](const std::function<bool(write::WriteDoc &, int)> &change) { return m_view->changeSelectedPicture(change); };
        m_formatPane = new WriteFormatPane(host);
        m_formatDock = new QDockWidget(tr("Format Shape"), this);
        m_formatDock->setObjectName(QStringLiteral("formatShapeDock"));
        m_formatDock->setFeatures(QDockWidget::NoDockWidgetFeatures);
        m_formatDock->setTitleBarWidget(new QWidget(m_formatDock));   // (the pane has a title and a close button of its own)
        m_formatDock->setWidget(m_formatPane);
        addDockWidget(Qt::RightDockWidgetArea, m_formatDock);
        resizeDocks({m_formatDock}, {300}, Qt::Horizontal);
        connect(m_formatPane, &WriteFormatPane::closeRequested, this, [this] { showFormatPane(false); });
        connect(m_formatPane, &WriteFormatPane::escaped, this, [this] { m_view->setFocus(Qt::OtherFocusReason); });
        m_formatDock->hide();
    }
    if (!m_formatDock) return;
    m_formatDock->setVisible(show);
    if (show) {
        m_formatPane->reload();
        m_formatDock->raise();
    } else {
        m_view->setFocus(Qt::OtherFocusReason);
    }
}

void WriteWindow::refreshFormatPane()
{
    const int at = m_doc && m_view ? m_view->selectedPictureForCommands() : -1;
    const write::PictureInfo info = at >= 0 ? write::pictureAt(*m_doc, m_doc->pictureStory(), at) : write::PictureInfo();
    const bool group = info.valid && !m_view->inHeaderFooter() && write::isGroupAt(*m_doc, at);
    QAction *format = act("object.format");
    format->setEnabled(takesFormat(info) && !group);
    format->setText(info.valid && info.kind == write::DrawnKind::Picture ? tr("Format Picture…") : tr("Format Shape…"));
    if (m_formatPane && m_formatDock->isVisible()) m_formatPane->reload();
}

} // namespace jp
