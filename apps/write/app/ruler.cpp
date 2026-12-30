#include "app/ruler.h"

#include "app/icons.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "core/editops.h"
#include "core/pagesetup.h"
#include "core/trackpolicy.h"

#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QHideEvent>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QPolygonF>
#include <QTextBlock>
#include <QToolTip>
#include <algorithm>
#include <cmath>

namespace jp::write {

namespace {

constexpr double kMarkerHalf = 5;      // the half width of a marker's target, in pixels
constexpr double kBandTop = 8, kBandBottom = 18;

// The step a drag snaps to, and the marks of the ruler, in points, for the unit the person measures in.
struct Scale {
    double major, minorsPerMajor, snap;
};

Scale scaleFor(Unit unit)
{
    switch (unit) {
    case Unit::Centimeter: return {72 / 2.54, 2, 72 / 25.4};
    case Unit::Millimeter: return {72 / 2.54, 2, 72 / 25.4};
    case Unit::Point: return {72, 4, 1};
    case Unit::Pica: return {72, 6, 3};
    case Unit::Inch:
    default: return {72, 8, 72 / 16.0};
    }
}

QTextBlock firstBlockOf(const QTextCursor &c) { return c.document()->findBlock(c.selectionStart()); }

} // namespace

Ruler::Ruler(PageView *view, QWidget *parent) : QWidget(parent), m_view(view)
{
    setObjectName(QStringLiteral("ruler"));
    setFixedHeight(kHeight);
    setMouseTracking(true);
    setAccessibleName(QCoreApplication::translate("jp::write::Ruler", "Ruler"));
    setAccessibleDescription(QCoreApplication::translate("jp::write::Ruler", "The margins, indents, and tab stops of the paragraph the caret is in. Drag a marker to change them."));
    connect(view, &PageView::caretChanged, this, &Ruler::sync);
    connect(view, &PageView::contentChanged, this, &Ruler::sync);
    connect(view, &PageView::zoomChanged, this, &Ruler::sync);
    connect(view, &PageView::pagesChanged, this, &Ruler::sync);
    connect(view->horizontalScrollBar(), &QScrollBar::valueChanged, this, &Ruler::sync);
    connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, &Ruler::sync);
    // The pages stay centered, so they move when the window's width changes:
    // read them again once the view has laid them out at the new size.
    view->viewport()->installEventFilter(this);
}

bool Ruler::eventFilter(QObject *watched, QEvent *e)
{
    if (watched == m_view->viewport() && (e->type() == QEvent::Resize || e->type() == QEvent::Move || e->type() == QEvent::Show))
        QMetaObject::invokeMethod(this, &Ruler::sync, Qt::QueuedConnection);
    return QWidget::eventFilter(watched, e);
}

QTextCursor Ruler::cursor() const { return m_view->cursor(); }

Ruler::State Ruler::read() const
{
    State s;
    WriteDoc *doc = m_view->document();
    if (!doc) return s;
    const QTextCursor c = m_view->cursor();
    if (c.isNull()) return s;
    const QRect page = m_view->pageRect(m_view->currentPage());
    if (page.isNull()) return s;
    const int section = m_view->cursorSection();
    const flow::Section &sec = doc->flow().section(section);
    s.valid = true;
    s.section = section;
    s.scale = m_view->zoom() * 96.0 / 72.0;
    s.pageLeftPx = mapFromGlobal(m_view->viewport()->mapToGlobal(QPoint(0, 0))).x() + page.left();
    s.paperWidth = sec.pageSize().width();
    s.textLeft = sec.margins.left();
    s.textWidth = std::max(1.0, s.paperWidth - sec.margins.left() - sec.margins.right());
    const QTextBlockFormat bf = firstBlockOf(c).blockFormat();
    s.left = bf.leftMargin();
    s.right = bf.rightMargin();
    s.first = bf.textIndent();
    s.tabs = tabStopsOf(bf);
    s.tabs.removeIf([](const TabStopEntry &e) { return e.bar; });   // (a bar is a line, set in the Tabs box: the ruler shows the stops the text goes to)
    if (s.tabs.size() > kMostTabStopsShown) s.tabs.resize(kMostTabStopsShown);   // (drawn, not changed: the stops are the paragraph's)
    return s;
}

void Ruler::sync()
{
    if (m_drag != Marker::None) return;   // (what is dragged is drawn from the drag; the document is not changed until it ends)
    m_state = read();
    update();
}

void Ruler::setTabKind(QTextOption::TabType kind)
{
    m_tabKind = kind;
    update();
}

double Ruler::snapped(double points, Qt::KeyboardModifiers modifiers) const
{
    if (modifiers & Qt::AltModifier) return std::round(points * 20) / 20;
    const double step = scaleFor(Settings::get().unit()).snap;
    return std::round(points / step) * step;
}

