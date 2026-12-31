#include "wml/frameprops.h"

#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include "office/xml.h"

namespace jp::office::wml {

namespace {

// The attributes of a frame in the order the format lists them (the order a new element has them in).
const char *const kNames[] = {"dropCap", "lines", "w", "h", "vSpace", "hSpace", "wrap", "hAnchor", "vAnchor", "x", "xAlign", "y", "yAlign", "hRule", "anchorLock"};
constexpr int kNameCount = int(sizeof kNames / sizeof *kNames);

const QRegularExpression &isFrameExpression()
{
    static const QRegularExpression e(QStringLiteral("^<((?:[\\w.-]+:)?)framePr[\\s/>]"));
    return e;
}

const QRegularExpression &attributeExpression()
{
    static const QRegularExpression e(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    return e;
}

// An attribute in either kind of quotes, for changing one (what the reading sees is only those in double quotes).
const QRegularExpression &editExpression()
{
    static const QRegularExpression e(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
    return e;
}

// The start of an element's first tag: the text up to its first '>' (or what is looked at of it).
QString headOf(const QByteArray &element, int *close)
{
    const QString head = QString::fromUtf8(element.left(kMostFrameElementBytes));
    *close = head.indexOf(QLatin1Char('>'));
    return head;
}

std::optional<double> numberOf(const QHash<QString, QString> &at, const char *name)
{
    const auto it = at.constFind(QString::fromLatin1(name));
    if (it == at.constEnd()) return std::nullopt;
    bool ok = false;
    const double v = it->toDouble(&ok);
    if (!ok || !std::isfinite(v)) return std::nullopt;
    return std::clamp(v, -kMostFrameTwips, kMostFrameTwips);
}

QString textOfNumber(const std::optional<double> &v)
{
    if (!v) return QString();
    if (*v == std::floor(*v) && std::fabs(*v) < 1e15) return QString::number(qlonglong(*v));
    return QString::number(*v, 'g', 17);
}

template <class E> E enumOf(const QHash<QString, QString> &at, const char *name, std::initializer_list<std::pair<const char *, E>> known, E unset, E other)
{
    const auto it = at.constFind(QString::fromLatin1(name));
    if (it == at.constEnd() || it->isEmpty()) return unset;
    for (const auto &k : known)
        if (*it == QLatin1String(k.first)) return k.second;
    return other;
}

template <class E> QString textOfEnum(E v, std::initializer_list<std::pair<const char *, E>> known, E unset, E other)
{
    if (v == unset) return QString();
    if (v == other) return QStringLiteral("\x01");   // (a value this program has no name for: it is not written, and is kept where it was not changed)
    for (const auto &k : known)
        if (v == k.second) return QString::fromLatin1(k.first);
    return QString();
}

using F = FrameProps;
const std::initializer_list<std::pair<const char *, F::Rule>> kRules = {{"auto", F::Rule::Auto}, {"atLeast", F::Rule::AtLeast}, {"exact", F::Rule::Exact}};
const std::initializer_list<std::pair<const char *, F::Anchor>> kAnchors = {{"text", F::Anchor::Text}, {"margin", F::Anchor::Margin}, {"page", F::Anchor::Page}};
const std::initializer_list<std::pair<const char *, F::XAlign>> kXAligns = {{"left", F::XAlign::Left}, {"center", F::XAlign::Center}, {"right", F::XAlign::Right}, {"inside", F::XAlign::Inside}, {"outside", F::XAlign::Outside}};
const std::initializer_list<std::pair<const char *, F::YAlign>> kYAligns = {{"inline", F::YAlign::Inline}, {"top", F::YAlign::Top}, {"center", F::YAlign::Center}, {"bottom", F::YAlign::Bottom}, {"inside", F::YAlign::Inside}, {"outside", F::YAlign::Outside}};
const std::initializer_list<std::pair<const char *, F::Wrap>> kWraps = {{"auto", F::Wrap::Auto}, {"notBeside", F::Wrap::NotBeside}, {"around", F::Wrap::Around}, {"tight", F::Wrap::Tight}, {"through", F::Wrap::Through}, {"none", F::Wrap::None}};
const std::initializer_list<std::pair<const char *, F::DropCap>> kDropCaps = {{"none", F::DropCap::None}, {"drop", F::DropCap::Drop}, {"margin", F::DropCap::Margin}};

// What each typed field comes to as the text of its attribute, in the order of kNames ("" for one that is not set).
QStringList textsOf(const FrameProps &f)
{
    QStringList t;
    t << textOfEnum(f.dropCap, kDropCaps, F::DropCap::Unset, F::DropCap::Other)
      << (f.lines ? QString::number(*f.lines) : QString())
      << textOfNumber(f.w) << textOfNumber(f.h) << textOfNumber(f.vSpace) << textOfNumber(f.hSpace)
      << textOfEnum(f.wrap, kWraps, F::Wrap::Unset, F::Wrap::Other)
      << textOfEnum(f.hAnchor, kAnchors, F::Anchor::Unset, F::Anchor::Other) << textOfEnum(f.vAnchor, kAnchors, F::Anchor::Unset, F::Anchor::Other)
      << textOfNumber(f.x) << textOfEnum(f.xAlign, kXAligns, F::XAlign::Unset, F::XAlign::Other)
      << textOfNumber(f.y) << textOfEnum(f.yAlign, kYAligns, F::YAlign::Unset, F::YAlign::Other)
      << textOfEnum(f.hRule, kRules, F::Rule::Unset, F::Rule::Other)
      << (f.anchorLock ? QString(*f.anchorLock ? QStringLiteral("1") : QStringLiteral("0")) : QString());
    return t;
}

} // namespace

bool FrameProps::isFrameElement(const QByteArray &element)
{
    return isFrameExpression().match(QString::fromUtf8(element.left(kMostFrameElementBytes))).hasMatch();
}

FrameProps FrameProps::fromAttributes(const QHash<QString, QString> &at)
{
    FrameProps f;
    f.written = at;
    f.w = numberOf(at, "w");
    f.h = numberOf(at, "h");
    f.x = numberOf(at, "x");
    f.y = numberOf(at, "y");
    f.hSpace = numberOf(at, "hSpace");
    f.vSpace = numberOf(at, "vSpace");
    if (const auto it = at.constFind(QStringLiteral("lines")); it != at.constEnd()) {
        bool ok = false;
        const int v = it->toInt(&ok);
        if (ok) f.lines = std::clamp(v, 0, kMostFrameDropLines);
    }
    f.hRule = enumOf(at, "hRule", kRules, Rule::Unset, Rule::Other);
    f.hAnchor = enumOf(at, "hAnchor", kAnchors, Anchor::Unset, Anchor::Other);
    f.vAnchor = enumOf(at, "vAnchor", kAnchors, Anchor::Unset, Anchor::Other);
    f.xAlign = enumOf(at, "xAlign", kXAligns, XAlign::Unset, XAlign::Other);
    f.yAlign = enumOf(at, "yAlign", kYAligns, YAlign::Unset, YAlign::Other);
    f.wrap = enumOf(at, "wrap", kWraps, Wrap::Unset, Wrap::Other);
    f.dropCap = enumOf(at, "dropCap", kDropCaps, DropCap::Unset, DropCap::Other);
    if (const auto it = at.constFind(QStringLiteral("anchorLock")); it != at.constEnd()) {
        if (*it == QLatin1String("1") || *it == QLatin1String("true") || *it == QLatin1String("on")) f.anchorLock = true;
        else if (*it == QLatin1String("0") || *it == QLatin1String("false") || *it == QLatin1String("off")) f.anchorLock = false;
    }
    return f;
}

FrameProps FrameProps::read(const QByteArray &element)
{
    int close = -1;
    const QString head = headOf(element, &close);
    if (!isFrameExpression().match(head).hasMatch()) return FrameProps();
    QHash<QString, QString> at;
    auto it = attributeExpression().globalMatch(head.left(close < 0 ? head.size() : close));
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        at.insert(m.captured(1), m.captured(2));   // (the last of an attribute that is repeated wins)
    }
    FrameProps f = fromAttributes(at);
    f.raw = element;
    return f;
}

FrameProps FrameProps::over(const FrameProps &base) const
{
    QHash<QString, QString> at = base.written;
    for (auto it = written.cbegin(); it != written.cend(); ++it) at.insert(it.key(), it.value());
    FrameProps f = fromAttributes(at);
    f.raw = raw.isEmpty() ? base.raw : raw;
    return f;
}

QByteArray FrameProps::key() const
{
    QStringList names = written.keys();
    names.sort();
    QByteArray out;
    for (const QString &n : std::as_const(names)) out += n.toUtf8() + '=' + written.value(n).toUtf8() + ';';
    if (out.isEmpty()) out = "frame";
    return out;
}

bool FrameProps::isBlank() const
{
    for (const QString &t : textsOf(*this))
        if (!t.isEmpty()) return false;
    return true;
}

FrameProps FrameProps::withFields(const FrameProps &from, FrameFields which, const FrameProps *base) const
{
    FrameProps out = *this;
    const QStringList f = textsOf(from), b = base ? textsOf(*base) : QStringList();
    auto pick = [&](int i, auto &dst, const auto &src, const auto &unset) {
        if (!(which >> i & 1u)) return;
        dst = base && f[i] == b[i] ? unset : src;
    };
    pick(0, out.dropCap, from.dropCap, DropCap::Unset);
    pick(1, out.lines, from.lines, std::optional<int>());
    pick(2, out.w, from.w, std::optional<double>());
    pick(3, out.h, from.h, std::optional<double>());
    pick(4, out.vSpace, from.vSpace, std::optional<double>());
    pick(5, out.hSpace, from.hSpace, std::optional<double>());
    pick(6, out.wrap, from.wrap, Wrap::Unset);
    pick(7, out.hAnchor, from.hAnchor, Anchor::Unset);
    pick(8, out.vAnchor, from.vAnchor, Anchor::Unset);
    pick(9, out.x, from.x, std::optional<double>());
    pick(10, out.xAlign, from.xAlign, XAlign::Unset);
    pick(11, out.y, from.y, std::optional<double>());
    pick(12, out.yAlign, from.yAlign, YAlign::Unset);
    pick(13, out.hRule, from.hRule, Rule::Unset);
    pick(14, out.anchorLock, from.anchorLock, std::optional<bool>());
    return out;
}

bool FrameProps::sameSettingsAs(const FrameProps &o) const { return textsOf(*this) == textsOf(o); }

QByteArray FrameProps::xml(bool *droppedUnknown) const
{
    if (droppedUnknown) *droppedUnknown = false;
    const QStringList want = textsOf(*this);
    const bool isElement = !raw.isEmpty() && isFrameElement(raw);
    if (isElement && textsOf(read(raw)) == want) return raw;
    auto made = [&]() {
        QByteArray out = "<w:framePr";
        for (int i = 0; i < kNameCount; ++i)
            if (!want[i].isEmpty() && !want[i].startsWith(QLatin1Char('\x01'))) out += QByteArray(" w:") + kNames[i] + "=\"" + want[i].toUtf8() + '"';
        return out + "/>";
    };
    if (!isElement) return made();   // (a new frame)
    // The start tag, the whole of it: an element that has none (no end of it) or more attributes than the reader allows an element is made again from the settings.
    const qsizetype gt = raw.indexOf('>');
    QString head = gt < 0 ? QString() : QString::fromUtf8(raw.left(gt));
    if (gt < 0 || int(head.count(QLatin1Char('='))) > kMaxAttributesPerElement) {
        if (droppedUnknown) *droppedUnknown = true;
        return made();
    }
    const QString tail = QString::fromUtf8(raw.mid(gt));
    // What the reading sees is the start of the element: the attributes that end inside it are the ones edited, and one that is added goes where the reading sees it.
    const int seen = QString::fromUtf8(raw.left(kMostFrameElementBytes)).size();
    const QStringList had = textsOf(read(raw));
    const QRegularExpressionMatch tag = isFrameExpression().match(head);
    const QString prefix = tag.captured(1);
    struct Edit { int from, to; QString text; };
    QVector<Edit> edits;
    QString added;
    for (int i = 0; i < kNameCount; ++i) {
        if (had[i] == want[i]) continue;
        const QString name = QString::fromLatin1(kNames[i]);
        const bool remove = want[i].isEmpty() || want[i].startsWith(QLatin1Char('\x01'));
        // (The one the reading sees, the last that is in double quotes, is the one changed; one in single quotes, which the reading does not see, is made into one in double quotes.)
        int onFrom = -1, onTo = -1;
        bool onDouble = false;
        for (auto it = editExpression().globalMatch(head); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            if (m.captured(1) != name || int(m.capturedEnd(0)) > seen) continue;
            if (remove) edits.push_back({int(m.capturedStart(0)), int(m.capturedEnd(0)), QString()});
            const bool isDouble = m.captured(2).startsWith(QLatin1Char('"'));
            if (isDouble || !onDouble) {
                onFrom = int(m.capturedStart(2));
                onTo = int(m.capturedEnd(2));
                onDouble = isDouble;
            }
        }
        if (remove) continue;
        if (onFrom >= 0) edits.push_back({onFrom, onTo, QLatin1Char('"') + want[i] + QLatin1Char('"')});
        else added += QLatin1Char(' ') + prefix + name + QLatin1String("=\"") + want[i] + QLatin1Char('"');
    }
    std::sort(edits.begin(), edits.end(), [](const Edit &a, const Edit &b) { return a.from > b.from; });
    const bool wholeTagSeen = head.size() < seen;
    const int nameEnd = int(tag.capturedEnd(0)) - 1;   // (where the first attribute's room begins)
    for (const Edit &e : std::as_const(edits)) head.replace(e.from, e.to - e.from, e.text);
    if (!added.isEmpty()) {
        int at = wholeTagSeen ? int(head.size()) : nameEnd;
        if (wholeTagSeen && head.endsWith(QLatin1Char('/'))) --at;
        head.insert(at, added);
    }
    return (head + tail).toUtf8();
}

} // namespace jp::office::wml
