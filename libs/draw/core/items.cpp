#include "core/items.h"
#include "core/blipeffects.h"
#include "render/shapes.h"

#include <algorithm>
#include <cmath>

#include <QCoreApplication>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QTransform>
#include <QUuid>
#include <QtMath>
#include <atomic>

namespace jp {

QString newId(const char *prefix)
{
    static std::atomic<quint32> counter{0};
    const quint32 n = counter++;
    return QString::fromLatin1(prefix) + QString::number(QRandomGenerator::global()->generate() & 0xffffff, 36) +
           QString::number(n, 36);
}

QString itemTypeName(ItemType t)
{
    switch (t) {
    case ItemType::Text: return QCoreApplication::translate("Core", "Text Box");
    case ItemType::Picture: return QCoreApplication::translate("Core", "Picture");
    case ItemType::Shape: return QCoreApplication::translate("Core", "Shape");
    case ItemType::Line: return QCoreApplication::translate("Core", "Line");
    case ItemType::Table: return QCoreApplication::translate("Core", "Table");
    case ItemType::TextArt: return QCoreApplication::translate("Core", "Text Art");
    case ItemType::Group: return QCoreApplication::translate("Core", "Group");
    case ItemType::Equation: return QCoreApplication::translate("Core", "Equation");
    }
    return {};
}

static const char *kTypeKeys[] = {"text", "picture", "shape", "line", "table", "textart", "group", "equation"};

static QJsonArray rectJson(const QRectF &r) { return {r.x(), r.y(), r.width(), r.height()}; }
// Geometry from a file is kept within 1,000,000 points (about 350 m) and
// finite: drawing turns these into pixel integers, and a larger or NaN value
// would overflow them.
static double sane(double v) { return std::isfinite(v) ? std::clamp(v, -1e6, 1e6) : 0.0; }
static QRectF rectFrom(const QJsonValue &v)
{
    const auto a = v.toArray();
    return a.size() == 4 ? QRectF(sane(a[0].toDouble()), sane(a[1].toDouble()), sane(a[2].toDouble()), sane(a[3].toDouble())) : QRectF();
}
static QJsonArray marginsJson(const QMarginsF &m) { return {m.left(), m.top(), m.right(), m.bottom()}; }
static QMarginsF marginsFrom(const QJsonValue &v, const QMarginsF &def)
{
    const auto a = v.toArray();
    if (a.size() != 4) return def;
    // (a finite length the file can hold, as every other length is)
    auto len = [](double v) { return std::isfinite(v) ? std::clamp(v, -20000.0, 20000.0) : 0.0; };
    return QMarginsF(len(a[0].toDouble()), len(a[1].toDouble()), len(a[2].toDouble()), len(a[3].toDouble()));
}

// ---------- Item ----------
bool Item::lockAspectByDefault(ItemType t) { return t == ItemType::Picture || t == ItemType::TextArt || t == ItemType::Equation; }

QTransform Item::transform() const
{
    QTransform t;
    t.translate(rect.center().x(), rect.center().y());
    t.rotate(rotation);
    t.scale(flipH ? -1 : 1, flipV ? -1 : 1);
    t.translate(-rect.width() / 2, -rect.height() / 2);
    return t;
}

QPolygonF Item::outline() const
{
    return transform().map(QPolygonF(QRectF(0, 0, rect.width(), rect.height())));
}

QRectF Item::bounds() const
{
    return rotation == 0 ? rect : outline().boundingRect();
}

void Item::moveBy(double dx, double dy) { rect.translate(dx, dy); }

void Item::scaleInto(const QRectF &from, const QRectF &to)
{
    const double sx = from.width() > 0 ? to.width() / from.width() : 1;
    const double sy = from.height() > 0 ? to.height() / from.height() : 1;
    const QPointF c = rect.center();
    const QPointF nc(to.left() + (c.x() - from.left()) * sx, to.top() + (c.y() - from.top()) * sy);
    const bool swap = std::abs(std::sin(qDegreesToRadians(rotation))) > 0.7;
    const double nw = std::max(1.0, rect.width() * (swap ? sy : sx));
    const double nh = std::max(1.0, rect.height() * (swap ? sx : sy));
    rect = QRectF(nc.x() - nw / 2, nc.y() - nh / 2, nw, nh);
}

void Item::rotateAround(double deg, const QPointF &c)
{
    QTransform t;
    t.translate(c.x(), c.y());
    t.rotate(deg);
    t.translate(-c.x(), -c.y());
    const QPointF nc = t.map(rect.center());
    rect.moveCenter(nc);
    rotation = std::fmod(std::fmod(rotation + deg, 360.0) + 360.0, 360.0);
}

void Item::copyBase(const Item &o)
{
    id = newId();
    sourceId = 0;
    name = o.name; role = o.role; altText = o.altText; altTitle = o.altTitle; decorative = o.decorative; hidden = o.hidden; hyperlink = o.hyperlink; hoverLink = o.hoverLink; keptClick = o.keptClick; clickExtras = o.clickExtras; hoverExtras = o.hoverExtras; keptHover = o.keptHover; clickSoundMedia = o.clickSoundMedia; clickSoundName = o.clickSoundName; clickStopsSound = o.clickStopsSound;
    rect = o.rect; rotation = o.rotation; flipH = o.flipH; flipV = o.flipV; locked = o.locked; lockAspect = o.lockAspect;
    fill = o.fill; stroke = o.stroke; fx = o.fx; keptEffects = o.keptEffects; keptShadow = o.keptShadow; keptShadowValue = o.keptShadowValue; keptHeld = o.keptHeld; keptGone = o.keptGone; styleRef = o.styleRef; wrap = o.wrap;
}

// The effects a presentation file had (kept as markup) come in here from a native file or the clipboard under the checks the import has: the size bound, and no relationship ids.
void Item::keptEffectsFromJson(const QJsonObject &o, qint64 limit)
{
    keptEffects = o["keptFx"].toString();
    keptShadow = o["keptShadow"].toString();
    keptShadowValue = keptShadow.isEmpty() ? QJsonObject() : o["keptShadowValue"].toObject();
    keptHeld = o["keptHeld"].toObject();
    keptGone = o["keptGone"].toInt() & (KeptShadow | KeptGlow | KeptReflection | KeptSoftEdge);
    QStringList markup{keptEffects, keptShadow};
    for (const QJsonValue &v : std::as_const(keptHeld)) markup << v.toObject().value(QLatin1String("xml")).toString();
    qint64 size = 0;
    for (const QString &xml : std::as_const(markup)) {
        size += xml.size();
        // (a prefix with no declaration is as much a relationship id as one with it)
        if (xml.contains(QLatin1String("/relationships")) || xml.contains(QLatin1String(" r:"))) size = limit + 1;
    }
    if (size > limit) forgetKeptEffects();
}

// The kinds (KeptKind bits) a change turns off, seen on a set of effects that has every kind on.
int Item::kindsTurnedOff(const std::function<void(Effects &)> &change)
{
    Effects probe;
    probe.shadow.on = probe.glow.on = probe.reflection.on = true;
    probe.softEdge = 5;
    change(probe);
    return (probe.shadow.on ? 0 : KeptShadow) | (probe.glow.on ? 0 : KeptGlow) | (probe.reflection.on ? 0 : KeptReflection) | (probe.softEdge > 0 ? 0 : KeptSoftEdge);
}

void Item::forgetKeptKinds(int kinds)
{
    keptGone |= kinds;
    if (kinds & KeptShadow) {
        keptShadow.clear();
        keptShadowValue = QJsonObject();
    }
    if (kinds & KeptGlow) keptHeld.remove(QStringLiteral("glow"));
    if (kinds & KeptReflection) keptHeld.remove(QStringLiteral("reflection"));
    if (kinds & KeptSoftEdge) keptHeld.remove(QStringLiteral("softEdge"));
}

int Item::kindsDiffering(const Effects &a, const Effects &b)
{
    auto of = [](const Effects &x, int kind) {
        Effects only;
        if (kind == KeptShadow) only.shadow = x.shadow;
        else if (kind == KeptGlow) only.glow = x.glow;
        else if (kind == KeptReflection) only.reflection = x.reflection;
        else only.softEdge = x.softEdge;
        return only.toJson();
    };
    int out = 0;
    for (int kind : {KeptShadow, KeptGlow, KeptReflection, KeptSoftEdge})
        if (of(a, kind) != of(b, kind)) out |= kind;
    return out;
}

void Item::changeEffects(const std::function<void(Effects &)> &change)
{
    forgetKeptKinds(kindsTurnedOff(change));
    change(fx);
}

QJsonObject Item::toJson() const
{
    QJsonObject o;
    o["type"] = QString::fromLatin1(kTypeKeys[int(type())]);
    o["id"] = id;
    if (sourceId) o["srcId"] = sourceId;
    if (!name.isEmpty()) o["name"] = name;
    if (!role.isEmpty()) o["role"] = role;
    if (!altText.isEmpty()) o["alt"] = altText;
    if (!altTitle.isEmpty()) o["altTitle"] = altTitle;
    if (decorative) o["decorative"] = true;
    if (hidden) o["hidden"] = true;
    if (bwMode != BwMode::Auto || bwModeSet) o["bw"] = bwModeName(bwMode);
    if (!hyperlink.isEmpty()) o["link"] = hyperlink;
    if (!hoverLink.isEmpty()) o["hoverLink"] = hoverLink;
    if (!clickExtras.isEmpty()) o["clickExtras"] = clickExtras;
    if (!hoverExtras.isEmpty()) o["hoverExtras"] = hoverExtras;
    if (!keptHover.isEmpty()) o["keptHover"] = keptHover;
    if (!keptClick.isEmpty()) o["keptClick"] = keptClick;
    if (!clickSoundMedia.isEmpty()) o["clickSound"] = clickSoundMedia;
    if (!clickSoundName.isEmpty()) o["clickSoundName"] = clickSoundName;
    if (clickStopsSound) o["clickStops"] = true;
    o["rect"] = rectJson(rect);
    if (rotation) o["rot"] = rotation;
    if (flipH) o["flipH"] = true;
    if (flipV) o["flipV"] = true;
    if (locked) o["locked"] = true;
    if (lockAspect != lockAspectByDefault(type())) o["lockAspect"] = lockAspect;
    if (fill.type != Fill::NoFill) o["fill"] = fill.toJson();
    if (!stroke.isNone()) o["stroke"] = stroke.toJson();
    if (fx.any()) o["fx"] = fx.toJson();
    if (!keptEffects.isEmpty()) o["keptFx"] = keptEffects;
    if (!keptShadow.isEmpty()) {
        o["keptShadow"] = keptShadow;
        o["keptShadowValue"] = keptShadowValue;
    }
    if (!keptHeld.isEmpty()) o["keptHeld"] = keptHeld;
    if (keptGone) o["keptGone"] = keptGone;
    if (styleRef.on) o["style"] = styleRef.toJson();
    o["wrap"] = wrap.toJson();
    return o;
}

void Item::fromJson(const QJsonObject &o)
{
    id = o["id"].toString(id);
    sourceId = o["srcId"].toInt();
    name = o["name"].toString();
    role = o["role"].toString();
    altText = o["alt"].toString();
    altTitle = o["altTitle"].toString();
    decorative = o["decorative"].toBool();
    hidden = o["hidden"].toBool();
    bwMode = bwModeFromName(o["bw"].toString());
    bwModeSet = o.contains("bw");
    hyperlink = o["link"].toString();
    hoverLink = o["hoverLink"].toString();
    clickExtras = o["clickExtras"].toString();
    hoverExtras = o["hoverExtras"].toString();
    keptHover = o["keptHover"].toString();
    keptClick = o["keptClick"].toString();
    clickSoundMedia = o["clickSound"].toString();
    clickSoundName = o["clickSoundName"].toString();
    clickStopsSound = o["clickStops"].toBool();
    rect = rectFrom(o["rect"]);
    rotation = o["rot"].toDouble();
    flipH = o["flipH"].toBool();
    flipV = o["flipV"].toBool();
    locked = o["locked"].toBool();
    lockAspect = o.contains("lockAspect") ? o["lockAspect"].toBool() : lockAspectByDefault(type());
    fill = Fill::fromJson(o["fill"].toObject());
    stroke = Stroke::fromJson(o["stroke"].toObject());
    fx = Effects::fromJson(o["fx"].toObject());
    keptEffectsFromJson(o, type() == ItemType::Table ? kMaxKeptTableEffectsChars : kMaxKeptEffectsChars);
    styleRef = StyleRef::fromJson(o["style"].toObject());
    wrap = Wrap::fromJson(o["wrap"].toObject());
}

ItemPtr Item::create(ItemType t)
{
    switch (t) {
    case ItemType::Text: return std::make_shared<TextItem>();
    case ItemType::Picture: return std::make_shared<PictureItem>();
    case ItemType::Shape: return std::make_shared<ShapeItem>();
    case ItemType::Line: return std::make_shared<LineItem>();
    case ItemType::Table: return std::make_shared<TableItem>();
    case ItemType::TextArt: return std::make_shared<TextArtItem>();
    case ItemType::Group: return std::make_shared<GroupItem>();
    case ItemType::Equation: return std::make_shared<EquationItem>();
    }
    return nullptr;
}

ItemPtr Item::fromJsonAny(const QJsonObject &o)
{
    const QString t = o["type"].toString();
    for (int i = 0; i < 8; ++i)
        if (t == QLatin1String(kTypeKeys[i])) {
            auto it = create(ItemType(i));
            it->fromJson(o);
            return it;
        }
    return nullptr;
}

QRectF unionBounds(const ItemList &items)
{
    QRectF r;
    for (const auto &it : items) r = r.isNull() ? it->bounds() : r.united(it->bounds());
    return r;
}

// ---------- TextItem ----------
TextItem::TextItem() { wrap.mode = Wrap::Square; }

ItemPtr TextItem::clone() const
{
    auto c = std::make_shared<TextItem>(*this);
    c->copyBase(*this);
    c->nextId.clear();
    return c;   // caller assigns a copied story
}

static QJsonArray pathJson(const QPainterPath &p);
static QPainterPath pathFrom(const QJsonArray &a);

QMarginsF TextItem::textAreaMargins() const
{
    const QSizeF size = rect.size();
    double l = 0, top = 0, r = 0, b = 0;
    if (!customPath.isEmpty()) {
        l = textArea.left(); top = textArea.top(); r = textArea.right(); b = textArea.bottom();
    } else if (!shape.isEmpty() && shapeDef(shape)) {
        const QRectF tr = shapeTextRect(shape, size, adj);
        l = tr.left(); top = tr.top(); r = size.width() - tr.right(); b = size.height() - tr.bottom();
    }
    // (An area that is not a number, lies outside the frame, or leaves no room is the frame.)
    auto side = [](double v) { return std::isfinite(v) ? std::max(0.0, v) : 0.0; };
    l = side(l); top = side(top); r = side(r); b = side(b);
    if (l + r >= size.width() || top + b >= size.height()) l = top = r = b = 0;
    return QMarginsF(l, top, r, b);
}

QRectF TextItem::textRoom() const { return QRectF(QPointF(0, 0), rect.size()).marginsRemoved(textAreaMargins()); }

void TextItem::scaleInto(const QRectF &from, const QRectF &to)
{
    const QSizeF before = rect.size();
    Item::scaleInto(from, to);
    if (customPath.isEmpty() || before.width() <= 0 || before.height() <= 0) return;
    const double kx = rect.width() / before.width(), ky = rect.height() / before.height();
    if (kx != 1 || ky != 1) customPath = QTransform::fromScale(kx, ky).map(customPath);
}

QJsonObject TextItem::toJson() const
{
    QJsonObject o = Item::toJson();
    if (!shape.isEmpty()) o["shape"] = shape;
    if (!adj.isEmpty()) {
        QJsonArray a;
        for (double v : adj) a.append(v);
        o["adj"] = a;
    }
    if (!shape.isEmpty()) o["adjModel"] = 3;
    if (!customPath.isEmpty()) o["path"] = pathJson(customPath);
    if (!textArea.isNull()) o["textArea"] = marginsJson(textArea);
    o["story"] = storyId;
    if (!nextId.isEmpty()) o["next"] = nextId;
    o["insets"] = marginsJson(insets);
    if (columns > 1) { o["columns"] = columns; o["columnGap"] = columnGap; }
    if (valign != VAlign::Top) o["valign"] = int(valign);
    if (autofit) o["autofit"] = int(autofit);
    if (vertical) o["vertical"] = true;
    if (turnedBack) o["turnedBack"] = true;
    if (!keptVert.isEmpty()) o["keptVert"] = keptVert;
    if (noWrap) o["noWrap"] = true;
    if (centerBlock) o["ctrBlock"] = true;
    if (continuedOn) o["contOn"] = true;
    if (!hyphenate) o["hyph"] = false;
    if (std::abs(hyphenZone - 18) > 1e-6) o["hyphZone"] = hyphenZone;
    if (continuedFrom) o["contFrom"] = true;
    if (fitScale != 1.0) o["fitScale"] = fitScale;
    if (fitLineCut != 0) o["fitLineCut"] = fitLineCut;
    if (!prompt.isEmpty()) o["prompt"] = prompt;
    if (fitAsStored) o["fitStored"] = true;
    return o;
}

void TextItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    shape = o["shape"].toString();
    adj.clear();
    for (const auto &v : o["adj"].toArray()) adj.append(v.toDouble());
    // (A save from before "adjModel" 2 holds the old library's meanings, and a save of 2 the ones of 0.42.)
    if (const int model = o["adjModel"].toInt(); !shape.isEmpty() && model < 3) adj = model < 2 ? adjFromOldLibrary(shape, rect.size(), adj) : adjFromModel2Library(shape, rect.size(), adj);
    customPath = pathFrom(o["path"].toArray());
    textArea = o.contains("textArea") ? marginsFrom(o["textArea"], QMarginsF()) : QMarginsF();
    storyId = o["story"].toString();
    nextId = o["next"].toString();
    insets = marginsFrom(o["insets"], insets);
    columns = std::clamp(o["columns"].toInt(1), 1, 99);   // (no more than the 99 a text box's dialog has)
    columnGap = std::clamp(o["columnGap"].toDouble(9), 0.0, 1000.0);
    valign = VAlign(std::clamp(o["valign"].toInt(), 0, int(VAlign::Bottom)));
    autofit = Autofit(std::clamp(o["autofit"].toInt(), int(NoAutofit), int(GrowBox)));
    vertical = o["vertical"].toBool();
    turnedBack = o["turnedBack"].toBool();
    keptVert = o["keptVert"].toString().left(32);
    noWrap = o["noWrap"].toBool();
    centerBlock = o["ctrBlock"].toBool();
    continuedOn = o["contOn"].toBool();
    hyphenate = o["hyph"].toBool(true);
    hyphenZone = std::clamp(o["hyphZone"].toDouble(18), 0.0, 1000.0);
    continuedFrom = o["contFrom"].toBool();
    prompt = o["prompt"].toString();
    fitScale = std::clamp(o["fitScale"].toDouble(1.0), 0.01, 8.0);   // (best fit grows text up to 8 times)
    fitLineCut = o["fitLineCut"].toDouble();
    fitAsStored = o["fitStored"].toBool();
}

