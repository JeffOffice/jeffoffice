// The Format pane in the JeffPub window: the pane every app with pages shares (libs/page/app/formatpane.h), on the right of the page.
#include "app/mainwindow.h"

#include "app/formatpane_p.h"
#include "app/paneframe.h"
#include "canvas/canvas.h"
#include "app/settings.h"
#include "app/sidepanes.h"
#include "app/taskpane.h"

#include <QFormLayout>
#include <QSplitter>

namespace jp {

namespace {

// What only a page-layout program has, on the Size & Properties page: how text goes round an object (under Position), and the notices of a text
// box that goes on in another (under Text Box).
void buildWrapping(FormatPane *pane, PanePage *page)
{
    using namespace format;
    PaneSection *wrap = page->addSection(MainWindow::tr("Text Wrapping"), true, QStringLiteral("textWrapping"));
    {
        QWidget *w = wrap->bodyWidget();
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        auto *mode = new QComboBox(w);
        mode->setObjectName(QStringLiteral("wrapMode"));
        mode->addItems({MainWindow::tr("None"), MainWindow::tr("Square"), MainWindow::tr("Tight"), MainWindow::tr("Through"), MainWindow::tr("Top and bottom")});
        auto *side = new QComboBox(w);
        side->setObjectName(QStringLiteral("wrapSide"));
        side->addItems({MainWindow::tr("Both sides"), MainWindow::tr("Left only"), MainWindow::tr("Right only"), MainWindow::tr("Largest side")});
        for (QComboBox *c : {mode, side}) ignoreWheelUnlessFocused(c);
        form->addRow(MainWindow::tr("Wrapping style"), mode);
        form->addRow(MainWindow::tr("Wrap text"), side);
        const QString label = MainWindow::tr("Text Wrapping");
        bindChoice(pane, mode, label, [](const Item &it) -> std::optional<int> { return int(it.wrap.mode); }, [](Item &it, int i) { it.wrap.mode = Wrap::Mode(i); });
        bindChoice(pane, side, label, [](const Item &it) -> std::optional<int> { return int(it.wrap.side); }, [](Item &it, int i) { it.wrap.side = Wrap::Side(i); });
        auto distance = [&](const char *name, const QString &text, double Wrap::*part) {
            auto *f = new NumberField(w);
            f->setObjectName(QLatin1String(name));
            f->setMeasure(true);
            f->setRange(0, 500);
            form->addRow(text, f);
            bindNumber(pane, f, label, [part](const Item &it) -> std::optional<double> { return it.wrap.*part; }, [part](Item &it, double v) { it.wrap.*part = v; });
        };
        distance("wrapTop", MainWindow::tr("Distance from text, top"), &Wrap::top);
        distance("wrapBottom", MainWindow::tr("Distance from text, bottom"), &Wrap::bottom);
        distance("wrapLeft", MainWindow::tr("Distance from text, left"), &Wrap::left);
        distance("wrapRight", MainWindow::tr("Distance from text, right"), &Wrap::right);
        wrap->body()->addLayout(form);
    }
}

void buildNotices(FormatPane *pane, PanePage *page)
{
    using namespace format;
    using std::nullopt;
    FormatSession *s = pane->session();
    Editor *ed = pane->editor();
    PaneSection *notices = page->addSection(MainWindow::tr("Continued Notices"), true, QStringLiteral("continuedNotices"));
    {
        QWidget *w = notices->bodyWidget();
        auto *on = new QCheckBox(MainWindow::tr("Include \"Continued on page…\""), w);
        on->setObjectName(QStringLiteral("continuedOn"));
        auto *from = new QCheckBox(MainWindow::tr("Include \"Continued from page…\""), w);
        from->setObjectName(QStringLiteral("continuedFrom"));
        notices->body()->addWidget(on);
        notices->body()->addWidget(from);
        const QString label = MainWindow::tr("Continued Notices");
        auto text = [](const Item &it) { return it.type() == ItemType::Text ? static_cast<const TextItem *>(&it) : nullptr; };
        bindCheck(pane, on, label, [=](const Item &it) -> std::optional<bool> { const TextItem *t = text(it); return t ? std::optional<bool>(t->continuedOn) : nullopt; },
                  [=](Item &it, bool v) { auto &t = static_cast<TextItem &>(it); t.continuedOn = v; ed->autoGrowText(&t); });
        bindCheck(pane, from, label, [=](const Item &it) -> std::optional<bool> { const TextItem *t = text(it); return t ? std::optional<bool>(t->continuedFrom) : nullopt; },
                  [=](Item &it, bool v) { auto &t = static_cast<TextItem &>(it); t.continuedFrom = v; ed->autoGrowText(&t); });
        s->enroll([=] { notices->setVisible(anyTakes(s->items(), [](const Item &it) { return it.type() == ItemType::Text; })); });
    }
}

} // namespace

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
        // (the files JeffPub saves keep all the recolors, an address on any object, and a text box's best fit)
        m_formatPane->setCapabilities({true, true, true});
        m_formatPane->addSections(FormatPane::Tab::SizeProperties, buildWrapping, QStringLiteral("position"));
        m_formatPane->addSections(FormatPane::Tab::SizeProperties, buildNotices, QStringLiteral("textBox"));
        m_split->addWidget(m_formatPane);
        connect(m_formatPane, &FormatPane::closeRequested, this, [this] { showFormatPane(false); });
        connect(m_formatPane, &FormatPane::escaped, this, [this] { m_canvas->setFocus(Qt::OtherFocusReason); });
    }
    if (m_formatPane) m_formatPane->setVisible(on);
    // (a window too narrow for the page and both panes keeps the one just opened)
    if (on && m_task->isVisibleTo(this) && !panesToShut(m_split, m_canvas, m_formatPane, {m_task}).isEmpty()) hideTaskPane();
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
        keepRoomForPage(m_split, m_canvas);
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
