#include "app/deckcanvas.h"

#include "app/editormedia.h"
#include "app/accessactivation.h"
#include "app/icons.h"
#include "core/deck.h"
#include "core/masteredit.h"
#include "core/reuse.h"

#include <numeric>

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>

namespace jp {

DeckCanvas::DeckCanvas(Editor *ed, QWidget *parent) : Canvas(ed, parent)
{
    m_media = new EditorMedia(this);
    // The name follows the slide and its title; one update for a run of edits (a keystroke in the title changes it, one in any other box does not).
    m_nameTimer.setSingleShot(true);
    m_nameTimer.setInterval(0);
    connect(&m_nameTimer, &QTimer::timeout, this, &DeckCanvas::updateSlideName);
    // (with no assistive tool listening there is nothing to name for; one that starts later is given the name then)
    for (auto changed : {&Editor::pageChanged, &Editor::changed, &Editor::documentReplaced})
        connect(ed, changed, this, [this] {
            if (QAccessible::isActive()) m_nameTimer.start();
        });
    m_activation = std::make_unique<AccessActivation>(this, [this] { updateSlideName(); });
    updateSlideName();
}

DeckCanvas::~DeckCanvas() = default;

void DeckCanvas::updateSlideName()
{
    const Document *d = editor()->doc();
    if (!QAccessible::isActive() || !d || d->pages.isEmpty()) return;
    ++m_nameWork;
    QString name;
    if (const MasterPage *m = editor()->masterView().isEmpty() ? nullptr : d->master(editor()->masterView())) {
        // The master or layout being edited, not the slide it was opened from.
        name = (deck::isSlideMaster(*m) ? tr("Slide master: %1") : tr("Layout: %1")).arg(m->name);
    } else {
        const int slide = std::clamp(editor()->currentPage(), 0, int(d->pages.size()) - 1);
        const QString title = deck::slideTitle(*d, slide).simplified().left(120);
        const bool hidden = d->pages[slide]->hidden;
        const int place = slide + 1, count = int(d->pages.size());
        if (title.isEmpty()) name = hidden ? tr("Slide %1 of %2: no title, hidden").arg(place).arg(count) : tr("Slide %1 of %2: no title").arg(place).arg(count);
        else name = hidden ? tr("Slide %1 of %2: %3, hidden").arg(place).arg(count).arg(title) : tr("Slide %1 of %2: %3").arg(place).arg(count).arg(title);
    }
    if (name == accessibleName()) return;
    setAccessibleName(name);   // (the widget tells a screen reader of the new name itself)
}

QString DeckCanvas::accessibleKind(const Item &it) const
{
    const QString type = deck::placeholderType(it);
    if (type == QLatin1String("title") || type == QLatin1String("ctrTitle")) return tr("Title");
    if (type == QLatin1String("subTitle")) return tr("Subtitle");
    if (type == QLatin1String("body") || type == QLatin1String("obj")) return tr("Content");
    if (type == QLatin1String("dt")) return tr("Date");
    if (type == QLatin1String("ftr")) return tr("Footer");
    if (type == QLatin1String("sldNum")) return tr("Slide number");
    return QString();
}

void DeckCanvas::accessibleReadingOrder(QStringList &ids) const
{
    // (read from the page's own list: one pass, not a search for each id)
    QHash<QString, int> rankOf;
    for (const ItemPtr &it : editor()->surfaceItems()) {
        const QString type = deck::placeholderType(*it);
        if (!type.isEmpty()) rankOf.insert(it->id, (type == QLatin1String("title") || type == QLatin1String("ctrTitle")) ? 0 : 1);
    }
    QVector<int> rank(ids.size());
    for (int i = 0; i < ids.size(); ++i) rank[i] = rankOf.value(ids[i], 2);
    QVector<int> order(ids.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return rank[a] < rank[b]; });
    QStringList sorted;
    sorted.reserve(ids.size());
    for (const int i : order) sorted << ids[i];
    ids = sorted;
}

bool DeckCanvas::viewportEvent(QEvent *e)
{
    if (e->type() == QEvent::Leave) m_media->leave();
    return Canvas::viewportEvent(e);
}

void DeckCanvas::setGuides(bool on)
{
    editor()->setView([on](ViewOptions &v) { v.guides = on; });
    viewport()->update();
}

void DeckCanvas::setGridlines(bool on)
{
    m_grid = on;
    viewport()->update();
}