// ---------- PictureItem ----------
PictureItem::PictureItem()
{
    wrap.mode = Wrap::Square;
    lockAspect = true;
}

ItemPtr PictureItem::clone() const
{
    auto c = std::make_shared<PictureItem>(*this);
    c->copyBase(*this);
    return c;
}

void PictureItem::fitImage(const QSize &px, bool fillFrame)
{
    if (px.isEmpty()) { imgRect = QRectF(0, 0, rect.width(), rect.height()); return; }
    const double fw = rect.width(), fh = rect.height();
    const double s = fillFrame ? std::max(fw / px.width(), fh / px.height()) : std::min(fw / px.width(), fh / px.height());
    const double w = px.width() * s, h = px.height() * s;
    imgRect = QRectF((fw - w) / 2, (fh - h) / 2, w, h);
}

void PictureItem::keepProportions(const QSize &px)
{
    if (px.isEmpty() || imgRect.isEmpty()) return;
    const double h = imgRect.width() * px.height() / px.width();
    if (std::abs(h - imgRect.height()) < imgRect.height() * 0.01) return;
    imgRect = QRectF(imgRect.x(), imgRect.center().y() - h / 2, imgRect.width(), h);
}

void PictureItem::scaleInto(const QRectF &from, const QRectF &to)
{
    const QSizeF before = rect.size();
    Item::scaleInto(from, to);
    const double kx = rect.width() / before.width(), ky = rect.height() / before.height();
    imgRect = QRectF(imgRect.x() * kx, imgRect.y() * ky, imgRect.width() * kx, imgRect.height() * ky);
}

