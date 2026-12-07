#include "app/animationpane.h"

#include "app/editor.h"
#include "app/effectsounds.h"
#include "app/icons.h"
#include "app/slideshow.h"
#include "core/document.h"

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QDropEvent>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTextBlock>
#include <QTextDocument>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include "app/plaintext.h"

namespace jp {

namespace {

constexpr int kBarWidth = 84;

// ---- pictures ----

// How a small shape stands halfway through an effect, on a slide of `size`.
struct MiniState {
    deck::TargetState state;
    QPainterPath path;      // a motion path: where it goes, on the slide
    bool lasts = false;     // it takes time (an appearing shape does not)
};

MiniState miniState(const deck::EffectKind &kind, const QString &variant, const QSizeF &size, const QRectF &box)
{
    MiniState out;
    deck::AnimSequence seq;
    deck::Anim a = deck::makeAnim(kind, 2);
    a.variant = variant;
    seq.add(a);
    Document doc;
    Page page;
    auto item = std::make_shared<ShapeItem>();
    item->sourceId = 2;
    item->rect = box;
    page.items.push_back(item);
    const deck::Timeline tl = deck::readTimeline(deck::animationsXml(doc, page, seq));
    if (tl.steps.isEmpty()) return out;
    deck::Geometry g;
    g.slide = size;
    g.shapes.insert(2, box);
    const deck::States states = deck::statesAt(tl, g, 0, tl.steps[0].duration() * 0.5);
    out.state = states.value(deck::Target{2});
    for (const deck::Effect &e : tl.steps[0].effects)
        for (const deck::Behavior &b : e.behaviors)
            if (b.kind == deck::Behavior::Kind::Motion && !b.path.isEmpty()) out.path = QTransform::fromScale(size.width(), size.height()).map(b.path);
    out.lasts = tl.steps[0].duration() >= 2;
    return out;
}

void paintShape(QPainter *p, const QRectF &box, const QColor &color)
{
    p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawRoundedRect(box, box.height() * 0.18, box.height() * 0.18);
    // Something to see it turn by: a notch at the top left, and a line of "text".
    p->setBrush(QColor(255, 255, 255, 210));
    p->drawRect(QRectF(box.left() + box.width() * 0.14, box.top() + box.height() * 0.2, box.width() * 0.3, box.height() * 0.14));
    p->drawRect(QRectF(box.left() + box.width() * 0.14, box.top() + box.height() * 0.5, box.width() * 0.6, box.height() * 0.1));
}

QString shapeName(const Item &it) { return it.name.isEmpty() ? QCoreApplication::translate("Animation", "Shape %1").arg(it.sourceId) : it.name; }

// The first words of a paragraph of the shape's text.
QString paragraphText(const Document *d, const Item &it, int paragraph)
{
    QString story;
    if (it.type() == ItemType::Text) story = static_cast<const TextItem &>(it).storyId;
    else if (it.type() == ItemType::Shape) story = static_cast<const ShapeItem &>(it).storyId;
    const QTextDocument *doc = story.isEmpty() ? nullptr : d->storyDoc(story);
    if (!doc) return QString();
    const QString text = doc->findBlockByNumber(paragraph).text().simplified();
    return text.size() > 28 ? text.left(27) + QChar(0x2026) : text;
}

// A list that reorders by drag: the drop says where, and the rows are drawn again from the sequence.
class AnimList : public QListWidget {
public:
    using QListWidget::QListWidget;
    std::function<void(int, int)> moved;
    std::function<void(const QVector<int> &)> removed;

protected:
    void dropEvent(QDropEvent *e) override
    {
        const int from = currentRow();
        int to = indexAt(e->position().toPoint()).row();
        if (to < 0) to = count() - 1;
        e->ignore();
        if (from >= 0 && moved) moved(from, to);
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) {
            QVector<int> rows;
            for (const QModelIndex &i : selectionModel()->selectedRows()) rows << i.row();
            std::sort(rows.begin(), rows.end());
            if (!rows.isEmpty() && removed) removed(rows);
            return;
        }
        QListWidget::keyPressEvent(e);
    }
};

} // namespace

struct AnimationPane::Row {
    QString shape, effect, start;
    int click = 0, begin = 0, end = 0;
    deck::EffectClass cls = deck::EffectClass::Entrance;
    bool onClick = false, playing = false;
    bool header = false;     // "When Button is clicked": the title of a trigger's effects, not an effect
    bool trigger = false;    // an effect of a trigger (it starts at the click on the object)
    int effectRow = -1;      // the effect it stands for, as the sequence has it; -1 for a title
    QIcon icon;
};

