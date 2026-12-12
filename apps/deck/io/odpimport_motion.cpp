// How an open document presentation moves, read back (odpexport_motion.cpp writes it): the comments of a slide, the effects of its
// animation, the custom shows, and how the show plays.

#include "io/odpexport.h"
#include "io/odpimport_p.h"
#include "io/pptxshow.h"

#include "core/animation.h"
#include "core/animation_presets.h"
#include "core/comments.h"
#include "core/items.h"
#include "core/showsettings.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonObject>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTimeZone>
#include <algorithm>
#include <cmath>

namespace jp::deck::odp {

namespace {

// What a file may hold of each kind, past which the rest is left out (real slides have a few dozen effects and a few nodes for each).
constexpr int kMaxEffects = 2000, kMaxNodes = 50000, kMaxNodeDepth = 12, kMaxAnnotations = 4000, kMaxPageNames = 16;

// A time as the file writes it ("0.5s", or a duration such as "PT5S"), in milliseconds; false for anything else ("next", "indefinite").
bool millisecondsOf(const QString &text, double *ms)
{
    const QString t = text.trimmed();
    double value = 0;
    if (t.endsWith(QLatin1Char('s')) && !t.startsWith(QLatin1Char('P')) && parseNumber(t.left(t.size() - 1), &value)) {
        *ms = value * 1000;
        return true;
    }
    if (parseDuration(t, &value)) {
        *ms = value * 1000;
        return true;
    }
    return false;
}

// The effects of the standard kinds by what the file names them: class, preset, and subtype -> the kind and the way it goes.
struct KindWay {
    const EffectKind *kind = nullptr;
    QString variant;
};

const QHash<QString, KindWay> &effectsByName()
{
    static const QHash<QString, KindWay> table = [] {
        QHash<QString, KindWay> t;
        for (const EffectKind &k : effectKinds()) {
            if (k.cls != EffectClass::Entrance && k.cls != EffectClass::Exit && k.cls != EffectClass::Emphasis) continue;
            for (const EffectVariant &v : k.variants) {
                QString sub;
                const QString name = odpPresetName(k.cls, v.presetId, v.subtype, v.key, &sub);
                if (name.isEmpty()) continue;
                const QString key = name + QLatin1Char('|') + sub;
                if (!t.contains(key)) t.insert(key, KindWay{&k, v.key});
            }
        }
        return t;
    }();
    return table;
}

// A motion path as the file writes it (the data of an SVG path, in fractions of the slide) as a path of at most `left` elements; false for a form with no match here (curves
// that are not cubic, arcs, a number that is not one) and for one with more elements than `left`.
bool motionPathOf(const QString &text, int left, QPainterPath *out)
{
    QPainterPath path;
    qsizetype i = 0;
    const qsizetype n = text.size();
    QChar cmd;
    QPointF current, start, lastControl;
    bool haveCurrent = false, smoothable = false;
    auto skip = [&] {
        while (i < n && (text[i].isSpace() || text[i] == QLatin1Char(','))) ++i;
    };
    auto number = [&](double *v) {
        skip();
        const qsizetype from = i;
        if (i < n && (text[i] == QLatin1Char('-') || text[i] == QLatin1Char('+'))) ++i;
        bool digits = false;
        while (i < n && text[i].isDigit()) ++i, digits = true;
        if (i < n && text[i] == QLatin1Char('.')) {
            ++i;
            while (i < n && text[i].isDigit()) ++i, digits = true;
        }
        if (!digits) return false;
        if (i < n && (text[i] == QLatin1Char('e') || text[i] == QLatin1Char('E'))) {
            qsizetype j = i + 1;
            if (j < n && (text[j] == QLatin1Char('-') || text[j] == QLatin1Char('+'))) ++j;
            if (j < n && text[j].isDigit()) {
                while (j < n && text[j].isDigit()) ++j;
                i = j;
            }
        }
        bool ok = false;
        *v = std::clamp(QStringView(text).mid(from, i - from).toDouble(&ok), -1e7, 1e7);
        return ok && std::isfinite(*v);
    };
    auto point = [&](QPointF *p) {
        double x = 0, y = 0;
        if (!number(&x) || !number(&y)) return false;
        *p = cmd.isLower() ? current + QPointF(x, y) : QPointF(x, y);
        return true;
    };
    while (true) {
        skip();
        if (i >= n) break;
        if (text[i].isLetter()) {
            cmd = text[i++];
            const QChar u = cmd.toUpper();
            if (u == QLatin1Char('E')) break;
            if (u == QLatin1Char('Z')) {
                if (haveCurrent) path.closeSubpath();
                current = start;
                smoothable = false;
                continue;
            }
            if (u != QLatin1Char('M') && u != QLatin1Char('L') && u != QLatin1Char('H') && u != QLatin1Char('V') && u != QLatin1Char('C') && u != QLatin1Char('S')) return false;
        } else if (cmd.isNull() || cmd.toUpper() == QLatin1Char('Z')) {
            return false;   // (numbers with no letter before them: after a close there is nothing they could go on, so the path is not one this reads)
        }
        const QChar u = cmd.toUpper();
        QPointF a, b, c;
        double v = 0;
        if (u == QLatin1Char('M')) {
            if (!point(&a)) return false;
            path.moveTo(a);
            current = start = a;
            haveCurrent = true;
            cmd = cmd.isLower() ? QLatin1Char('l') : QLatin1Char('L');
            smoothable = false;
        } else if (!haveCurrent) {
            return false;
        } else if (u == QLatin1Char('L')) {
            if (!point(&a)) return false;
            path.lineTo(a);
            current = a;
            smoothable = false;
        } else if (u == QLatin1Char('H') || u == QLatin1Char('V')) {
            if (!number(&v)) return false;
            a = u == QLatin1Char('H') ? QPointF(cmd.isLower() ? current.x() + v : v, current.y()) : QPointF(current.x(), cmd.isLower() ? current.y() + v : v);
            path.lineTo(a);
            current = a;
            smoothable = false;
        } else if (u == QLatin1Char('C')) {
            if (!point(&a) || !point(&b) || !point(&c)) return false;
            path.cubicTo(a, b, c);
            current = c;
            lastControl = b;
            smoothable = true;
        } else {
            if (!point(&b) || !point(&c)) return false;
            path.cubicTo(smoothable ? 2 * current - lastControl : current, b, c);
            current = c;
            lastControl = b;
            smoothable = true;
        }
        if (path.elementCount() > left) return false;
    }
    *out = path;
    return true;
}

// The standard motion paths as paths, to know one in a file by its shape.
struct KnownPath {
    const EffectKind *kind;
    QString variant;
    QPainterPath path;
};

const QVector<KnownPath> &knownPaths()
{
    static const QVector<KnownPath> table = [] {
        QVector<KnownPath> t;
        for (const EffectKind &k : effectKinds()) {
            if (k.cls != EffectClass::MotionPath) continue;
            for (const EffectVariant &v : k.variants)
                for (int i = 0; i < kPresetPathCount; ++i) {
                    QPainterPath p;
                    if (kPresetPaths[i].presetId == v.presetId && motionPathOf(QString::fromLatin1(kPresetPaths[i].path), kMaxMotionPathElements, &p)) t.append({&k, v.key, p});
                }
        }
        return t;
    }();
    return table;
}

const KnownPath *knownPathLike(const QPainterPath &path)
{
    constexpr double kSame = 1e-3;   // (a path is written to four places, the standard ones have three)
    for (const KnownPath &k : knownPaths()) {
        if (k.path.elementCount() != path.elementCount()) continue;
        bool same = true;
        for (int i = 0; same && i < path.elementCount(); ++i) {
            const QPainterPath::Element a = k.path.elementAt(i), b = path.elementAt(i);
            same = a.type == b.type && std::fabs(a.x - b.x) <= kSame && std::fabs(a.y - b.y) <= kSame;
        }
        if (same) return &k;
    }
    return nullptr;
}

// A path as the text the timing keeps it in.
QString motionPathText(const QPainterPath &path)
{
    QString out;
    auto num = [](double v) { return QString::number(v, 'g', 9); };
    for (int i = 0; i < path.elementCount(); ++i) {
        const QPainterPath::Element e = path.elementAt(i);
        if (e.type == QPainterPath::MoveToElement) out += QStringLiteral("M %1 %2 ").arg(num(e.x), num(e.y));
        else if (e.type == QPainterPath::LineToElement) out += QStringLiteral("L %1 %2 ").arg(num(e.x), num(e.y));
        else if (e.type == QPainterPath::CurveToElement && i + 2 < path.elementCount()) {
            out += QStringLiteral("C %1 %2 %3 %4 %5 %6 ").arg(num(e.x), num(e.y), num(path.elementAt(i + 1).x), num(path.elementAt(i + 1).y), num(path.elementAt(i + 2).x), num(path.elementAt(i + 2).y));
            i += 2;
        }
    }
    return out.trimmed();
}

struct EffectReader {
    Page &page;
    const QHash<QString, ItemPtr> &byId;
    const QHash<QString, QPair<QString, int>> &paragraphOf;
    AnimSequence seq;
    int lost = 0, triggers = 0, nodes = 0;
    bool full = false;
    TriggerSeq *into = nullptr;   // the effects of a click on an object go here, the others to the main sequence
    int triggerEffects = 0, pathLeft = kMaxMotionPathElements;
    bool extras = false;   // the effect being read has a part with no match here (by word or by letter, a sound)