bool Ruler::markerPoint(Marker marker, int index, QPointF *point) const
{
    if (!m_state.valid) return false;
    switch (marker) {
    case Marker::FirstLine: *point = QPointF(xOf(m_state.left + m_state.first), 4.5); return true;
    case Marker::Hanging: *point = QPointF(xOf(m_state.left), 21); return true;
    case Marker::LeftIndent: *point = QPointF(xOf(m_state.left), 27); return true;
    case Marker::RightIndent: *point = QPointF(xOf(m_state.textWidth - m_state.right), 21); return true;
    case Marker::LeftMargin: *point = QPointF(xOf(0), 13); return true;
    case Marker::RightMargin: *point = QPointF(xOf(m_state.textWidth), 13); return true;
    case Marker::TabStop:
        if (index < 0 || index >= m_state.tabs.size()) return false;
        *point = QPointF(xOf(m_state.tabs[index].position), 13);
        return true;
    case Marker::TabKind: *point = QPointF(12, kHeight / 2.0); return true;
    default: return false;
    }
}

Ruler::Marker Ruler::markerAt(const QPointF &p, int *index) const
{
    if (!m_state.valid) return Marker::None;
    if (p.x() < 24) return Marker::TabKind;
    auto near = [&](Marker m, int i, double halfWidth, double top, double bottom) {
        QPointF at;
        return markerPoint(m, i, &at) && std::abs(p.x() - at.x()) <= halfWidth && p.y() >= top && p.y() <= bottom;
    };
    if (near(Marker::FirstLine, 0, kMarkerHalf, 0, kBandTop)) return Marker::FirstLine;
    if (near(Marker::LeftIndent, 0, kMarkerHalf, 25, kHeight)) return Marker::LeftIndent;
    if (near(Marker::Hanging, 0, kMarkerHalf, kBandBottom, 25)) return Marker::Hanging;
    if (near(Marker::RightIndent, 0, kMarkerHalf, kBandBottom, kHeight)) return Marker::RightIndent;
    for (int i = int(m_state.tabs.size()) - 1; i >= 0; --i)
        if (near(Marker::TabStop, i, 4, kBandTop + 1, kBandBottom)) {
            if (index) *index = i;
            return Marker::TabStop;
        }
    if (near(Marker::LeftMargin, 0, 3, kBandTop, kBandBottom)) return Marker::LeftMargin;
    if (near(Marker::RightMargin, 0, 3, kBandTop, kBandBottom)) return Marker::RightMargin;
    if (p.x() > xOf(0) && p.x() < xOf(m_state.textWidth) && p.y() >= kBandTop && p.y() <= kBandBottom) return Marker::Blank;
    return Marker::None;
}

void Ruler::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    m_state = read();
    int index = -1;
    const Marker m = markerAt(e->position(), &index);
    if (m == Marker::None) {
        m_guidePending = true;   // (pulled down into the page it is a guide)
        grabKeyboard();
        return;
    }
    if (m == Marker::TabKind) {
        // Left, center, right, and decimal, in turn.
        setTabKind(m_tabKind == QTextOption::LeftTab ? QTextOption::CenterTab : m_tabKind == QTextOption::CenterTab ? QTextOption::RightTab
                                                                              : m_tabKind == QTextOption::RightTab ? QTextOption::DelimiterTab : QTextOption::LeftTab);
        return;
    }
    m_drag = m == Marker::Blank ? Marker::TabStop : m;
    grabKeyboard();   // (Esc gives the drag up)
    m_dragIndex = m == Marker::Blank ? -1 : index;
    m_dragMoved = false;
    m_dragOut = false;
    const double at = pointsAt(e->position().x());
    switch (m_drag) {
    case Marker::FirstLine: m_dragFrom = m_state.left + m_state.first; break;
    case Marker::Hanging:
    case Marker::LeftIndent: m_dragFrom = m_state.left; break;
    case Marker::RightIndent: m_dragFrom = m_state.textWidth - m_state.right; break;
    case Marker::LeftMargin: m_dragFrom = 0; break;
    case Marker::RightMargin: m_dragFrom = m_state.textWidth; break;
    case Marker::TabStop: m_dragFrom = m_dragIndex >= 0 ? m_state.tabs[m_dragIndex].position : snapped(at, e->modifiers()); break;
    default: break;
    }
    m_dragValue = m_dragFrom;
    if (m == Marker::Blank) m_dragMoved = true;   // (a new stop is made where the press was)
    update();
}

// A drag that is over without a release (the button let go outside the window, the focus or the ruler lost, Esc) changes nothing.
void Ruler::cancelDrag()
{
    if (m_guideOn || m_guidePending) {
        if (m_guideOn) m_view->cancelGuideDrag();
        m_guideOn = m_guidePending = false;
        if (m_drag == Marker::None) releaseKeyboard();
    }
    if (m_drag == Marker::None) return;
    m_drag = Marker::None;
    m_dragIndex = -1;
    m_dragMoved = false;
    m_dragOut = false;
    releaseKeyboard();
    m_state = read();
    update();
}

void Ruler::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && (m_drag != Marker::None || m_guideOn || m_guidePending)) {
        cancelDrag();
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}

void Ruler::focusOutEvent(QFocusEvent *e)
{
    cancelDrag();
    QWidget::focusOutEvent(e);
}

void Ruler::hideEvent(QHideEvent *e)
{
    cancelDrag();
    QWidget::hideEvent(e);
}