namespace {

class RowDelegate : public QStyledItemDelegate {
public:
    RowDelegate(const QVector<AnimationPane::Row> *rows, const int *scale, QObject *parent) : QStyledItemDelegate(parent), m_rows(rows), m_scale(scale) {}
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override
    {
        const int row = index.row();
        return QSize(100, row >= 0 && row < m_rows->size() && (*m_rows)[row].header ? 30 : 42);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const int row = index.row();
        if (row < 0 || row >= m_rows->size()) return;
        const AnimationPane::Row &d = (*m_rows)[row];
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect r = option.rect;
        if (d.header) {
            // "When Button is clicked": a pointer, and the object's name, over a faint band.
            const QColor band = uiAccent();
            p->fillRect(r.adjusted(2, 1, -2, 0), QColor(band.red(), band.green(), band.blue(), 24));
            p->setPen(QPen(uiText(), 1.4));
            p->setBrush(Qt::NoBrush);
            QPainterPath pointer;
            const QPointF at(r.left() + 12, r.center().y() - 6);
            pointer.moveTo(at);
            pointer.lineTo(at + QPointF(0, 11));
            pointer.lineTo(at + QPointF(3, 8));
            pointer.lineTo(at + QPointF(6, 13));
            pointer.lineTo(at + QPointF(8, 12));
            pointer.lineTo(at + QPointF(5.5, 7));
            pointer.lineTo(at + QPointF(9, 7));
            pointer.closeSubpath();
            p->drawPath(pointer);
            QFont f = option.font;
            f.setBold(true);
            p->setFont(f);
            p->setPen(uiText());
            p->drawText(QRect(r.left() + 30, r.top(), r.width() - 38, r.height()), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(d.shape, Qt::ElideRight, r.width() - 38));
            p->restore();
            return;
        }
        const bool selected = option.state & QStyle::State_Selected;
        const QColor accent = uiAccent();
        if (selected) p->fillRect(r.adjusted(2, 1, -2, -1), QColor(accent.red(), accent.green(), accent.blue(), 46));
        else if (d.playing) p->fillRect(r.adjusted(2, 1, -2, -1), QColor(0xB6, 0x42, 0x0F, 30));
        p->setPen(QPen(uiLine(), 1));
        p->drawLine(r.bottomLeft() + QPoint(8, 0), r.bottomRight() - QPoint(8, 0));
        int x = r.left() + 8;
        const int mid = r.center().y();
        // The click it takes: a number for an effect that starts at a click; the others hang from the one before.
        const QRect badge(x, mid - 9, 20, 18);
        if (d.onClick && d.trigger) {
            // At the click on the object, not a click of the slide's own: a pointer instead of a number.
            p->setPen(Qt::NoPen);
            p->setBrush(accent);
            p->drawRoundedRect(badge, 5, 5);
            p->setPen(QPen(Qt::white, 1.3));
            p->setBrush(Qt::NoBrush);
            QPainterPath pointer;
            const QPointF at(badge.center().x() - 4, badge.top() + 3);
            pointer.moveTo(at);
            pointer.lineTo(at + QPointF(0, 10));
            pointer.lineTo(at + QPointF(2.6, 7.4));
            pointer.lineTo(at + QPointF(5, 11.5));
            pointer.lineTo(at + QPointF(6.4, 10.8));
            pointer.lineTo(at + QPointF(4.2, 6.6));
            pointer.lineTo(at + QPointF(7.6, 6.6));
            pointer.closeSubpath();
            p->drawPath(pointer);
        } else if (d.onClick) {
            p->setPen(Qt::NoPen);
            p->setBrush(accent);
            p->drawRoundedRect(badge, 5, 5);
            p->setPen(Qt::white);
            QFont f = option.font;
            f.setPixelSize(11);
            f.setBold(true);
            p->setFont(f);
            p->drawText(badge, Qt::AlignCenter, QString::number(d.click));
        } else {
            p->setPen(QPen(uiText(), 1.4));
            p->setBrush(Qt::NoBrush);
            p->drawLine(QPointF(x + 4, mid - 7), QPointF(x + 4, mid + 1));
            p->drawLine(QPointF(x + 4, mid + 1), QPointF(x + 12, mid + 1));
        }
        x += 26;
        d.icon.paint(p, QRect(x, mid - 12, 30, 24));
        x += 36;
        const int textRight = r.right() - kBarWidth - 14;
        QFont big = option.font;
        big.setBold(true);
        QFont small = option.font;
        small.setPointSizeF(std::max(7.0, option.font.pointSizeF() - 1.5));
        const QFontMetrics fm(big), sm(small);
        p->setPen(uiText());
        p->setFont(big);
        p->drawText(QRect(x, r.top() + 4, textRight - x, fm.height()), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(d.shape, Qt::ElideRight, textRight - x));
        p->setFont(small);
        QColor dim = uiText();
        dim.setAlpha(150);
        p->setPen(dim);
        p->drawText(QRect(x, r.top() + 4 + fm.height(), textRight - x, sm.height() + 2), Qt::AlignLeft | Qt::AlignVCenter,
                    sm.elidedText(d.effect + QStringLiteral(" · ") + d.start, Qt::ElideRight, textRight - x));
        // When it plays after its click, against the longest of the slide's.
        const QRect track(r.right() - kBarWidth - 8, mid - 4, kBarWidth, 8);
        p->setPen(Qt::NoPen);
        QColor trackColor = uiLine();
        trackColor.setAlpha(120);
        p->setBrush(trackColor);
        p->drawRoundedRect(track, 4, 4);
        const double span = std::max(1, *m_scale);
        const double from = std::clamp(d.begin / span, 0.0, 1.0), to = std::clamp(d.end / span, 0.0, 1.0);
        p->setBrush(effectColor(d.cls));
        p->drawRoundedRect(QRectF(track.left() + from * track.width(), track.top(), std::max(4.0, (to - from) * track.width()), track.height()), 4, 4);
        p->restore();
    }

private:
    const QVector<AnimationPane::Row> *m_rows;
    const int *m_scale;
};

} // namespace