    // What an effect aims at: an object, or a run of the paragraphs of its text (the file names a paragraph by its id). False for what has no match: an id that names
    // nothing, paragraphs of more than one object, or paragraphs with a gap between them.
    bool aim(const QVector<QDomElement> &parts, int *number, int *first, int *last)
    {
        *first = *last = -1;
        if (parts.isEmpty()) return false;
        const QString firstId = at(parts.first(), "smil:targetElement");
        bool paragraphs = false;
        for (const QDomElement &p : parts) {
            const QString id = at(p, "smil:targetElement");
            paragraphs |= !byId.contains(id) && paragraphOf.contains(id);
        }
        if (!paragraphs) {
            const auto shape = byId.constFind(firstId);
            *number = shape == byId.cend() ? 0 : shapeNumber(page, (*shape)->id);
            return *number > 0;
        }
        if (m_stories.isEmpty()) {
            walkItems(page.items, [&](const ItemPtr &it) {
                if (it->type() == ItemType::Text && !static_cast<const TextItem &>(*it).storyId.isEmpty()) m_stories.insert(static_cast<const TextItem &>(*it).storyId, it);
                else if (it->type() == ItemType::Shape && !static_cast<const ShapeItem &>(*it).storyId.isEmpty()) m_stories.insert(static_cast<const ShapeItem &>(*it).storyId, it);
            });
        }
        QSet<int> places;
        ItemPtr item;
        for (const QDomElement &p : parts) {
            const auto found = paragraphOf.constFind(at(p, "smil:targetElement"));
            const auto owner = found == paragraphOf.cend() ? m_stories.cend() : m_stories.constFind(found->first);
            if (owner == m_stories.cend() || (item && item != owner.value())) return false;
            item = owner.value();
            places.insert(found->second);
        }
        const int lowest = *std::min_element(places.cbegin(), places.cend()), highest = *std::max_element(places.cbegin(), places.cend());
        if (highest - lowest + 1 != places.size()) return false;
        *number = shapeNumber(page, item->id);
        *first = lowest;
        *last = highest;
        return *number > 0;
    }
    QHash<QString, ItemPtr> m_stories;