double PictureItem::saturationMove() const
{
    for (const BlipEffect &e : blipEffects)
        if (e.kind == BlipEffect::Hsl) return std::isfinite(e.saturation) ? std::clamp(e.saturation, -1.0, 1.0) * 100 : 0;
    return 0;
}

void PictureItem::setSaturationMove(double percent)
{
    if (!std::isfinite(percent)) return;   // (not a number: nothing is changed)
    const double move = std::clamp(percent, -100.0, 100.0) / 100;
    for (qsizetype i = 0; i < blipEffects.size(); ++i) {
        BlipEffect &e = blipEffects[i];
        if (e.kind != BlipEffect::Hsl) continue;
        e.saturation = move;
        if (e.saturation == 0 && e.hue == 0 && e.lightness == 0) blipEffects.removeAt(i);
        return;
    }
    if (move == 0) return;
    BlipEffect e;
    e.kind = BlipEffect::Hsl;
    e.saturation = move;
    blipEffects.append(e);
}

namespace {
// The one effect of the kind (and, for an artistic one, any style), or nullptr.
BlipEffect *filterOf(QVector<BlipEffect> &effects, BlipEffect::Kind kind)
{
    for (BlipEffect &e : effects)
        if (e.kind == kind) return &e;
    return nullptr;
}

void putFilter(QVector<BlipEffect> &effects, BlipEffect::Kind kind, bool none, const BlipEffect &made)
{
    for (qsizetype i = 0; i < effects.size(); ++i) {
        if (effects[i].kind != kind) continue;
        if (none) effects.removeAt(i);
        else effects[i] = made;
        return;
    }
    if (!none) effects.append(made);
}
} // namespace

double PictureItem::sharpenMove() const
{
    QVector<BlipEffect> all = blipEffects;
    const BlipEffect *e = filterOf(all, BlipEffect::Sharpen);
    return e && std::isfinite(e->amount) ? std::clamp(e->amount, -1.0, 1.0) * 100 : 0;
}