QColor effectColor(deck::EffectClass cls)
{
    switch (cls) {
    case deck::EffectClass::Entrance: return QColor(0x3B, 0x8F, 0x4E);
    case deck::EffectClass::Emphasis: return QColor(0xC4, 0x8A, 0x00);
    case deck::EffectClass::Exit: return QColor(0xC0, 0x39, 0x2B);
    case deck::EffectClass::MotionPath: return QColor(0x3A, 0x6E, 0xA5);
    default: return QColor(0x80, 0x84, 0x8C);
    }
}

QString effectClassLabel(deck::EffectClass cls)
{
    switch (cls) {
    case deck::EffectClass::Entrance: return QCoreApplication::translate("Animation", "Entrance");
    case deck::EffectClass::Emphasis: return QCoreApplication::translate("Animation", "Emphasis");
    case deck::EffectClass::Exit: return QCoreApplication::translate("Animation", "Exit");
    case deck::EffectClass::MotionPath: return QCoreApplication::translate("Animation", "Motion Path");
    default: return QCoreApplication::translate("Animation", "Other");
    }
}

QString startLabel(deck::EffectStart start)
{
    return start == deck::EffectStart::WithPrevious ? QCoreApplication::translate("Animation", "With Previous") : start == deck::EffectStart::AfterPrevious ? QCoreApplication::translate("Animation", "After Previous") : QCoreApplication::translate("Animation", "On Click");
}

QString effectLabel(const deck::Anim &a)
{
    const deck::EffectKind *kind = a.custom() ? nullptr : deck::effectKind(a.kind);
    if (!kind) return QCoreApplication::translate("Animation", "Custom");
    const deck::EffectVariant *v = kind->variant(a.variant);
    const bool named = v && kind->variants.size() > 1 && kind->amount == deck::EffectKind::Amount::None && (kind->cls == deck::EffectClass::MotionPath || v != &kind->variants.first());
    return named ? kind->name + QStringLiteral(": ") + v->name : kind->name;
}

namespace {

constexpr double kNameStrip = 12;   // the height of the name under a gallery picture

// An effect's name, centered in `strip`, in a size that fits the width (and cut with an ellipsis if even the smallest does not).
void paintName(QPainter *p, const QRectF &strip, const QString &name)
{
    QFont font = QGuiApplication::font();
    int size = 10;
    font.setPixelSize(size);
    QFontMetricsF fm(font);
    while (size > 7 && fm.horizontalAdvance(name) > strip.width() - 2) {
        font.setPixelSize(--size);
        fm = QFontMetricsF(font);
    }
    p->save();
    p->setFont(font);
    p->setPen(uiDark() ? QColor(0xE4, 0xE6, 0xEA) : QColor(0x2B, 0x2F, 0x36));
    p->drawText(strip, Qt::AlignCenter, fm.elidedText(name, Qt::ElideRight, strip.width() - 2));
    p->restore();
}

} // namespace