    // The effect is kept: in the sequence, or in the trigger being read (to their limits; what is past is left out and counted).
    void keep(const Anim &a)
    {
        if (!into) {
            seq.add(a);
            return;
        }
        if (into->effects.size() >= kMaxTriggerEffects || triggerEffects >= kMaxSlideTriggerEffects) {
            ++lost;
            return;
        }
        into->effects.push_back(a);
        ++triggerEffects;
    }

    // How an effect starts and goes on, from its own node.
    void timing(Anim &a, const QDomElement &e, const QString &nodeType)
    {
        a.start = nodeType == QLatin1String("with-previous") ? EffectStart::WithPrevious : nodeType == QLatin1String("after-previous") ? EffectStart::AfterPrevious : EffectStart::OnClick;
        double ms = 0;
        if (millisecondsOf(at(e, "smil:begin"), &ms)) a.delay = int(std::clamp(std::round(ms), 0.0, 3600000.0));
        a.rewind = at(e, "smil:fill") == QLatin1String("remove");
        double count = 1;
        if (parseNumber(at(e, "smil:repeatCount"), &count)) a.repeat = std::clamp(count, 1.0, 1000.0);
    }

    // What the effect does to its object when it is over: a part that hides it, which the file begins at a time (when the effect ends), or when the next click comes (no time).
    static void hidingOf(Anim &a, const QVector<QDomElement> &parts)
    {
        for (const QDomElement &p : parts) {
            if (tagOf(p) != QLatin1String("anim:set") || at(p, "smil:attributeName") != QLatin1String("visibility") || at(p, "smil:to") != QLatin1String("hidden")) continue;
            const QString begin = at(p, "smil:begin").trimmed();
            a.after = begin.isEmpty() || begin == QLatin1String("next") ? AfterEffect::HideOnNextClick : AfterEffect::Hide;
            return;
        }
    }