// A guide: a press that is on no marker, or on the blank of the ruler that would make a tab stop, and a pointer that comes down over the page. True where the move is the guide's.
bool Ruler::guideMove(QMouseEvent *e)
{
    const bool fromBlank = m_drag == Marker::TabStop && m_dragIndex < 0;
    if (!m_guideOn && !m_guidePending && !fromBlank) return false;
    if (!(e->buttons() & Qt::LeftButton)) {
        cancelDrag();
        return true;
    }
    const QPoint at = m_view->viewport()->mapFromGlobal(e->globalPosition().toPoint());
    if (!m_guideOn) {
        if (at.y() < 0 || !m_view->beginGuideDrag(true)) return !fromBlank;
        m_guideOn = true;
        m_guidePending = false;
        if (fromBlank) {   // (not a tab stop after all; the keyboard stays held for Esc)
            m_drag = Marker::None;
            m_dragIndex = -1;
            m_dragMoved = false;
            m_dragOut = false;
        }
    }
    m_view->moveGuideDrag(at);
    update();
    return true;
}

void Ruler::guideEnd(QMouseEvent *e)
{
    if (m_guideOn) {
        m_view->moveGuideDrag(m_view->viewport()->mapFromGlobal(e->globalPosition().toPoint()));
        m_view->endGuideDrag();
    }
    m_guideOn = m_guidePending = false;
    releaseKeyboard();
    update();
}

void Ruler::mouseMoveEvent(QMouseEvent *e)
{
    if (guideMove(e)) return;
    if (m_drag != Marker::None && !(e->buttons() & Qt::LeftButton)) cancelDrag();
    if (m_drag == Marker::None) {
        // The shape of the pointer says what a press would do.
        const Marker m = markerAt(e->position());
        setCursor(m == Marker::None ? Qt::ArrowCursor : m == Marker::LeftMargin || m == Marker::RightMargin ? Qt::SizeHorCursor : Qt::PointingHandCursor);
        return;
    }
    double v = snapped(pointsAt(e->position().x()), e->modifiers());
    // The margins are dragged within the page, leaving some text; a tab stop within the farthest a stop may be; the indents within the text area.
    double least = 0, most = m_state.textWidth;
    if (m_drag == Marker::LeftMargin) {
        least = -m_state.textLeft;
        most = m_state.textWidth - kLeastText;
    } else if (m_drag == Marker::RightMargin) {
        least = kLeastText;
        most = m_state.paperWidth - m_state.textLeft;
    } else if (m_drag == Marker::TabStop) {
        most = kMostTabPosition;
    }
    v = std::clamp(v, least, std::max(least, most));
    if (std::abs(v - m_dragValue) > 0.001) m_dragMoved = true;
    m_dragValue = v;
    // A tab stop pulled well off the ruler is a stop to take away.
    m_dragOut = m_drag == Marker::TabStop && m_dragIndex >= 0 && (e->position().y() < -12 || e->position().y() > kHeight + 24);
    update();
}

void Ruler::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_guideOn || m_guidePending) {
        guideEnd(e);
        return;
    }
    if (m_drag == Marker::None) return;
    if (m_dragMoved || m_dragOut) {
        const UntrackedGesture untrackedNote(m_view->document());
        commit();
    }
    m_drag = Marker::None;
    m_dragIndex = -1;
    m_dragOut = false;
    releaseKeyboard();
    m_state = read();
    update();
}

void Ruler::commit()
{
    WriteDoc *doc = m_view->document();
    if (!doc || m_view->editsBlockedAtParagraphs()) return;   // (indents and tabs change whole paragraphs)
    if (m_view->partsOpen() && (m_drag == Marker::LeftMargin || m_drag == Marker::RightMargin)) return;   // (the margins are the page's: no part holds them)
    QTextCursor c = cursor();
    const double value = m_dragValue;
    // (The step is named for the marker pulled, as the tips of the markers name them.)
    QString name;
    switch (m_drag) {
    case Marker::FirstLine: name = tr("First Line Indent"); break;
    case Marker::Hanging: name = tr("Hanging Indent"); break;
    case Marker::LeftIndent: name = tr("Left Indent"); break;
    case Marker::RightIndent: name = tr("Right Indent"); break;
    case Marker::LeftMargin: name = tr("Left Margin"); break;
    case Marker::RightMargin: name = tr("Right Margin"); break;
    case Marker::TabStop: name = tr("Tab Stop"); break;
    default: break;
    }
    const WriteDoc::StepName stepName(*doc, name);
    switch (m_drag) {
    case Marker::FirstLine: {
        const double d = value - (m_state.left + m_state.first);
        changeBlockFormat(*doc, c, [d](QTextBlockFormat &bf) { bf.setTextIndent(bf.textIndent() + d); });
        break;
    }
    case Marker::Hanging: {
        // The left indent moves and the first line stays where it is.
        const double d = value - m_state.left;
        changeBlockFormat(*doc, c, [d](QTextBlockFormat &bf) {
            const double left = std::max(0.0, bf.leftMargin() + d);
            bf.setTextIndent(bf.textIndent() - (left - bf.leftMargin()));
            bf.setLeftMargin(left);
        });
        break;
    }
    case Marker::LeftIndent: {
        const double d = value - m_state.left;
        changeBlockFormat(*doc, c, [d](QTextBlockFormat &bf) { bf.setLeftMargin(std::max(0.0, bf.leftMargin() + d)); });
        break;
    }
    case Marker::RightIndent: {
        const double d = (m_state.textWidth - value) - m_state.right;
        changeBlockFormat(*doc, c, [d](QTextBlockFormat &bf) { bf.setRightMargin(std::max(0.0, bf.rightMargin() + d)); });
        break;
    }
    case Marker::LeftMargin:
    case Marker::RightMargin: {
        const SectionSetup before = pageSetupOf(doc->sectionProps(m_state.section), doc->differentOddEven());
        SectionSetup after = before;
        if (m_drag == Marker::LeftMargin) after.left = std::max(0.0, m_state.textLeft + value - before.gutter);
        else after.right = std::max(0.0, m_state.paperWidth - (m_state.textLeft + value));
        applyPageSetup(*doc, m_state.section, PageSetupScope::ThisSection, before, after);
        break;
    }
    case Marker::TabStop:
        if (m_dragIndex < 0) {
            TabStopEntry stop;
            stop.position = value;
            stop.type = m_tabKind;
            addTabStop(*doc, c, stop);
        } else if (m_dragOut) {
            removeTabStop(*doc, c, m_dragFrom);
        } else {
            moveTabStop(*doc, c, m_dragFrom, value);
        }
        break;
    default: break;
    }
    m_view->refresh();
}

