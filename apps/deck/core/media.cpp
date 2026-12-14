#include "core/media.h"
#include "core/items.h"

#include "core/animation.h"
#include "office/package.h"

#include <QBuffer>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <cstring>
#include <vector>

namespace jp::deck {

namespace {

// ---- the timing as a small tree ----
//
// The slide's timing is kept as the file wrote it. Changing what it says of
// one picture reads it into this tree (names and attributes as written, in
// their order, so what isn't touched is written back as it was), changes the
// tree, and writes it again.

constexpr int kMaxTreeNodes = 200000, kMaxTreeDepth = 128;

struct Node {
    QString name;                                 // with its prefix, as written
    std::vector<std::pair<QString, QString>> attrs;
    std::vector<Node> kids;                       // elements
    QString text;                                 // of an element that has no element inside it

    QString local() const { return name.mid(name.indexOf(QLatin1Char(':')) + 1); }
    QString attr(const char *key) const
    {
        for (const auto &a : attrs)
            if (a.first == QLatin1String(key)) return a.second;
        return QString();
    }
    void set(const char *key, const QString &value)
    {
        for (auto &a : attrs)
            if (a.first == QLatin1String(key)) {
                a.second = value;
                return;
            }
        attrs.emplace_back(QLatin1String(key), value);
    }
    const Node *find(const char *localName) const
    {
        for (const Node &k : kids)
            if (k.local() == QLatin1String(localName)) return &k;
        return nullptr;
    }
    Node *find(const char *localName)
    {
        for (Node &k : kids)
            if (k.local() == QLatin1String(localName)) return &k;
        return nullptr;
    }
};

bool readTree(const QString &xml, Node *out)
{
    QXmlStreamReader r(xml);
    std::vector<Node> open;
    int count = 0;
    while (!r.atEnd()) {
        switch (r.readNext()) {
        case QXmlStreamReader::StartElement: {
            if (++count > kMaxTreeNodes || int(open.size()) >= kMaxTreeDepth) return false;
            Node n;
            n.name = r.qualifiedName().toString();
            for (const QXmlStreamNamespaceDeclaration &d : r.namespaceDeclarations())
                n.attrs.emplace_back(d.prefix().isEmpty() ? QStringLiteral("xmlns") : QStringLiteral("xmlns:") + d.prefix().toString(), d.namespaceUri().toString());
            for (const QXmlStreamAttribute &a : r.attributes()) n.attrs.emplace_back(a.qualifiedName().toString(), a.value().toString());
            open.push_back(std::move(n));
            break;
        }
        case QXmlStreamReader::EndElement: {
            Node n = std::move(open.back());
            open.pop_back();
            if (!n.kids.empty()) n.text.clear();
            if (open.empty()) {
                *out = std::move(n);
                return !r.hasError();
            }
            open.back().kids.push_back(std::move(n));
            break;
        }
        case QXmlStreamReader::Characters:
            if (!open.empty() && open.back().kids.empty()) open.back().text += r.text().toString();
            break;
        default:
            break;
        }
    }
    return false;
}

void writeTree(QXmlStreamWriter &w, const Node &n)
{
    w.writeStartElement(n.name);
    for (const auto &a : n.attrs) w.writeAttribute(a.first, a.second);
    if (n.kids.empty() && !n.text.isEmpty()) w.writeCharacters(n.text);
    for (const Node &k : n.kids) writeTree(w, k);
    w.writeEndElement();
}

QString treeXml(const Node &root)
{
    QString out;
    QXmlStreamWriter w(&out);
    writeTree(w, root);
    return out;
}

using Attrs = std::initializer_list<std::pair<const char *, QString>>;

Node el(const char *name, Attrs attrs = {}, std::vector<Node> kids = {})
{
    Node n;
    n.name = QLatin1String(name);
    for (const auto &a : attrs) n.attrs.emplace_back(QLatin1String(a.first), a.second);
    n.kids = std::move(kids);
    return n;
}

// ---- reading what the timing says of the media ----

// The shape number a node's target names (the first p:spTgt under it), 0 for none.
int targetOf(const Node &n, int depth = 0)
{
    if (n.local() == QLatin1String("spTgt")) return n.attr("spid").toInt();
    if (depth > kMaxTreeDepth) return 0;
    for (const Node &k : n.kids)
        if (const int s = targetOf(k, depth + 1)) return s;
    return 0;
}

struct MediaNode {
    bool video = false;
    int volume = 50000;
    bool mute = false;
    int across = 1;
    bool showWhenStopped = true;
    bool fullScreen = false;
    bool loop = false;
    bool rewind = false;
};

// The p:video and p:audio nodes under the timing's root, by the shape they play.
void collectMediaNodes(const Node &n, QHash<int, MediaNode> &out, int depth = 0)
{
    const QString local = n.local();
    if (local == QLatin1String("video") || local == QLatin1String("audio")) {
        const Node *media = n.find("cMediaNode");
        const int shape = media ? targetOf(*media) : 0;
        if (shape > 0 && !out.contains(shape)) {
            MediaNode m;
            m.video = local == QLatin1String("video");
            const QString full = n.attr("fullScrn");
            m.fullScreen = m.video && (full == QLatin1String("1") || full == QLatin1String("true"));
            auto number = [&](const char *key, int fallback) {
                bool ok = false;
                const qint64 v = media->attr(key).toLongLong(&ok);
                return ok ? int(std::clamp<qint64>(v, 0, 1000000000)) : fallback;
            };
            m.volume = std::min(number("vol", 50000), 100000);
            const QString mute = media->attr("mute");
            m.mute = mute == QLatin1String("1") || mute == QLatin1String("true");
            m.across = std::max(1, number("numSld", 1));
            const QString show = media->attr("showWhenStopped");
            m.showWhenStopped = !(show == QLatin1String("0") || show == QLatin1String("false"));
            if (const Node *cTn = media->find("cTn")) {
                m.loop = cTn->attr("repeatCount") == QLatin1String("indefinite");
                m.rewind = cTn->attr("fill") == QLatin1String("remove");
            }
            out.insert(shape, m);
        }
        return;
    }
    if (depth > kMaxTreeDepth) return;
    for (const Node &k : n.kids) collectMediaNodes(k, out, depth + 1);
}

QHash<int, MediaNode> mediaNodesOf(const QString &timingXml)
{
    QHash<int, MediaNode> out;
    Node root;
    if (!timingXml.isEmpty() && readTree(timingXml, &root)) collectMediaNodes(root, out);
    return out;
}

// How the timing starts each picture: in the click sequence (or automatically,
// when its call goes with or after another, or its step begins by itself), or
// by a click on a shape.
struct Starts {
    QHash<int, MediaStart> byShape;
    QHash<int, int> length;   // ms the call to the media says it lasts, where it says
};

Starts startsOf(const Timeline &tl)
{
    Starts s;
    for (const Step &step : tl.steps)
        for (const Effect &e : step.effects) {
            if (e.cls != EffectClass::Media) continue;
            for (const Behavior &b : e.behaviors)
                if (b.kind == Behavior::Kind::Command && b.target.shape > 0 && !s.byShape.contains(b.target.shape)) {
                    s.byShape.insert(b.target.shape, step.automatic || e.start != EffectStart::OnClick ? MediaStart::Automatically : MediaStart::ClickSequence);
                    if (b.timing.duration > 1 && b.timing.duration < 86400000) s.length.insert(b.target.shape, int(b.timing.duration));
                }
        }
    for (const Trigger &t : tl.triggers)
        for (const Effect &e : t.effects)
            if (e.cls == EffectClass::Media)
                for (const Behavior &b : e.behaviors)
                    if (b.kind == Behavior::Kind::Command && b.target.shape > 0 && !s.byShape.contains(b.target.shape)) {
                        s.byShape.insert(b.target.shape, MediaStart::WhenClickedOn);
                        if (b.timing.duration > 1 && b.timing.duration < 86400000) s.length.insert(b.target.shape, int(b.timing.duration));
                    }
    return s;
}

MediaPlay playOf(const PictureItem &pic, const QHash<int, MediaNode> &nodes, const Starts &starts)
{
    MediaPlay p;
    p.shape = pic.sourceId;
    p.video = pic.mediaKind == QLatin1String("video");
    p.trimStart = std::max(0, pic.mediaTrimStart);
    p.trimEnd = std::max(0, pic.mediaTrimEnd);
    p.fadeIn = std::max(0, pic.mediaFadeIn);
    p.fadeOut = std::max(0, pic.mediaFadeOut);
    if (pic.sourceId > 0) {
        const auto node = nodes.constFind(pic.sourceId);
        if (node != nodes.constEnd()) {
            p.volume = node->volume;
            p.mute = node->mute;
            p.loop = node->loop;
            p.rewind = node->rewind;
            p.fullScreen = node->fullScreen;
            p.hideWhenStopped = !node->showWhenStopped;
            p.acrossSlides = node->across;
        }
        p.start = starts.byShape.value(pic.sourceId, MediaStart::ClickSequence);
        p.lengthHint = starts.length.value(pic.sourceId, 0);
    }
    return p;
}

// ---- writing ----

// Where the timing's nodes are: its root's list of children, and the main sequence in it.
struct TimingTree {
    Node root;                        // p:timing
    Node *list = nullptr;             // the childTnLst of the root time node
    Node *mainSeq = nullptr;          // the p:seq of the main sequence, if any
    int nextId = 2;