    // An effect that moves its object along a path: one of the standard paths, or a path of its own.
    void motion(const QDomElement &e, const QString &nodeType)
    {
        QVector<QDomElement> parts;
        extras = false;
        behaviors(e, 0, &parts);
        QDomElement move;
        int moves = 0, others = 0;
        for (const QDomElement &p : std::as_const(parts)) {
            const QString tag = tagOf(p);
            if (tag == QLatin1String("anim:animateMotion")) {
                if (moves++ == 0) move = p;
            } else if (!(tag == QLatin1String("anim:set") && at(p, "smil:attributeName") == QLatin1String("visibility") && at(p, "smil:to") == QLatin1String("hidden"))) {
                ++others;
            }
        }
        int number = 0, firstParagraph = -1, lastParagraph = -1;
        QPainterPath path;
        if (extras || moves != 1 || others || !aim(parts, &number, &firstParagraph, &lastParagraph) || firstParagraph >= 0 || !motionPathOf(at(move, "svg:path"), pathLeft, &path) || path.elementCount() < 2) {
            ++lost;
            return;
        }
        pathLeft -= path.elementCount();
        const KnownPath *known = knownPathLike(path);
        const EffectKind *kind = known ? known->kind : nullptr;
        if (!kind)
            for (const EffectKind &k : effectKinds())
                if (k.cls == EffectClass::MotionPath) {
                    kind = &k;
                    break;
                }
        if (!kind) {
            ++lost;
            return;
        }
        Anim a = makeAnim(*kind, number);
        if (known) a.variant = known->variant;
        timing(a, e, nodeType);
        hidingOf(a, parts);
        double ms = 0, from = 0;
        if (millisecondsOf(at(move, "smil:dur"), &ms)) {
            if (millisecondsOf(at(move, "smil:begin"), &from)) ms += std::max(0.0, from);
            a.duration = int(std::clamp(std::round(ms), 1.0, 3600000.0));
        }
        double smooth = 0;
        a.smoothStart = (parseNumber(at(move, "smil:accelerate"), &smooth) && smooth > 0) || (parseNumber(at(e, "smil:accelerate"), &smooth) && smooth > 0);
        a.smoothEnd = (parseNumber(at(move, "smil:decelerate"), &smooth) && smooth > 0) || (parseNumber(at(e, "smil:decelerate"), &smooth) && smooth > 0);
        if (!known) {
            a = withDrawnPath(a, motionPathText(path));
            if (a.shape <= 0 || a.cls != EffectClass::MotionPath) {
                ++lost;
                return;
            }
        }
        keep(a);
    }

