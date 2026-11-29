// The Format pane in the JeffPub window: the pane every app with pages shares (libs/page/app/formatpane.h), on the right of the page.
#include "app/mainwindow.h"

#include "app/paneframe.h"
#include "canvas/canvas.h"
#include "app/settings.h"

#include <QSplitter>

namespace jp {

void MainWindow::showFormatPane(bool on)
{
    if (on && isReadOnly()) {
        // (its boxes change the page: a publication open for reading only keeps it hidden, and the open state that is remembered stays as it was)
        refuseReadOnlyChange();
        const QSignalBlocker block(act("obj.formatPane"));
        act("obj.formatPane")->setChecked(false);
        return;
    }
    if (on && !m_formatPane) {
        m_formatPane = new FormatPane(m_ed, this);
        m_formatPane->setEnabled(!isReadOnly());
        m_formatPane->hide();
        m_split->addWidget(m_formatPane);
        connect(m_formatPane, &FormatPane::closeRequested, this, [this] { showFormatPane(false); });
        connect(m_formatPane, &FormatPane::escaped, this, [this] { m_canvas->setFocus(Qt::OtherFocusReason); });
    }
    if (m_formatPane) m_formatPane->setVisible(on);
    {
        QAction *a = act("obj.formatPane");
        const QSignalBlocker block(a);
        a->setChecked(on);
    }
    if (!isReadOnly()) Settings::get().setValue(QStringLiteral("view/formatPane"), on);
    if (on) {
        QList<int> sz = m_split->sizes();
        const int at = m_split->indexOf(m_formatPane);
        if (sz.value(at) < 380) {
            sz[at] = 400;
            m_split->setSizes(sz);
        }
        m_formatPane->reload();
    }
}

void MainWindow::formatSelection(FormatPane::Tab tab)
{
    showFormatPane(true);
    if (!m_formatPane || !m_formatPane->isVisibleTo(this)) return;
    m_formatPane->showTab(tab);
    m_formatPane->frame()->focusTabs();
}

} // namespace jp