bool Ruler::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        const auto *h = static_cast<QHelpEvent *>(e);
        int index = -1;
        const Marker m = markerAt(h->pos(), &index);
        const char *text = nullptr;
        switch (m) {
        case Marker::FirstLine: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "First line indent"); break;
        case Marker::Hanging: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Hanging indent"); break;
        case Marker::LeftIndent: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Left indent"); break;
        case Marker::RightIndent: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Right indent"); break;
        case Marker::LeftMargin: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Left margin"); break;
        case Marker::RightMargin: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Right margin"); break;
        case Marker::TabStop: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Tab stop"); break;
        case Marker::TabKind: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Kind of tab stop (click to change)"); break;
        default: break;
        }
        if (text) QToolTip::showText(h->globalPos(), QCoreApplication::translate("jp::write::Ruler", text), this);
        else QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}

void Ruler::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const bool dark = uiDark();
    const QColor ground = dark ? QColor(0x30, 0x30, 0x30) : QColor(0xE4, 0xE6, 0xE9);
    const QColor margin = dark ? QColor(0x45, 0x45, 0x45) : QColor(0xC4, 0xC8, 0xCE);
    const QColor paper = dark ? QColor(0x1E, 0x1E, 0x1E) : QColor(Qt::white);
    const QColor ink = uiText();
    p.fillRect(rect(), ground);
    if (!m_state.valid) return;
    p.setRenderHint(QPainter::Antialiasing, false);
    // The values as dragged.
    State s = m_state;
    if (m_drag == Marker::FirstLine) s.first = m_dragValue - s.left;
    else if (m_drag == Marker::Hanging) {
        s.first -= m_dragValue - s.left;
        s.left = m_dragValue;
    } else if (m_drag == Marker::LeftIndent) s.left = m_dragValue;
    else if (m_drag == Marker::RightIndent) s.right = s.textWidth - m_dragValue;
    else if (m_drag == Marker::LeftMargin) {
        s.textLeft += m_dragValue;
        s.textWidth -= m_dragValue;
    } else if (m_drag == Marker::RightMargin) s.textWidth = m_dragValue;
    auto x = [&](double pt) { return s.pageLeftPx + (s.textLeft + pt) * s.scale; };
    // The page's strip: margins gray, the text area white.
    const double pageLeft = s.pageLeftPx, pageRight = s.pageLeftPx + s.paperWidth * s.scale;
    p.fillRect(QRectF(pageLeft, kBandTop, pageRight - pageLeft, kBandBottom - kBandTop), margin);
    p.fillRect(QRectF(x(0), kBandTop, x(s.textWidth) - x(0), kBandBottom - kBandTop), paper);
    // The marks, from the left edge of the text, both ways.
    const Scale sc = scaleFor(Settings::get().unit());
    const double step = sc.major / sc.minorsPerMajor;
    p.setPen(ink);
    QFont f = font();
    f.setPixelSize(9);
    p.setFont(f);
    const int from = int(std::floor(-s.textLeft / step)) - 1, to = int(std::ceil((s.paperWidth - s.textLeft) / step)) + 1;
    const int count = std::min(to - from, 4000);
    for (int i = from; i < from + count; ++i) {
        const double pt = i * step;
        const double px = std::round(x(pt)) + 0.5;
        if (px < 0 || px > width()) continue;
        if (px < pageLeft - 1 || px > pageRight + 1) continue;
        const int k = ((i % int(sc.minorsPerMajor)) + int(sc.minorsPerMajor)) % int(sc.minorsPerMajor);
        if (k == 0) {
            if (i != 0 && s.scale * step > 3) {
                const QString label = QString::number(std::abs(i) / int(sc.minorsPerMajor));
                p.drawText(QRectF(px - 12, kBandTop, 24, kBandBottom - kBandTop), Qt::AlignCenter, label);
            }
        } else if (s.scale * step > 3.5) {
            const bool mid = int(sc.minorsPerMajor) % 2 == 0 && k == int(sc.minorsPerMajor) / 2;
            const double h = mid ? 4 : 2;
            p.drawLine(QPointF(px, (kBandTop + kBandBottom) / 2 - h / 2), QPointF(px, (kBandTop + kBandBottom) / 2 + h / 2));
        }
    }
    // The tab stops.
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor mark = dark ? QColor(0xD8, 0xDC, 0xE2) : QColor(0x33, 0x3A, 0x45);
    p.setPen(QPen(mark, 1.4));
    auto drawTab = [&](double px, QTextOption::TabType type, double top) {
        const double base = top + 8;
        switch (type) {
        case QTextOption::RightTab: p.drawLine(QPointF(px, top), QPointF(px, base)); p.drawLine(QPointF(px, base), QPointF(px - 5, base)); break;
        case QTextOption::CenterTab: p.drawLine(QPointF(px, top), QPointF(px, base)); p.drawLine(QPointF(px - 4, base), QPointF(px + 4, base)); break;
        case QTextOption::DelimiterTab:
            p.drawLine(QPointF(px, top), QPointF(px, base));
            p.drawLine(QPointF(px - 4, base), QPointF(px + 4, base));
            p.drawPoint(QPointF(px + 3, base - 3));
            break;
        default: p.drawLine(QPointF(px, top), QPointF(px, base)); p.drawLine(QPointF(px, base), QPointF(px + 5, base)); break;
        }
    };
    for (int i = 0; i < s.tabs.size(); ++i) {
        if (m_drag == Marker::TabStop && i == m_dragIndex) continue;
        drawTab(std::round(x(s.tabs[i].position)) + 0.5, s.tabs[i].type, 9.5);
    }
    if (m_drag == Marker::TabStop && !m_dragOut) {
        const QTextOption::TabType type = m_dragIndex >= 0 ? s.tabs[m_dragIndex].type : m_tabKind;
        drawTab(std::round(x(m_dragValue)) + 0.5, type, 9.5);
    }
    // The indents: the first line's marker points down from above, the hanging indent's up from below with the left indent's box under it, and the right indent's up.
    p.setPen(QPen(mark, 1));
    p.setBrush(dark ? QColor(0x9A, 0xA4, 0xB2) : QColor(0xF4, 0xF5, 0xF7));
    const double fx = x(s.left + s.first), lx = x(s.left), rx = x(s.textWidth - s.right);
    p.drawPolygon(QPolygonF({QPointF(fx - 4.5, 1.5), QPointF(fx + 4.5, 1.5), QPointF(fx + 4.5, 4.5), QPointF(fx, 8.5), QPointF(fx - 4.5, 4.5)}));
    p.drawPolygon(QPolygonF({QPointF(lx, 18.5), QPointF(lx + 4.5, 22), QPointF(lx + 4.5, 24.5), QPointF(lx - 4.5, 24.5), QPointF(lx - 4.5, 22)}));
    p.drawRect(QRectF(lx - 4.5, 25.5, 9, 3.5));
    p.drawPolygon(QPolygonF({QPointF(rx, 18.5), QPointF(rx + 4.5, 22), QPointF(rx + 4.5, 24.5), QPointF(rx - 4.5, 24.5), QPointF(rx - 4.5, 22)}));
    // The box at the left end: the kind of tab stop a click adds.
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(margin, 1));
    p.drawRect(QRectF(3.5, 3.5, 17, kHeight - 7));
    p.setPen(QPen(mark, 1.4));
    drawTab(12, m_tabKind, 9);
}