void PictureItem::setSharpenMove(double percent)
{
    if (!std::isfinite(percent)) return;
    BlipEffect e;
    e.kind = BlipEffect::Sharpen;
    e.amount = std::clamp(percent, -100.0, 100.0) / 100;
    putFilter(blipEffects, e.kind, e.amount == 0, e);
}

double PictureItem::temperatureMove() const
{
    QVector<BlipEffect> all = blipEffects;
    const BlipEffect *e = filterOf(all, BlipEffect::Temperature);
    return e && std::isfinite(e->amount) ? std::clamp(e->amount, -1.0, 1.0) * 100 : 0;
}

void PictureItem::setTemperatureMove(double percent)
{
    if (!std::isfinite(percent)) return;
    BlipEffect e;
    e.kind = BlipEffect::Temperature;
    e.amount = std::clamp(percent, -100.0, 100.0) / 100;
    putFilter(blipEffects, e.kind, e.amount == 0, e);
}

int PictureItem::artisticStyle() const
{
    QVector<BlipEffect> all = blipEffects;
    const BlipEffect *e = filterOf(all, BlipEffect::Artistic);
    return e ? e->style : -1;
}

void PictureItem::setArtistic(int style, double strength)
{
    BlipEffect e;
    e.kind = BlipEffect::Artistic;
    e.style = std::clamp(style, 0, 3);
    e.amount = std::isfinite(strength) ? std::clamp(strength, 0.0, 1.0) : 0.5;
    putFilter(blipEffects, e.kind, style < 0, e);
}

QVector<BlipEffect> PictureItem::colorEffects() const
{
    QVector<BlipEffect> out;
    // The color that is clear is the one the picture has, before the others change it.
    if (hasTransparentColor && transparentColor.isValid()) {
        BlipEffect e;
        e.kind = BlipEffect::ColorChange;
        e.color = QColor(transparentColor.red(), transparentColor.green(), transparentColor.blue());
        e.color2 = e.color;
        e.color2.setAlpha(0);
        out.append(e);
    }
    if (brightness != 0 || contrast != 0) {
        BlipEffect e;
        e.kind = BlipEffect::Luminance;
        e.brightness = std::clamp(brightness, -100.0, 100.0) / 100;
        e.contrast = std::clamp(contrast, -100.0, 100.0) / 100;
        out.append(e);
    }
    if (recolor == Grayscale) {
        BlipEffect e;
        e.kind = BlipEffect::Grayscale;
        out.append(e);
    } else if (recolor == BlackWhite) {
        BlipEffect e;
        e.kind = BlipEffect::BiLevel;
        e.threshold = blackWhiteLevel;
        out.append(e);
    }
    return out + blipEffects;
}

void PictureItem::takeEffects(const QVector<BlipEffect> &listed)
{
    int rank = -1, held = 0;
    for (const BlipEffect &e : listed) {
        int at = -1;
        if (e.kind == BlipEffect::ColorChange && e.useAlpha && e.color2.alpha() == 0 && e.color2.rgb() == e.color.rgb()) at = 0;
        else if (e.kind == BlipEffect::Luminance && (e.brightness != 0 || e.contrast != 0)) at = 1;
        else if (e.kind == BlipEffect::Grayscale || e.kind == BlipEffect::BiLevel) at = 2;
        if (at <= rank) break;
        rank = at;
        ++held;
    }
    for (int i = 0; i < held; ++i) {
        const BlipEffect &e = listed[i];
        switch (e.kind) {
        case BlipEffect::ColorChange:
            hasTransparentColor = true;
            transparentColor = QColor(e.color.red(), e.color.green(), e.color.blue());
            break;
        case BlipEffect::Luminance:
            brightness = std::clamp(e.brightness, -1.0, 1.0) * 100;
            contrast = std::clamp(e.contrast, -1.0, 1.0) * 100;
            break;
        case BlipEffect::Grayscale: recolor = Grayscale; break;
        default:
            recolor = BlackWhite;
            blackWhiteLevel = e.threshold;
            break;
        }
    }
    blipEffects = listed.mid(held);
}

QVector<ImgEffect> PictureItem::imgEffects() const
{
    QVector<ImgEffect> out;
    for (const KeptBlipExtension &k : keptBlip)
        for (const ImgEffect &e : artisticImgEffectsIn(k.xml))
            if (out.size() < kMaxImgEffects) out.append(e);
    return out;
}

QJsonObject PictureItem::toJson() const
{
    QJsonObject o = Item::toJson();
    if (!imageId.isEmpty()) o["image"] = imageId;
    o["imgRect"] = rectJson(imgRect);
    if (maskShape != QLatin1String("rect")) o["mask"] = maskShape;
    if (brightness) o["brightness"] = brightness;
    if (contrast) o["contrast"] = contrast;
    if (recolor) { o["recolor"] = int(recolor); o["recolorColor"] = recolorColor.toString(); }
    if (hasTransparentColor) o["transparentColor"] = transparentColor.name();
    if (transparency) o["transparency"] = transparency;
    if (blackWhiteLevel != 0.5) o["bwLevel"] = blackWhiteLevel;
    if (!blipEffects.isEmpty()) o["effects"] = blipEffectsToJson(blipEffects);
    if (removal.isValid()) o["removal"] = removal.toJson();
    if (!keptBlip.isEmpty()) {
        QJsonArray kept;
        for (const KeptBlipExtension &k : keptBlip) {
            QJsonArray parts;
            for (const KeptBlipExtension::Part &part : k.parts)
                parts.append(QJsonObject{{"data", QString::fromLatin1(part.bytes.toBase64())}, {"type", part.contentType}, {"rel", part.relationType}, {"ext", part.extension}});
            kept.append(QJsonObject{{"xml", k.xml}, {"parts", parts}});
        }
        o["keptBlip"] = kept;
    }
    if (!caption.isEmpty()) o["caption"] = caption;
    if (!chartXml.isEmpty()) {
        o["chart"] = QString::fromLatin1(chartXml.toBase64());
        o["chartSize"] = QJsonArray{chartSize.width(), chartSize.height()};
        if (!chartLook.isEmpty()) o["chartLook"] = chartLook;
    }
    if (!mediaKind.isEmpty()) {
        o["mediaKind"] = mediaKind;
        if (!mediaId.isEmpty()) o["media"] = mediaId;
        if (!mediaLink.isEmpty()) o["mediaLink"] = mediaLink;
        if (mediaTrimStart || mediaTrimEnd) o["mediaTrim"] = QJsonArray{mediaTrimStart, mediaTrimEnd};
        if (mediaFadeIn || mediaFadeOut) o["mediaFade"] = QJsonArray{mediaFadeIn, mediaFadeOut};
        if (!mediaCaptions.isEmpty()) {
            QJsonArray tracks;
            for (const Caption &c : mediaCaptions) tracks.append(QJsonObject{{"lang", c.language}, {"media", c.mediaId}});
            o["captions"] = tracks;
        }
    }
    return o;
}

void PictureItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    imageId = o["image"].toString();
    imgRect = rectFrom(o["imgRect"]);
    if (imgRect.isNull()) imgRect = QRectF(0, 0, rect.width(), rect.height());
    maskShape = o["mask"].toString(QStringLiteral("rect"));
    brightness = o["brightness"].toDouble();
    contrast = o["contrast"].toDouble();
    recolor = Recolor(o["recolor"].toInt());
    recolorColor = ColorRef::fromString(o["recolorColor"].toString());
    hasTransparentColor = o.contains("transparentColor");
    transparentColor = QColor(o["transparentColor"].toString());
    transparency = o["transparency"].toDouble();
    blackWhiteLevel = o["bwLevel"].toDouble(0.5);
    blipEffects = blipEffectsFromJson(o["effects"].toArray());
    removal = BackgroundRemoval::fromJson(o["removal"].toObject());
    keptBlip.clear();
    {
        // (the most one picture keeps, as when it is read from a presentation file)
        qint64 room = kMaxKeptBlipBytes;
        const QJsonArray kept = o["keptBlip"].toArray();
        for (int i = 0; i < kept.size() && i < kMaxKeptBlipExtensions; ++i) {
            KeptBlipExtension k;
            k.xml = kept.at(i).toObject()["xml"].toString();
            const QJsonArray parts = kept.at(i).toObject()["parts"].toArray();
            bool ok = !k.xml.isEmpty() && k.xml.size() <= kMaxKeptBlipXml && parts.size() <= kMaxKeptBlipParts;
            for (int j = 0; ok && j < parts.size(); ++j) {
                const QJsonObject po = parts.at(j).toObject();
                const QString coded = po["data"].toString();
                if (qint64(coded.size()) / 4 * 3 > room) { ok = false; break; }
                KeptBlipExtension::Part part{QByteArray::fromBase64(coded.toLatin1()), po["type"].toString(), po["rel"].toString(), po["ext"].toString().left(16)};
                room -= part.bytes.size();
                ok = !part.bytes.isEmpty() && !part.contentType.isEmpty() && !part.relationType.isEmpty();
                k.parts.append(part);
            }
            if (ok) keptBlip.append(k);
        }
    }
    caption = o["caption"].toString();
    // (A part is the text's size less its coding: one past the most is not decoded.)
    const QString coded = o["chart"].toString();
    chartXml = coded.size() <= kMaxChartPartBytes / 3 * 4 + 8 ? QByteArray::fromBase64(coded.toLatin1()) : QByteArray();
    chartLook = chartXml.isEmpty() ? QJsonObject() : o["chartLook"].toObject();
    chartSize = chartXml.isEmpty() ? QSizeF() : QSizeF(o["chartSize"].toArray().at(0).toDouble(), o["chartSize"].toArray().at(1).toDouble());
    mediaKind = o["mediaKind"].toString();
    mediaId = o["media"].toString();
    mediaLink = o["mediaLink"].toString();
    const QJsonArray trim = o["mediaTrim"].toArray(), fade = o["mediaFade"].toArray();
    mediaTrimStart = trim.at(0).toInt();
    mediaTrimEnd = trim.at(1).toInt();
    mediaFadeIn = fade.at(0).toInt();
    mediaFadeOut = fade.at(1).toInt();
    mediaCaptions.clear();
    const QJsonArray tracks = o["captions"].toArray();
    for (int i = 0; i < tracks.size() && i < kMaxMediaCaptions; ++i)
        if (const QJsonObject t = tracks.at(i).toObject(); !t["media"].toString().isEmpty()) mediaCaptions.push_back({t["lang"].toString(), t["media"].toString()});
}

// ---------- ShapeItem ----------
ShapeItem::ShapeItem()
{
    fill = Fill::solid(ColorRef::scheme(Accent1));
    stroke = Stroke::line(ColorRef::scheme(Accent1, 0, 25), 1);
}

ItemPtr ShapeItem::clone() const
{
    auto c = std::make_shared<ShapeItem>(*this);
    c->copyBase(*this);
    return c;
}

void ShapeItem::resized(const QSizeF &before)
{
    if (before.width() <= 0 || before.height() <= 0) return;
    const double kx = rect.width() / before.width(), ky = rect.height() / before.height();
    if (kx == 1 && ky == 1) return;
    if (!customPath.isEmpty()) customPath = QTransform::fromScale(kx, ky).map(customPath);
    if (isArt()) stroke.width *= std::sqrt(kx * ky);
}

void ShapeItem::scaleInto(const QRectF &from, const QRectF &to)
{
    const QSizeF before = rect.size();
    Item::scaleInto(from, to);
    resized(before);
}

static QJsonArray pathJson(const QPainterPath &p)
{
    QJsonArray a;
    for (int i = 0; i < p.elementCount(); ++i) {
        const auto e = p.elementAt(i);
        a.append(QJsonArray{int(e.type), e.x, e.y});
    }
    return a;
}

static QPainterPath pathFrom(const QJsonArray &a)
{
    QPainterPath p;
    for (int i = 0; i < a.size(); ++i) {
        const auto e = a[i].toArray();
        const int t = e[0].toInt();
        const QPointF pt(sane(e[1].toDouble()), sane(e[2].toDouble()));
        if (t == QPainterPath::MoveToElement) p.moveTo(pt);
        else if (t == QPainterPath::LineToElement) p.lineTo(pt);
        else if (t == QPainterPath::CurveToElement && i + 2 < a.size()) {
            const auto c2 = a[i + 1].toArray(), c3 = a[i + 2].toArray();
            p.cubicTo(pt, QPointF(sane(c2[1].toDouble()), sane(c2[2].toDouble())), QPointF(sane(c3[1].toDouble()), sane(c3[2].toDouble())));
            i += 2;
        }
    }
    return p;
}

QJsonObject ShapeItem::toJson() const
{
    QJsonObject o = Item::toJson();
    o["shape"] = shape;
    if (!adj.isEmpty()) {
        QJsonArray a;
        for (double v : adj) a.append(v);
        o["adj"] = a;
    }
    o["adjModel"] = 3;
    if (!customPath.isEmpty()) o["path"] = pathJson(customPath);
    // Overlapping outlines fill by winding (as SVG does by default).
    if (!customPath.isEmpty() && customPath.fillRule() == Qt::WindingFill) o["winding"] = true;
    if (!gluePoints.isEmpty()) {
        QJsonArray g;
        for (const QPointF &q : gluePoints) g.append(QJsonArray{q.x(), q.y()});
        o["glue"] = g;
    }
    if (noWrap) o["noWrap"] = true;
    if (centerBlock) o["ctrBlock"] = true;
    if (columns > 1) {
        o["columns"] = columns;
        o["columnGap"] = columnGap;
    }
    if (growsBox) o["growsBox"] = true;
    if (wordsUpright) o["wordsUpright"] = true;
    if (vertical) o["vertical"] = true;
    if (turnedBack) o["turnedBack"] = true;
    if (!keptVert.isEmpty()) o["keptVert"] = keptVert;
    if (bestFit) o["bestFit"] = true;
    if (fitAsStored) o["fitStored"] = true;
    if (shrinks) {
        o["shrinks"] = true;
        if (fitScale != 1.0) o["fitScale"] = fitScale;
        if (fitLineCut != 0) o["fitLineCut"] = fitLineCut;
    }
    if (!storyId.isEmpty()) o["story"] = storyId;
    // A shape with no text yet keeps where its text will sit, when that isn't where a new shape's goes.
    static const ShapeItem plain;
    if (!storyId.isEmpty() || insets != plain.insets || valign != plain.valign) {
        o["insets"] = marginsJson(insets);
        if (!textArea.isNull()) o["textArea"] = marginsJson(textArea);
        o["valign"] = int(valign);
    }
    return o;
}

void ShapeItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    shape = o["shape"].toString(QStringLiteral("rect"));
    adj.clear();
    for (const auto &v : o["adj"].toArray()) adj.push_back(v.toDouble());
    // (A save from before "adjModel" 2 holds the old library's meanings, and a save of 2 the ones of 0.42.)
    if (const int model = o["adjModel"].toInt(); model < 3) adj = model < 2 ? adjFromOldLibrary(shape, rect.size(), adj) : adjFromModel2Library(shape, rect.size(), adj);
    // A corner radius is a share of the shorter side, from none to half (a file may say anything).
    if (hasCornerRadius(shape) && !adj.isEmpty()) adj[0] = std::isfinite(adj[0]) ? std::clamp(adj[0], 0.0, 0.5) : 0;
    customPath = pathFrom(o["path"].toArray());
    if (o["winding"].toBool()) customPath.setFillRule(Qt::WindingFill);
    gluePoints.clear();
    for (const auto &v : o["glue"].toArray()) {
        const QJsonArray q = v.toArray();
        if (gluePoints.size() >= kMostGluePoints) break;
        if (q.size() == 2 && std::isfinite(q[0].toDouble()) && std::isfinite(q[1].toDouble())) gluePoints.push_back(QPointF(std::clamp(q[0].toDouble(), 0.0, 1.0), std::clamp(q[1].toDouble(), 0.0, 1.0)));
    }
    storyId = o["story"].toString();
    insets = marginsFrom(o["insets"], insets);
    textArea = o.contains("textArea") ? marginsFrom(o["textArea"], QMarginsF()) : QMarginsF();
    valign = VAlign(std::clamp(o["valign"].toInt(int(VAlign::Middle)), 0, int(VAlign::Bottom)));
    noWrap = o["noWrap"].toBool();
    centerBlock = o["ctrBlock"].toBool();
    wordsUpright = o["wordsUpright"].toBool();
    columns = std::clamp(o["columns"].toInt(1), 1, 16);
    columnGap = std::clamp(o["columnGap"].toDouble(), 0.0, 1000.0);
    shrinks = o["shrinks"].toBool();
    growsBox = o["growsBox"].toBool();
    vertical = o["vertical"].toBool();
    turnedBack = o["turnedBack"].toBool();
    keptVert = o["keptVert"].toString().left(32);
    bestFit = o["bestFit"].toBool();
    fitAsStored = o["fitStored"].toBool();
    fitScale = o["fitScale"].toDouble(1.0);
    fitLineCut = o["fitLineCut"].toDouble();
}

// ---------- LineItem ----------
LineItem::LineItem()
{
    stroke = Stroke::line(ColorRef::scheme(Main), 1);
    wrap.mode = Wrap::None;
    syncRect();
}

ItemPtr LineItem::clone() const
{
    auto c = std::make_shared<LineItem>(*this);
    c->copyBase(*this);
    return c;
}

void LineItem::syncRect()
{
    rect = bounds();
    rotation = 0;
}

QVector<QPointF> LineItem::routePoints() const
{
    if (route == Straight) return {p1, p2};
    const QPointF d = p2 - p1;
    // Both ends level: out, across at the bend, and in (an S for a curve).
    if (!startVertical && !endVertical) {
        const double x = p1.x() + bend * d.x();
        return {p1, {x, p1.y()}, {x, p2.y()}, p2};
    }
    if (startVertical && endVertical) {
        const double y = p1.y() + bend * d.y();
        return {p1, {p1.x(), y}, {p2.x(), y}, p2};
    }
    // One end level, the other upright: a single corner (a quarter curve).
    const QPointF corner = startVertical ? QPointF(p1.x(), p2.y()) : QPointF(p2.x(), p1.y());
    if (route == Elbow) return {p1, corner, p2};
    const double k = 0.5523;
    return {p1, p1 + (corner - p1) * k, p2 + (corner - p2) * k, p2};
}

QPainterPath LineItem::path() const
{
    const QVector<QPointF> pts = routePoints();
    QPainterPath p(pts.first());
    if (route == Curved && pts.size() == 4) p.cubicTo(pts[1], pts[2], pts[3]);
    else for (int i = 1; i < pts.size(); ++i) p.lineTo(pts[i]);
    return p;
}

QRectF LineItem::bounds() const
{
    if (route == Straight) return QRectF(p1, p2).normalized();
    return path().boundingRect().united(QRectF(p1, p2).normalized());
}
void LineItem::moveBy(double dx, double dy) { p1 += QPointF(dx, dy); p2 += QPointF(dx, dy); syncRect(); }

void LineItem::scaleInto(const QRectF &from, const QRectF &to)
{
    auto m = [&](QPointF p) {
        const double sx = from.width() > 0 ? to.width() / from.width() : 1, sy = from.height() > 0 ? to.height() / from.height() : 1;
        return QPointF(to.left() + (p.x() - from.left()) * sx, to.top() + (p.y() - from.top()) * sy);
    };
    p1 = m(p1); p2 = m(p2);
    syncRect();
}

void LineItem::rotateAround(double deg, const QPointF &c)
{
    QTransform t;
    t.translate(c.x(), c.y());
    t.rotate(deg);
    t.translate(-c.x(), -c.y());
    p1 = t.map(p1); p2 = t.map(p2);
    // A quarter turn makes level ends upright and upright ends level.
    if (std::abs(std::remainder(deg, 180.0)) > 45) {
        startVertical = !startVertical;
        endVertical = !endVertical;
    }
    syncRect();
}

QJsonObject LineItem::toJson() const
{
    QJsonObject o = Item::toJson();
    o["p1"] = QJsonArray{p1.x(), p1.y()};
    o["p2"] = QJsonArray{p2.x(), p2.y()};
    if (route != Straight) {
        o["route"] = route == Elbow ? QStringLiteral("elbow") : QStringLiteral("curved");
        if (bend != 0.5) o["bend"] = bend;
    }
    if (startVertical) o["startVertical"] = true;
    if (endVertical) o["endVertical"] = true;
    auto glue = [&](const char *key, const Glue &g) {
        // (An end whose number is still a side, one not read as part of a document, is written as it was read.)
        if (!g.id.isEmpty()) {
            QJsonObject e{{"id", g.id}, {"site", g.site}};
            if (!g.sideNumber) e["model"] = 2;
            o[QLatin1String(key)] = e;
        }
    };
    glue("startGlue", start);
    glue("endGlue", end);
    return o;
}

void LineItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    const auto a = o["p1"].toArray(), b = o["p2"].toArray();
    p1 = QPointF(a[0].toDouble(), a[1].toDouble());
    p2 = QPointF(b[0].toDouble(), b[1].toDouble());
    const QString r = o["route"].toString();
    route = r == QLatin1String("elbow") ? Elbow : r == QLatin1String("curved") ? Curved : Straight;
    bend = o["bend"].toDouble(0.5);
    startVertical = o["startVertical"].toBool();
    endVertical = o["endVertical"].toBool();
    auto glue = [&](const char *key) {
        const QJsonObject g = o[QLatin1String(key)].toObject();
        // (A save from before the sites were counted the standard's way has no "model": its number is a side.)
        return Glue{g["id"].toString(), g["site"].toInt(-1), !g.contains(QLatin1String("model"))};
    };
    start = glue("startGlue");
    end = glue("endGlue");
    syncRect();
}

// ---------- TableItem ----------
TableItem::TableItem() { wrap.mode = Wrap::Square; }

ItemPtr TableItem::clone() const
{
    auto c = std::make_shared<TableItem>(*this);
    c->copyBase(*this);
    return c;   // caller copies cell stories
}

QRectF TableItem::cellRect(int r, int c) const
{
    double x = 0, y = 0;
    for (int i = 0; i < c; ++i) x += colW[i];
    for (int i = 0; i < r; ++i) y += rowH[i];
    const auto &cl = cell(r, c);
    double w = 0, h = 0;
    // Spans are counted from the cell and cut at the table's edge (c + span could overflow).
    for (int i = c; i < cols && i - c < cl.colSpan; ++i) w += colW[i];
    for (int i = r; i < rows && i - r < cl.rowSpan; ++i) h += rowH[i];
    return QRectF(x, y, w, h);
}

