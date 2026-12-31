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
bool takesFormat(const write::PictureInfo &info)
{
    return info.valid && info.editable && !info.keptModel &&
           (info.kind == write::DrawnKind::Picture || info.kind == write::DrawnKind::Shape || info.kind == write::DrawnKind::TextBox || info.kind == write::DrawnKind::Line);
}

// The objects of the selection the pane formats, as the shape tab's commands take them: those picked together in the text, or the one object (of a header or a footer as well). A group is one object whose parts take no fill or line through it, so it is left out.
QVector<WriteFormatPane::Target> formatTargets(write::WriteDoc *doc, write::PageView *view)
{
    QVector<WriteFormatPane::Target> out;
    if (!doc || !view) return out;
    QVector<int> at = view->inHeaderFooter() ? QVector<int>() : view->selectedObjects();
    if (at.size() < 2) {
        at.clear();
        if (const int one = view->selectedPictureForCommands(); one >= 0) at << one;
    }
    for (const int position : at) {
        const write::PictureInfo info = write::pictureAt(*doc, doc->pictureStory(), position);
        if (!takesFormat(info) || (!view->inHeaderFooter() && write::isGroupAt(*doc, position))) continue;
        out.push_back({position, info});
    }
    return out;
}

// Format Picture while only pictures are selected, Format Shape otherwise.
bool onlyPictures(const QVector<WriteFormatPane::Target> &targets)
{
    for (const WriteFormatPane::Target &t : targets)
        if (t.info.kind != write::DrawnKind::Picture) return false;
    return !targets.isEmpty();
}

} // namespace

void WriteWindow::showFormatPane(bool show)
{
    if (show && !m_formatPane) {
        WriteFormatPane::Host host;
        host.targets = [this] { return formatTargets(m_doc.get(), m_view); };
        host.colors = [this] { return m_doc ? write::shapeLookColors(*m_doc) : ColorScheme(); };
        host.change = [this](const std::function<bool(write::WriteDoc &, const QVector<int> &)> &change) { return m_view->changePickedObjects(change); };
        host.lockAspect = [this] { return act("picture.lockAspect")->isChecked(); };
        host.setLockAspect = [this](bool on) { act("picture.lockAspect")->setChecked(on); };
        m_formatPane = new WriteFormatPane(host);
        connect(act("picture.lockAspect"), &QAction::toggled, m_formatPane, [this] { m_formatPane->reload(); });
        m_formatDock = new QDockWidget(m_formatPane->title(), this);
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
        m_formatDock->setWindowTitle(m_formatPane->title());
        m_formatDock->raise();
    } else {
        m_view->setFocus(Qt::OtherFocusReason);
    }
}

void WriteWindow::refreshFormatPane()
{
    const QVector<WriteFormatPane::Target> targets = formatTargets(m_doc.get(), m_view);
    QAction *format = act("object.format");
    format->setEnabled(!targets.isEmpty());
    format->setText(onlyPictures(targets) ? tr("Format Picture…") : tr("Format Shape…"));
    if (m_formatPane && m_formatDock->isVisible()) {
        m_formatPane->reload();
        m_formatDock->setWindowTitle(m_formatPane->title());
    }
}

} // namespace jp