QIcon noEffectIcon()
{
    const QString name = QCoreApplication::translate("Animation", "None");
    return drawnIcon([name](QPainter *p, const QRectF &rc) {
        const QRectF picture = rc.adjusted(0, 0, 0, -kNameStrip);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(QColor(0x80, 0x84, 0x8C), 1.4));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(picture.adjusted(1, 1, -1, -1), 3, 3);
        p->drawLine(picture.topLeft() + QPointF(picture.width() * 0.3, picture.height() * 0.3), picture.bottomRight() - QPointF(picture.width() * 0.3, picture.height() * 0.3));
        paintName(p, QRectF(rc.left(), rc.bottom() - kNameStrip, rc.width(), kNameStrip), name);
    });
}

QIcon effectIcon(const deck::EffectKind &kindIn, const QString &variantIn, bool named)
{
    const deck::EffectKind kind = kindIn;
    const QString variant = variantIn.isEmpty() ? kind.firstVariant().key : variantIn;
    return drawnIcon([kind, variant, named](QPainter *p, const QRectF &rcFull) {
        // Named, the picture is above a strip that holds the name.
        const QRectF rc = named ? rcFull.adjusted(0, 0, 0, -kNameStrip) : rcFull;
        if (named) paintName(p, QRectF(rcFull.left(), rcFull.bottom() - kNameStrip, rcFull.width(), kNameStrip), kind.name);
        p->save();
        p->translate(rc.topLeft());
        p->setRenderHint(QPainter::Antialiasing);
        const double w = rc.width(), h = rc.height();
        const QColor color = effectColor(kind.cls);
        // The slide, with a border in the class's color.
        const QRectF slide(1, 1, w - 2, h - 2);
        p->setPen(QPen(color, 1.4));
        p->setBrush(uiDark() ? QColor(0x2A, 0x2D, 0x33) : QColor(0xF6, 0xF7, 0xF9));
        p->drawRoundedRect(slide, 3, 3);
        const QRectF at(w * 0.34 - 1, h * 0.32 - 1, w * 0.32, h * 0.36);
        const MiniState m = miniState(kind, variant, slide.size(), at);
        p->translate(1, 1);
        if (kind.cls == deck::EffectClass::MotionPath && !m.path.isEmpty()) {
            // The path, as large as the picture holds, from a green dot to a red one.
            const QRectF b = m.path.boundingRect();
            const double s = std::min((slide.width() - 10) / std::max(b.width(), 1e-3), (slide.height() - 10) / std::max(b.height(), 1e-3));
            QTransform t;
            t.translate(slide.width() / 2 - b.center().x() * s, slide.height() / 2 - b.center().y() * s);
            t.scale(s, s);
            p->setPen(QPen(color, 1.5, Qt::DashLine));
            p->setBrush(Qt::NoBrush);
            p->drawPath(t.map(m.path));
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(0x3B, 0x8F, 0x4E));
            p->drawEllipse(t.map(m.path.pointAtPercent(0)), 2.4, 2.4);
            p->setBrush(QColor(0xC0, 0x39, 0x2B));
            p->drawEllipse(t.map(m.path.pointAtPercent(1)), 2.4, 2.4);
        } else {
            // Where the shape is, dotted, and the shape halfway through.
            const bool disappears = !m.lasts && kind.cls == deck::EffectClass::Exit;
            if (m.lasts || disappears) {
                p->setPen(QPen(color, 1, Qt::DotLine));
                p->setBrush(Qt::NoBrush);
                p->drawRoundedRect(at, at.height() * 0.18, at.height() * 0.18);
            }
            const deck::TargetState &s = m.state;
            if (!disappears && s.visible) {
                p->save();
                QTransform t;
                t.translate(at.center().x() + s.offset.x(), at.center().y() + s.offset.y());
                t.rotate(s.rotation);
                t.scale(s.scaleX, s.scaleY);
                t.translate(-at.center().x(), -at.center().y());
                p->setTransform(t, true);
                if (!s.clip.isNull()) {
                    auto part = [&](const QRectF &q) { return QRectF(at.x() + at.width() * q.x(), at.y() + at.height() * q.y(), at.width() * q.width(), at.height() * q.height()); };
                    QPainterPath parts;
                    parts.addRect(part(s.clip));
                    if (!s.clip2.isNull()) parts.addRect(part(s.clip2));
                    p->setClipPath(parts, Qt::IntersectClip);
                }
                if (s.masked) p->setClipPath(QTransform(at.width(), 0, 0, at.height(), at.x(), at.y()).map(s.mask), Qt::IntersectClip);
                p->setOpacity(std::clamp(s.opacity, 0.15, 1.0));
                paintShape(p, at, color);
                p->restore();
            }
        }
        p->restore();
    });
}