QPolygonF TableCell::halfShape(int half, const QSizeF &size) const
{
    const QPointF tl(0, 0), tr(size.width(), 0), bl(0, size.height()), br(size.width(), size.height());
    if (diagonal == 1) return half ? QPolygonF{tl, tr, br} : QPolygonF{tl, bl, br};   // \: upper right, lower left
    return half ? QPolygonF{tr, br, bl} : QPolygonF{tl, tr, bl};                        // /: lower right, upper left
}

int TableCell::halfAt(const QPointF &pt, const QSizeF &size) const
{
    if (!diagonal || size.width() <= 0 || size.height() <= 0) return 0;
    const double u = pt.x() / size.width(), v = pt.y() / size.height();
    if (diagonal == 1) return v > u ? 0 : 1;
    return u + v < 1 ? 0 : 1;
}

void TableItem::cellAt(const QPointF &local, int *row, int *col) const
{
    if (rows <= 0 || cols <= 0) {   // no cell to be near
        *row = *col = 0;
        return;
    }
    int rr = 0, cc = 0;
    double acc = 0;
    for (cc = 0; cc < cols - 1 && local.x() >= acc + colW[cc]; ++cc) acc += colW[cc];
    acc = 0;
    for (rr = 0; rr < rows - 1 && local.y() >= acc + rowH[rr]; ++rr) acc += rowH[rr];
    // Under a merged cell: the cell it belongs to.
    for (int r = 0; r <= rr; ++r)
        for (int c = 0; c <= cc; ++c) {
            const TableCell &cl = cell(r, c);
            if (!cl.covered && r + cl.rowSpan > rr && c + cl.colSpan > cc) { *row = r; *col = c; return; }
        }
    *row = rr;
    *col = cc;
}

CellRange TableItem::cellsBetween(int r0, int c0, int r1, int c1) const
{
    if (rows <= 0 || cols <= 0) return CellRange();
    CellRange g;
    g.r0 = std::clamp(std::min(r0, r1), 0, rows - 1);
    g.r1 = std::clamp(std::max(r0, r1), 0, rows - 1);
    g.c0 = std::clamp(std::min(c0, c1), 0, cols - 1);
    g.c1 = std::clamp(std::max(c0, c1), 0, cols - 1);
    for (bool grew = true; grew;) {
        grew = false;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) {
                const TableCell &cl = cell(r, c);
                if (cl.covered) continue;
                const int rEnd = std::min(rows, r + cl.rowSpan) - 1, cEnd = std::min(cols, c + cl.colSpan) - 1;
                if (r > g.r1 || rEnd < g.r0 || c > g.c1 || cEnd < g.c0) continue;   // clear of the block
                if (r >= g.r0 && rEnd <= g.r1 && c >= g.c0 && cEnd <= g.c1) continue;   // already whole in it
                g.r0 = std::min(g.r0, r);
                g.r1 = std::max(g.r1, rEnd);
                g.c0 = std::min(g.c0, c);
                g.c1 = std::max(g.c1, cEnd);
                grew = true;
            }
    }
    return g;
}

void TableItem::syncRect()
{
    double w = 0, h = 0;
    for (double v : colW) w += v;
    for (double v : rowH) h += v;
    rect.setSize(QSizeF(w, h));
}

void TableItem::scaleInto(const QRectF &from, const QRectF &to)
{
    const QSizeF before = rect.size();
    Item::scaleInto(from, to);
    const double kx = rect.width() / before.width(), ky = rect.height() / before.height();
    for (double &w : colW) w *= kx;
    for (double &h : rowH) h *= ky;
}

static QJsonObject borderJson(const CellBorder &b)
{
    QJsonObject o;
    if (!b.top.isNone()) o["t"] = b.top.toJson();
    if (!b.bottom.isNone()) o["b"] = b.bottom.toJson();
    if (!b.left.isNone()) o["l"] = b.left.toJson();
    if (!b.right.isNone()) o["r"] = b.right.toJson();
    return o;
}

QJsonObject TableItem::toJson() const
{
    QJsonObject o = Item::toJson();
    o["rows"] = rows;
    o["cols"] = cols;
    QJsonArray cw, rh, cs;
    for (double v : colW) cw.append(v);
    for (double v : rowH) rh.append(v);
    for (const auto &c : cells) {
        QJsonObject co{{"story", c.storyId}};
        if (!c.storyId2.isEmpty()) co["story2"] = c.storyId2;
        if (c.fill.type != Fill::NoFill) co["fill"] = c.fill.toJson();
        if (c.rowSpan > 1) co["rs"] = c.rowSpan;
        if (c.colSpan > 1) co["cs"] = c.colSpan;
        if (c.covered) co["covered"] = true;
        if (c.diagonal) {
            co["diag"] = c.diagonal;
            co["diagLine"] = c.diagonalLine.isNone() ? QJsonObject() : c.diagonalLine.toJson();
        }
        if (c.valign != VAlign::Top) co["valign"] = int(c.valign);
        if (c.vertical) co["vertical"] = true;
        if (!c.hyphenate) co["hyph"] = false;
        if (std::abs(c.hyphenZone - 18) > 1e-6) co["hyphZone"] = c.hyphenZone;
        co["margins"] = marginsJson(c.margins);
        const auto b = borderJson(c.border);
        if (!b.isEmpty()) co["border"] = b;
        if (!c.keptCell3D.isEmpty()) co["k3d"] = c.keptCell3D;
        cs.append(co);
    }
    o["colW"] = cw;
    o["rowH"] = rh;
    o["cells"] = cs;
    if (!format.isEmpty()) o["format"] = format;
    o["grow"] = growToFit;
    if (lockSize) o["lockSize"] = true;
    o["header"] = header;
    o["banded"] = banded;
    if (totalRow) o["totalRow"] = true;
    if (firstCol) o["firstCol"] = true;
    if (lastCol) o["lastCol"] = true;
    if (bandedCols) o["bandedCols"] = true;
    return o;
}

void TableItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    // Twice the other program's largest table: more is a damaged file, and
    // rows x cols cells are made below. A table has a row and a column at least.
    rows = std::clamp(o["rows"].toInt(), 1, kMaxTableRowsOrColumns);
    cols = std::clamp(o["cols"].toInt(), 1, kMaxTableRowsOrColumns);
    colW.clear(); rowH.clear(); cells.clear();
    for (const auto &v : o["colW"].toArray()) colW.push_back(v.toDouble());
    for (const auto &v : o["rowH"].toArray()) rowH.push_back(v.toDouble());
    for (const auto &v : o["cells"].toArray()) {
        const auto co = v.toObject();
        TableCell c;
        c.storyId = co["story"].toString();
        c.storyId2 = co["story2"].toString();
        c.fill = Fill::fromJson(co["fill"].toObject());
        // A damaged file's span stops at the table's last row and column.
        const int index = int(cells.size());
        c.rowSpan = std::clamp(co["rs"].toInt(1), 1, std::max(1, rows - (cols > 0 ? index / cols : 0)));
        c.colSpan = std::clamp(co["cs"].toInt(1), 1, std::max(1, cols - (cols > 0 ? index % cols : 0)));
        c.covered = co["covered"].toBool();
        c.diagonal = std::clamp(co["diag"].toInt(), 0, 2);   // 0 none, 1 down, 2 up
        c.valign = VAlign(co["valign"].toInt());
        c.vertical = co["vertical"].toBool();
        c.hyphenate = co["hyph"].toBool(true);
        c.hyphenZone = co["hyphZone"].toDouble(18);
        c.margins = marginsFrom(co["margins"], c.margins);
        c.keptCell3D = co["k3d"].toString();
        const auto b = co["border"].toObject();
        c.border.top = Stroke::fromJson(b["t"].toObject());
        c.border.bottom = Stroke::fromJson(b["b"].toObject());
        c.border.left = Stroke::fromJson(b["l"].toObject());
        c.border.right = Stroke::fromJson(b["r"].toObject());
        // Older files drew a diagonal with the cell's top border, or a thin line in the main color.
        if (c.diagonal)
            c.diagonalLine = co.contains("diagLine") ? Stroke::fromJson(co["diagLine"].toObject())
                                                     : (c.border.top.isNone() ? Stroke::line(ColorRef::scheme(Main), 0.75) : c.border.top);
        cells.push_back(c);
    }
    cells.resize(rows * cols);
    colW.resize(cols);
    rowH.resize(rows);
    format = o["format"].toString();
    growToFit = o["grow"].toBool(true);
    lockSize = o["lockSize"].toBool();
    header = o["header"].toBool(true);
    banded = o["banded"].toBool(true);
    totalRow = o["totalRow"].toBool();
    firstCol = o["firstCol"].toBool();
    lastCol = o["lastCol"].toBool();
    bandedCols = o["bandedCols"].toBool();
}