VerticalRuler::VerticalRuler(PageView *view, QWidget *parent) : QWidget(parent), m_view(view)
{
    setObjectName(QStringLiteral("verticalRuler"));
    setFixedWidth(kWidth);
    setAccessibleName(QCoreApplication::translate("jp::write::Ruler", "Vertical ruler"));
    setAccessibleDescription(QCoreApplication::translate("jp::write::Ruler", "The top and bottom margins of the pages on show, and the distance of the header and the footer from the edge. Drag an edge to change it."));
    setMouseTracking(true);
    connect(view, &PageView::contentChanged, this, qOverload<>(&QWidget::update));
    connect(view, &PageView::caretChanged, this, qOverload<>(&QWidget::update));
    connect(view, &PageView::zoomChanged, this, qOverload<>(&QWidget::update));
    connect(view, &PageView::pagesChanged, this, qOverload<>(&QWidget::update));
    connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));
}

double VerticalRuler::scale() const { return m_view->zoom() * 96.0 / 72.0; }

double VerticalRuler::pageTopRow(int page) const
{
    const QRect r = m_view->pageRect(page);
    return mapFromGlobal(m_view->viewport()->mapToGlobal(QPoint(0, 0))).y() + r.top();
}

// The values of the section the page is in (the page's own, as the pages are laid out: not the caret's).
VerticalRuler::Values VerticalRuler::read(int page) const
{
    Values v;
    WriteDoc *doc = m_view->document();
    if (!doc) return v;
    v.section = m_view->sectionOfPage(page);
    const SectionSetup setup = pageSetupOf(doc->sectionProps(v.section), doc->differentOddEven());
    v.valid = true;
    v.paperHeight = doc->flow().section(v.section).pageSize().height();
    v.top = setup.top;
    v.bottom = setup.bottom;
    v.header = setup.header;
    v.footer = setup.footer;
    return v;
}