// ---- the pane ----

AnimationPane::AnimationPane(Editor *ed, QWidget *parent) : QWidget(parent), m_ed(ed)
{
    setObjectName(QStringLiteral("animationPane"));
    setAccessibleName(tr("Animation Pane"));
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(8, 8, 8, 8);
    auto *play = new QHBoxLayout();
    m_playAll = new QPushButton(icon("play"), tr("Play All"), this);
    m_playAll->setObjectName(QStringLiteral("animPlayAll"));
    m_playAll->setToolTip(tr("Play all the effects of this slide"));
    m_playFrom = new QPushButton(icon("play"), tr("Play From"), this);
    m_playFrom->setObjectName(QStringLiteral("animPlayFrom"));
    m_playFrom->setToolTip(tr("Play the effects from the one picked"));
    play->addWidget(m_playAll);
    play->addWidget(m_playFrom);
    column->addLayout(play);

    auto *list = new AnimList(this);
    m_list = list;
    m_list->setObjectName(QStringLiteral("animList"));
    m_list->setAccessibleName(tr("Effects of the slide"));
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->setDropIndicatorShown(true);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setItemDelegate(new RowDelegate(&m_rows, &m_scale, m_list));
    column->addWidget(m_list, 1);

    m_empty = new QLabel(tr("No animation on this slide. Pick a shape, and an effect on the Animations tab."), m_list->viewport());
    m_empty->setObjectName(QStringLiteral("animEmpty"));
    m_empty->setWordWrap(true);
    m_empty->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_empty->setContentsMargins(10, 10, 10, 10);
    m_list->viewport()->installEventFilter(this);

    auto *order = new QHBoxLayout();
    order->addWidget(new QLabel(tr("Re-Order"), this));
    order->addStretch(1);
    m_earlier = new QPushButton(icon("arrow-up"), QString(), this);
    m_earlier->setObjectName(QStringLiteral("animEarlier"));
    m_earlier->setToolTip(tr("Move the effect earlier"));
    m_earlier->setAccessibleName(tr("Move Earlier"));
    m_later = new QPushButton(icon("arrow-down"), QString(), this);
    m_later->setObjectName(QStringLiteral("animLater"));
    m_later->setToolTip(tr("Move the effect later"));
    m_later->setAccessibleName(tr("Move Later"));
    order->addWidget(m_earlier);
    order->addWidget(m_later);
    column->addLayout(order);

    connect(m_playAll, &QPushButton::clicked, this, [this] { Q_EMIT playRequested(-1); });
    connect(m_playFrom, &QPushButton::clicked, this, [this] {
        const QVector<int> rows = selectedRows();
        Q_EMIT playRequested(rows.isEmpty() ? -1 : rows.first());
    });
    connect(m_earlier, &QPushButton::clicked, this, [this] { Q_EMIT reorderRequested(-1); });
    connect(m_later, &QPushButton::clicked, this, [this] { Q_EMIT reorderRequested(1); });
    list->moved = [this](int from, int to) {
        // A drop on a title lands at the start of its effects; below the last row, at the end.
        const int effectFrom = effectRowOf(from);
        int effectTo = effectRowOf(to);
        if (effectTo < 0 && to >= 0 && to < m_rows.size())
            for (int k = to + 1; k < m_rows.size() && effectTo < 0; ++k) effectTo = m_rows[k].effectRow;
        if (effectFrom >= 0 && effectTo >= 0) Q_EMIT moveRequested(effectFrom, effectTo);
    };
    list->removed = [this](const QVector<int> &rows) {
        QVector<int> effects;
        for (int r : rows)
            if (const int e = effectRowOf(r); e >= 0) effects << e;
        if (!effects.isEmpty()) Q_EMIT removeRequested(effects);
    };
    connect(m_list, &QListWidget::itemSelectionChanged, this, [this] {
        const QVector<int> rows = selectedRows();
        m_playFrom->setEnabled(!rows.isEmpty());
        m_earlier->setEnabled(!rows.isEmpty() && rows.first() > 0);
        m_later->setEnabled(!rows.isEmpty() && rows.last() < rowCount() - 1);
        if (!m_quiet) Q_EMIT rowsChosen(rows);
    });
    connect(m_list, &QListWidget::customContextMenuRequested, this, [this](const QPoint &at) {
        const QModelIndex i = m_list->indexAt(at);
        if (!i.isValid() || effectRowOf(i.row()) < 0) return;
        if (!m_list->selectionModel()->isSelected(i)) m_list->setCurrentRow(i.row());
        Q_EMIT menuRequested(effectRowOf(i.row()), m_list->viewport()->mapToGlobal(at));
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        if (const int e = effectRowOf(m_list->row(it)); e >= 0) Q_EMIT optionsRequested(e);
    });
    connect(ed, &Editor::changed, this, &AnimationPane::reload);
    connect(ed, &Editor::pageChanged, this, &AnimationPane::reload);
    connect(ed, &Editor::documentReplaced, this, &AnimationPane::reload);
    reload();
}

