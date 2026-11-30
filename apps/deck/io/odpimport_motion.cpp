// How an open document presentation moves, read back (odpexport_motion.cpp writes it): the comments of a slide, the effects of its
// animation, the custom shows, and how the show plays.

#include "io/odpexport.h"
#include "io/odpimport_p.h"
#include "io/pptxshow.h"

#include "core/animation.h"
#include "core/comments.h"
#include "core/items.h"
#include "core/showsettings.h"

#include <QCoreApplication>
#include <QDateTime>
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

struct EffectReader {
    Page &page;
    const QHash<QString, ItemPtr> &byId;
    AnimSequence seq;
    int lost = 0, triggers = 0, nodes = 0;
    bool full = false;

    // The behaviors under an effect (its descendants that name a target), in order; bounded by the file's own node budget.
    void behaviors(const QDomElement &e, int depth, QVector<QDomElement> *out)
    {
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            if (++nodes > kMaxNodes) return;
            if (!at(c, "smil:targetElement").isEmpty()) out->append(c);
            else if (depth < kMaxNodeDepth) behaviors(c, depth + 1, out);
        }
    }

    void effect(const QDomElement &e, const QString &nodeType)
    {
        const QString cls = at(e, "presentation:preset-class");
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
        behaviors(e, 0, &parts);
        const auto shape = parts.isEmpty() ? byId.cend() : byId.constFind(at(parts.first(), "smil:targetElement"));
        if (shape == byId.cend()) {
            ++lost;
            return;
        }
        const int number = shapeNumber(page, (*shape)->id);
        if (number <= 0) {
            ++lost;
            return;
        }
        Anim a = makeAnim(*way->kind, number);
        a.variant = way->variant;
        a.start = nodeType == QLatin1String("with-previous") ? EffectStart::WithPrevious : nodeType == QLatin1String("after-previous") ? EffectStart::AfterPrevious : EffectStart::OnClick;
        double ms = 0;
        if (millisecondsOf(at(e, "smil:begin"), &ms)) a.delay = int(std::clamp(std::round(ms), 0.0, 3600000.0));
        a.rewind = at(e, "smil:fill") == QLatin1String("remove");
        double count = 1;
        if (parseNumber(at(e, "smil:repeatCount"), &count)) a.repeat = std::clamp(count, 1.0, 1000.0);
        double longest = 0;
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
        seq.add(a);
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
                ++triggers;
                continue;
            }
            if (tag == QLatin1String("anim:par") && (type == QLatin1String("on-click") || type == QLatin1String("with-previous") || type == QLatin1String("after-previous"))) {
                if (seq.effects.size() + lost >= kMaxEffects) {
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
    EffectReader reader{page, byId, {}, 0, 0, 0, false};
    reader.walk(root, 0);
    if (!reader.seq.effects.isEmpty()) setAnimations(m_doc, page, reader.seq);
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
    s.loop = a.get("presentation:endless") == QLatin1String("true");
    s.animation = a.get("presentation:animations") != QLatin1String("disabled");
    s.useTimings = a.get("presentation:force-manual") != QLatin1String("true");
    double pause = 0;
    if (kiosk && parseDuration(a.get("presentation:pause"), &pause) && pause > 0) s.kioskRestart = qint64(std::min(pause, 86400.0) * 1000);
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