bool VerticalRuler::textAreaOf(int page, double *top, double *bottom) const
{
    WriteDoc *doc = m_view->document();
    if (!doc || page < 0 || page >= m_view->pageCount()) return false;
    const QRect r = m_view->pageRect(page);
    if (r.isNull()) return false;
    const int section = m_view->sectionOfPage(page);
    const flow::Section &sec = doc->flow().section(section);
    const double s = scale();
    const double offset = mapFromGlobal(m_view->viewport()->mapToGlobal(QPoint(0, 0))).y();
    double marginTop = sec.margins.top(), marginBottom = sec.margins.bottom();
    // (what is dragged is drawn from the drag; the document is not changed until it ends)
    if (m_drag != Marker::None && m_values.section == section) {
        if (m_drag == Marker::TopMargin) marginTop = m_dragValue;
        else if (m_drag == Marker::BottomMargin) marginBottom = m_dragValue;
    }
    if (top) *top = offset + r.top() + marginTop * s;
    if (bottom) *bottom = offset + r.bottom() - marginBottom * s;
    return true;
}

bool VerticalRuler::markerRow(Marker marker, int page, double *row) const
{
    WriteDoc *doc = m_view->document();
    if (!doc || page < 0 || page >= m_view->pageCount() || m_view->pageRect(page).isNull()) return false;
    // (While a drag runs, the pages of its section show the values it has; the pages of another section show their own.)
    const bool dragged = m_drag != Marker::None && m_values.section == m_view->sectionOfPage(page);
    const Values v = dragged ? m_values : read(page);
    if (!v.valid) return false;
    const QRect r = m_view->pageRect(page);
    const double offset = mapFromGlobal(m_view->viewport()->mapToGlobal(QPoint(0, 0))).y();
    const double s = scale();
    const double top = dragged && m_drag == Marker::TopMargin ? m_dragValue : v.top, bottom = dragged && m_drag == Marker::BottomMargin ? m_dragValue : v.bottom;
    const double header = dragged && m_drag == Marker::HeaderDistance ? m_dragValue : v.header, footer = dragged && m_drag == Marker::FooterDistance ? m_dragValue : v.footer;
    switch (marker) {
    case Marker::TopMargin: *row = offset + r.top() + top * s; return true;
    case Marker::BottomMargin: *row = offset + r.bottom() - bottom * s; return true;
    case Marker::HeaderDistance: *row = offset + r.top() + header * s; return true;
    case Marker::FooterDistance: *row = offset + r.bottom() - footer * s; return true;
    default: return false;
    }
}

namespace {
constexpr double kEdgeHit = 3;       // how far (in pixels) from the line of a margin a press still takes it
constexpr double kTriangleHit = 5;   // and from the point of a header or footer triangle
constexpr int kTriangleWidth = 9;    // the triangles are drawn in the left of the band, this wide
}

VerticalRuler::Marker VerticalRuler::markerAt(const QPointF &p, int *page) const
{
    if (!m_view->document()) return Marker::None;
    const int pages = std::min(m_view->pageCount(), 100000);
    for (int pg = m_view->firstPageOnShow(); pg < pages; ++pg) {   // (the pages above the window have no place to hit: a pointer moved over a long document costs what the window shows)
        const QRect r = m_view->pageRect(pg);
        if (r.isNull()) continue;
        const double top = pageTopRow(pg), bottom = top + r.height();
        if (bottom < 0) continue;
        if (top > height()) break;
        if (p.y() < top - kTriangleHit || p.y() > bottom + kTriangleHit) continue;
        double row = 0;
        // The small triangles first: they are the left of the band, where a margin's line is as well.
        if (p.x() <= 4 + kTriangleWidth) {
            for (Marker m : {Marker::HeaderDistance, Marker::FooterDistance})
                if (markerRow(m, pg, &row) && std::abs(p.y() - row) <= kTriangleHit) {
                    if (page) *page = pg;
                    return m;
                }
        }
        if (p.x() < 4 || p.x() > kWidth - 4) continue;
        for (Marker m : {Marker::TopMargin, Marker::BottomMargin})
            if (markerRow(m, pg, &row) && std::abs(p.y() - row) <= kEdgeHit) {
                if (page) *page = pg;
                return m;
            }
    }
    return Marker::None;
}

double VerticalRuler::valueAt(Marker marker, int page, double row, Qt::KeyboardModifiers modifiers) const
{
    const QRect r = m_view->pageRect(page);
    const double s = scale();
    const double top = pageTopRow(page);
    const bool fromBottom = marker == Marker::BottomMargin || marker == Marker::FooterDistance;
    const double points = fromBottom ? (top + r.height() - row) / s : (row - top) / s;
    if (modifiers & Qt::AltModifier) return std::round(points * 20) / 20;
    const double step = scaleFor(Settings::get().unit()).snap;
    return std::round(points / step) * step;
}