AnimationPane::~AnimationPane()
{
    // The list clears itself as it goes, and says its selection changed: nobody is left to hear it.
    m_quiet = true;
    m_list->disconnect(this);
}

bool AnimationPane::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_list->viewport() && e->type() == QEvent::Resize) m_empty->setGeometry(m_list->viewport()->rect());
    return QWidget::eventFilter(o, e);
}

int AnimationPane::rowCount() const { return m_seq.rowCount(); }

int AnimationPane::effectRowOf(int listRow) const { return listRow >= 0 && listRow < m_rows.size() ? m_rows[listRow].effectRow : -1; }

int AnimationPane::listRowOf(int effectRow) const { return effectRow >= 0 && effectRow < m_listRows.size() ? m_listRows[effectRow] : -1; }

QVector<int> AnimationPane::selectedRows() const
{
    QVector<int> rows;
    for (const QModelIndex &i : m_list->selectionModel()->selectedRows())
        if (const int e = effectRowOf(i.row()); e >= 0) rows << e;
    std::sort(rows.begin(), rows.end());
    return rows;
}

void AnimationPane::selectRows(const QVector<int> &rows)
{
    const bool was = m_quiet;
    m_quiet = true;
    m_list->clearSelection();
    for (int r : rows)
        if (const int at = listRowOf(r); at >= 0) m_list->item(at)->setSelected(true);
    if (!rows.isEmpty() && listRowOf(rows.first()) >= 0) m_list->setCurrentRow(listRowOf(rows.first()), QItemSelectionModel::NoUpdate);
    m_quiet = was;
}

void AnimationPane::selectShapes(const QSet<int> &numbers)
{
    QVector<int> rows;
    for (int i = 0; i < m_seq.rowCount(); ++i)
        if (numbers.contains(m_seq.anim(i).shape)) rows << i;
    selectRows(rows);
}

const deck::Anim *AnimationPane::effect(int row) const { return row >= 0 && row < m_seq.rowCount() ? &m_seq.anim(row) : nullptr; }

void AnimationPane::setPlaying(int row)
{
    for (int i = 0; i < m_rows.size(); ++i) m_rows[i].playing = m_rows[i].effectRow == row && row >= 0;
    m_list->viewport()->update();
}

void AnimationPane::reload()
{
    const Document *d = m_ed->doc();
    const int slide = m_ed->currentPage();
    if (!d || slide < 0 || slide >= d->pages.size()) return;
    const Page &page = *d->pages[slide];
    // The rows show the shapes' names, so they are drawn again when those or the animations are not what they show.
    const quint64 signature = deck::animationSignature(*d, page);
    if (page.id == m_page && signature == m_signature) return;
    // The effects picked stay picked where they are now (the rows picked are of the list as it was, and only of this slide).
    const QStringList picked = page.id == m_page ? keysOfRows(selectedRows()) : QStringList();
    m_page = page.id;
    m_signature = signature;
    m_seq = signature ? deck::readAnimations(page, d) : deck::AnimSequence();
    rebuild(picked);
}

QStringList AnimationPane::keysOfRows(const QVector<int> &rows) const
{
    const QStringList all = deck::effectKeys(m_seq);
    QStringList keys;
    for (int r : rows)
        if (r >= 0 && r < all.size()) keys << all[r];
    return keys;
}