    // The behaviors under an effect (its descendants that name a target), in order; bounded by the file's own node budget.
    void behaviors(const QDomElement &e, int depth, QVector<QDomElement> *out)
    {
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            if (++nodes > kMaxNodes) return;
            const QString tag = tagOf(c);
            // (an effect by word or by letter holds its parts inside the node that says so, and a sound has no target: neither has a match here)
            if (tag == QLatin1String("anim:iterate") || tag == QLatin1String("anim:audio")) extras = true;
            else if (!at(c, "smil:targetElement").isEmpty()) out->append(c);
            else if (depth < kMaxNodeDepth) behaviors(c, depth + 1, out);
        }
    }

    void effect(const QDomElement &e, const QString &nodeType)
    {
        const QString cls = at(e, "presentation:preset-class");
        if (cls == QLatin1String("motion-path")) {
            motion(e, nodeType);
            return;
        }
        const QString key = at(e, "presentation:preset-id") + QLatin1Char('|') + at(e, "presentation:preset-sub-type");
        const auto &table = effectsByName();
        const auto found = table.constFind(key);
        const bool standard = (cls == QLatin1String("entrance") || cls == QLatin1String("exit") || cls == QLatin1String("emphasis")) && !at(e, "presentation:preset-id").isEmpty();
        const KindWay *way = standard && found != table.cend() ? &found.value() : nullptr;
        if (!way || !way->kind || (cls == QLatin1String("entrance")) != (way->kind->cls == EffectClass::Entrance) || (cls == QLatin1String("exit")) != (way->kind->cls == EffectClass::Exit)) {
            ++lost;
            return;
        }
        QVector<QDomElement> parts;
        extras = false;
        behaviors(e, 0, &parts);
        int number = 0, firstParagraph = -1, lastParagraph = -1;
        if (extras || !aim(parts, &number, &firstParagraph, &lastParagraph)) {
            ++lost;
            return;
        }
        Anim a = makeAnim(*way->kind, number);
        a.variant = way->variant;
        a.firstParagraph = firstParagraph;
        a.lastParagraph = lastParagraph;
        timing(a, e, nodeType);
        if (way->kind->cls != EffectClass::Exit) hidingOf(a, parts);
        double ms = 0, longest = 0;
        for (const QDomElement &p : std::as_const(parts)) {
            const QString tag = tagOf(p);
            if (tag != QLatin1String("anim:set") && millisecondsOf(at(p, "smil:dur"), &ms)) {
                double from = 0;   // (a part that begins after the effect has: it ends that much later)
                if (millisecondsOf(at(p, "smil:begin"), &from)) ms += std::max(0.0, from);
                longest = std::max(longest, ms);
            }
            double v = 0;
            // The amounts: how far it turns, how large it grows, how clear it gets.
            if (way->kind->amount == EffectKind::Amount::Spin && tag == QLatin1String("anim:animateTransform") && at(p, "svg:type") == QLatin1String("rotate") && parseNumber(at(p, "smil:by"), &v) && v != 0) {
                a.amount = std::min(std::fabs(v), 100000.0);
                a.variant = v < 0 ? QStringLiteral("ccw") : QStringLiteral("cw");
            } else if (way->kind->amount == EffectKind::Amount::Size && tag == QLatin1String("anim:animateTransform") && at(p, "svg:type") == QLatin1String("scale")) {
                // (by x,y: how much larger, 0 for no change; the axis that changes says how much)
                double bx = 0, by = 0;
                const QStringList both = at(p, "smil:by").split(QLatin1Char(','));
                if (both.size() == 2 && parseNumber(both[0], &bx) && parseNumber(both[1], &by)) a.amount = std::clamp(std::round((1 + (std::fabs(bx) >= std::fabs(by) ? bx : by)) * 100), 0.0, 100000.0);
            } else if (way->kind->amount == EffectKind::Amount::Transparency && tag == QLatin1String("anim:animate") && at(p, "smil:attributeName") == QLatin1String("opacity") && (parseNumber(at(p, "smil:to"), &v) || parseNumber(at(p, "smil:values").section(QLatin1Char(';'), -1), &v))) {
                a.amount = std::clamp(std::round((1 - v) * 100), 0.0, 100.0);
            }
        }
        if (way->kind->duration > 0 && longest > 0) a.duration = int(std::clamp(std::round(longest), 1.0, 3600000.0));
        keep(a);
    }