// The most each may be: the margins leave the least text between them, and the distances are no farther than the middle of the page or than that room allows.
double VerticalRuler::clamped(Marker marker, double value) const
{
    const Values &v = m_values;
    double most = 0;
    switch (marker) {
    case Marker::TopMargin: most = v.paperHeight - v.bottom - kLeastText; break;
    case Marker::BottomMargin: most = v.paperHeight - v.top - kLeastText; break;
    case Marker::HeaderDistance: most = std::min(v.paperHeight / 2, v.paperHeight - v.bottom - kLeastText); break;
    case Marker::FooterDistance: most = std::min(v.paperHeight / 2, v.paperHeight - v.top - kLeastText); break;
    default: break;
    }
    return std::clamp(value, 0.0, std::max(0.0, most));
}

void VerticalRuler::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    int page = -1;
    const Marker m = markerAt(e->position(), &page);
    if (m == Marker::None) {
        m_guidePending = true;   // (pulled right into the page it is a guide)
        grabKeyboard();
        return;
    }
    if (page < 0 || m_view->partsOpen() || m_view->editsBlockedAtSelection()) return;
    m_values = read(page);
    if (!m_values.valid) return;
    m_drag = m;
    m_dragPage = page;
    m_dragFrom = m == Marker::TopMargin ? m_values.top : m == Marker::BottomMargin ? m_values.bottom : m == Marker::HeaderDistance ? m_values.header : m_values.footer;
    m_dragValue = m_dragFrom;
    m_dragMoved = false;
    grabKeyboard();   // (Esc gives the drag up)
    update();
}

void VerticalRuler::mouseMoveEvent(QMouseEvent *e)
{
    if (m_guideOn || m_guidePending) {
        if (!(e->buttons() & Qt::LeftButton)) {
            cancelDrag();
            return;
        }
        const QPoint at = m_view->viewport()->mapFromGlobal(e->globalPosition().toPoint());
        if (!m_guideOn) {
            if (at.x() < 0 || !m_view->beginGuideDrag(false)) return;
            m_guideOn = true;
            m_guidePending = false;
        }
        m_view->moveGuideDrag(at);
        update();
        return;
    }
    if (m_drag != Marker::None && !(e->buttons() & Qt::LeftButton)) cancelDrag();
    if (m_drag == Marker::None) {
        // The shape of the pointer says what a press would do.
        setCursor(markerAt(e->position()) == Marker::None ? Qt::ArrowCursor : Qt::SizeVerCursor);
        return;
    }
    const double v = clamped(m_drag, valueAt(m_drag, m_dragPage, e->position().y(), e->modifiers()));
    if (std::abs(v - m_dragValue) > 0.001) m_dragMoved = true;
    m_dragValue = v;
    // The guide line across the page, where the edge would be.
    double row = 0;
    if (markerRow(m_drag, m_dragPage, &row)) {
        const double offset = mapFromGlobal(m_view->viewport()->mapToGlobal(QPoint(0, 0))).y();
        m_view->setGuideRow(int(std::lround(row - offset)));
    }
    update();
}

void VerticalRuler::guideEnd(QMouseEvent *e)
{
    if (m_guideOn) {
        m_view->moveGuideDrag(m_view->viewport()->mapFromGlobal(e->globalPosition().toPoint()));
        m_view->endGuideDrag();
    }
    m_guideOn = m_guidePending = false;
    releaseKeyboard();
    update();
}

void VerticalRuler::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_guideOn || m_guidePending) {
        guideEnd(e);
        return;
    }
    if (m_drag == Marker::None) return;
    if (m_dragMoved) {
        const UntrackedGesture untrackedNote(m_view->document());
        commit();
    }
    m_drag = Marker::None;
    m_dragPage = -1;
    m_view->setGuideRow(-1);
    releaseKeyboard();
    update();
}

void VerticalRuler::commit()
{
    WriteDoc *doc = m_view->document();
    if (!doc || m_view->partsOpen() || m_view->editsBlockedAtSelection()) return;
    const SectionSetup before = pageSetupOf(doc->sectionProps(m_values.section), doc->differentOddEven());
    SectionSetup after = before;
    const WriteDoc::StepName stepName(*doc, m_drag == Marker::TopMargin ? tr("Top Margin") : m_drag == Marker::BottomMargin ? tr("Bottom Margin") : m_drag == Marker::HeaderDistance ? tr("Header Distance") : tr("Footer Distance"));
    switch (m_drag) {
    case Marker::TopMargin: after.top = m_dragValue; break;
    case Marker::BottomMargin: after.bottom = m_dragValue; break;
    case Marker::HeaderDistance: after.header = m_dragValue; break;
    case Marker::FooterDistance: after.footer = m_dragValue; break;
    default: return;
    }
    applyPageSetup(*doc, m_values.section, PageSetupScope::ThisSection, before, after);
    m_view->refresh();
}

// A drag that is over without a release (the button let go outside the window, the focus or the ruler lost, Esc) changes nothing.
void VerticalRuler::cancelDrag()
{
    if (m_guideOn || m_guidePending) {
        if (m_guideOn) m_view->cancelGuideDrag();
        m_guideOn = m_guidePending = false;
        releaseKeyboard();
        update();
    }
    if (m_drag == Marker::None) return;
    m_drag = Marker::None;
    m_dragPage = -1;
    m_dragMoved = false;
    m_view->setGuideRow(-1);
    releaseKeyboard();
    update();
}

void VerticalRuler::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && (m_drag != Marker::None || m_guideOn || m_guidePending)) {
        cancelDrag();
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}