void AnimationPane::rebuild(const QStringList &pickedKeys)
{
    const Document *d = m_ed->doc();
    const Page &page = *d->pages[m_ed->currentPage()];
    const QStringList keys = deck::effectKeys(m_seq);
    QVector<int> picked;
    for (int i = 0; i < keys.size(); ++i)
        if (pickedKeys.contains(keys[i])) picked << i;
    QHash<int, const Item *> shapes;
    walkItems(page.items, [&](const ItemPtr &it) {
        if (it->sourceId > 0 && !shapes.contains(it->sourceId)) shapes.insert(it->sourceId, it.get());
    });
    m_rows.clear();
    m_listRows.clear();
    const bool was = m_quiet;
    m_quiet = true;
    m_list->clear();
    int longest = 1000;
    // One row of the list for the effect at `effectRow`.
    auto addEffect = [&](int effectRow, bool trigger) {
        const deck::Anim &a = m_seq.anim(effectRow);
        Row r;
        const Item *it = shapes.value(a.shape, nullptr);
        const QString name = it ? shapeName(*it) : QCoreApplication::translate("Animation", "Shape %1").arg(a.shape);
        // A paragraph effect is named by its paragraph, as the shape's name and the effect are on the second line.
        const QString text = it && a.paragraphs() ? paragraphText(d, *it, a.firstParagraph) : QString();
        r.shape = text.isEmpty() ? name : text;
        r.effect = effectLabel(a);   // its class shows in the picture's color, and in the tip
        r.start = startLabel(a.start);
        r.click = m_seq.clickOf(effectRow);
        r.begin = m_seq.beginOf(effectRow);
        r.end = m_seq.endOf(effectRow);
        r.cls = a.cls;
        r.onClick = a.start == deck::EffectStart::OnClick;
        r.trigger = trigger;
        r.effectRow = effectRow;
        const deck::EffectKind *kind = a.custom() ? nullptr : deck::effectKind(a.kind);
        if (kind) {
            r.icon = effectIcon(*kind, a.variant);
        } else {
            const deck::EffectClass cls = a.cls;
            r.icon = drawnIcon([cls](QPainter *p, const QRectF &rc) {
                p->setRenderHint(QPainter::Antialiasing);
                p->setPen(QPen(effectColor(cls), 1.4));
                p->setBrush(Qt::NoBrush);
                p->drawRoundedRect(rc.adjusted(1, 1, -1, -1), 3, 3);
                p->setPen(effectColor(cls));
                p->drawText(rc, Qt::AlignCenter, QStringLiteral("?"));
            });
        }
        longest = std::max(longest, r.end);
        m_rows.push_back(r);
        m_listRows.push_back(int(m_rows.size()) - 1);
        auto *item = new QListWidgetItem(trigger ? QStringLiteral("%1, %2: %3, %4").arg(r.shape, effectClassLabel(a.cls), r.effect, r.start)
                                                 : QStringLiteral("%1. %2, %3: %4, %5").arg(r.click).arg(r.shape, effectClassLabel(a.cls), r.effect, r.start),
                                         m_list);
        item->setData(Qt::AccessibleTextRole, item->text());
        item->setToolTip(jp::plainToolTip(QStringLiteral("%1\n%2\n%3").arg(name, effectClassLabel(a.cls) + QStringLiteral(": ") + effectLabel(a), r.start)));
    };
    for (int i = 0; i < m_seq.effects.size(); ++i) addEffect(i, false);
    for (int g = 0; g < m_seq.triggers.size(); ++g) {
        const deck::TriggerSeq &t = m_seq.triggers[g];
        if (t.effects.isEmpty()) continue;
        Row title;
        const Item *it = shapes.value(t.shape, nullptr);
        const QString object = it ? shapeName(*it) : QCoreApplication::translate("Animation", "Shape %1").arg(t.shape);
        title.shape = t.event == QLatin1String("onClick") ? tr("When %1 is clicked").arg(object)
                    : t.event == QLatin1String("onMouseOver") ? tr("When the pointer is over %1").arg(object)
                                                              : tr("Effects that start from %1").arg(object);
        title.header = true;
        m_rows.push_back(title);
        auto *head = new QListWidgetItem(title.shape, m_list);
        head->setData(Qt::AccessibleTextRole, title.shape);
        head->setFlags(Qt::ItemIsEnabled);
        for (int i = 0; i < t.effects.size(); ++i) addEffect(m_seq.rowOf(g, i), true);
    }
    m_scale = std::min(longest, 30000);
    for (int r : picked)
        if (listRowOf(r) >= 0) m_list->item(listRowOf(r))->setSelected(true);
    m_quiet = was;
    m_empty->setVisible(m_seq.rowCount() == 0);
    m_empty->setGeometry(m_list->viewport()->rect());
    m_playAll->setEnabled(!m_seq.effects.isEmpty());
    m_playFrom->setEnabled(!selectedRows().isEmpty());
    m_list->viewport()->update();
}

// ---- the preview ----