    // The object an interactive sequence waits for a click on, by the id the file gives it ("id5.click"); empty when it names none, or more than one.
    static QString clickedId(const QDomElement &sequence)
    {
        auto from = [](const QString &begin) {
            const int dot = begin.indexOf(QLatin1String(".click"));
            return dot > 0 && !begin.contains(QLatin1Char(';')) ? begin.left(dot).trimmed() : QString();
        };
        QString id = from(at(sequence, "smil:begin"));
        for (QDomElement c = sequence.firstChildElement(); id.isEmpty() && !c.isNull(); c = c.nextSiblingElement()) id = from(at(c, "smil:begin"));
        return id;
    }

    // How many effects a sequence holds (at least one, for the click itself), for the count of what is left out; bounded by the file's own node budget.
    int effectsIn(const QDomElement &e, int depth)
    {
        int n = 0;
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            if (++nodes > kMaxNodes) break;
            const QString tag = tagOf(c), type = at(c, "presentation:node-type");
            if (tag == QLatin1String("anim:par") && (type == QLatin1String("on-click") || type == QLatin1String("with-previous") || type == QLatin1String("after-previous"))) ++n;
            else if ((tag == QLatin1String("anim:par") || tag == QLatin1String("anim:seq")) && depth < kMaxNodeDepth) n += effectsIn(c, depth + 1);
        }
        return n;
    }

    // The effects a click on an object starts, read as a group of the object's.
    void trigger(const QDomElement &sequence, int depth)
    {
        const auto shape = byId.constFind(clickedId(sequence));
        const int number = shape == byId.cend() ? 0 : shapeNumber(page, (*shape)->id);
        int found = -1;
        for (int i = 0; i < seq.triggers.size(); ++i)
            if (seq.triggers[i].shape == number) found = i;
        if (number <= 0 || (found < 0 && seq.triggers.size() >= kMaxTriggers)) {
            triggers += std::max(1, effectsIn(sequence, depth + 1));
            return;
        }
        TriggerSeq made;
        made.shape = number;
        into = &made;
        walk(sequence, depth + 1);
        into = nullptr;
        if (made.effects.isEmpty()) return;
        if (found < 0) seq.triggers.push_back(made);
        else
            for (const Anim &a : std::as_const(made.effects)) {
                if (seq.triggers[found].effects.size() >= kMaxTriggerEffects) ++lost;
                else seq.triggers[found].effects.push_back(a);
            }
    }

    void walk(const QDomElement &e, int depth)
    {
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            if (++nodes > kMaxNodes || full) {
                full = true;
                return;
            }
            const QString tag = tagOf(c), type = at(c, "presentation:node-type");
            if (tag == QLatin1String("anim:seq") && type == QLatin1String("interactive-sequence")) {
                if (into) triggers += std::max(1, effectsIn(c, depth + 1));   // (one inside another is not read)
                else trigger(c, depth);
                continue;
            }
            if (tag == QLatin1String("anim:par") && (type == QLatin1String("on-click") || type == QLatin1String("with-previous") || type == QLatin1String("after-previous"))) {
                if (seq.effects.size() + triggerEffects + lost >= kMaxEffects) {
                    full = true;
                    return;
                }
                effect(c, type);
            } else if ((tag == QLatin1String("anim:par") || tag == QLatin1String("anim:seq")) && depth < kMaxNodeDepth) {
                walk(c, depth + 1);
            }
        }
    }
};