    bool locate()
    {
        Node *tnLst = root.find("tnLst");
        Node *par = tnLst ? tnLst->find("par") : nullptr;
        Node *cTn = par ? par->find("cTn") : nullptr;
        list = cTn ? cTn->find("childTnLst") : nullptr;
        mainSeq = nullptr;
        if (!list) return false;
        for (Node &k : list->kids)
            if (k.local() == QLatin1String("seq"))
                if (const Node *c = k.find("cTn"); c && c->attr("nodeType") == QLatin1String("mainSeq")) {
                    mainSeq = &k;
                    break;
                }
        return true;
    }
    int takeId() { return nextId++; }
    void scanIds(const Node &n, int depth = 0)
    {
        if (n.local() == QLatin1String("cTn")) nextId = std::max(nextId, n.attr("id").toInt() + 1);
        if (depth > kMaxTreeDepth) return;
        for (const Node &k : n.kids) scanIds(k, depth + 1);
    }
};

Node skeleton()
{
    return el("p:timing", {{"xmlns:p", QStringLiteral("http://schemas.openxmlformats.org/presentationml/2006/main")}},
              {el("p:tnLst", {}, {el("p:par", {}, {el("p:cTn", {{"id", QStringLiteral("1")}, {"dur", QStringLiteral("indefinite")}, {"restart", QStringLiteral("never")},
                                                                {"nodeType", QStringLiteral("tmRoot")}},
                                                   {el("p:childTnLst")})})})});
}

Node mainSequence(int id)
{
    auto cond = [](const char *evt) {
        return el("p:cond", {{"evt", QLatin1String(evt)}, {"delay", QStringLiteral("0")}}, {el("p:tgtEl", {}, {el("p:sldTgt")})});
    };
    return el("p:seq", {{"concurrent", QStringLiteral("1")}, {"nextAc", QStringLiteral("seek")}},
              {el("p:cTn", {{"id", QString::number(id)}, {"dur", QStringLiteral("indefinite")}, {"nodeType", QStringLiteral("mainSeq")}}, {el("p:childTnLst")}),
               el("p:prevCondLst", {}, {cond("onPrev")}), el("p:nextCondLst", {}, {cond("onNext")})});
}

bool isMediaCall(const Node &par)
{
    const Node *cTn = par.local() == QLatin1String("par") ? par.find("cTn") : nullptr;
    return cTn && cTn->attr("presetClass") == QLatin1String("mediacall");
}

// Takes out of an effect of media calls the calls aimed at `shape`; whether any went.
bool removeCmds(Node &effect, int shape)
{
    bool removed = false;
    Node *cTn = effect.find("cTn");
    Node *list = cTn ? cTn->find("childTnLst") : nullptr;
    if (!list) return false;
    for (size_t i = 0; i < list->kids.size();) {
        if (list->kids[i].local() == QLatin1String("cmd") && targetOf(list->kids[i]) == shape) {
            list->kids.erase(list->kids.begin() + i);
            removed = true;
        } else {
            ++i;
        }
    }
    return removed;
}

bool effectIsEmpty(const Node &effect)
{
    const Node *cTn = effect.find("cTn");
    const Node *list = cTn ? cTn->find("childTnLst") : nullptr;
    return !list || list->kids.empty();
}

bool containerIsEmpty(const Node &par)
{
    const Node *cTn = par.find("cTn");
    const Node *list = cTn ? cTn->find("childTnLst") : nullptr;
    return !list || list->kids.empty();
}

// Takes the calls to `shape` out of the nodes under `n`, and what held only them with them; whether any went.
bool stripCalls(Node &n, int shape, int depth = 0)
{
    if (depth > kMaxTreeDepth) return false;
    bool changed = false;
    for (size_t i = 0; i < n.kids.size();) {
        Node &k = n.kids[i];
        bool gone = false;
        if (isMediaCall(k)) {
            if (removeCmds(k, shape)) {
                changed = true;
                gone = effectIsEmpty(k);
            }
        } else if (stripCalls(k, shape, depth + 1)) {
            changed = true;
            gone = k.local() == QLatin1String("par") && containerIsEmpty(k);
        }
        if (gone) n.kids.erase(n.kids.begin() + i);
        else ++i;
    }
    return changed;
}

// Takes out everything the timing does for the shape's media.
void removeMedia(TimingTree &t, int shape)
{
    if (!t.list) return;
    for (size_t i = 0; i < t.list->kids.size();) {
        Node &k = t.list->kids[i];
        const QString local = k.local();
        bool gone = false;
        if ((local == QLatin1String("video") || local == QLatin1String("audio")) && targetOf(k) == shape) {
            gone = true;
        } else if (local == QLatin1String("seq")) {
            Node *cTn = k.find("cTn");
            if (stripCalls(k, shape) && cTn && cTn->attr("nodeType") == QLatin1String("interactiveSeq")) {
                const Node *inner = cTn->find("childTnLst");
                gone = !inner || inner->kids.empty();
            }
        }
        if (gone) t.list->kids.erase(t.list->kids.begin() + i);
        else ++i;
    }
}

Node target(int shape) { return el("p:tgtEl", {}, {el("p:spTgt", {{"spid", QString::number(shape)}})}); }

// An effect that calls `command` on the shape's media.
Node mediaCall(TimingTree &t, int shape, const QString &command, int preset, const char *nodeType, qint64 ms, int *effectId = nullptr)
{
    const int id = t.takeId(), cmdId = t.takeId();
    if (effectId) *effectId = id;
    return el("p:par", {},
              {el("p:cTn", {{"id", QString::number(id)}, {"presetID", QString::number(preset)}, {"presetClass", QStringLiteral("mediacall")}, {"presetSubtype", QStringLiteral("0")},
                            {"fill", QStringLiteral("hold")}, {"nodeType", QLatin1String(nodeType)}},
                    {el("p:stCondLst", {}, {el("p:cond", {{"delay", QStringLiteral("0")}})}),
                     el("p:childTnLst", {},
                        {el("p:cmd", {{"type", QStringLiteral("call")}, {"cmd", command}},
                            {el("p:cBhvr", {}, {el("p:cTn", {{"id", QString::number(cmdId)}, {"dur", QString::number(std::max<qint64>(1, ms))}, {"fill", QStringLiteral("hold")}}), target(shape)})})})})});
}

// A group at a moment of a step, holding an effect.
Node group(int id, const QString &delay, Node effect)
{
    return el("p:par", {}, {el("p:cTn", {{"id", QString::number(id)}, {"fill", QStringLiteral("hold")}},
                                {el("p:stCondLst", {}, {el("p:cond", {{"delay", delay}})}), el("p:childTnLst", {}, {std::move(effect)})})});
}

// A click on the shape does what the effect says.
Node trigger(TimingTree &t, int shape, const QString &command, int preset, qint64 ms)
{
    const int id = t.takeId(), outer = t.takeId(), inner = t.takeId();
    Node effect = group(outer, QStringLiteral("0"), group(inner, QStringLiteral("0"), mediaCall(t, shape, command, preset, "clickEffect", ms)));
    return el("p:seq", {{"concurrent", QStringLiteral("1")}, {"nextAc", QStringLiteral("seek")}},
              {el("p:cTn", {{"id", QString::number(id)}, {"restart", QStringLiteral("whenNotActive")}, {"fill", QStringLiteral("hold")}, {"evtFilter", QStringLiteral("cancelBubble")},
                            {"nodeType", QStringLiteral("interactiveSeq")}},
                    {el("p:stCondLst", {}, {el("p:cond", {{"evt", QStringLiteral("onClick")}, {"delay", QStringLiteral("0")}}, {target(shape)})}),
                     el("p:endSync", {{"evt", QStringLiteral("end")}, {"delay", QStringLiteral("0")}}, {el("p:rtn", {{"val", QStringLiteral("all")}})}),
                     el("p:childTnLst", {}, {std::move(effect)})}),
               el("p:nextCondLst", {}, {el("p:cond", {{"evt", QStringLiteral("onClick")}, {"delay", QStringLiteral("0")}}, {target(shape)})})});
}

// The p:video or p:audio that says how the media plays. (The presentation program's says nothing of the call that starts it.)
Node mediaNode(TimingTree &t, const MediaPlay &p)
{
    const int id = t.takeId();
    Node cTn = el("p:cTn", {{"id", QString::number(id)}});
    if (p.loop) cTn.attrs.emplace_back(QStringLiteral("repeatCount"), QStringLiteral("indefinite"));
    cTn.attrs.emplace_back(QStringLiteral("fill"), p.rewind ? QStringLiteral("remove") : QStringLiteral("hold"));
    cTn.attrs.emplace_back(QStringLiteral("display"), QStringLiteral("0"));
    cTn.kids.push_back(el("p:stCondLst", {}, {el("p:cond", {{"delay", QStringLiteral("indefinite")}})}));
    if (!p.video)
        cTn.kids.push_back(el("p:endCondLst", {}, {el("p:cond", {{"evt", QStringLiteral("onStopAudio")}, {"delay", QStringLiteral("0")}}, {el("p:tgtEl", {}, {el("p:sldTgt")})})}));
    Node media = el("p:cMediaNode", {{"vol", QString::number(p.volume)}});
    if (p.mute) media.set("mute", QStringLiteral("1"));
    if (p.acrossSlides > 1) media.set("numSld", QString::number(p.acrossSlides));
    if (p.hideWhenStopped) media.set("showWhenStopped", QStringLiteral("0"));
    media.kids.push_back(std::move(cTn));
    media.kids.push_back(target(p.shape));
    Node out = el(p.video ? "p:video" : "p:audio");
    if (p.video && p.fullScreen) out.set("fullScrn", QStringLiteral("1"));
    out.kids.push_back(std::move(media));
    return out;
}

// Puts what the timing does to play the media as `p` says into the tree.
void addMedia(TimingTree &t, const MediaPlay &p, qint64 lengthMs)
{
    if (!t.list) return;
    // How long the call lasts: what the file's length leaves after what is cut off each end, else what the settings it comes from say, else nothing known.
    const qint64 ms = lengthMs > 0 ? std::max<qint64>(1, lengthMs - p.trimStart - p.trimEnd) : std::max<qint64>(1, p.lengthHint);
    const QString start = QStringLiteral("playFrom(0.0)");
    if (p.start != MediaStart::WhenClickedOn) {
        if (!t.mainSeq) {
            t.list->kids.insert(t.list->kids.begin(), mainSequence(t.takeId()));
            t.mainSeq = &t.list->kids.front();
        }
        Node *steps = t.mainSeq->find("cTn")->find("childTnLst");
        const bool first = steps->kids.empty();
        if (p.start == MediaStart::Automatically && !first) {
            // After the last step's effects, in that step.
            Node &last = steps->kids.back();
            Node *inner = last.find("cTn") ? last.find("cTn")->find("childTnLst") : nullptr;
            if (inner) {
                const Timeline tl = readTimeline(treeXml(t.root));
                const double end = tl.steps.isEmpty() ? 0 : tl.steps.last().duration();
                const int groupId = t.takeId();
                inner->kids.push_back(group(groupId, QString::number(qint64(end + 0.5)), mediaCall(t, p.shape, start, 1, "afterEffect", ms)));
            }
        } else {
            const int stepId = t.takeId(), groupId = t.takeId();
            Node stCond = el("p:stCondLst", {}, {el("p:cond", {{"delay", QStringLiteral("indefinite")}})});
            if (p.start == MediaStart::Automatically)
                stCond.kids.push_back(el("p:cond", {{"evt", QStringLiteral("onBegin")}, {"delay", QStringLiteral("0")}}, {el("p:tn", {{"val", t.mainSeq->find("cTn")->attr("id")}})}));
            Node call = group(groupId, QStringLiteral("0"), mediaCall(t, p.shape, start, 1, p.start == MediaStart::Automatically ? "afterEffect" : "clickEffect", ms));
            steps->kids.push_back(el("p:par", {}, {el("p:cTn", {{"id", QString::number(stepId)}, {"fill", QStringLiteral("hold")}}, {std::move(stCond), el("p:childTnLst", {}, {std::move(call)})})}));
        }
    }
    // A movie or sound that waits for a click has its sequence first, and its node after it, as the program writes them; the others have their node
    // before the sequences a click starts, and a movie's click on it pauses it or plays it again.
    if (p.start == MediaStart::WhenClickedOn) {
        t.list->kids.push_back(trigger(t, p.shape, p.video ? QStringLiteral("togglePause") : start, p.video ? 2 : 1, p.video ? 1 : ms));
        t.list->kids.push_back(mediaNode(t, p));
        return;
    }
    Node node = mediaNode(t, p);
    size_t at = t.list->kids.size();
    for (size_t i = 0; i < t.list->kids.size(); ++i) {
        const Node &k = t.list->kids[i];
        const Node *cTn = k.local() == QLatin1String("seq") ? k.find("cTn") : nullptr;
        if (cTn && cTn->attr("nodeType") == QLatin1String("interactiveSeq")) {
            at = i;
            break;
        }
    }
    t.list->kids.insert(t.list->kids.begin() + at, std::move(node));
    if (p.video) t.list->kids.push_back(trigger(t, p.shape, QStringLiteral("togglePause"), 2, 1));
}

// Takes out a main sequence with no steps: the presentation program writes none, and refuses a file that has one.
void dropEmptyMainSequence(TimingTree &t)
{
    if (!t.list) return;
    for (size_t i = 0; i < t.list->kids.size(); ++i) {
        const Node &k = t.list->kids[i];
        const Node *cTn = k.local() == QLatin1String("seq") ? k.find("cTn") : nullptr;
        if (!cTn || cTn->attr("nodeType") != QLatin1String("mainSeq")) continue;
        const Node *inner = cTn->find("childTnLst");
        if (!inner || inner->kids.empty()) {
            t.list->kids.erase(t.list->kids.begin() + i);
            t.mainSeq = nullptr;
        }
        return;
    }
}

// Whether anything is left in the timing worth keeping.
bool timingIsEmpty(const TimingTree &t)
{
    if (!t.list) return true;
    for (const Node &k : t.list->kids) {
        if (k.local() != QLatin1String("seq")) return false;
        const Node *cTn = k.find("cTn");
        if (!cTn || cTn->attr("nodeType") != QLatin1String("mainSeq")) return false;
        const Node *inner = cTn->find("childTnLst");
        if (inner && !inner->kids.empty()) return false;
    }
    // Builds and extensions the file had stay with it.
    for (const Node &k : t.root.kids)
        if (k.local() != QLatin1String("tnLst")) return false;
    return true;
}

int highestShapeNumber(const Page &slide)
{
    int highest = 1;
    walkItems(slide.items, [&](const ItemPtr &it) { highest = std::max(highest, it->sourceId); });
    // The frames the reader kept as they were, and the charts' frames, keep the numbers they had.
    static const QRegularExpression numbers(QStringLiteral("<\\w+:cNvPr\\b[^>]*?\\bid=\"(\\d+)\""));
    auto scan = [&](const QJsonValue &v, const char *key) {
        const QString xml = v.toObject().value(QLatin1String(key)).toString();
        for (auto it = numbers.globalMatch(xml); it.hasNext();) highest = std::max<qint64>(highest, std::min<qint64>(it.next().captured(1).toLongLong(), 2000000000));
    };
    for (const QJsonValue &v : slide.props.value(QStringLiteral("unread")).toArray()) scan(v, "xml");
    for (const QJsonValue &v : slide.props.value(QStringLiteral("charts")).toArray()) scan(v, "frameXml");
    return highest;
}

} // namespace

bool MediaPlay::operator==(const MediaPlay &o) const
{
    return shape == o.shape && video == o.video && start == o.start && volume == o.volume && mute == o.mute && loop == o.loop && rewind == o.rewind && fullScreen == o.fullScreen &&
           hideWhenStopped == o.hideWhenStopped && acrossSlides == o.acrossSlides && trimStart == o.trimStart && trimEnd == o.trimEnd && fadeIn == o.fadeIn && fadeOut == o.fadeOut;
}

qint64 knownFileLength(const MediaPlay &play) { return play.lengthHint > 0 ? qint64(play.trimStart) + play.trimEnd + play.lengthHint : 0; }

QVector<const PictureItem *> mediaPicturesOf(const Page &slide)
{
    QVector<const PictureItem *> out;
    walkItems(slide.items, [&](const ItemPtr &it) {
        if (it->type() != ItemType::Picture) return;
        const auto *pic = static_cast<const PictureItem *>(it.get());
        if ((pic->mediaKind == QLatin1String("video") || pic->mediaKind == QLatin1String("audio")) && (!pic->mediaId.isEmpty() || !pic->mediaLink.isEmpty())) out.push_back(pic);
    });
    return out;
}

MediaPlay mediaPlayOf(const Page &slide, const PictureItem &pic)
{
    const QString timing = slide.props.value(QStringLiteral("timingXml")).toString();
    if (pic.sourceId <= 0 || timing.isEmpty()) return playOf(pic, {}, {});
    return playOf(pic, mediaNodesOf(timing), startsOf(readTimeline(timing)));
}

void setMediaPlay(Page &slide, PictureItem &pic, const MediaPlay &play, qint64 lengthMs)
{
    if (pic.mediaKind != QLatin1String("video") && pic.mediaKind != QLatin1String("audio")) return;
    if (pic.sourceId < 2) pic.sourceId = std::min(highestShapeNumber(slide) + 1, 2000000000);
    pic.mediaTrimStart = std::clamp(play.trimStart, 0, 86400000);
    pic.mediaTrimEnd = std::clamp(play.trimEnd, 0, 86400000);
    pic.mediaFadeIn = std::clamp(play.fadeIn, 0, 86400000);
    pic.mediaFadeOut = std::clamp(play.fadeOut, 0, 86400000);
    MediaPlay p = play;
    p.shape = pic.sourceId;
    p.video = pic.mediaKind == QLatin1String("video");
    p.volume = std::clamp(p.volume, 0, 100000);
    p.acrossSlides = std::max(1, p.acrossSlides);   // (the file's own count stays, whatever it is)
    TimingTree t;
    const QString was = slide.props.value(QStringLiteral("timingXml")).toString();
    if (was.isEmpty() || !readTree(was, &t.root) || t.root.local() != QLatin1String("timing")) t.root = skeleton();
    if (!t.locate()) t.root = skeleton(), t.locate();
    t.scanIds(t.root);
    removeMedia(t, p.shape);
    t.locate();   // (taking nodes out moved the main sequence)
    addMedia(t, p, lengthMs);
    dropEmptyMainSequence(t);
    if (timingIsEmpty(t)) slide.props.remove(QStringLiteral("timingXml"));
    else slide.props[QStringLiteral("timingXml")] = treeXml(t.root);
}

void clearMediaPlay(Page &slide, int shape)
{
    const QString was = slide.props.value(QStringLiteral("timingXml")).toString();
    TimingTree t;
    if (shape <= 0 || was.isEmpty() || !readTree(was, &t.root) || t.root.local() != QLatin1String("timing") || !t.locate()) return;
    removeMedia(t, shape);
    dropEmptyMainSequence(t);
    if (timingIsEmpty(t)) slide.props.remove(QStringLiteral("timingXml"));
    else slide.props[QStringLiteral("timingXml")] = treeXml(t.root);
}

// Every shape the timing plays or calls media of.
void collectMediaShapes(const Node &n, QSet<int> &out, int depth = 0)
{
    const QString local = n.local();
    if (local == QLatin1String("video") || local == QLatin1String("audio") || local == QLatin1String("cmd")) {
        if (const int shape = targetOf(n); shape > 0) out.insert(shape);
        return;
    }
    if (depth > kMaxTreeDepth) return;
    for (const Node &k : n.kids) collectMediaShapes(k, out, depth + 1);
}

namespace {

// ---- what the timing names of shapes the file doesn't get ----

bool namesMissingShape(const Node &n, const QSet<qint64> &shapes, int depth = 0)
{
    if (const QString spid = n.attr("spid"); !spid.isEmpty() && !shapes.contains(spid.toLongLong())) return true;
    if (depth > kMaxTreeDepth) return false;
    for (const Node &k : n.kids)
        if (namesMissingShape(k, shapes, depth + 1)) return true;
    return false;
}

bool isEffectNode(const Node &n)
{
    const Node *cTn = n.local() == QLatin1String("par") ? n.find("cTn") : nullptr;
    const QString type = cTn ? cTn->attr("nodeType") : QString();
    return type == QLatin1String("clickEffect") || type == QLatin1String("withEffect") || type == QLatin1String("afterEffect");
}

bool isInteractiveSequence(const Node &n)
{
    const Node *cTn = n.local() == QLatin1String("seq") ? n.find("cTn") : nullptr;
    return cTn && cTn->attr("nodeType") == QLatin1String("interactiveSeq");
}

bool holdsEffect(const Node &n, int depth = 0)
{
    if (isEffectNode(n)) return true;
    if (depth > kMaxTreeDepth) return false;
    for (const Node &k : n.kids)
        if (holdsEffect(k, depth + 1)) return true;
    return false;
}

// The shape a click waits for (the same one the animation reader takes), 0 for none.
int triggerObjectOf(const Node &seq)
{
    const Node *cTn = seq.find("cTn");
    const Node *conds = cTn ? cTn->find("stCondLst") : nullptr;
    int shape = 0;
    if (conds)
        for (const Node &cond : conds->kids)
            if (const Node *tgt = cond.find("tgtEl"))
                if (const Node *sp = tgt->find("spTgt")) shape = sp->attr("spid").toInt();
    return shape;
}

// Takes out of the nodes under `n` what names a shape that is not among `shapes`: an effect, a whole sequence that waits for a click on such a shape (or has no
// effect left), a movie's or sound's node; what held only those goes with them. What names one elsewhere stays, and the caller sees it is still there.
bool dropMissingShapes(Node &n, const QSet<qint64> &shapes, int &removed, int depth = 0)
{
    if (depth > kMaxTreeDepth) return false;
    bool changed = false;
    for (size_t i = 0; i < n.kids.size();) {
        Node &k = n.kids[i];
        const QString local = k.local();
        bool gone = false;
        if (isEffectNode(k)) {
            gone = namesMissingShape(k, shapes);
        } else if (isInteractiveSequence(k)) {
            const int object = triggerObjectOf(k);
            if (object > 0 && !shapes.contains(object)) gone = true;
            else if (dropMissingShapes(k, shapes, removed, depth + 1)) gone = !holdsEffect(k);
        } else if (local == QLatin1String("video") || local == QLatin1String("audio")) {
            gone = namesMissingShape(k, shapes);
        } else if (dropMissingShapes(k, shapes, removed, depth + 1)) {
            changed = true;
            gone = local == QLatin1String("par") && containerIsEmpty(k);
        }
        if (gone) {
            if (isEffectNode(k) || isInteractiveSequence(k) || local == QLatin1String("video") || local == QLatin1String("audio")) ++removed;
            n.kids.erase(n.kids.begin() + i);
            changed = true;
        } else {
            ++i;
        }
    }
    return changed;
}

// Whether every time node a condition starts at is one the timing still has.
bool timeNodeRefsHold(const Node &root)
{
    QSet<QString> ids, refs;
    std::vector<const Node *> stack{&root};
    int count = 0;
    while (!stack.empty() && ++count <= kMaxTreeNodes) {
        const Node &n = *stack.back();
        stack.pop_back();
        if (n.local() == QLatin1String("cTn")) ids.insert(n.attr("id"));
        if (n.local() == QLatin1String("tn")) refs.insert(n.attr("val"));
        for (const Node &k : n.kids) stack.push_back(&k);
    }
    return refs.subtract(ids).isEmpty();
}

} // namespace

QString timingWithoutShapes(const QString &timingXml, const QSet<qint64> &shapes, int *removedCount)
{
    if (removedCount) *removedCount = 0;
    TimingTree t;
    if (timingXml.isEmpty() || !readTree(timingXml, &t.root) || t.root.local() != QLatin1String("timing") || !t.locate()) return timingXml;
    int removed = 0;
    dropMissingShapes(*t.list, shapes, removed);
    if (Node *builds = t.root.find("bldLst")) {
        const size_t had = builds->kids.size();
        builds->kids.erase(std::remove_if(builds->kids.begin(), builds->kids.end(), [&](const Node &b) { return namesMissingShape(b, shapes); }), builds->kids.end());
        if (builds->kids.size() != had) ++removed;
        if (builds->kids.empty())
            t.root.kids.erase(std::remove_if(t.root.kids.begin(), t.root.kids.end(), [](const Node &k) { return k.local() == QLatin1String("bldLst"); }), t.root.kids.end());
    }
    if (removed == 0 || !timeNodeRefsHold(t.root)) return timingXml;
    if (removedCount) *removedCount = removed;
    dropEmptyMainSequence(t);
    return timingIsEmpty(t) ? QString() : treeXml(t.root);
}

namespace {

// The r:embed an effect's sound names ("media:<id>"), in the p:sndTgt inside a p:audio; null for another kind of audio node.
std::pair<QString, QString> *soundEmbed(Node &audio)
{
    std::vector<Node *> pending{&audio};
    int looked = 0;
    while (!pending.empty() && ++looked <= 16) {
        Node *n = pending.back();
        pending.pop_back();
        if (n->local() == QLatin1String("sndTgt")) {
            for (auto &a : n->attrs)
                if (a.first.endsWith(QLatin1String(":embed")) && a.second.startsWith(QLatin1String("media:"))) return &a;
            return nullptr;
        }
        for (Node &k : n->kids) pending.push_back(&k);
    }
    return nullptr;
}

} // namespace

QStringList timingSoundIds(const QString &timingXml)
{
    QStringList found;
    QSet<QString> seen;
    Node root;
    if (!timingXml.contains(QLatin1String("embed=\"media:")) || !readTree(timingXml, &root)) return found;
    std::vector<Node *> pending{&root};
    while (!pending.empty()) {
        Node *n = pending.back();
        pending.pop_back();
        if (n->local() == QLatin1String("subTnLst"))
            for (Node &k : n->kids) {
                if (k.local() != QLatin1String("audio")) continue;
                if (auto *embed = soundEmbed(k)) {
                    const QString id = embed->second.mid(6);
                    if (!seen.contains(id)) {
                        seen.insert(id);
                        found << id;
                    }
                }
            }
        for (Node &k : n->kids) pending.push_back(&k);
    }
    return found;
}

QString timingWithSoundIds(const QString &timingXml, const QHash<QString, QString> &ids)
{
    Node root;
    if (ids.isEmpty() || !timingXml.contains(QLatin1String("embed=\"media:")) || !readTree(timingXml, &root)) return timingXml;
    bool changed = false;
    QSet<const Node *> emptied;   // the lists that had only sounds that went
    std::vector<Node *> pending{&root};
    while (!pending.empty()) {
        Node *n = pending.back();
        pending.pop_back();
        if (n->local() == QLatin1String("subTnLst")) {
            const size_t had = n->kids.size();
            for (Node &k : n->kids) {
                if (k.local() != QLatin1String("audio")) continue;
                auto *embed = soundEmbed(k);
                if (!embed) continue;
                const auto to = ids.constFind(embed->second.mid(6));
                if (to == ids.cend() || *to == embed->second.mid(6)) continue;
                changed = true;
                if (!to->isEmpty()) embed->second = QStringLiteral("media:") + *to;
                else k.name.clear();   // (taken out below)
            }
            n->kids.erase(std::remove_if(n->kids.begin(), n->kids.end(), [](const Node &k) { return k.name.isEmpty(); }), n->kids.end());
            if (had > 0 && n->kids.empty()) emptied.insert(n);
        }
        for (Node &k : n->kids) pending.push_back(&k);
    }
    if (!changed) return timingXml;
    std::vector<Node *> lists{&root};
    while (!lists.empty()) {
        Node *n = lists.back();
        lists.pop_back();
        n->kids.erase(std::remove_if(n->kids.begin(), n->kids.end(), [&](const Node &k) { return emptied.contains(&k); }), n->kids.end());
        for (Node &k : n->kids) lists.push_back(&k);
    }
    return treeXml(root);
}

QString mediaTimingForShapes(const QString &timingXml, const QSet<qint64> &shapes)
{
    TimingTree t;
    if (timingXml.isEmpty() || !readTree(timingXml, &t.root) || t.root.local() != QLatin1String("timing") || !t.locate()) return timingXml;
    QSet<int> played;
    collectMediaShapes(t.root, played);
    bool changed = false;
    for (const int shape : std::as_const(played))
        if (!shapes.contains(shape)) {
            removeMedia(t, shape);
            changed = true;
        }
    if (!changed) return timingXml;
    dropEmptyMainSequence(t);
    return timingIsEmpty(t) ? QString() : treeXml(t.root);
}

MediaPlan mediaPlanOf(const Page &slide)
{
    MediaPlan plan;
    const QVector<const PictureItem *> pictures = mediaPicturesOf(slide);
    if (pictures.isEmpty()) return plan;
    const QString timing = slide.props.value(QStringLiteral("timingXml")).toString();
    const QHash<int, MediaNode> nodes = mediaNodesOf(timing);
    const Timeline tl = readTimeline(timing);
    const Starts starts = startsOf(tl);
    for (const PictureItem *pic : pictures) {
        MediaPlay p = playOf(*pic, nodes, starts);
        if (pic->sourceId > 0) plan.plays.insert(pic->sourceId, p);
    }
    // Only calls to the slide's own media count, and a step or a click holds no more than a few of them.
    constexpr int kMaxCues = 64;
    auto cuesOf = [&](const QVector<Effect> &effects) {
        QVector<MediaCue> cues;
        for (const Effect &e : effects) {
            if (e.cls != EffectClass::Media) continue;
            for (const Behavior &b : e.behaviors)
                if (b.kind == Behavior::Kind::Command && plan.plays.contains(b.target.shape) && cues.size() < kMaxCues) cues.push_back(MediaCue{b.target.shape, b.command, b.timing.begin});
        }
        return cues;
    };
    for (const Step &s : tl.steps) plan.steps.push_back(MediaStep{s.automatic, s.visual(), cuesOf(s.effects)});
    for (const Trigger &t : tl.triggers)
        if (t.shape > 0 && plan.triggers.size() < 1000) plan.triggers[t.shape] += cuesOf(t.effects);
    return plan;
}

QSet<QString> mediaHiddenWhenStopped(const Page &slide)
{
    QSet<QString> ids;
    const QVector<const PictureItem *> pictures = mediaPicturesOf(slide);
    if (pictures.isEmpty()) return ids;
    const QHash<int, MediaNode> nodes = mediaNodesOf(slide.props.value(QStringLiteral("timingXml")).toString());
    for (const PictureItem *pic : pictures)
        if (pic->sourceId > 0 && nodes.contains(pic->sourceId) && !nodes.value(pic->sourceId).showWhenStopped) ids.insert(pic->id);
    return ids;
}

// ---- a file put on a slide ----

namespace {
struct FileKind {
    const char *extension, *kind, *type;
};
const FileKind kFiles[] = {
    {"mp4", "video", "video/mp4"},           {"m4v", "video", "video/mp4"},         {"mov", "video", "video/quicktime"},   {"avi", "video", "video/avi"},
    {"wmv", "video", "video/x-ms-wmv"},      {"asf", "video", "video/x-ms-asf"},    {"mpg", "video", "video/mpeg"},        {"mpeg", "video", "video/mpeg"},
    {"mkv", "video", "video/x-matroska"},    {"webm", "video", "video/webm"},       {"ogv", "video", "video/ogg"},         {"3gp", "video", "video/3gpp"},
    {"mp3", "audio", "audio/mpeg"},          {"wav", "audio", "audio/wav"},         {"m4a", "audio", "audio/x-m4a"},       {"wma", "audio", "audio/x-ms-wma"},
    {"aac", "audio", "audio/aac"},           {"ogg", "audio", "audio/ogg"},         {"oga", "audio", "audio/ogg"},         {"flac", "audio", "audio/flac"},
    {"mid", "audio", "audio/mid"},           {"midi", "audio", "audio/mid"},        {"aif", "audio", "audio/aiff"},        {"aiff", "audio", "audio/aiff"},
    {"opus", "audio", "audio/ogg"},
};
} // namespace

QString mediaKindOfFile(const QString &fileName)
{
    const QString ext = QFileInfo(fileName).suffix().toLower();
    for (const FileKind &f : kFiles)
        if (ext == QLatin1String(f.extension)) return QLatin1String(f.kind);
    return QString();
}

QString mediaTypeOfFile(const QString &fileName, const QString &kind)
{
    const QString ext = QFileInfo(fileName).suffix().toLower();
    for (const FileKind &f : kFiles)
        if (ext == QLatin1String(f.extension)) return QLatin1String(f.type);
    return kind == QLatin1String("audio") ? QStringLiteral("audio/unknown") : QStringLiteral("video/unknown");
}

QString mediaExtensionFor(const QString &extension)
{
    const QString lower = extension.toLower();
    for (const FileKind &f : kFiles)
        if (lower == QLatin1String(f.extension)) return lower;
    return QStringLiteral("bin");
}

bool looksLikeMediaFile(const QByteArray &bytes)
{
    // Smaller than any header there is.
    if (bytes.size() < 12) return false;
    QByteArrayView head = QByteArrayView(bytes).first(std::min<qsizetype>(bytes.size(), 512));
    if (head.startsWith("\xEF\xBB\xBF")) head = head.sliced(3);   // a UTF-8 byte order mark
    // What begins as one of the lists of places to fetch, whatever else is in the file (a stray byte makes no movie of it).
    QByteArrayView lead = head;
    while (!lead.isEmpty() && (lead.front() == ' ' || lead.front() == '\t' || lead.front() == '\r' || lead.front() == '\n' || lead.front() == '\f')) lead = lead.sliced(1);
    for (const char *sign : {"#EXT", "ffconcat", "v=0", "<?xml", "<mpd", "<asx", "[playlist]", "rtsp:", "rtp:", "http", "file:", "data:", "concat:", "subfile:", "pipe:", "unix:", "tcp:", "udp:"})
        if (lead.size() >= qsizetype(strlen(sign)) && lead.first(qsizetype(strlen(sign))).compare(QByteArrayView(sign), Qt::CaseInsensitive) == 0) return false;
    // What no movie or sound begins with: a text. Every container starts with bytes that are not text (a size, a signature, zeros), and
    // audio frames carry such bytes within a few hundred; a file with none in its first 512 bytes is a text, whatever else is in it.
    for (const char c : head) {
        const uchar u = uchar(c);
        if ((u < 0x20 && u != '\t' && u != '\n' && u != '\r' && u != '\f') || u == 0x7F) return true;
    }
    return false;
}

bool looksLikeSoundFile(const QByteArray &bytes)
{
    if (bytes.size() < 12) return false;
    const QByteArrayView b(bytes);
    const auto at = [&](qsizetype from, const char *sign) { return b.sliced(from).startsWith(QByteArrayView(sign)); };
    if (at(0, "RIFF") && at(8, "WAVE")) return true;
    if (at(0, "ID3") || at(0, "OggS") || at(0, "fLaC") || at(4, "ftyp")) return true;
    if (at(0, "FORM") && (at(8, "AIFF") || at(8, "AIFC"))) return true;
    if (b.startsWith(QByteArrayView("\x30\x26\xB2\x75\x8E\x66\xCF\x11", 8)) || b.startsWith(QByteArrayView("\x1A\x45\xDF\xA3", 4))) return true;
    // The sync bits of an MP3 or AAC frame: eleven set bits.
    return uchar(b[0]) == 0xFF && (uchar(b[1]) & 0xE0) == 0xE0;
}

QStringList mediaExtensions(const QString &kind)
{
    QStringList out;
    // (Not offered: the FFmpeg that is packaged, tools/build_ffmpeg.sh, has no reader for Ogg video, and none ever played MIDI. A deck's
    // own part with one of these names is still known for what it is, above.)
    static const char *const notOffered[] = {"ogv", "mid", "midi"};
    for (const FileKind &f : kFiles) {
        if (kind != QLatin1String(f.kind)) continue;
        bool offered = true;
        for (const char *no : notOffered)
            if (QLatin1String(f.extension) == QLatin1String(no)) offered = false;
        if (offered) out << QLatin1String(f.extension);
    }
    return out;
}

QImage soundPoster()
{
    QImage img(256, 256, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x3B, 0x44, 0x52));
    p.drawEllipse(QRectF(8, 8, 240, 240));
    p.setBrush(Qt::white);
    QPainterPath speaker;
    speaker.addPolygon(QPolygonF({QPointF(62, 106), QPointF(94, 106), QPointF(132, 72), QPointF(132, 184), QPointF(94, 150), QPointF(62, 150)}));
    speaker.closeSubpath();
    p.drawPath(speaker);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(Qt::white, 11, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(QRectF(100, 98, 60, 60), -50 * 16, 100 * 16);
    p.drawArc(QRectF(82, 70, 116, 116), -52 * 16, 104 * 16);
    return img;
}

namespace {
qint64 g_mediaLimit = 0;
}

qint64 mediaByteLimit()
{
    // What a file may inflate to when it is read, less room for the slides' own parts.
    return g_mediaLimit > 0 ? g_mediaLimit : office::Package::kDefaultMaxInflated - (qint64(128) << 20);
}

void setMediaByteLimit(qint64 limit) { g_mediaLimit = limit; }

bool mediaWouldFit(const Document &doc, const QByteArray &bytes)
{
    qint64 used = 0;
    bool kept = false;
    for (const MediaData &m : doc.media) {
        used += m.bytes.size();
        kept = kept || (m.bytes.size() == bytes.size() && m.bytes == bytes);
    }
    for (const ImageData &image : doc.images) used += image.bytes.size();
    return used + (kept ? 0 : bytes.size()) <= mediaByteLimit();
}

bool readMediaBytes(QIODevice &device, qint64 most, QByteArray *out)
{
    out->clear();
    QByteArray data;
    // One byte past the most is as far as it goes.
    while (data.size() <= most) {
        const QByteArray chunk = device.read(std::min<qint64>(qint64(1) << 20, most + 1 - data.size()));
        if (chunk.isEmpty()) break;
        data += chunk;
    }
    if (data.size() > most) return false;
    *out = data;
    return true;
}

std::shared_ptr<PictureItem> newMediaPicture(Document &doc, Page &slide, const QByteArray &bytes, const QString &fileName, const QImage &poster, qint64 lengthMs, const QPointF &at)
{
    const QString kind = mediaKindOfFile(fileName);
    if (kind.isEmpty() || bytes.isEmpty()) return nullptr;
    const bool video = kind == QLatin1String("video");
    QImage image = video ? poster : soundPoster();
    if (image.isNull()) {
        // A movie that gives no picture: a dark frame the size of a screen.
        image = QImage(640, 360, QImage::Format_RGB32);
        image.fill(QColor(0x20, 0x24, 0x2B));
    }
    // A picture of a frame is kept no larger than a screen needs.
    if (image.width() > 1920) image = image.scaledToWidth(1920, Qt::SmoothTransformation);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    auto pic = std::make_shared<PictureItem>();
    const QSizeF page = doc.pageSize();
    QSizeF size = video ? QSizeF(image.width() * 0.75, image.height() * 0.75) : QSizeF(48, 48);
    if (video) {
        const QSizeF most = page * 0.8;
        if (size.width() > most.width() || size.height() > most.height()) size.scale(most, Qt::KeepAspectRatio);
    }
    pic->rect = QRectF(at.x() < 0 ? QPointF((page.width() - size.width()) / 2, (page.height() - size.height()) / 2) : at, size);
    pic->imgRect = QRectF(QPointF(0, 0), size);
    pic->imageId = doc.addImage(png, QStringLiteral("png"), QString());
    pic->name = QFileInfo(fileName).fileName();
    pic->mediaKind = kind;
    pic->mediaId = doc.addMedia(bytes, mediaTypeOfFile(fileName, kind), QFileInfo(fileName).suffix());
    if (pic->imageId.isEmpty() || pic->mediaId.isEmpty()) return nullptr;
    MediaPlay play;
    setMediaPlay(slide, *pic, play, lengthMs);
    return pic;
}

} // namespace jp::deck