void DeckCanvas::setAnimationBadges(const QVector<AnimationBadge> &badges)
{
    if (badges.size() == m_badges.size() && std::equal(badges.begin(), badges.end(), m_badges.begin(), [](const AnimationBadge &a, const AnimationBadge &b) { return a.at == b.at && a.text == b.text && a.picked == b.picked && a.slot == b.slot; })) return;
    m_badges = badges;
    viewport()->update();
}

void DeckCanvas::setReviewMarks(const QVector<ReviewMark> &marks, int slideLevel)
{
    const bool same = slideLevel == m_slideMarks && marks.size() == m_marks.size()
                      && std::equal(marks.begin(), marks.end(), m_marks.begin(), [](const ReviewMark &a, const ReviewMark &b) { return a.rect == b.rect && a.current == b.current && a.added == b.added; });
    if (same) return;
    m_marks = marks;
    m_slideMarks = slideLevel;
    viewport()->update();
}

void DeckCanvas::mousePressEvent(QMouseEvent *e)
{
    if (m_media->press(e)) return;
    // A right click on the bare slide while typing is the slide's: it ends the typing, so that the menu is the slide's, not the text's.
    if (e->button() == Qt::RightButton && editor()->isEditingText() && hitTest(e->position()).kind == HitKind::None) editor()->endTextEdit();
    Canvas::mousePressEvent(e);
}

void DeckCanvas::mouseMoveEvent(QMouseEvent *e)
{
    if (m_media->move(e)) return;
    Canvas::mouseMoveEvent(e);
}

void DeckCanvas::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_media->release(e)) return;
    Canvas::mouseReleaseEvent(e);
}

// On a slide master or layout every placeholder has its dotted outline, and one that holds a kind of content (a picture, a chart, a table)
// says which, as it has no sample text to say it.
void DeckCanvas::paintMasterPlaceholders()
{
    const Document *d = editor()->doc();
    const MasterPage *m = d ? d->master(editor()->masterView()) : nullptr;
    if (!m) return;
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(0x80, 0x84, 0x8C), 1, Qt::DotLine));
    p.setBrush(Qt::NoBrush);
    for (const auto &it : m->items) {
        if (it->type() != ItemType::Text || deck::placeholderType(*it).isEmpty()) continue;
        QPolygonF poly;
        for (const QPointF &pt : it->outline()) poly << pageToView(pt);
        p.drawPolygon(poly);
        const QString label = deck::placeholderLabel(deck::placeholderType(*it));
        const QTextDocument *story = d->storyDoc(static_cast<const TextItem &>(*it).storyId);
        if (label.isEmpty() || (story && !story->isEmpty())) continue;
        p.setPen(QColor(0x60, 0x64, 0x6C));
        p.drawText(QRectF(pageToView(it->rect.topLeft()), pageToView(it->rect.bottomRight())), Qt::AlignCenter, label);
        p.setPen(QPen(QColor(0x80, 0x84, 0x8C), 1, Qt::DotLine));
    }
}

