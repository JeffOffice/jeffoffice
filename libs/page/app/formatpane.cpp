#include "app/formatpane.h"
#include "app/pictureask.h"

#include "app/editor.h"
#include "app/filedialogs.h"
#include "app/formatops.h"
#include "app/formatpane_p.h"
#include "app/icons.h"
#include "app/paneframe.h"
#include "app/settings.h"

#include <QApplication>
#include <QComboBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHideEvent>
#include <QShowEvent>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace jp {

// ---------------- FormatSession ----------------

FormatSession::FormatSession(Editor *ed, QObject *parent) : QObject(parent), m_ed(ed) {}

QVector<Item *> FormatSession::items() const { return m_ed->selectedItems(); }

QVector<Item *> FormatSession::leaves() const
{
    QVector<Item *> out;
    std::function<void(Item *)> add = [&](Item *it) {
        if (it->type() == ItemType::Group) {
            for (const auto &c : static_cast<GroupItem *>(it)->children) add(c.get());
        } else if (!out.contains(it)) {
            out << it;
        }
    };
    for (Item *it : items()) add(it);
    return out;
}

void FormatSession::apply(const QString &label, const std::function<void(Item &)> &change, Scope scope, bool last, bool includeLocked)
{
    const QVector<Item *> list = scope == Scope::Leaves ? leaves() : items();
    if (list.isEmpty()) return;
    if (!m_open) {
        m_ed->beginChange(label);
        m_open = true;
    }
    for (Item *it : list)
        if (includeLocked || !it->locked) change(*it);
    m_ed->notifyLive();
    if (last) finish();
}

void FormatSession::finish()
{
    if (!m_open) return;
    m_open = false;
    m_ed->endChange();
}

void FormatSession::refresh()
{
    for (const auto &fn : std::as_const(m_refresh)) fn();
}

// ---------------- FormatPane ----------------

FormatPane::FormatPane(Editor *ed, QWidget *parent) : QWidget(parent), m_ed(ed)
{
    setObjectName(QStringLiteral("formatPane"));
    // (every color button of the pane offers the colors of the document being formatted, whichever it is and however they change)
    ColorButton::setSchemeSource(this, [this] { return m_ed->doc()->colors; });
    m_session = new FormatSession(ed, this);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    m_frame = new PaneFrame(this);
    v->addWidget(m_frame);
    m_frame->setTitle(tr("Format Shape"));
    m_frame->setAccessibleName(tr("Format pane"));

    m_frame->addPage(QStringLiteral("fill"), icon(QStringLiteral("paint-bucket")), tr("Fill & Line"));
    m_frame->addPage(QStringLiteral("effects"), icon(QStringLiteral("sparkles")), tr("Effects"));
    m_frame->addPage(QStringLiteral("size"), icon(QStringLiteral("scaling")), tr("Size & Properties"));
    m_frame->addPage(QStringLiteral("picture"), icon(QStringLiteral("image")), tr("Picture"));
    // (The controls of the pages are made when the pane is first shown or asked for them: it is closed at the start of a program.)

    connect(m_frame, &PaneFrame::closeRequested, this, [this] {
        m_session->finish();
        Q_EMIT closeRequested();
    });
    connect(m_frame, &PaneFrame::escaped, this, &FormatPane::escaped);
    // Following the selection: a step still open ends first, with the selection it was made on.
    auto leave = [this] {
        m_session->finish();
        follow();
    };
    // Undo and Redo never wait for a control: a step it was still making ends first (so it is the step undone).
    connect(ed, &Editor::historyAboutToChange, this, [this] { m_session->finish(); });
    // The keyboard going out of the pane ends a step too (whatever control was held, a release elsewhere would never end it).
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (m_session->isOpen() && (!now || !isAncestorOf(now))) m_session->finish();
    });
    connect(ed, &Editor::selectionChanged, this, leave);
    connect(ed, &Editor::pageChanged, this, leave);
    connect(ed, &Editor::documentReplaced, this, leave);
    connect(ed, &Editor::changed, this, [this] { follow(); });
}

void FormatPane::ensureBuilt() const
{
    if (m_built) return;
    auto *self = const_cast<FormatPane *>(this);
    self->m_built = true;
    format::buildPages(self, m_frame->page(int(Tab::FillLine)), m_frame->page(int(Tab::Effects)), m_frame->page(int(Tab::SizeProperties)), m_frame->page(int(Tab::Picture)));
    for (const auto &host : std::as_const(self->m_hostSections)) self->buildHostSections(host);
    self->shrinkChoiceBoxes();
    self->reload();
}

// A choice box is as wide as its longest choice unless told otherwise, and at the pane's least width that cut its right end off: each shrinks with the pane
// instead, and shows its text elided.
void FormatPane::shrinkChoiceBoxes()
{
    for (QComboBox *c : findChildren<QComboBox *>()) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(6);
    }
    // and a row whose label and box do not fit side by side puts the box under the label, so the page is never wider than the pane
    for (QFormLayout *f : findChildren<QFormLayout *>()) f->setRowWrapPolicy(QFormLayout::WrapLongRows);
}

