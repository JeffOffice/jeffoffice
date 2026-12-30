#include "text/composingtext.h"

#include <QGuiApplication>
#include <QInputMethod>
#include <QPainter>
#include <QTextLayout>
#include <QTextOption>

#include <algorithm>

namespace jp {

namespace {
// What is being composed is a few dozen letters. It comes from another program and is laid out at every paint, so what is past these is left out.
constexpr int kMostComposed = 4000;
constexpr int kMostMarks = 400;
}

bool ComposingText::take(const QInputMethodEvent &event)
{
    const bool was = active();
    m_text = event.preeditString().left(kMostComposed);
    if (!m_text.isEmpty() && m_text.back().isHighSurrogate()) m_text.chop(1);   // (never half a character)
    m_marks.clear();
    m_caret = int(m_text.size());
    m_caretShown = true;
    for (const QInputMethodEvent::Attribute &a : event.attributes()) {
        if (a.type == QInputMethodEvent::Cursor) {
            m_caret = std::clamp(a.start, 0, int(m_text.size()));
            m_caretShown = a.length != 0;
        } else if (a.type == QInputMethodEvent::TextFormat) {
            // (cut to the text, whatever numbers it was given)
            const qint64 from = std::max<qint64>(0, a.start), to = std::min<qint64>(m_text.size(), qint64(a.start) + a.length);
            if (from < to && m_marks.size() < kMostMarks) m_marks.append(QInputMethodEvent::Attribute(a.type, int(from), int(to - from), a.value));
        }
    }
    return was || active();
}

bool ComposingText::clear()
{
    const bool was = active();
    m_text.clear();
    m_marks.clear();
    m_caret = 0;
    return was;
}

void ComposingText::finish()
{
    if (!active()) return;
    QGuiApplication::inputMethod()->commit();
    clear();
}

// Lays the text out; gives the place of its top left corner.
QPointF ComposingText::lay(QTextLayout *layout, const QRectF &caret, const QRectF &bounds) const
{
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout->setTextOption(option);
    QList<QTextLayout::FormatRange> formats;
    QTextCharFormat line;
    line.setFontUnderline(true);
    formats.append({0, int(m_text.size()), line});
    for (const QInputMethodEvent::Attribute &a : m_marks) {
        const QTextCharFormat f = qvariant_cast<QTextFormat>(a.value).toCharFormat();
        if (f.isValid()) formats.append({a.start, a.length, f});
    }
    layout->setFormats(formats);
    const double most = std::max(1.0, bounds.width());
    double wide = 0, high = 0;
    layout->beginLayout();
    for (QTextLine l = layout->createLine(); l.isValid(); l = layout->createLine()) {
        l.setLineWidth(most);
        l.setPosition(QPointF(0, high));
        high += l.height();
        wide = std::max(wide, l.naturalTextWidth());
    }
    layout->endLayout();
    const double first = layout->lineCount() > 0 ? layout->lineAt(0).height() : 0;
    const double x = std::max(bounds.left(), std::min(caret.center().x(), bounds.right() - wide - 1));
    return QPointF(x, caret.center().y() - first / 2);
}

QRectF ComposingText::caretIn(const QTextLayout &layout, const QPointF &at) const
{
    const QTextLine l = layout.lineForTextPosition(m_caret);
    if (!l.isValid()) return QRectF();
    return QRectF(at.x() + l.cursorToX(m_caret), at.y() + l.y(), 1, l.height());
}

void ComposingText::paint(QPainter &p, const QRectF &caret, const QRectF &bounds, const Look &look) const
{
    if (!active()) return;
    QTextLayout layout(m_text, look.font);
    const QPointF at = lay(&layout, caret, bounds);
    const QColor ink = look.ink.isValid() && look.ink.alpha() > 0 ? look.ink : QColor(Qt::black);
    const QColor paper = ink.lightnessF() > 0.6 ? QColor(0x30, 0x30, 0x30) : QColor(Qt::white);
    p.save();
    for (int i = 0; i < layout.lineCount(); ++i) p.fillRect(layout.lineAt(i).naturalTextRect().translated(at).adjusted(0, 0, 1, 0), paper);
    p.setPen(ink);
    layout.draw(&p, at);
    if (m_caretShown) p.fillRect(caretIn(layout, at), ink);
    p.restore();
}

QRectF ComposingText::caretRect(const QRectF &caret, const QRectF &bounds, const Look &look) const
{
    if (!active()) return caret;
    QTextLayout layout(m_text, look.font);
    const QPointF at = lay(&layout, caret, bounds);
    return caretIn(layout, at);
}

} // namespace jp