// ---------- TextArtItem ----------
TextArtItem::TextArtItem()
{
    text = QCoreApplication::translate("Core", "Your Text Here");
    fill = Fill::solid(ColorRef::scheme(Accent1));
    stroke = Stroke::none();
    wrap.mode = Wrap::Square;
    lockAspect = true;
}

ItemPtr TextArtItem::clone() const
{
    auto c = std::make_shared<TextArtItem>(*this);
    c->copyBase(*this);
    return c;
}

QJsonObject TextArtItem::toJson() const
{
    QJsonObject o = Item::toJson();
    o["text"] = text;
    o["font"] = font;
    if (bold) o["bold"] = true;
    if (italic) o["italic"] = true;
    o["size"] = size;
    if (evenHeight) o["even"] = true;
    if (vertical) o["vertical"] = true;
    o["spacing"] = spacing;
    o["align"] = align;
    o["transform"] = transform_;
    o["adj"] = transformAdj;
    if (!styleId.isEmpty()) o["style"] = styleId;
    return o;
}

void TextArtItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    text = o["text"].toString();
    font = o["font"].toString(font);
    bold = o["bold"].toBool();
    italic = o["italic"].toBool();
    size = o["size"].toDouble(36);
    evenHeight = o["even"].toBool();
    vertical = o["vertical"].toBool();
    spacing = o["spacing"].toDouble(1.0);
    align = o["align"].toInt(1);
    transform_ = o["transform"].toString(QStringLiteral("plain"));
    transformAdj = o["adj"].toDouble(0.5);
    styleId = o["style"].toString();
}

// ---------- EquationItem ----------
EquationItem::EquationItem()
{
    fill = Fill::solid(ColorRef::scheme(Main));
    stroke = Stroke::none();
    wrap.mode = Wrap::Square;
    lockAspect = true;
}

ItemPtr EquationItem::clone() const
{
    auto c = std::make_shared<EquationItem>(*this);
    c->copyBase(*this);
    return c;
}

QJsonObject EquationItem::toJson() const
{
    QJsonObject o = Item::toJson();
    if (!linear.isEmpty()) o["linear"] = linear;
    o["markup"] = QString::fromUtf8(markup);
    if (linearForm) o["linearForm"] = true;
    o["size"] = size;
    return o;
}

void EquationItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    linear = o["linear"].toString();
    markup = o["markup"].toString().left(1 << 20).toUtf8();
    linearForm = o["linearForm"].toBool();
    size = std::clamp(o["size"].toDouble(24), 1.0, 1000.0);
}

// ---------- GroupItem ----------
GroupItem::GroupItem() { wrap.mode = Wrap::Square; }

ItemPtr GroupItem::clone() const
{
    auto g = std::make_shared<GroupItem>();
    g->copyBase(*this);
    for (const auto &c : children) g->children.push_back(c->clone());
    g->barcode = barcode;
    return g;
}

QRectF GroupItem::bounds() const { return unionBounds(children); }

void GroupItem::moveBy(double dx, double dy)
{
    for (auto &c : children) c->moveBy(dx, dy);
    syncRect();
}

void GroupItem::scaleInto(const QRectF &from, const QRectF &to)
{
    for (auto &c : children) c->scaleInto(from, to);
    syncRect();
}

void GroupItem::rotateAround(double deg, const QPointF &c)
{
    for (auto &ch : children) ch->rotateAround(deg, c);
    syncRect();
}

QJsonObject GroupItem::toJson() const
{
    QJsonObject o = Item::toJson();
    QJsonArray a;
    for (const auto &c : children) a.append(c->toJson());
    o["children"] = a;
    if (!barcode.isEmpty()) o["barcode"] = barcode;
    return o;
}

void GroupItem::fromJson(const QJsonObject &o)
{
    Item::fromJson(o);
    children.clear();
    for (const auto &v : o["children"].toArray())
        if (auto it = Item::fromJsonAny(v.toObject())) children.push_back(it);
    barcode = o["barcode"].toObject();
    syncRect();
}

// The outline an object of a shape is drawn in, where it may reach outside its frame: edited points or a file's own outline (any shape), and the drawing of a preset callout (its pointer
// or its line). No other preset does, so no other is drawn here.
static bool reachingOutline(const Item &it, QPainterPath *path)
{
    const QString *name = nullptr;
    const QVector<double> *adj = nullptr;
    const QPainterPath *custom = nullptr;
    if (it.type() == ItemType::Shape) {
        const auto &s = static_cast<const ShapeItem &>(it);
        name = &s.shape, adj = &s.adj, custom = &s.customPath;
    } else if (it.type() == ItemType::Text) {
        const auto &t = static_cast<const TextItem &>(it);
        name = &t.shape, adj = &t.adj, custom = &t.customPath;
    } else {
        return false;
    }
    if (!custom->isEmpty()) {
        *path = *custom;
        return true;
    }
    const ShapeDef *d = name->isEmpty() ? nullptr : shapeDef(*name);
    if (!d || d->category != QLatin1String("Callouts")) return false;
    *path = shapePath(*name, it.rect.size(), *adj);
    return true;
}

QRectF localReach(const Item &it)
{
    const QRectF frame(QPointF(0, 0), it.rect.size());
    QPainterPath path;
    return reachingOutline(it, &path) ? frame.united(path.boundingRect()) : frame;
}

QRectF pageReach(const Item &it)
{
    QPainterPath path;
    if (!reachingOutline(it, &path)) return it.bounds();
    return it.transform().map(QPolygonF(QRectF(QPointF(0, 0), it.rect.size()).united(path.boundingRect()))).boundingRect();
}

bool reachesPoint(const Item &it, const QPointF &page)
{
    const QPointF local = it.transform().inverted().map(page);
    if (QRectF(QPointF(0, 0), it.rect.size()).contains(local)) return true;
    QPainterPath path;
    return reachingOutline(it, &path) && path.boundingRect().contains(local) && path.contains(local);
}

void remapGlue(const ItemList &items, const QHash<QString, QString> &ids)
{
    walkItems(items, [&](const ItemPtr &it) {
        if (it->type() != ItemType::Line) return;
        auto *l = static_cast<LineItem *>(it.get());
        for (LineItem::Glue *g : {&l->start, &l->end})
            if (!g->id.isEmpty()) *g = ids.contains(g->id) ? LineItem::Glue{ids.value(g->id), g->site, g->sideNumber} : LineItem::Glue();
    });
}

} // namespace jp
