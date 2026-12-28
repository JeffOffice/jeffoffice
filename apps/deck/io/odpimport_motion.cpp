// How an open document presentation moves, read back (odpexport_motion.cpp writes it): the comments of a slide, the effects of its
// animation, the custom shows, and how the show plays.

#include "io/odpexport.h"
#include "io/odpimport_p.h"
#include "io/pptxshow.h"

#include "core/animation.h"
#include "core/animation_presets.h"
#include "core/comments.h"
#include "core/items.h"
#include "core/media.h"
#include "core/showsettings.h"
#include "office/xml.h"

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
constexpr int kMaxNodes = 50000, kMaxNodeDepth = 12, kMaxAnnotations = 4000, kMaxPageNames = 16;
// What an effect of a kind with no standard form may hold, and what the slide's such effects may come to together (real ones have a few parts, each with up to a few keyframes, and
// a few hundred bytes each), past which the effect is left out and counted.
constexpr int kMaxCustomParts = 64, kMaxKeyframes = 64, kMaxFormulaChars = 200;
constexpr qint64 kMaxCustomBytes = qint64(4) << 20;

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

    // A part of an effect: the node, the object it aims at (its own, or the one of the node that holds it by word or by letter), and how long after the effect begins the nodes around it begin.
    struct Part {
        QDomElement e;
        QString target;
        double offset = 0;
    };

    // What an effect aims at: an object, or a run of the paragraphs of its text (the file names a paragraph by its id). False for what has no match: an id that names
    // nothing, paragraphs of more than one object, or paragraphs with a gap between them.
    bool aim(const QVector<Part> &parts, int *number, int *first, int *last)
    {
        *first = *last = -1;
        if (parts.isEmpty()) return false;
        const QString firstId = parts.first().target;
        bool paragraphs = false;
        for (const Part &p : parts) paragraphs |= !byId.contains(p.target) && paragraphOf.contains(p.target);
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
        for (const Part &p : parts) {
            const auto found = paragraphOf.constFind(p.target);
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
            iterationsChanged += iterateChanged;
            return;
        }
        if (into->effects.size() >= kMaxTriggerEffects || triggerEffects >= kMaxSlideTriggerEffects) {
            ++lost;
            return;
        }
        into->effects.push_back(a);
        ++triggerEffects;
        iterationsChanged += iterateChanged;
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
    static void hidingOf(Anim &a, const QVector<Part> &parts)
    {
        for (const Part &part : parts) {
            const QDomElement &p = part.e;
            if (tagOf(p) != QLatin1String("anim:set") || at(p, "smil:attributeName") != QLatin1String("visibility") || at(p, "smil:to") != QLatin1String("hidden")) continue;
            const QString begin = at(p, "smil:begin").trimmed();
            a.after = begin.isEmpty() || begin == QLatin1String("next") ? AfterEffect::HideOnNextClick : AfterEffect::Hide;
            return;
        }
    }

    // An effect that moves its object along a path: one of the standard paths, or a path of its own.
    void motion(const QDomElement &e, const QString &nodeType)
    {
        QVector<Part> parts;
        extras = false;
        resetExtras();
        behaviors(e, 0, &parts, 0, QString());
        QDomElement move;
        int moves = 0, others = 0;
        for (const Part &part : std::as_const(parts)) {
            const QDomElement &p = part.e;
            const QString tag = tagOf(p);
            if (tag == QLatin1String("anim:animateMotion")) {
                if (moves++ == 0) move = p;
            } else if (!(tag == QLatin1String("anim:set") && at(p, "smil:attributeName") == QLatin1String("visibility") && at(p, "smil:to") == QLatin1String("hidden"))) {
                ++others;
            }
        }
        int number = 0, firstParagraph = -1, lastParagraph = -1;
        QPainterPath path;
        if (extras || iterating || sounded() || moves != 1 || others || !aim(parts, &number, &firstParagraph, &lastParagraph) || firstParagraph >= 0 || !motionPathOf(at(move, "svg:path"), pathLeft, &path) || path.elementCount() < 2) {
            // (a path with more parts than one move, a paragraph as its target, or a sound: kept as it is written, as a custom effect)
            if (!custom(e, nodeType, QStringLiteral("motion-path"), parts)) ++lost;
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

    // What the parts of the effect being read held besides targets: text by word or by letter (the kind, and the time between pieces as the file gives it), a sound
    // (the file it names, or the stopping of those before it), and a part that has no match here.
    int iterating = 0;
    double iterateMs = -1, iteratePercent = -1;
    QString soundHref, soundName;
    bool stopSound = false, soundBad = false, iterateChanged = false;
    int iterationsChanged = 0;   // effects kept with a time between words or letters that is not the file's
    int soundsLeftOut = 0;   // effects kept with no sound, for the sound could not be read
    void resetExtras()
    {
        iterating = 0;
        iterateMs = iteratePercent = -1;
        soundHref.clear();
        soundName.clear();
        stopSound = soundBad = iterateChanged = false;
    }
    bool sounded() const { return stopSound || !soundHref.isEmpty() || soundBad; }
    // (the sound of an effect being read, saved as the file it names, in the package: its id among the media, or empty with `unread` said when it can't be)
    std::function<QString(const QString &href, bool *unread)> keepSound;

    // The behaviors under an effect (its descendants that name a target, or are inside a node that does), in order; bounded by the file's own node budget.
    void behaviors(const QDomElement &e, int depth, QVector<Part> *out, double offset, const QString &inherited)
    {
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            if (++nodes > kMaxNodes) {
                extras = true;   // (the rest of the effect is not read: the effect is left out and counted, not kept with fewer parts)
                return;
            }
            const QString tag = tagOf(c);
            double begin = 0;
            if (tag == QLatin1String("anim:iterate")) {
                const QString type = at(c, "anim:iterate-type");
                double ms = 0, pct = 0;
                if (iterating || (type != QLatin1String("by-word") && type != QLatin1String("by-letter")) || !inherited.isEmpty()) {
                    extras = true;   // (one inside another, or by paragraph: no match here)
                } else {
                    iterating = type == QLatin1String("by-word") ? 1 : 2;
                    const bool timed = millisecondsOf(at(c, "anim:iterate-interval"), &ms);
                    if (timed) iterateMs = std::clamp(ms, 0.0, kMaxIterateMs);
                    if (parseNumber(at(c, "jo:iterate-percent"), &pct) && pct >= 0 && pct <= 100) iteratePercent = pct;
                    // (a time the file gives that is past the limit or is no time is changed here: said when the effect is kept)
                    if (iteratePercent < 0 && ((timed && iterateMs != ms) || (!timed && !at(c, "anim:iterate-interval").trimmed().isEmpty()))) iterateChanged = true;
                    if (depth < kMaxNodeDepth) {
                        const QString target = at(c, "smil:targetElement");
                        if (target.isEmpty()) extras = true;
                        else behaviors(c, depth + 1, out, offset + (millisecondsOf(at(c, "smil:begin"), &begin) ? std::max(0.0, begin) : 0.0), target);
                    } else {
                        extras = true;   // (nested deeper than is read: the effect is left out and counted, not kept with fewer parts)
                    }
                }
            } else if (tag == QLatin1String("anim:audio")) {
                if (!soundHref.isEmpty() || stopSound || soundBad || (millisecondsOf(at(c, "smil:begin"), &begin) && begin > 0.5) || at(c, "xlink:href").trimmed().isEmpty()) {
                    soundBad = true;   // (more than one sound, or one that begins later than its effect: none is kept)
                    soundHref.clear();
                    stopSound = false;
                } else soundHref = at(c, "xlink:href").trimmed(), soundName = at(c, "jo:name");
            } else if (tag == QLatin1String("anim:command") && at(c, "anim:command") == QLatin1String("stop-audio") && at(c, "smil:targetElement").isEmpty()) {
                if (stopSound || !soundHref.isEmpty() || soundBad) {
                    soundBad = true;
                    soundHref.clear();
                    stopSound = false;
                } else {
                    stopSound = true;
                }
            } else if (!at(c, "smil:targetElement").isEmpty()) {
                out->append({c, at(c, "smil:targetElement"), offset});
            } else if (!inherited.isEmpty() && tag.startsWith(QLatin1String("anim:")) && tag != QLatin1String("anim:par") && tag != QLatin1String("anim:seq")) {
                out->append({c, inherited, offset});
            } else if (depth < kMaxNodeDepth) {
                behaviors(c, depth + 1, out, offset + (millisecondsOf(at(c, "smil:begin"), &begin) ? std::max(0.0, begin) : 0.0), inherited);
            } else {
                extras = true;
            }
        }
    }

    // ---- an effect of a kind with no standard form: its parts as the timing the program keeps (a custom effect)

    static QString quoted(const QString &v) { return v.toHtmlEscaped().replace(QLatin1Char('"'), QStringLiteral("&quot;")); }

    // A formula as the timing writes it: the names of a shape's place and size in the timing's own names; false for what is not a plain formula.
    static bool formulaOf(const QString &text, QString *out)
    {
        out->clear();
        if (text.size() > kMaxFormulaChars) return false;
        qsizetype i = 0;
        while (i < text.size()) {
            const QChar c = text[i];
            if (c.isLetter() || c == QLatin1Char('_')) {
                qsizetype j = i;
                while (j < text.size() && (text[j].isLetterOrNumber() || text[j] == QLatin1Char('_'))) ++j;
                const QString word = text.mid(i, j - i);
                static const QHash<QString, QString> names = {{QStringLiteral("x"), QStringLiteral("#ppt_x")}, {QStringLiteral("y"), QStringLiteral("#ppt_y")}, {QStringLiteral("width"), QStringLiteral("#ppt_w")}, {QStringLiteral("height"), QStringLiteral("#ppt_h")}};
                const auto found = names.constFind(word);
                if (found == names.cend()) return false;
                *out += found.value();
                i = j;
            } else if (c.isDigit() || c == QLatin1Char('.') || c == QLatin1Char('+') || c == QLatin1Char('-') || c == QLatin1Char('*') || c == QLatin1Char('/') || c == QLatin1Char('(') || c == QLatin1Char(')') || c == QLatin1Char(' ')) {
                *out += c;
                ++i;
            } else {
                return false;
            }
        }
        return !out->trimmed().isEmpty();
    }

    // One part as a behavior of the timing, its numbers counted up from `id`; empty for a part with no match here.
    QString behaviorXml(const Part &part, const QString &target, int *id)
    {
        const QDomElement &p = part.e;
        const QString tag = tagOf(p);
        double begin = 0, dur = -1, v = 0;
        millisecondsOf(at(p, "smil:begin"), &begin);
        if (!millisecondsOf(at(p, "smil:dur"), &dur)) dur = -1;
        const qint64 delay = qint64(std::clamp(std::round(part.offset + std::max(0.0, begin)), 0.0, 3600000.0));
        const double length = dur < 0 ? -1 : std::clamp(std::round(dur), 0.0, 3600000.0);
        QString cTn = QStringLiteral("<p:cTn id=\"%1\"").arg((*id)++);
        if (length >= 0) cTn += QStringLiteral(" dur=\"%1\"").arg(qint64(length));
        const QString fill = at(p, "smil:fill");
        if (fill == QLatin1String("hold") || fill == QLatin1String("freeze")) cTn += QStringLiteral(" fill=\"hold\"");
        double accel = 0, decel = 0;
        if (parseNumber(at(p, "smil:accelerate"), &accel) && accel > 0) cTn += QStringLiteral(" accel=\"%1\"").arg(qint64(std::clamp(accel, 0.0, 1.0) * 100000));
        if (parseNumber(at(p, "smil:decelerate"), &decel) && decel > 0) cTn += QStringLiteral(" decel=\"%1\"").arg(qint64(std::clamp(decel, 0.0, 1.0) * 100000));
        if (at(p, "smil:autoReverse") == QLatin1String("true")) cTn += QStringLiteral(" autoRev=\"1\"");
        cTn += QStringLiteral("><p:stCondLst><p:cond delay=\"%1\"/></p:stCondLst></p:cTn>").arg(delay);
        auto bhvr = [&](const QString &attribute, bool sum) {
            return QStringLiteral("<p:cBhvr%1>%2%3%4</p:cBhvr>").arg(sum ? QStringLiteral(" additive=\"sum\"") : QString(), cTn, target, attribute.isEmpty() ? QString() : QStringLiteral("<p:attrNameLst><p:attrName>%1</p:attrName></p:attrNameLst>").arg(attribute));
        };
        static const QHash<QString, QString> attributes = {{QStringLiteral("x"), QStringLiteral("ppt_x")}, {QStringLiteral("y"), QStringLiteral("ppt_y")}, {QStringLiteral("width"), QStringLiteral("ppt_w")},
                                                          {QStringLiteral("height"), QStringLiteral("ppt_h")}, {QStringLiteral("rotate"), QStringLiteral("style.rotation")}, {QStringLiteral("opacity"), QStringLiteral("style.opacity")},
                                                          {QStringLiteral("visibility"), QStringLiteral("style.visibility")}};
        const QString name = at(p, "smil:attributeName");
        if (tag == QLatin1String("anim:set")) {
            const QString to = at(p, "smil:to");
            if (name != QLatin1String("visibility") || (to != QLatin1String("visible") && to != QLatin1String("hidden"))) return QString();
            return QStringLiteral("<p:set>%1<p:to><p:strVal val=\"%2\"/></p:to></p:set>").arg(bhvr(QStringLiteral("style.visibility"), false), to);
        }
        if (tag == QLatin1String("anim:transitionFilter")) {
            const QString filter = odpFilterOf(at(p, "smil:type"), at(p, "smil:subtype"), at(p, "smil:direction") == QLatin1String("reverse"));
            if (filter.isEmpty()) return QString();
            return QStringLiteral("<p:animEffect transition=\"%1\" filter=\"%2\">%3</p:animEffect>").arg(at(p, "smil:mode") == QLatin1String("out") ? QStringLiteral("out") : QStringLiteral("in"), quoted(filter), bhvr(QString(), false));
        }
        if (tag == QLatin1String("anim:animate")) {
            const auto attribute = attributes.constFind(name);
            if (attribute == attributes.cend()) return QString();
            QString attrs = at(p, "smil:calcMode") == QLatin1String("discrete") ? QStringLiteral(" calcmode=\"discrete\"") : QStringLiteral(" calcmode=\"lin\"");
            attrs += name == QLatin1String("visibility") ? QStringLiteral(" valueType=\"str\"") : QStringLiteral(" valueType=\"num\"");
            QString keys;
            const QString values = at(p, "smil:values");
            if (!values.isEmpty()) {
                const QStringList list = values.split(QLatin1Char(';')), times = at(p, "smil:keyTimes").split(QLatin1Char(';'), Qt::SkipEmptyParts);
                if (list.size() > kMaxKeyframes || (!times.isEmpty() && times.size() != list.size()) || (times.isEmpty() && list.size() < 2)) return QString();
                for (int i = 0; i < list.size(); ++i) {
                    double at01 = list.size() > 1 ? double(i) / (list.size() - 1) : 0;
                    if (!times.isEmpty() && (!parseNumber(times[i], &at01) || at01 < 0 || at01 > 1)) return QString();
                    QString value;
                    if (name == QLatin1String("visibility")) value = list[i].trimmed();
                    else if (!formulaOf(list[i].trimmed(), &value)) return QString();
                    if (name == QLatin1String("visibility") && value != QLatin1String("visible") && value != QLatin1String("hidden")) return QString();
                    bool number = false;
                    value.toDouble(&number);
                    keys += QStringLiteral("<p:tav tm=\"%1\"><p:val><p:%2 val=\"%3\"/></p:val></p:tav>").arg(qint64(std::round(at01 * 100000))).arg(number ? QStringLiteral("fltVal") : QStringLiteral("strVal"), quoted(value));
                }
                keys = QStringLiteral("<p:tavLst>%1</p:tavLst>").arg(keys);
            } else {
                for (const char *which : {"from", "to", "by"}) {
                    const QString text = at(p, (QByteArray("smil:") + which).constData());
                    if (text.isEmpty()) continue;
                    QString formula = text;
                    if (name != QLatin1String("visibility") && !formulaOf(text, &formula)) return QString();
                    attrs += QStringLiteral(" %1=\"%2\"").arg(QLatin1String(which), quoted(formula));
                }
                if (!attrs.contains(QLatin1String(" to=")) && !attrs.contains(QLatin1String(" by="))) return QString();
            }
            return QStringLiteral("<p:anim%1>%2%3</p:anim>").arg(attrs, bhvr(attribute.value(), at(p, "smil:additive") == QLatin1String("sum")), keys);
        }
        if (tag == QLatin1String("anim:animateMotion")) {
            QPainterPath path;
            if (!motionPathOf(at(p, "svg:path"), pathLeft, &path) || path.elementCount() < 2) return QString();
            pathLeft -= path.elementCount();
            return QStringLiteral("<p:animMotion origin=\"layout\" path=\"%1\" pathEditMode=\"relative\">%2</p:animMotion>").arg(quoted(motionPathText(path)), bhvr(QString(), false));
        }
        if (tag == QLatin1String("anim:animateTransform")) {
            const QString type = at(p, "svg:type");
            if (name != QLatin1String("transform")) return QString();
            if (type == QLatin1String("rotate")) {
                QString attrs;
                for (const char *which : {"from", "to", "by"}) {
                    const QString text = at(p, (QByteArray("smil:") + which).constData());
                    if (text.isEmpty()) continue;
                    if (!parseNumber(text, &v)) return QString();
                    attrs += QStringLiteral(" %1=\"%2\"").arg(QLatin1String(which)).arg(qint64(std::round(std::clamp(v, -1e5, 1e5) * 60000)));
                }
                if (!attrs.contains(QLatin1String(" to=")) && !attrs.contains(QLatin1String(" by="))) return QString();
                return QStringLiteral("<p:animRot%1>%2</p:animRot>").arg(attrs, bhvr(QString(), false));
            }
            if (type == QLatin1String("scale")) {
                QString kids;
                auto pair = [&](const char *which, bool factor, const char *tagName) {
                    const QString text = at(p, (QByteArray("smil:") + which).constData());
                    if (text.isEmpty()) return true;
                    const QStringList both = text.split(QLatin1Char(','));
                    double x = 0, y = 0;
                    if (both.size() != 2 || !parseNumber(both[0], &x) || !parseNumber(both[1], &y)) return false;
                    if (factor) x += 1, y += 1;
                    kids += QStringLiteral("<p:%1 x=\"%2\" y=\"%3\"/>").arg(QLatin1String(tagName)).arg(qint64(std::round(std::clamp(x, -1e3, 1e3) * 100000))).arg(qint64(std::round(std::clamp(y, -1e3, 1e3) * 100000)));
                    return true;
                };
                const bool by = !at(p, "smil:by").isEmpty();
                if (!pair("from", false, "from") || !pair("to", false, "to") || !pair("by", true, "to") || (by && !at(p, "smil:to").isEmpty()) || (!by && at(p, "smil:to").isEmpty())) return QString();
                return QStringLiteral("<p:animScale>%1%2</p:animScale>").arg(bhvr(QString(), false), kids);
            }
        }
        return QString();
    }

    // The effect as a custom row (its timing kept as written by the program), or false for one with a part that has no match, or that is too large.
    bool custom(const QDomElement &e, const QString &nodeType, const QString &cls, QVector<Part> &parts)
    {
        if (extras || parts.isEmpty()) return false;
        // The parts of the first target are the effect's; each other target (a paragraph of the run) has the same number of them.
        const QString first = parts.first().target;
        QVector<Part> mine;
        QHash<QString, int> counts;
        for (const Part &p : std::as_const(parts)) {
            ++counts[p.target];
            if (p.target == first) mine.append(p);
        }
        for (auto it = counts.cbegin(); it != counts.cend(); ++it)
            if (it.value() != mine.size()) return false;
        if (mine.size() > kMaxCustomParts) return false;
        int number = 0, firstParagraph = -1, lastParagraph = -1;
        if (!aim(parts, &number, &firstParagraph, &lastParagraph)) return false;
        const QString target = firstParagraph < 0 ? QStringLiteral("<p:tgtEl><p:spTgt spid=\"%1\"/></p:tgtEl>").arg(number)
                                                  : QStringLiteral("<p:tgtEl><p:spTgt spid=\"%1\"><p:txEl><p:pRg st=\"%2\" end=\"%3\"/></p:txEl></p:spTgt></p:tgtEl>").arg(number).arg(firstParagraph).arg(lastParagraph);
        int id = 2;
        QString body, hide;
        double length = 0;
        int sets = 0;
        for (const Part &p : std::as_const(mine)) {
            // (a part that hides its object with no time of its own is the hiding at the next click)
            const QString begin = at(p.e, "smil:begin").trimmed();
            if (tagOf(p.e) == QLatin1String("anim:set") && at(p.e, "smil:attributeName") == QLatin1String("visibility") && at(p.e, "smil:to") == QLatin1String("hidden") && (begin.isEmpty() || begin == QLatin1String("next"))) {
                hide = QStringLiteral("<p:set><p:cBhvr override=\"childStyle\"><p:cTn dur=\"1\" fill=\"hold\" display=\"0\" masterRel=\"nextClick\" afterEffect=\"1\"/>%1<p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val=\"hidden\"/></p:to></p:set>").arg(target);
                continue;
            }
            const QString xml = behaviorXml(p, target, &id);
            if (xml.isEmpty()) return false;
            body += xml;
            double from = 0, dur = 0;
            millisecondsOf(at(p.e, "smil:begin"), &from);
            if (millisecondsOf(at(p.e, "smil:dur"), &dur)) length = std::max(length, p.offset + std::max(0.0, from) + dur);
            ++sets;
        }
        if (!sets) return false;
        Anim a = makeCustom(cls, nodeType);
        a.shape = number;
        a.firstParagraph = firstParagraph;
        a.lastParagraph = lastParagraph;
        timing(a, e, nodeType);
        a.duration = int(std::clamp(std::round(length), 0.0, 3600000.0));
        // The effect's own node: what it repeats, whether it takes its work with it, how it speeds up and slows down, its text by word or letter, and its sound.
        QString attrs = QStringLiteral(" presetID=\"0\" presetClass=\"%1\" presetSubtype=\"0\"")
                            .arg(cls == QLatin1String("entrance") ? QStringLiteral("entr") : cls == QLatin1String("exit") ? QStringLiteral("exit") : cls == QLatin1String("motion-path") ? QStringLiteral("path") : QStringLiteral("emph"));
        if (a.repeat > 1) attrs += QStringLiteral(" repeatCount=\"%1\"").arg(qint64(std::round(a.repeat * 1000)));
        double smooth = 0;
        if (parseNumber(at(e, "smil:accelerate"), &smooth) && smooth > 0) attrs += QStringLiteral(" accel=\"%1\"").arg(qint64(std::clamp(smooth, 0.0, 1.0) * 100000));
        if (parseNumber(at(e, "smil:decelerate"), &smooth) && smooth > 0) attrs += QStringLiteral(" decel=\"%1\"").arg(qint64(std::clamp(smooth, 0.0, 1.0) * 100000));
        attrs += a.rewind ? QStringLiteral(" fill=\"remove\"") : QStringLiteral(" fill=\"hold\"");
        attrs += QStringLiteral(" nodeType=\"clickEffect\"");
        QString iterate;
        if (iterating) {
            const QString kind = iterating == 1 ? QStringLiteral("wd") : QStringLiteral("lt");
            if (iteratePercent >= 0) iterate = QStringLiteral("<p:iterate type=\"%1\"><p:tmPct val=\"%2\"/></p:iterate>").arg(kind).arg(qint64(std::round(iteratePercent * 1000)));
            else iterate = QStringLiteral("<p:iterate type=\"%1\"><p:tmAbs val=\"%2\"/></p:iterate>").arg(kind).arg(qint64(std::round(std::max(0.0, iterateMs))));
        }
        if (soundBad) ++soundsLeftOut;
        QString sub = hide;
        const QString begins = QStringLiteral("<p:stCondLst><p:cond evt=\"begin\" delay=\"0\"><p:tn val=\"1\"/></p:cond></p:stCondLst>");
        if (stopSound) {
            sub = QStringLiteral("<p:cmd type=\"evt\" cmd=\"onstopaudio\"><p:cBhvr><p:cTn display=\"0\" masterRel=\"sameClick\">%1</p:cTn><p:tgtEl><p:sldTgt/></p:tgtEl></p:cBhvr></p:cmd>").arg(begins) + sub;
        } else if (!soundHref.isEmpty()) {
            bool unread = false;
            const QString media = keepSound ? keepSound(soundHref, &unread) : QString();
            if (media.isEmpty()) ++soundsLeftOut;
            else
                sub = QStringLiteral("<p:audio><p:cMediaNode><p:cTn display=\"0\" masterRel=\"sameClick\">%1<p:endCondLst><p:cond evt=\"onStopAudio\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:endCondLst></p:cTn>"
                                     "<p:tgtEl><p:sndTgt r:embed=\"media:%2\" name=\"%3\"/></p:tgtEl></p:cMediaNode></p:audio>")
                          .arg(begins, quoted(media), quoted(soundName.isEmpty() ? soundBase(soundHref) : soundName)) + sub;
        }
        if (!sub.isEmpty()) sub = QStringLiteral("<p:subTnLst>%1</p:subTnLst>").arg(sub);
        a.xml = QStringLiteral("<p:par xmlns:p=\"%1\" xmlns:a=\"%2\" xmlns:r=\"%3\"><p:cTn id=\"1\"%4><p:stCondLst><p:cond delay=\"%5\"/></p:stCondLst>%6<p:childTnLst>%7</p:childTnLst>%8</p:cTn></p:par>")
                    .arg(office::ns::P, office::ns::A, office::ns::R, attrs).arg(a.delay).arg(iterate, body, sub);
        if (customBytes + a.xml.size() > kMaxCustomBytes) {
            bigger = true;
            return false;
        }
        if (customBytes + a.xml.size() > deckLeft) {
            deckBigger = true;
            return false;
        }
        customBytes += a.xml.size();
        keep(a);
        return true;
    }
    qint64 customBytes = 0;
    bool bigger = false;   // a slide's custom effects went past kMaxCustomBytes
    qint64 deckLeft = 0;     // what the whole file's custom effects may still come to (as this slide begins)
    bool deckBigger = false; // the whole file's custom effects went past kMaxDeckCustomEffectBytes

    static QString soundBase(const QString &href) { return href.mid(href.lastIndexOf(QLatin1Char('/')) + 1); }

    static Anim makeCustom(const QString &cls, const QString &)
    {
        Anim a;
        a.cls = cls == QLatin1String("entrance") ? EffectClass::Entrance : cls == QLatin1String("exit") ? EffectClass::Exit : cls == QLatin1String("motion-path") ? EffectClass::MotionPath : EffectClass::Emphasis;
        return a;
    }

    // The effect's sound, as the standard effect has it; false (with the effect still kept, and the sound said to be left out) when the file can't be read.
    void soundOf(Anim &a)
    {
        if (stopSound) {
            a.sound = SoundKind::StopPrevious;
        } else if (!soundHref.isEmpty()) {
            bool unread = false;
            const QString media = keepSound ? keepSound(soundHref, &unread) : QString();
            if (media.isEmpty()) {
                ++soundsLeftOut;
                return;
            }
            a.sound = SoundKind::File;
            a.soundMedia = media;
            a.soundName = soundName.isEmpty() ? soundBase(soundHref) : soundName;
        }
    }

    void effect(const QDomElement &e, const QString &nodeType)
    {
        const QString cls = at(e, "presentation:preset-class");
        if (cls == QLatin1String("motion-path")) {
            motion(e, nodeType);
            return;
        }
        const bool kindOfClass = cls == QLatin1String("entrance") || cls == QLatin1String("exit") || cls == QLatin1String("emphasis");
        const QString key = at(e, "presentation:preset-id") + QLatin1Char('|') + at(e, "presentation:preset-sub-type");
        const auto &table = effectsByName();
        const auto found = table.constFind(key);
        const bool standard = kindOfClass && !at(e, "presentation:preset-id").isEmpty();
        const KindWay *way = standard && found != table.cend() ? &found.value() : nullptr;
        if (way && (!way->kind || (cls == QLatin1String("entrance")) != (way->kind->cls == EffectClass::Entrance) || (cls == QLatin1String("exit")) != (way->kind->cls == EffectClass::Exit))) way = nullptr;
        QVector<Part> parts;
        extras = false;
        resetExtras();
        behaviors(e, 0, &parts, 0, QString());
        if (kindOfClass && !way) {
            if (!custom(e, nodeType, cls, parts)) ++lost;
            return;
        }
        int number = 0, firstParagraph = -1, lastParagraph = -1;
        if (!way || extras || !aim(parts, &number, &firstParagraph, &lastParagraph)) {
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
        for (const Part &part : std::as_const(parts)) {
            const QDomElement &p = part.e;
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
        if (iterating) {
            // The time between pieces is a share of the effect's length here (a whole number of percent); the file's own share, or its time over the length.
            const double one = longest > 0 ? longest : 1;
            double percent = iteratePercent;
            if (percent < 0 && iterateMs >= 0) percent = iterateMs / one * 100;
            if (percent < 0) percent = 10;
            const double whole = std::round(percent);
            if (percent > 100 || (iteratePercent >= 0 ? std::fabs(whole - percent) > 0.01 : iterateMs >= 0 && std::fabs(whole / 100 * one - iterateMs) > 1)) {
                // (a time that a share cannot be: kept as a custom effect that says the time)
                if (!custom(e, nodeType, cls, parts)) ++lost;
                return;
            }
            a.textBuild = iterating == 1 ? TextBuild::ByWord : TextBuild::ByLetter;
            a.textDelay = int(std::clamp(whole, 0.0, 100.0));
        }
        if (soundBad) ++soundsLeftOut;
        soundOf(a);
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
                if (seq.effects.size() + triggerEffects + lost >= odpLimits().effects) {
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

QString Reader::keepEffectSound(const QString &href, bool *unread)
{
    *unread = true;
    QString path = href.trimmed();
    static const QString prefix = QStringLiteral("vnd.sun.star.Package:");
    if (path.startsWith(prefix, Qt::CaseInsensitive)) path.remove(0, prefix.size());
    if (path.startsWith(QLatin1String("./"))) path.remove(0, 2);
    // (refused: an absolute path, a place with a scheme or a drive, a part that goes up, a fragment; a plain name that has dots or a colon inside the package is fine)
    static const QRegularExpression scheme(QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*:"));
    if (path.isEmpty() || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('#')) || path.contains(QLatin1Char('\\')) || scheme.match(path).hasMatch() || path.split(QLatin1Char('/')).contains(QLatin1String("..")))
        return QString();
    const QString part = QStringLiteral("/") + path;
    if (!m_pkg.hasPart(part)) return QString();
    const QString key = part.toLower();
    if (const auto known = m_effectSoundIds.constFind(key); known != m_effectSoundIds.cend()) {
        *unread = false;
        return known.value();
    }
    if (m_unusableSounds.contains(key)) return QString();   // (a part found unusable is not unpacked again for each shape that names it)
    // (the size is looked at before the file is inflated)
    const qint64 size = m_pkg.partSize(part);
    if (size <= 0 || size > deck::kMaxEffectSoundBytes || m_effectSoundBytes + size > deck::gMostSoundBytes.load()) {
        m_unusableSounds.insert(key);
        return QString();
    }
    const QByteArray bytes = m_pkg.part(part);
    ++deck::gSoundPartsUnpacked;
    if (bytes.isEmpty() || !deck::looksLikeSoundFile(bytes)) {
        m_unusableSounds.insert(key);
        return QString();
    }
    const qsizetype dot = path.lastIndexOf(QLatin1Char('.'));
    const QString extension = dot > path.lastIndexOf(QLatin1Char('/')) ? deck::mediaExtensionFor(path.mid(dot + 1)) : QString();
    const QString id = m_doc.addMedia(bytes, m_pkg.contentType(part), extension);
    if (id.isEmpty()) {
        m_unusableSounds.insert(key);
        return QString();
    }
    m_effectSoundBytes += bytes.size();
    m_effectSoundIds.insert(key, id);
    *unread = false;
    return id;
}

// A sound is read before its effect is known to fit: when the effect is then left out, its file goes too, unless a slide's timing or a movie names it still (equal bytes are one copy).
void Reader::dropUnusedEffectSounds()
{
    QSet<QString> unused;
    for (auto it = m_effectSoundIds.cbegin(); it != m_effectSoundIds.cend(); ++it) unused.insert(it.value());
    if (unused.isEmpty()) return;
    for (const auto &page : m_doc.pages)
        for (const QString &id : deck::timingSoundIds(page->props.value(QStringLiteral("timingXml")).toString())) unused.remove(id);
    auto scan = [&](const ItemList &items) {
        walkItems(items, [&](const ItemPtr &it) {
            unused.remove(it->clickSoundMedia);
            if (it->type() != ItemType::Picture) return;
            const auto &pic = static_cast<const PictureItem &>(*it);
            unused.remove(pic.mediaId);
            for (const PictureItem::Caption &c : pic.mediaCaptions) unused.remove(c.mediaId);
        });
    };
    for (const auto &page : m_doc.pages) scan(page->items);
    for (const auto &master : m_doc.masters) scan(master->items);
    for (const QString &id : std::as_const(unused)) m_doc.media.remove(id);
}

void Reader::readAnimations(const QDomElement &pageElement, Page &page, const QHash<QString, ItemPtr> &byId)
{
    const QDomElement root = kid(pageElement, "anim:par");
    if (root.isNull()) return;
    EffectReader reader{page, byId, m_paragraphOf, {}, 0, 0, 0, false};
    reader.deckLeft = std::max<qint64>(0, deck::kMaxDeckCustomEffectBytes - m_customEffectBytes);
    reader.keepSound = [this](const QString &href, bool *unread) { return keepEffectSound(href, unread); };
    reader.walk(root, 0);
    m_effectSoundsLeftOut += reader.soundsLeftOut;
    m_customEffectBytes += reader.customBytes;
    if (reader.deckBigger && !m_said.contains(QStringLiteral("effects-deck-big"))) {
        m_said.insert(QStringLiteral("effects-deck-big"));
        note(QCoreApplication::translate("OdpImport", "The animation effects with no standard form come to more than %1 MB in this file, so the ones past that were left out.").arg(deck::kMaxDeckCustomEffectBytes >> 20));
    }
    if (reader.bigger && !m_said.contains(QStringLiteral("effects-big"))) {
        m_said.insert(QStringLiteral("effects-big"));
        note(QCoreApplication::translate("OdpImport", "A slide has more effects with no standard form than fit in %1 MB, so the ones past that were left out.").arg(kMaxCustomBytes >> 20));
    }
    if (reader.iterationsChanged && !m_said.contains(QStringLiteral("effects-iterate"))) {
        m_said.insert(QStringLiteral("effects-iterate"));
        note(QCoreApplication::translate("OdpImport", "The time between the words or letters of some animation effects could not be kept as the file gives it, so it was changed."));
    }
    if (!reader.seq.effects.isEmpty() || !reader.seq.triggers.isEmpty()) setAnimations(m_doc, page, reader.seq);
    m_effectsLost += reader.lost + reader.triggers;
    if (reader.full && !m_said.contains(QStringLiteral("effects-all"))) {
        m_said.insert(QStringLiteral("effects-all"));
        note(QCoreApplication::translate("OdpImport", "A slide has more animation than %1 keeps, so what is past that was left out.").arg(odpLimits().effects));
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