void DeckCanvas::paintEvent(QPaintEvent *e)
{
    Canvas::paintEvent(e);
    const Document *d = editor()->doc();
    const int page = editor()->currentPage();
    if (d && !editor()->masterView().isEmpty()) {
        paintMasterPlaceholders();
        return;
    }
    if (!d || page < 0 || page >= d->pages.size()) return;
    QPainter p(viewport());
    const QSizeF ps = d->pageSize();
    const QRectF slide(pageToView(QPointF(0, 0)), pageToView(QPointF(ps.width(), ps.height())));
    if (m_grid) {
        // The grid's spacing, or a multiple of it where that would crowd.
        double step = std::max(1.0, editor()->view.gridSpacing);
        while (step * ppp() < 7) step *= 2;
        p.setPen(QColor(0x80, 0x84, 0x8C, 150));
        // (only the dots in the area to paint)
        const QRectF area = e->rect();
        for (double y = step; y < ps.height(); y += step) {
            const double vy = pageToView(QPointF(0, y)).y();
            if (vy < area.top() - 1 || vy > area.bottom() + 1) continue;
            for (double x = step; x < ps.width(); x += step) {
                const QPoint at = pageToView(QPointF(x, y)).toPoint();
                if (at.x() >= area.left() - 1 && at.x() <= area.right() + 1) p.drawPoint(at);
            }
        }
    }
    if (guides()) {
        QPen dash(QColor(0x80, 0x84, 0x8C), 1, Qt::DashLine);
        p.setPen(dash);
        const QPointF mid = slide.center();
        p.drawLine(QPointF(mid.x(), slide.top()), QPointF(mid.x(), slide.bottom()));
        p.drawLine(QPointF(slide.left(), mid.y()), QPointF(slide.right(), mid.y()));
    }
    // Placeholders: dotted while empty, selected, or typed in; a text box only while typed in. Other objects show no outline.
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(0x80, 0x84, 0x8C), 1, Qt::DotLine));
    p.setBrush(Qt::NoBrush);
    const QStringList selected = editor()->selection();
    for (const auto &it : d->pages[page]->items) {
        if (it->type() != ItemType::Text || it->hidden) continue;   // (a hidden placeholder has no dotted outline)
        const auto *t = static_cast<const TextItem *>(it.get());
        const QTextDocument *story = d->storyDoc(t->storyId);
        const bool typing = editor()->isEditingText() && editor()->textTarget().itemId == t->id;
        const bool placeholder = !deck::placeholderType(*it).isEmpty();
        if (!(typing || (placeholder && (selected.contains(t->id) || !story || story->isEmpty())))) continue;
        QPolygonF poly;
        for (const QPointF &pt : t->outline()) poly << pageToView(pt);
        p.drawPolygon(poly);
    }
    m_media->paint(&p);
    // The animation numbers: a small tag at the top left of each animated shape, the one of an effect that is picked in the pane filled.
    if (!m_badges.isEmpty()) {
        QFont number = p.font();
        number.setPixelSize(11);
        number.setBold(true);
        p.setFont(number);
        for (const AnimationBadge &b : std::as_const(m_badges)) {
            const QPointF at = pageToView(b.at);
            const QRectF tag(at.x() - 24 - 22 * b.slot, at.y() - 2, 20, 18);
            p.setPen(QPen(QColor(0xB6, 0x42, 0x0F), 1.4));
            p.setBrush(b.picked ? QColor(0xB6, 0x42, 0x0F) : QColor(255, 255, 255, 235));
            p.drawRoundedRect(tag, 5, 5);
            p.setPen(b.picked ? Qt::white : QColor(0xB6, 0x42, 0x0F));
            p.drawText(tag, Qt::AlignCenter, b.text);
        }
    }
    // Compare's marks: a frame round each object with a change pending, and a tag for the slide's own changes.
    if (!m_marks.isEmpty() || m_slideMarks > 0) {
        const QColor mark = uiAccent();
        p.setBrush(Qt::NoBrush);
        for (const ReviewMark &m : std::as_const(m_marks)) {
            QPen pen(mark, m.current ? 3 : 2, m.added ? Qt::DashLine : Qt::SolidLine);
            p.setPen(pen);
            const QRectF box(pageToView(m.rect.topLeft()), pageToView(m.rect.bottomRight()));
            p.drawRoundedRect(box.adjusted(-3, -3, 3, 3), 4, 4);
        }
        if (m_slideMarks > 0) {
            QFont f = p.font();
            f.setPixelSize(11);
            f.setBold(true);
            p.setFont(f);
            const QString text = QCoreApplication::translate("DeckCanvas", "Changes on this slide: %1").arg(m_slideMarks);
            const QSizeF size(p.fontMetrics().horizontalAdvance(text) + 16, 20);
            const QRectF tag(slide.right() - size.width() - 6, slide.top() + 6, size.width(), size.height());
            p.setPen(Qt::NoPen);
            p.setBrush(mark);
            p.drawRoundedRect(tag, 6, 6);
            p.setPen(Qt::white);
            p.drawText(tag, Qt::AlignCenter, text);
        }
    }
}

// Page Down and Page Up on the slide go to the next and the previous slide, as in the thumbnails (in text they are the caret's; not while a master is open).
void DeckCanvas::keyPressEvent(QKeyEvent *e)
{
    const int key = e->key();
    if ((key == Qt::Key_PageDown || key == Qt::Key_PageUp) && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier | Qt::MetaModifier))
        && !editor()->isEditingText() && !editor()->readOnly() && editor()->masterView().isEmpty()) {
        editor()->setCurrentPage(editor()->currentPage() + (key == Qt::Key_PageDown ? 1 : -1));
        e->accept();
        return;
    }
    Canvas::keyPressEvent(e);
}
} // namespace jp