QDateTime dateOf(const QString &text)
{
    QDateTime d = QDateTime::fromString(text.trimmed(), Qt::ISODate);
    if (d.isValid() && d.timeSpec() == Qt::LocalTime) d.setTimeZone(QTimeZone::utc());
    return d;
}

} // namespace

void Reader::readComments(const QDomElement &pageElement, Page &page)
{
    QVector<comments::Comment> list;
    int seen = 0;
    for (QDomElement e = pageElement.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const QString tag = tagOf(e);
        if (tag != QLatin1String("officeooo:annotation") && tag != QLatin1String("office:annotation")) continue;
        // (the threads and the replies of a thread are held to their limits once, by comments::limitComments, which counts what it cuts; here only the work is bounded)
        if (++seen > kMaxAnnotations) {
            if (!m_said.contains(QStringLiteral("comments-slide"))) note(QCoreApplication::translate("OdpImport", "Only the first %1 comments and replies of a slide are read.").arg(kMaxAnnotations));
            m_said.insert(QStringLiteral("comments-slide"));
            break;
        }
        if (m_commentsRead >= comments::kMaxComments + comments::kMaxTotalReplies) {
            if (!m_said.contains(QStringLiteral("comments-all"))) note(QCoreApplication::translate("OdpImport", "Only the first %1 comments and replies of the file are read.").arg(comments::kMaxComments + comments::kMaxTotalReplies));
            m_said.insert(QStringLiteral("comments-all"));
            break;
        }
        const Attrs a(e);
        QString text;
        for (const QDomElement &line : kids(e, "text:p")) {
            if (!text.isEmpty()) text += QLatin1Char('\n');
            text += line.text();
            if (text.size() > comments::kMaxCommentText) break;
        }
        const QString author = kid(e, "dc:creator").text().trimmed(), initials = kid(e, "meta:creator-initials").text().trimmed();
        const QDateTime date = dateOf(kid(e, "dc:date").text());
        const bool reply = a.get("jo:reply") == QLatin1String("true") && !list.isEmpty();
        if (reply) {
            list.last().replies.append(comments::CommentReply{QString(), author, initials, date, comments::commentText(text)});
            ++m_commentsRead;
            continue;
        }
        comments::Comment c;
        c.author = author;
        c.initials = initials;
        c.date = date;
        c.text = comments::commentText(text);
        double x = 0, y = 0;
        if (parseLength(a.get("svg:x"), &x) && parseLength(a.get("svg:y"), &y)) c.at = QPointF(x, y);
        list.append(c);
        ++m_commentsRead;
    }
    if (!list.isEmpty()) comments::setComments(page, list);
}

void Reader::readAnimations(const QDomElement &pageElement, Page &page, const QHash<QString, ItemPtr> &byId)
{
    const QDomElement root = kid(pageElement, "anim:par");
    if (root.isNull()) return;
    EffectReader reader{page, byId, m_paragraphOf, {}, 0, 0, 0, false};
    reader.walk(root, 0);
    if (!reader.seq.effects.isEmpty() || !reader.seq.triggers.isEmpty()) setAnimations(m_doc, page, reader.seq);
    m_effectsLost += reader.lost + reader.triggers;
    if (reader.full && !m_said.contains(QStringLiteral("effects-all"))) {
        m_said.insert(QStringLiteral("effects-all"));
        note(QCoreApplication::translate("OdpImport", "A slide has more animation than %1 keeps, so what is past that was left out.").arg(kMaxEffects));
    }
}