void FormatPane::buildHostSections(const HostSections &host)
{
    PanePage *page = m_frame->page(int(host.tab));
    const QList<PaneSection *> had = page->sections();
    host.build(this, page);
    QList<PaneSection *> made;
    for (PaneSection *s : page->sections())
        if (!had.contains(s)) made << s;
    page->placeAfter(made, host.after);
}

void FormatPane::addSections(Tab tab, const SectionBuilder &build, const QString &after)
{
    if (!m_built) {
        m_hostSections.append({tab, build, after});
        return;
    }
    buildHostSections({tab, build, after});
    shrinkChoiceBoxes();
    reload();
}

FormatPane::~FormatPane()
{
    // (a shown pane that goes hides in ~QWidget, where the application's focus change would call it as a plain QWidget)
    disconnect(qApp, nullptr, this, nullptr);
}

QString FormatPane::title() const { return m_frame->title(); }

FormatPane::Tab FormatPane::currentTab() const { return Tab(std::max(0, m_frame->currentPage())); }

bool FormatPane::isTabShown(Tab tab) const
{
    ensureBuilt();
    return m_frame->isPageVisible(int(tab));
}

void FormatPane::showTab(Tab tab)
{
    ensureBuilt();
    if (isTabShown(tab)) m_frame->setCurrentPage(int(tab));
}

QString FormatPane::choosePicture()
{
    if (m_pictureChooser) return m_pictureChooser();
    const QString dir = Settings::get().value(QStringLiteral("dirs/pictures"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString();
    const QString filter = tr("All Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.tif *.tiff *.webp *.svg *.wmf *.emf)") + QStringLiteral(";;") + tr("All Files (*)");
    const QStringList paths = askPicturePaths(window(), tr("Insert Picture"), dir, filter, false, nullptr);
    if (paths.isEmpty()) return QString();
    Settings::get().setValue(QStringLiteral("dirs/pictures"), QFileInfo(paths.first()).absolutePath());
    return paths.first();
}

// A change still in progress (a control let go of out of sight) ends as the pane closes.
void FormatPane::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    m_session->finish();
}

bool FormatPane::applyFillPicture(const QString &path)
{
    QByteArray bytes = readPictureBytes(path);
    QString kind;
    QSize pixels;
    bool asksNotToBeCopied = false;
    if (bytes.isEmpty() || !readPictureFileAsking(this, path, 0, &bytes, &kind, &pixels, nullptr, &asksNotToBeCopied)) {
        Q_EMIT m_ed->status(tr("%1 can't be read as a picture.").arg(QFileInfo(path).fileName()));
        return false;
    }
    if (asksNotToBeCopied) Q_EMIT m_ed->status(tr("%1 asks not to be copied. It is placed all the same.").arg(QFileInfo(path).fileName()));
    QString id;
    m_session->apply(tr("Fill"), [&](Item &it) {
        if (!formatops::takesFill(it)) return;
        if (id.isEmpty()) id = m_ed->doc()->addImage(bytes, kind, path);
        Fill f = it.fill;
        const double t = f.transparency;
        if (f.type != Fill::Picture && f.type != Fill::Texture) f = Fill();
        f.type = f.type == Fill::Texture ? Fill::Texture : Fill::Picture;
        f.imageId = id;
        f.transparency = t;
        f.blipEffects.clear();
        it.fill = f;
    }, FormatSession::Scope::Leaves);
    return true;
}

bool FormatPane::chooseFillPicture()
{
    const QString path = choosePicture();
    return !path.isEmpty() && applyFillPicture(path);
}

void FormatPane::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    ensureBuilt();
    reload();
}

// A change the pane doesn't need to show while it is closed (or the window is); it brings itself up to date as it opens.
void FormatPane::follow()
{
    if (!isVisible()) return;
    reload();
}

void FormatPane::reload()
{
    ensureBuilt();
    const QVector<Item *> sel = m_session->items();
    if (sel.isEmpty()) {
        m_frame->setMessage(tr("Select a shape, text box, line, or picture to format it."));
        return;
    }
    m_frame->setMessage(QString());
    bool pictures = true, corrected = true;
    for (const Item *it : sel) {
        pictures = pictures && it->type() == ItemType::Picture;
        // (A movie's or a sound's picture is its poster, and has a tab of its own in the app.)
        corrected = corrected && it->type() == ItemType::Picture && static_cast<const PictureItem *>(it)->mediaKind.isEmpty();
    }
    m_frame->setTitle(pictures ? tr("Format Picture") : tr("Format Shape"));
    const bool fill = format::anyTakes(m_session->leaves(), [](const Item &it) { return format::takesFill(it) || format::takesLine(it); });
    m_frame->setPageVisible(int(Tab::FillLine), fill);
    m_frame->setPageVisible(int(Tab::Picture), corrected);
    m_session->refresh();
}

} // namespace jp