void VerticalRuler::focusOutEvent(QFocusEvent *e)
{
    cancelDrag();
    QWidget::focusOutEvent(e);
}

void VerticalRuler::hideEvent(QHideEvent *e)
{
    cancelDrag();
    QWidget::hideEvent(e);
}

bool VerticalRuler::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        const auto *h = static_cast<QHelpEvent *>(e);
        const char *text = nullptr;
        switch (markerAt(h->pos())) {
        case Marker::TopMargin: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Top margin"); break;
        case Marker::BottomMargin: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Bottom margin"); break;
        case Marker::HeaderDistance: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Header distance from the top edge"); break;
        case Marker::FooterDistance: text = QT_TRANSLATE_NOOP("jp::write::Ruler", "Footer distance from the bottom edge"); break;
        default: break;
        }
        if (text) QToolTip::showText(h->globalPos(), QCoreApplication::translate("jp::write::Ruler", text), this);
        else QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}

void VerticalRuler::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const bool dark = uiDark();
    const QColor ground = dark ? QColor(0x30, 0x30, 0x30) : QColor(0xE4, 0xE6, 0xE9);
    const QColor margin = dark ? QColor(0x45, 0x45, 0x45) : QColor(0xC4, 0xC8, 0xCE);
    const QColor paper = dark ? QColor(0x1E, 0x1E, 0x1E) : QColor(Qt::white);
    const QColor ink = uiText();
    p.fillRect(rect(), ground);
    WriteDoc *doc = m_view->document();
    if (!doc) return;
    p.setRenderHint(QPainter::Antialiasing, false);
    const double scale = m_view->zoom() * 96.0 / 72.0;
    const double offset = mapFromGlobal(m_view->viewport()->mapToGlobal(QPoint(0, 0))).y();
    const Scale sc = scaleFor(Settings::get().unit());
    const double step = sc.major / sc.minorsPerMajor;
    QFont f = font();
    f.setPixelSize(9);
    p.setFont(f);
    const int bandLeft = 4, bandRight = kWidth - 4;
    const int pages = std::min(m_view->pageCount(), 100000);
    for (int page = 0; page < pages; ++page) {
        const QRect r = m_view->pageRect(page);
        if (r.isNull()) continue;
        const double pageTop = offset + r.top(), pageBottom = offset + r.bottom();
        if (pageBottom < 0) continue;
        if (pageTop > height()) break;
        double textTop = 0, textBottom = 0;
        if (!textAreaOf(page, &textTop, &textBottom)) continue;
        p.fillRect(QRectF(bandLeft, pageTop, bandRight - bandLeft, pageBottom - pageTop), margin);
        p.fillRect(QRectF(bandLeft, textTop, bandRight - bandLeft, textBottom - textTop), paper);
        // The marks, from the top of the text area, both ways.
        p.setPen(ink);
        const int from = int(std::floor((pageTop - textTop) / scale / step)) - 1, to = int(std::ceil((pageBottom - textTop) / scale / step)) + 1;
        const int count = std::min(to - from, 4000);
        for (int i = from; i < from + count; ++i) {
            const double y = std::round(textTop + i * step * scale) + 0.5;
            if (y < pageTop - 1 || y > pageBottom + 1 || y < 0 || y > height()) continue;
            const int k = ((i % int(sc.minorsPerMajor)) + int(sc.minorsPerMajor)) % int(sc.minorsPerMajor);
            if (k == 0) {
                if (i != 0 && step * scale > 3) {
                    p.save();
                    p.translate(kWidth / 2.0, y);
                    p.rotate(-90);
                    p.drawText(QRectF(-12, -kWidth / 2.0, 24, kWidth), Qt::AlignCenter, QString::number(std::abs(i) / int(sc.minorsPerMajor)));
                    p.restore();
                }
            } else if (step * scale > 3.5) {
                const bool mid = int(sc.minorsPerMajor) % 2 == 0 && k == int(sc.minorsPerMajor) / 2;
                const double h = mid ? 4 : 2;
                p.drawLine(QPointF(kWidth / 2.0 - h / 2, y), QPointF(kWidth / 2.0 + h / 2, y));
            }
        }
        // The header's and the footer's distance from the edge: a triangle at the left of the band, pointing at the line (the edges of the text area are what the margins are dragged by).
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(ink, 1));
        p.setBrush(dark ? QColor(0x9A, 0xA4, 0xB2) : QColor(0xF4, 0xF5, 0xF7));
        for (Marker m : {Marker::HeaderDistance, Marker::FooterDistance}) {
            double row = 0;
            if (!markerRow(m, page, &row) || row < -6 || row > height() + 6) continue;
            p.drawPolygon(QPolygonF({QPointF(bandLeft - 3, row - 4), QPointF(bandLeft + 5, row), QPointF(bandLeft - 3, row + 4)}));
        }
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setBrush(Qt::NoBrush);
        // The line of the edge that is being dragged.
        double dragRow = 0;
        if (m_drag != Marker::None && markerRow(m_drag, page, &dragRow)) {
            p.setPen(QPen(uiAccent(), 1, Qt::DashLine));
            p.drawLine(QPointF(0, std::round(dragRow) + 0.5), QPointF(kWidth, std::round(dragRow) + 0.5));
        }
    }
}

} // namespace jp::write