void Reader::readShow(const QDomElement &presentation)
{
    const QDomElement settings = kid(presentation, "presentation:settings");
    if (settings.isNull()) return;
    const Attrs a(settings);
    // The custom shows: each names its slides, by the names they have, in the order they play.
    QVector<CustomShow> shows;
    QHash<QString, int> showOfName;
    int entries = 0;
    bool said = false;
    for (const QDomElement &s : kids(settings, "presentation:show")) {
        if (shows.size() >= kMaxCustomShows || entries >= kMaxCustomShowEntries) {
            said = true;
            break;
        }
        const QStringList names = at(s, "presentation:pages").split(QLatin1Char(','));
        CustomShow show;
        show.id = shows.size();
        show.name = at(s, "presentation:name").left(kMaxCustomShowName);
        // (a slide's name may hold a comma: the longest run of pieces that names a slide is the name)
        for (int i = 0; i < names.size() && show.slides.size() < kMaxCustomShowSlides && entries < kMaxCustomShowEntries;) {
            int used = 0, page = -1;
            QString joined;
            for (int n = 1; n <= kMaxPageNames && i + n <= names.size(); ++n) {
                joined += (n > 1 ? QStringLiteral(",") : QString()) + names[i + n - 1];
                if (const auto it = m_pageByName.constFind(joined); it != m_pageByName.constEnd()) used = n, page = it.value();
            }
            if (used == 0) {
                ++i;
                continue;
            }
            show.slides << m_doc.pages[page]->id;
            ++entries;
            i += used;
        }
        if (show.slides.isEmpty()) continue;
        showOfName.insert(show.name, int(shows.size()));
        shows << show;
    }
    if (said) note(QCoreApplication::translate("OdpImport", "The file has more custom shows, or slides in them, than %1 keeps, so the rest were left out.").arg(kMaxCustomShows));
    if (!shows.isEmpty()) setCustomShows(m_doc, shows);
    // How it plays.
    ShowSettings s;
    const bool kiosk = a.get("presentation:transition-on-click") == QLatin1String("disabled");
    s.type = kiosk ? ShowSettings::Type::Kiosk : a.get("presentation:full-screen") == QLatin1String("false") ? ShowSettings::Type::Individual : ShowSettings::Type::Speaker;
    if (kiosk && a.get("presentation:full-screen") == QLatin1String("false")) s.kioskWindowed = true;
    s.loop = a.get("presentation:endless") == QLatin1String("true");
    s.animation = a.get("presentation:animations") != QLatin1String("disabled");
    s.useTimings = a.get("presentation:force-manual") != QLatin1String("true");
    double pause = 0;
    if (kiosk && parseDuration(a.get("presentation:pause"), &pause) && pause > 0) s.kioskRestart = qint64(std::min(pause, 86400.0) * 1000);
    // What this program adds to the settings (jo: names): a kiosk that does not loop or ignores timings, the colors, narration, and the scroll bar. A value that is not well formed is not taken.
    if (kiosk && a.get("jo:loop") == QLatin1String("false")) s.loop = false;
    if (kiosk && a.get("jo:use-timings") == QLatin1String("false")) s.useTimings = false;
    static const QRegularExpression hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    if (const QString c = a.get("jo:pen-color"); hex.match(c).hasMatch()) s.penColor = QColor(c);
    if (const QString c = a.get("jo:laser-color"); hex.match(c).hasMatch()) s.laserColor = QColor(c);
    if (a.get("jo:narration") == QLatin1String("true")) s.narration = true;
    if (a.get("jo:scrollbar") == QLatin1String("false")) s.scrollbar = false;
    // The settings of the format that the show has no feature for are kept as found and written back.
    QJsonObject kept;
    for (const char *name : kOdpShowKeptNames) {
        const QString v = a.get((QByteArray("presentation:") + name).constData());
        if (v == QLatin1String("true") || v == QLatin1String("false")) kept[QLatin1String(name)] = v == QLatin1String("true");
    }
    if (!kept.isEmpty()) m_doc.appData[QLatin1String(kOdpShowKeptKey)] = kept;
    if (const auto start = m_pageByName.constFind(a.get("presentation:start-page")); start != m_pageByName.constEnd()) {
        s.slides = ShowSettings::Slides::Range;
        s.from = start.value() + 1;
        s.to = int(m_doc.pages.size());
    } else if (const auto custom = showOfName.constFind(a.get("presentation:show")); custom != showOfName.constEnd()) {
        s.slides = ShowSettings::Slides::Custom;
        s.customShow = custom.value();
    }
    setShowSettings(m_doc, s);
}

} // namespace jp::deck::odp