AnimationPreview::AnimationPreview(const Document *doc, LayoutCache *cache, QWidget *parent) : QWidget(parent), m_doc(doc), m_cache(cache)
{
    setObjectName(QStringLiteral("animationPreview"));
    setAccessibleName(QCoreApplication::translate("ScreenReader", "Animation preview"));
    setFocusPolicy(Qt::StrongFocus);
    m_timer.setInterval(16);
    m_sounds = new EffectSounds(doc, this);
    connect(&m_timer, &QTimer::timeout, this, &AnimationPreview::tick);
    hide();
}

bool AnimationPreview::play(int slide, const QRect &area, int fromStep)
{
    if (slide < 0 || slide >= m_doc->pages.size()) return false;
    const Page &page = *m_doc->pages[slide];
    m_timeline = deck::playableTimeline(*m_doc, page);
    if (m_timeline.steps.isEmpty()) return false;
    begin(slide, area, fromStep);
    return true;
}

bool AnimationPreview::playTrigger(int slide, const QRect &area, int shape)
{
    if (slide < 0 || slide >= m_doc->pages.size()) return false;
    const Page &page = *m_doc->pages[slide];
    const deck::Timeline all = deck::playableTimeline(*m_doc, page);
    const auto found = std::find_if(all.triggers.cbegin(), all.triggers.cend(), [shape](const deck::Trigger &t) { return t.shape == shape; });
    if (found == all.triggers.cend() || !found->step().visual()) return false;
    // Only the click on the object: its effects, as one step, with what they bring in hidden until they play.
    m_timeline = deck::Timeline();
    m_timeline.steps.push_back(found->step());
    begin(slide, area, 0);
    return true;
}

void AnimationPreview::begin(int slide, const QRect &area, int fromStep)
{
    const Page &page = *m_doc->pages[slide];
    m_geometry = deck::geometryOf(*m_doc, page);
    m_slide = slide;
    m_area = area;
    m_first = std::clamp(fromStep, 0, int(m_timeline.steps.size()) - 1);
    m_total = 0;
    for (int k = m_first; k < m_timeline.steps.size(); ++k) m_total += m_timeline.steps[k].duration();
    m_step = -1;
    m_sounds->stopAll();
    m_soundStep = m_first;
    m_soundAt = -1;
    setGeometry(parentWidget()->rect());
    raise();
    show();
    setFocus();
    m_clock.start();
    m_timer.start();
    tick();
}

void AnimationPreview::stopSounds() { m_sounds->stopAll(); }

void AnimationPreview::tick() { tickAt(m_clock.nsecsElapsed() / 1e6); }

// The sounds of the steps up to `step` that begin by `inside` ms into it; each starts once.
void AnimationPreview::playSoundsTo(int step, double inside)
{
    for (; m_soundStep <= step && m_soundStep < m_timeline.steps.size(); ++m_soundStep, m_soundAt = -1) {
        if (m_soundAt < 0) m_sounds->beginStep();
        const bool last = m_soundStep == step;
        const double upTo = last ? inside : m_timeline.steps[m_soundStep].duration();
        for (const deck::SoundCue &c : deck::soundCuesBetween(m_timeline.steps[m_soundStep], m_soundAt, upTo)) m_sounds->cue(c);
        if (last) {
            m_soundAt = std::max(m_soundAt, inside);
            return;
        }
    }
}

void AnimationPreview::tickAt(double ms)
{
    // A moment after the last step ends, it is over.
    if (ms > m_total + 250) {
        stop();
        return;
    }
    int step = m_first;
    double at = 0;
    for (int k = m_first; k < m_timeline.steps.size(); ++k) {
        const double length = m_timeline.steps[k].duration();
        step = k;
        if (ms < at + length || k == m_timeline.steps.size() - 1) break;
        at += length;
    }
    const double inside = std::clamp(ms - at, 0.0, m_timeline.steps[step].duration());
    if (step != m_step) {
        m_step = step;
        Q_EMIT stepChanged(step);
    }
    playSoundsTo(step, inside);
    const deck::States states = deck::statesAt(m_timeline, m_geometry, step, inside);
    m_frame = renderSlideImage(m_doc, m_cache, m_slide, m_area.size(), devicePixelRatioF(), Qt::white, &states);
    update();
}

void AnimationPreview::stop()
{
    if (!m_timer.isActive() && !isVisible()) return;
    m_timer.stop();
    m_step = -1;
    hide();
    Q_EMIT stepChanged(-1);
    Q_EMIT finished();
}

void AnimationPreview::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        m_sounds->stopAll();
        stop();
    }
    else QWidget::keyPressEvent(e);
}

void AnimationPreview::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (!m_frame.isNull()) p.drawImage(m_area.topLeft(), m_frame);
}

} // namespace jp
