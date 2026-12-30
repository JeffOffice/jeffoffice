#include "app/picturetools.h"

#include "app/clipboardpicture.h"
#include "app/formatpresets.h"
#include "app/icons.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "core/picturestyles.h"
#include "core/removebg.h"
#include "app/plaintext.h"
#include "core/workthread.h"
#include "office/drawingml_write.h"
#include "render/shapes.h"
#include "render/pictureguard.h"
#include "render/renderer.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QHash>
#include <QLinearGradient>
#include <QPainter>
#include <QEventLoop>
#include <QProgressDialog>
#include <QWidgetAction>
#include <atomic>
#include <cmath>

namespace jp {

namespace {

// The sample picture the tiles show: sky, a sun, and two hills, so that a crop, a border, a bevel, and a turn all show.
QImage samplePicture()
{
    QImage img(160, 112, QImage::Format_ARGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient sky(0, 0, 0, img.height());
    sky.setColorAt(0, QColor(88, 148, 214));
    sky.setColorAt(1, QColor(206, 228, 244));
    p.fillRect(img.rect(), sky);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 214, 92));
    p.drawEllipse(QPointF(118, 30), 15, 15);
    p.setBrush(QColor(74, 144, 92));
    p.drawEllipse(QPointF(40, 128), 90, 54);
    p.setBrush(QColor(46, 108, 72));
    p.drawEllipse(QPointF(128, 140), 80, 50);
    return img;
}

bool holdsPicture(const Item *it)
{
    const auto *p = dynamic_cast<const PictureItem *>(it);
    return p && !p->imageId.isEmpty() && p->mediaKind.isEmpty() && p->chartXml.isEmpty();
}

} // namespace

QPixmap pictureStylePixmap(int k, const ColorScheme &scheme, const QSize &tile, const QImage &given)
{
    // A picture of the size a slide's would be (200 by 140 points) is drawn small, so that a border, a blur, and a bevel are as thick in the tile as they are in use.
    double kWidth = 200, kHeight = 140;
    const double ratio = 2;
    Document doc;
    doc.colors = scheme;
    const QImage sample = given.isNull() ? samplePicture() : given;
    if (!given.isNull()) {
        // (A picture given keeps its shape inside the same box.)
        const double fit = std::min(kWidth / sample.width(), kHeight / sample.height());
        kWidth = std::max(1.0, sample.width() * fit);
        kHeight = std::max(1.0, sample.height() * fit);
    }
    QByteArray bytes;
    {
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        sample.save(&buffer, "PNG");
    }
    PictureItem pic;
    pic.imageId = doc.addImage(bytes, QStringLiteral("png"), QString(), sample);
    pic.rect = QRectF(0, 0, kWidth, kHeight);
    pic.imgRect = pic.rect;
    if (k >= 0) applyPictureStyle(&pic, k);
    QPixmap pm((tile * ratio));
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(ratio);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double scale = std::min(tile.width() * 0.70 / kWidth, tile.height() * 0.62 / kHeight);
    p.translate((tile.width() - kWidth * scale) / 2, tile.height() * 0.07);
    p.scale(scale, scale);
    PaintContext ctx;
    ctx.doc = &doc;
    Renderer::paintItem(&p, ctx, pic);
    return pm;
}

QVector<GalleryItem> pictureStyleItems(const ColorScheme &scheme, const QSize &tile, const QImage &sample)
{
    // The tiles are drawn once for a set of colors (and the names are as the language was when they were made).
    static QHash<QString, QVector<GalleryItem>> made;
    QString key = QStringLiteral("%1x%2").arg(tile.width()).arg(tile.height()) + QCoreApplication::translate("jp::PictureTools", "Picture Style");
    for (const QColor &c : scheme.c) key += c.name(QColor::HexRgb);
    if (!sample.isNull()) key += QStringLiteral("|%1").arg(sample.cacheKey());
    const auto it = made.constFind(key);
    if (it != made.constEnd()) return *it;
    QVector<GalleryItem> items;
    for (int k = 0; k < pictureStyleCount(); ++k) items << GalleryItem{QString::number(k), pictureStyleName(k), QIcon(pictureStylePixmap(k, scheme, tile, sample)), QString()};
    if (made.size() > 16) made.clear();
    made.insert(key, items);
    return items;
}

void applyPictureStyleToSelection(Editor *ed, int k)
{
    if (!ed || k < 0 || k >= pictureStyleCount()) return;
    ed->forEachSelected(QCoreApplication::translate("jp::PictureTools", "Picture Style"), [k](Item *it) {
        if (holdsPicture(it)) applyPictureStyle(static_cast<PictureItem *>(it), k);
    });
}

bool resetSelectedPictures(Editor *ed, bool andSize)
{
    if (!ed) return false;
    bool any = false;
    for (const Item *it : ed->selectedItems()) any = any || holdsPicture(it);
    if (!any) return false;
    ed->cancelRemoveBackgroundFor(ed->selection());   // (work still going on for the picture would put its answer back after the reset)
    ed->forEachSelected(andSize ? QCoreApplication::translate("jp::PictureTools", "Reset Picture & Size") : QCoreApplication::translate("jp::PictureTools", "Reset Picture"), [ed, andSize](Item *it) {
        if (holdsPicture(it)) resetPictureLook(static_cast<PictureItem *>(it), ed->doc()->imageSize(static_cast<PictureItem *>(it)->imageId), andSize);
    });
    return true;
}

bool changePictureTo(Editor *ed, const QString &pictureIdIn, const QString &imageId)
{
    if (!ed) return false;
    const QString pictureId = pictureIdIn;   // (a copy: the caller may hold the id of the picture itself, which the mode's end replaces)
    ed->cancelRemoveBackgroundFor({pictureId});   // (work still going on for the old picture would put its mask on the new one; first, as it takes the document's items back)
    auto *pic = dynamic_cast<PictureItem *>(ed->doc()->item(pictureId));
    if (!pic || imageId.isEmpty()) return false;
    const QSize px = ed->doc()->imageSize(imageId);
    ed->change(QCoreApplication::translate("jp::PictureTools", "Change Picture"), [&] { changePictureImage(pic, imageId, px); });
    return true;
}

bool changePictureFromClipboard(Editor *ed, const QString &pictureIdIn, QString *why, qint64 mostBytes)
{
    const QString pictureId = pictureIdIn;   // (a copy, as changePictureTo takes: the caller may hold the id of the picture itself)
    if (!ed || !dynamic_cast<PictureItem *>(ed->doc()->item(pictureId))) return false;
    bool tooLarge = false;
    // (As a picture from a file is held to: no more than kMaxPictureFile bytes, and a header within the picture limits.)
    const QByteArray png = clipboardPicturePng(&tooLarge, mostBytes > 0 ? mostBytes : kMaxPictureFile);
    if (!png.isEmpty() && checkPictureBytes(png) != PictureRefusal::None) {
        if (why) *why = QCoreApplication::translate("jp::PictureTools", "The picture on the clipboard is too large to use.");
        return false;
    }
    if (png.isEmpty()) {
        if (why) *why = tooLarge ? QCoreApplication::translate("jp::PictureTools", "The picture on the clipboard is too large to use.") : QCoreApplication::translate("jp::PictureTools", "There is no picture on the clipboard.");
        return false;
    }
    const QString imageId = ed->doc()->addImage(png, QStringLiteral("png"));
    if (imageId.isEmpty()) return false;
    return changePictureTo(ed, pictureId, imageId);
}

void fillPictureBorderMenu(QMenu *menu, Editor *ed, QWidget *dialogParent, const std::function<void()> &options)
{
    menu->clear();
    const ColorScheme scheme = ed->doc()->colors;
    const QString label = QCoreApplication::translate("jp::PictureTools", "Picture Border");
    auto border = [ed, label](std::function<void(Stroke &)> change) {
        ed->forEachSelected(label, [change](Item *it) {
            if (holdsPicture(it)) change(it->stroke);
        });
    };
    auto *grid = new QWidgetAction(menu);
    grid->setDefaultWidget(colorGridWidget(scheme, [menu, border](const ColorRef &c) {
        menu->close();
        border([c](Stroke &st) {
            if (st.isNone() || st.width <= 0) st = Stroke::line(c, 2.25);
            else st.color = c;
        });
    }));
    menu->addAction(grid);
    menu->addAction(QCoreApplication::translate("jp::PictureTools", "No Outline"), menu, [border] { border([](Stroke &st) { st.color = ColorRef::none(); }); });
    menu->addAction(icon("palette"), QCoreApplication::translate("jp::PictureTools", "More Outline Colors…"), menu, [border, dialogParent, ed] {
        // (opens at the color the borders have when the pictures selected share one; black when they differ or none has a border)
        QColor now;
        bool one = true;
        for (const Item *it : ed->selectedItems()) {
            if (!holdsPicture(it) || it->stroke.isNone() || it->stroke.color.isNone()) continue;
            const QColor c = it->stroke.color.resolve(ed->doc()->colors);
            if (!now.isValid()) now = c;
            else if (now != c) one = false;
        }
        const QColor c = colorsDialog(dialogParent, one && now.isValid() ? now : QColor(Qt::black));
        if (!c.isValid()) return;
        border([c](Stroke &st) {
            if (st.isNone() || st.width <= 0) st = Stroke::line(ColorRef::rgb(c), 2.25);
            else st.color = ColorRef::rgb(c);
        });
    });
    menu->addSeparator();
    double shared = -1;
    bool same = true;
    for (const Item *it : ed->selectedItems())
        if (holdsPicture(it) && !it->stroke.isNone()) {
            if (shared < 0) shared = it->stroke.width;
            else if (std::abs(shared - it->stroke.width) > 1e-6) same = false;
        }
    QMenu *weight = menu->addMenu(icon("minus"), QCoreApplication::translate("jp::PictureTools", "Weight"));
    for (const double pt : {0.25, 0.5, 0.75, 1.0, 1.5, 2.25, 3.0, 4.5, 6.0}) {
        QAction *a = weight->addAction(QCoreApplication::translate("jp::PictureTools", "%1 pt").arg(pt), weight, [border, pt] {
            border([pt](Stroke &st) {
                if (st.isNone()) st = Stroke::line(ColorRef::scheme(Main), pt);
                st.width = pt;
            });
        });
        a->setCheckable(true);
        a->setChecked(same && std::abs(shared - pt) < 1e-6);
    }
    QMenu *dashes = menu->addMenu(icon("ellipsis"), QCoreApplication::translate("jp::PictureTools", "Dashes"));
    for (int d = 0; d <= int(Stroke::LongDashDotDot); ++d)
        dashes->addAction(dashName(Stroke::Dash(d)), dashes, [border, d] {
            border([d](Stroke &st) {
                if (st.isNone()) st = Stroke::line(ColorRef::scheme(Main), 2.25);
                st.dash = Stroke::Dash(d);
            });
        });
    if (options) {
        menu->addSeparator();
        menu->addAction(icon("sliders-horizontal"), QCoreApplication::translate("jp::PictureTools", "More Border Options…"), menu, options);
    }
}

void fillPictureEffectsMenu(QMenu *menu, Editor *ed, const std::function<void()> &options)
{
    fillPictureEffectsMenu(menu, [ed](const QString &label, const EffectChange &change) {
        ed->forEachSelected(label, [change](Item *it) {
            if (holdsPicture(it)) it->changeEffects(change);
        });
    }, options);
}

namespace {
// The entries of a Shadow menu: "No Shadow", and the presets.
void addShadowEntries(QMenu *shadow, const QString &label, const std::function<void(const QString &label, const EffectChange &change)> &effects, bool hasShadow = true, const QString &why = QString())
{
    QAction *none = shadow->addAction(QCoreApplication::translate("jp::PictureTools", "No Shadow"), shadow, [effects, label] { effects(label, [](Effects &fx) { fx.shadow.on = false; }); });
    none->setEnabled(hasShadow);
    shadow->addSeparator();
    for (int i = 0; i < formatpresets::shadowCount(); ++i)
        shadow->addAction(formatpresets::shadowName(i), shadow, [effects, label, i] { effects(label, [i](Effects &fx) { formatpresets::applyShadow(fx, i); }); });
    if (why.isEmpty()) return;
    shadow->setToolTipsVisible(true);
    for (QAction *a : shadow->actions()) {
        a->setEnabled(false);
        a->setToolTip(plainToolTip(why));
    }
}

// The menu both Picture Effects and Shape Effects are: Shadow, Reflection, Glow, and Soft Edges, and (with `solid`) Bevel and 3-D Rotation, each with its presets and a "No" entry first.
void fillEffectsMenu(QMenu *menu, const QString &label, bool solid, const std::function<void(const QString &label, const EffectChange &change)> &effects, const std::function<void()> &options)
{
    menu->clear();
    QMenu *shadow = menu->addMenu(icon("layers"), QCoreApplication::translate("jp::PictureTools", "Shadow"));
    addShadowEntries(shadow, label, effects);
    QMenu *reflection = menu->addMenu(icon("flip-vertical-2"), QCoreApplication::translate("jp::PictureTools", "Reflection"));
    reflection->addAction(QCoreApplication::translate("jp::PictureTools", "No Reflection"), reflection, [effects, label] { effects(label, [](Effects &fx) { fx.reflection.on = false; }); });
    reflection->addSeparator();
    for (int i = 0; i < formatpresets::reflectionCount(); ++i)
        reflection->addAction(formatpresets::reflectionName(i), reflection, [effects, label, i] { effects(label, [i](Effects &fx) { formatpresets::applyReflection(fx, i); }); });
    QMenu *glow = menu->addMenu(icon("sparkles"), QCoreApplication::translate("jp::PictureTools", "Glow"));
    glow->addAction(QCoreApplication::translate("jp::PictureTools", "No Glow"), glow, [effects, label] { effects(label, [](Effects &fx) { fx.glow.on = false; }); });
    glow->addSeparator();
    for (int i = 0; i < formatpresets::glowCount(); ++i)
        glow->addAction(formatpresets::glowName(i), glow, [effects, label, i] { effects(label, [i](Effects &fx) { formatpresets::applyGlow(fx, i, ColorRef::scheme(Accent1)); }); });
    QMenu *soft = menu->addMenu(icon("circle-dashed"), QCoreApplication::translate("jp::PictureTools", "Soft Edges"));
    soft->addAction(QCoreApplication::translate("jp::PictureTools", "No Soft Edges"), soft, [effects, label] { effects(label, [](Effects &fx) { fx.softEdge = 0; }); });
    soft->addSeparator();
    for (int i = 0; i < formatpresets::softEdgeCount(); ++i)
        soft->addAction(formatpresets::softEdgeName(i), soft, [effects, label, i] { effects(label, [i](Effects &fx) { formatpresets::applySoftEdge(fx, i); }); });
    if (solid) {
        QMenu *bevel = menu->addMenu(icon("square"), QCoreApplication::translate("jp::PictureTools", "Bevel"));
        bevel->addAction(QCoreApplication::translate("jp::PictureTools", "No Bevel"), bevel, [effects, label] { effects(label, [](Effects &fx) { fx.bevel.type = 0; }); });
        bevel->addSeparator();
        for (int i = 0; i < formatpresets::bevelCount(); ++i)
            bevel->addAction(formatpresets::bevelName(i), bevel, [effects, label, i] { effects(label, [i](Effects &fx) { formatpresets::applyBevel(fx, i); }); });
        QMenu *rotation = menu->addMenu(icon("box"), QCoreApplication::translate("jp::PictureTools", "3-D Rotation"));
        for (int i = 0; i < formatpresets::rotationCount(); ++i)
            rotation->addAction(formatpresets::rotationName(i), rotation, [effects, label, i] { effects(label, [i](Effects &fx) { formatpresets::applyRotation(fx, i); }); });
    }
    if (options) {
        menu->addSeparator();
        menu->addAction(icon("sliders-horizontal"), QCoreApplication::translate("jp::PictureTools", "More Effects Options…"), menu, options);
    }
}
} // namespace

void fillPictureEffectsMenu(QMenu *menu, const std::function<void(const QString &label, const EffectChange &change)> &effects, const std::function<void()> &options)
{
    fillEffectsMenu(menu, QCoreApplication::translate("jp::PictureTools", "Picture Effects"), true, effects, options);
}

void fillShapeEffectsMenu(QMenu *menu, bool solid, const std::function<void(const QString &label, const EffectChange &change)> &effects, const std::function<void()> &options)
{
    fillEffectsMenu(menu, QCoreApplication::translate("jp::PictureTools", "Shape Effects"), solid, effects, options);
}

void fillShadowMenu(QMenu *menu, const QString &label, bool hasShadow, const std::function<void(const QString &label, const EffectChange &change)> &effects, const std::function<void()> &options,
                    const QString &why)
{
    menu->clear();
    addShadowEntries(menu, label, effects, hasShadow, why);
    if (options) {
        menu->addSeparator();
        menu->addAction(icon("sliders-horizontal"), QCoreApplication::translate("jp::PictureTools", "More Effects Options…"), menu, options);
    }
}

void fillTextEffectsMenu(QMenu *menu, const ColorScheme &scheme, const std::function<void(const TextEffectChange &letters, const EffectChange &art)> &effect)
{
    menu->clear();
    QMenu *shadow = menu->addMenu(icon("layers"), QCoreApplication::translate("jp::PictureTools", "Shadow"));
    shadow->addAction(QCoreApplication::translate("jp::PictureTools", "No Shadow"), shadow, [effect] { effect([](TextEffects &fx) { fx.outer.on = false; }, [](Effects &fx) { fx.shadow.on = false; }); });
    shadow->addSeparator();
    for (int i = 0; i < formatpresets::shadowCount(); ++i)
        shadow->addAction(formatpresets::shadowName(i), shadow, [effect, i] { effect([i](TextEffects &fx) { formatpresets::applyTextShadow(fx, i); }, [i](Effects &fx) { formatpresets::applyShadow(fx, i); }); });
    QMenu *reflection = menu->addMenu(icon("flip-vertical-2"), QCoreApplication::translate("jp::PictureTools", "Reflection"));
    reflection->addAction(QCoreApplication::translate("jp::PictureTools", "No Reflection"), reflection, [effect] { effect([](TextEffects &fx) { fx.reflection.on = false; }, [](Effects &fx) { fx.reflection.on = false; }); });
    reflection->addSeparator();
    for (int i = 0; i < formatpresets::reflectionCount(); ++i)
        reflection->addAction(formatpresets::reflectionName(i), reflection, [effect, i] { effect([i](TextEffects &fx) { formatpresets::applyTextReflection(fx, i); }, [i](Effects &fx) { formatpresets::applyReflection(fx, i); }); });
    QMenu *glow = menu->addMenu(icon("sparkles"), QCoreApplication::translate("jp::PictureTools", "Glow"));
    glow->addAction(QCoreApplication::translate("jp::PictureTools", "No Glow"), glow, [effect] { effect([](TextEffects &fx) { fx.glow.on = false; }, [](Effects &fx) { fx.glow.on = false; }); });
    glow->addSeparator();
    for (int i = 0; i < formatpresets::glowCount(); ++i)
        glow->addAction(formatpresets::glowName(i), glow, [effect, scheme, i] {
            effect([scheme, i](TextEffects &fx) { formatpresets::applyTextGlow(fx, i, ColorRef::scheme(Accent1).resolve(scheme)); }, [i](Effects &fx) { formatpresets::applyGlow(fx, i, ColorRef::scheme(Accent1)); });
        });
}

QVector<GalleryItem> cropShapeItems()
{
    QVector<GalleryItem> v;
    for (const auto &s : shapeLibrary())
        if (!s.open && !office::presetForShape(s.id).isEmpty()) v << GalleryItem{s.id, s.name, shapeIcon(s.id), s.category};
    return v;
}

GalleryButton *cropToShapeButton(const std::function<void(const QString &shapeId)> &chosen, const QString &objectName)
{
    auto *b = new GalleryButton(icon("shapes"), QCoreApplication::translate("jp::PictureTools", "Crop to Shape"), QSize(24, 24), 12, true);
    if (!objectName.isEmpty()) b->setObjectName(objectName);
    b->setItemsProvider([] { return cropShapeItems(); });
    QObject::connect(b, &GalleryButton::activated, b, [chosen](const QString &id) { chosen(id); });
    return b;
}

namespace {
std::atomic<int> threadedRuns{0};

QString signedPercent(int v) { return v > 0 ? QStringLiteral("+%1%").arg(v) : QStringLiteral("%1%").arg(v); }

bool plainPicture(const Item *it)
{
    const auto *p = dynamic_cast<const PictureItem *>(it);
    return p && p->mediaKind.isEmpty() && p->chartXml.isEmpty() && !p->imageId.isEmpty();
}
} // namespace

QVector<PictureFxCommand> pictureSharpenCommands()
{
    QVector<PictureFxCommand> v;
    const QString step = QCoreApplication::translate("jp::PictureTools", "Sharpen and Soften");
    for (int amount : {-50, -25, 0, 25, 50}) {
        const QString text = amount == 0 ? QCoreApplication::translate("jp::PictureTools", "Sharpen: 0% (Normal)")
                           : amount < 0 ? QCoreApplication::translate("jp::PictureTools", "Soften: %1%").arg(-amount)
                                        : QCoreApplication::translate("jp::PictureTools", "Sharpen: %1%").arg(amount);
        v.append({QStringLiteral("pic.sharpen.%1").arg(amount), text, step, [amount](PictureItem &p) { p.setSharpenMove(amount); }});
    }
    return v;
}

QVector<PictureFxCommand> pictureTemperatureCommands()
{
    QVector<PictureFxCommand> v;
    const QString step = QCoreApplication::translate("jp::PictureTools", "Color Temperature");
    for (int amount : {-100, -50, 0, 50, 100}) {
        const QString text = amount == 0 ? QCoreApplication::translate("jp::PictureTools", "Temperature: 0% (Normal)")
                           : amount < 0 ? QCoreApplication::translate("jp::PictureTools", "Temperature: %1 (Cooler)").arg(signedPercent(amount))
                                        : QCoreApplication::translate("jp::PictureTools", "Temperature: %1 (Warmer)").arg(signedPercent(amount));
        v.append({QStringLiteral("pic.temperature.%1").arg(amount), text, step, [amount](PictureItem &p) { p.setTemperatureMove(amount); }});
    }
    return v;
}

QVector<GalleryItem> artisticEffectItems(const QImage &sample, const QSize &tile)
{
    QImage base = sample;
    if (base.isNull()) {
        // A sample with a sun, a hill, and sky, so that every effect has something to show.
        base = QImage(96, 72, QImage::Format_ARGB32);
        base.fill(QColor(120, 180, 230));
        QPainter p(&base);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(90, 160, 80));
        p.drawEllipse(QRect(-20, 40, 140, 70));
        p.setBrush(QColor(250, 210, 60));
        p.drawEllipse(QRect(64, 8, 20, 20));
    }
    // The thumbnails are worked out on a small copy (a few thousand pixels), in the same filters the picture gets.
    const QImage small = base.scaled(tile * 2, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);
    QVector<GalleryItem> v;
    const QString none = QCoreApplication::translate("jp::PictureTools", "No Artistic Effect");
    BlipEffect e;
    e.kind = BlipEffect::Artistic;
    e.amount = 0.5;
    for (int style = -1; style <= int(ArtisticStyle::Last); ++style) {
        QImage shown = small;
        QString name = none;
        if (style >= 0) {
            e.style = style;
            shown = applyBlipEffects(small, {e});
            name = blipFilterName(e);
        }
        QPixmap pm = QPixmap::fromImage(shown.scaled(tile, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        v.append(GalleryItem{QString::number(style), name, QIcon(pm), QString()});
    }
    return v;
}

GalleryButton *artisticEffectsButton(const std::function<QImage()> &sample, const std::function<void(int)> &chosen, const QString &objectName)
{
    auto *b = new GalleryButton(icon("wand-sparkles"), QCoreApplication::translate("jp::PictureTools", "Artistic Effects"), QSize(48, 36), 5, true);
    if (!objectName.isEmpty()) b->setObjectName(objectName);
    b->setItemsProvider([sample] { return artisticEffectItems(sample ? sample() : QImage()); });
    QObject::connect(b, &GalleryButton::activated, b, [chosen](const QString &id) { chosen(id.toInt()); });
    return b;
}

void applyArtisticEffect(Editor *ed, QWidget *window, int style)
{
    changePicturesWithFilter(ed, window, QCoreApplication::translate("jp::PictureTools", "Artistic Effects"), [style](PictureItem &p) { p.setArtistic(style); });
}

int pictureFxThreadedRuns() { return threadedRuns; }

std::function<void(const std::atomic<bool> &)> pictureFxWorkerHook;

bool workOutPictureFilters(QWidget *window, const std::vector<PictureFilterJob> &jobs)
{
    qint64 work = 0;
    for (const PictureFilterJob &j : jobs) work += blipEffectsWork(qint64(j.image.width()) * j.image.height(), j.filters);
    if (work > kPictureFxBusyWork && window) {
        std::atomic<bool> stop{false};
        QEventLoop loop;
        QProgressDialog box(QCoreApplication::translate("jp::PictureTools", "Changing the picture…"), QCoreApplication::translate("jp::PictureTools", "Cancel"), 0, 0, window);
        box.setObjectName(QStringLiteral("pictureEffectBusy"));
        box.setWindowModality(Qt::WindowModal);
        box.setMinimumDuration(400);
        QObject::connect(&box, &QProgressDialog::canceled, &box, [&stop] { stop = true; });
        ++threadedRuns;
        bool finished = false;
        WorkThread thread([&jobs, &stop, &loop, &finished] {
            if (pictureFxWorkerHook) pictureFxWorkerHook(stop);
            for (const PictureFilterJob &j : jobs) blipAdjusted(j.image, j.filters, &stop, j.sourceKey);
            QMetaObject::invokeMethod(&loop, [&loop, &finished] { finished = true; loop.quit(); }, Qt::QueuedConnection);
        });
        if (!thread.started()) stop = true;
        else loop.exec();
        thread.join();
        return !stop && finished;   // (cancelled: nothing changes)
    }
    for (const PictureFilterJob &j : jobs) blipAdjusted(j.image, j.filters, nullptr, j.sourceKey);
    return true;
}

void changePicturesWithFilter(Editor *ed, QWidget *window, const QString &step, const std::function<void(PictureItem &)> &change)
{
    // What the pictures would have for filters after the change, and what that costs: worked out beside the document, which is not touched until the work is done.
    std::vector<PictureFilterJob> jobs;
    for (Item *it : ed->selectedItems()) {
        if (!plainPicture(it)) continue;
        PictureItem probe(*static_cast<PictureItem *>(it));
        change(probe);
        PictureFilterJob job{ed->doc()->image(probe.imageId), blipFilters(probe.blipEffects), QString()};
        // (named as the renderer names the picture it draws, so that its first draw finds what is worked out here)
        const QByteArray fileBytes = ed->doc()->images.value(probe.imageId).bytes;
        const bool slide = ed->doc()->slidePictures && (probe.recolor == PictureItem::NoRecolor || probe.recolor == PictureItem::Grayscale || probe.recolor == PictureItem::BlackWhite);
        if (!fileBytes.isEmpty()) job.sourceKey = blipSourceKey(fileBytes, job.image.size(), slide);
        if (job.image.isNull() || !blipEffectsChange(job.filters) || probe.removal.isValid()) continue;   // (a removal changes the picture first: drawn, not prepared)
        jobs.push_back(std::move(job));
    }
    if (!workOutPictureFilters(window, jobs)) return;
    ed->forEachSelected(step, [&change](Item *it) {
        if (plainPicture(it)) change(*static_cast<PictureItem *>(it));
    });
}

namespace {

// A picture of pixels (not a drawing kept as drawing: those have nothing to take away).
bool bakeable(const Document &doc, const PictureItem &p)
{
    if (!p.mediaKind.isEmpty() || !p.chartXml.isEmpty() || p.imageId.isEmpty()) return false;
    const QString format = doc.images.value(p.imageId).format;
    return format != QLatin1String("svg") && format != QLatin1String("wmf") && format != QLatin1String("emf") && format != QLatin1String("pdf") && doc.imageSize(p.imageId).isValid();
}

// The part of the picture that shows, frame-local (as imgRect is).
QRectF shownPart(const PictureItem &p) { return QRectF(QPointF(0, 0), p.rect.size()).intersected(p.imgRect); }

bool keeps(const Document &doc, const PictureItem &p, PictureKept kind)
{
    if (!bakeable(doc, p)) return false;
    switch (kind) {
    case PictureKept::FilterOriginals: return blipEffectsChange(blipFilters(p.blipEffects));
    case PictureKept::RemovedBackgrounds: return p.removal.isValid() && p.removal.source == doc.imageSize(p.imageId);
    case PictureKept::CroppedAreas: return false;   // (cutPlans: a cut is planned for the pictures that share a picture together)
    }
    return false;
}

// The pixels of a picture of `px` pixels that its frame shows, whole pixels rounded outward, and a margin all round: the smooth drawing of a pixel at the edge of what shows reads the
// pixels beside it (one for a picture drawn larger than it is, as many as it covers for one drawn smaller, and the picture is drawn at half and a quarter of its size too), and a
// picture without them would draw that edge differently. Empty when nothing shows.
QRect shownPixels(const PictureItem &p, const QSize &px)
{
    const QRectF vis = shownPart(p);
    if (p.imgRect.width() <= 0 || p.imgRect.height() <= 0 || vis.width() < 1 || vis.height() < 1 || px.isEmpty()) return QRect();
    const double sx = px.width() / p.imgRect.width(), sy = px.height() / p.imgRect.height();
    const int x0 = int(std::floor((vis.left() - p.imgRect.left()) * sx)), y0 = int(std::floor((vis.top() - p.imgRect.top()) * sy));
    const int x1 = int(std::ceil((vis.right() - p.imgRect.left()) * sx)), y1 = int(std::ceil((vis.bottom() - p.imgRect.top()) * sy));
    const int margin = 1 + 4 * int(std::ceil(std::max({sx, sy, 1.0})));
    return QRect(QPoint(x0 - margin, y0 - margin), QPoint(x1 + margin, y1 + margin)).intersected(QRect(QPoint(0, 0), px));
}

// Whether the picture has no transparency (a photograph): it is then cleared to one opaque color, not to clear, so that it stays the kind of picture it was.
bool hasNoTransparency(const QImage &img)
{
    if (!img.hasAlphaChannel()) return true;
    const QImage a = img.format() == QImage::Format_ARGB32 ? img : img.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < a.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            if (qAlpha(row[x]) != 255) return false;
    }
    return true;
}

// The color a picture with no transparency is cleared to: the average of the edge (one pixel deep) of `keep`.
QRgb edgeAverage(const QImage &img, const QRect &keep)
{
    const QRect k = keep.intersected(img.rect());
    qint64 r = 0, g = 0, b = 0, n = 0;
    for (int y = k.top(); y <= k.bottom(); ++y)
        for (int x = k.left(); x <= k.right(); ++x) {
            if (y != k.top() && y != k.bottom() && x != k.left() && x != k.right()) {
                x = k.right() - 1;
                continue;
            }
            const QRgb c = img.pixel(x, y);
            r += qRed(c);
            g += qGreen(c);
            b += qBlue(c);
            ++n;
        }
    return n ? qRgb(int(r / n), int(g / n), int(b / n)) : qRgb(128, 128, 128);
}

// Whether any pixel of `img` outside `keep` is something: not clear, and (in a picture with no transparency) not the color it is cleared to, as a picture already cleared is.
bool hasContentOutside(const QImage &img, const QRect &keep)
{
    const QImage a = img.format() == QImage::Format_ARGB32 ? img : img.convertToFormat(QImage::Format_ARGB32);
    const bool opaque = hasNoTransparency(a);
    const QRgb flat = opaque ? edgeAverage(a, keep) : 0;
    for (int y = 0; y < a.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        const bool inside = y >= keep.top() && y <= keep.bottom();
        for (int x = 0; x < a.width(); ++x) {
            if (inside && x >= keep.left() && x <= keep.right()) continue;
            if (opaque ? row[x] != flat : qAlpha(row[x]) != 0) return true;
        }
    }
    return false;
}

// What clearing the parts that are cropped away does to each picture, so that the page looks exactly as before: the pixels outside what shows (and a margin) are made clear, so the
// picture keeps its size and its place, and every pixel that shows is drawn the way it was (a smaller picture would be put in another place, rounded to whole pixels another way).
// The pictures that have effects are first made into their finished pictures (their effects read the pixels beside each one, and a mosaic is aligned to the whole picture), and those
// that share a picture are cleared outside the part that any of them shows.
struct CutPlan {
    PictureItem *pic = nullptr;
    bool finish = false;   // made into its finished picture first (a removal and effects worked in)
    QRect keep;            // the pixels kept, in the pixels of the picture it is cleared from (the finished one when `finish`)
    QSize size;            // those pixels' size
};

struct CutPlans {
    QVector<CutPlan> plans;
    int left = 0;   // pictures with a crop that are left as they are (they share a picture with one that shows all of it)
};

CutPlans cutPlans(const Document &doc)
{
    struct Seen {
        PictureItem *pic;
        bool finish;
        QRect shows;
        QSize size;
        bool ok, changes;   // can be cleared, and has pixels outside what shows
    };
    QVector<Seen> seen;
    QHash<QString, QRect> united;
    QSet<QString> blocked;   // a picture that holds the same picture and stays as it is
    doc.forEachItem([&](Item *it, int, const QString &) {
        auto *p = dynamic_cast<PictureItem *>(it);
        if (!p || !bakeable(doc, *p)) return;
        const bool finish = blipEffectsChange(blipFilters(p->blipEffects));
        const QSize own = doc.imageSize(p->imageId), size = finish ? pictureFxWorkSize(own) : own;
        const QRect shows = shownPixels(*p, size);
        const bool ok = !shows.isEmpty();
        // (a finished picture's pixels are those the filters make: it is cleared when it is made, so it counts for what it will have)
        const bool changes = ok && shows != QRect(QPoint(0, 0), size);
        seen.push_back({p, finish, shows, size, ok, changes});
    });
    for (const Seen &s : seen) {
        const QString &id = s.pic->imageId;
        if (s.finish) {
            if (!s.changes) blocked.insert(id);   // (one that is cleared is finished into a picture of its own, and leaves)
        } else if (!s.ok) {
            blocked.insert(id);
        } else {
            united[id] = united.contains(id) ? united[id].united(s.shows) : s.shows;
        }
    }
    CutPlans out;
    int cropped = 0;
    QHash<QString, bool> content;   // (what a picture still holds outside what shows, looked at once for each)
    for (const Seen &s : seen) {
        const QRect full(QPoint(0, 0), s.size);
        if (!s.shows.isEmpty() && s.shows != full) ++cropped;
        if (s.finish) {
            if (s.changes) out.plans.push_back({s.pic, true, s.shows, s.size});
            continue;
        }
        if (!s.ok || blocked.contains(s.pic->imageId)) continue;
        const QRect all = united.value(s.pic->imageId);
        if (all == full) continue;
        if (!content.contains(s.pic->imageId)) content.insert(s.pic->imageId, hasContentOutside(doc.image(s.pic->imageId), all));
        if (content.value(s.pic->imageId)) out.plans.push_back({s.pic, false, all, s.size});
    }
    out.left = cropped - int(out.plans.size());
    // (a picture already cleared is not "left": it has nothing to take away)
    for (const Seen &s : seen) {
        if (s.finish || !s.ok || blocked.contains(s.pic->imageId) || s.shows == QRect(QPoint(0, 0), s.size) || united.value(s.pic->imageId) == QRect(QPoint(0, 0), s.size)) continue;
        if (!content.value(s.pic->imageId)) --out.left;
    }
    return out;
}

// The finished picture of `p`: its removal and filters worked in (as they are drawn: removal first), as a picture of its own. The removal is worked in whenever the filters are (it
// can't stay beside a picture made another size by them).
QImage finishedPicture(const Document &doc, const PictureItem &p, bool removal, bool filters)
{
    QImage img = doc.image(p.imageId);
    if (img.isNull()) return img;
    if (removal) img = applyBackgroundRemoval(img, p.removal);
    if (filters) img = applyBlipEffects(img, blipFilters(p.blipEffects));
    return img;
}

QString addPng(Document &doc, const QImage &img)
{
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    if (!(img.format() == QImage::Format_RGB32 ? img : img.convertToFormat(QImage::Format_ARGB32)).save(&buffer, "PNG")) return QString();
    return doc.addImage(png, QStringLiteral("png"));
}

bool bakePicture(Document &doc, PictureItem &p, PictureKept kind)
{
    const bool filters = kind == PictureKept::FilterOriginals, removal = p.removal.isValid() && p.removal.source == doc.imageSize(p.imageId) && (filters || kind == PictureKept::RemovedBackgrounds);
    const QImage img = finishedPicture(doc, p, removal, filters);
    if (img.isNull()) return false;
    const QString id = addPng(doc, img);
    if (id.isEmpty()) return false;
    p.imageId = id;
    if (removal) p.removal = BackgroundRemoval();
    if (filters) p.blipEffects = blipColorEffects(p.blipEffects);
    return true;
}

// `in` with every pixel outside `keep` made what it is cleared to.
QImage clearedOutside(const QImage &in, const QRect &keep)
{
    QImage img = in.convertToFormat(QImage::Format_ARGB32);
    // A picture with no transparency stays one: its outside is the average color of the edge of what is kept, opaque, and it is stored with no alpha channel when it had none (one that
    // had a channel that is all opaque keeps it, as it is drawn the way its kind is).
    const bool opaque = hasNoTransparency(img);
    const QRgb outside = opaque ? edgeAverage(img, keep) : 0;
    for (int y = 0; y < img.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
        const bool inside = y >= keep.top() && y <= keep.bottom();
        for (int x = 0; x < img.width(); ++x)
            if (!(inside && x >= keep.left() && x <= keep.right())) row[x] = outside;
    }
    return opaque && !in.hasAlphaChannel() ? img.convertToFormat(QImage::Format_RGB32) : img;
}

// Clears `p` (and the others of `images`, which hold the same picture) outside the plan's pixels: the picture keeps its size, its place, and its crop, so each pixel that shows is
// drawn where it was. A removal's mask is cleared the same way (its strokes are not kept: they were shares of the whole picture).
bool cutPicture(Document &doc, PictureItem &p, const CutPlan &plan, QHash<QString, QString> &images)
{
    auto cleared = [&plan](const QImage &in) { return clearedOutside(in, plan.keep); };
    if (plan.finish) {
        const QImage img = finishedPicture(doc, p, p.removal.isValid() && p.removal.source == doc.imageSize(p.imageId), true);
        if (img.size() != plan.size) return false;   // (a picture too big to be worked on is not finished: it is left as it is)
        const QString id = addPng(doc, cleared(img));
        if (id.isEmpty()) return false;
        p.removal = BackgroundRemoval();
        p.blipEffects = blipColorEffects(p.blipEffects);
        p.imageId = id;
        return true;
    }
    const QString key = p.imageId;
    if (!images.contains(key)) images.insert(key, addPng(doc, cleared(doc.image(key))));
    if (images.value(key).isEmpty()) return false;
    p.imageId = images.value(key);
    if (p.removal.isValid() && p.removal.source == plan.size) {
        // The mask outside the kept pixels (and two of its own pixels more) is cleared: nothing of it shows.
        const int mw = p.removal.size.width(), mh = p.removal.size.height();
        const QRect mk = QRect(QPoint(plan.keep.left() * mw / plan.size.width() - 2, plan.keep.top() * mh / plan.size.height() - 2),
                               QPoint((plan.keep.right() + 1) * mw / plan.size.width() + 2, (plan.keep.bottom() + 1) * mh / plan.size.height() + 2));
        BackgroundRemoval r = p.removal;
        uchar *m = reinterpret_cast<uchar *>(r.mask.data());
        for (int y = 0; y < mh; ++y)
            for (int x = 0; x < mw; ++x)
                if (!mk.contains(x, y)) m[qsizetype(y) * mw + x] = 0;
        r.marks.clear();
        p.removal = r;
    } else if (p.removal.isValid()) {
        p.removal = BackgroundRemoval();   // (made for a picture of another size: it was not used)
    }
    return true;
}

} // namespace

int picturesKeeping(const Document &doc, PictureKept kind)
{
    if (kind == PictureKept::CroppedAreas) return int(cutPlans(doc).plans.size());
    int n = 0;
    doc.forEachItem([&](Item *it, int, const QString &) {
        if (const auto *p = dynamic_cast<const PictureItem *>(it); p && keeps(doc, *p, kind)) ++n;
    });
    return n;
}

int picturesCroppedAndLeft(const Document &doc) { return cutPlans(doc).left; }

int picturesNotChanged(const Document &doc, PictureKept kind)
{
    int n = 0;
    doc.forEachItem([&](Item *it, int, const QString &) {
        const auto *p = dynamic_cast<const PictureItem *>(it);
        if (!p || !p->mediaKind.isEmpty() || !p->chartXml.isEmpty() || p->imageId.isEmpty() || bakeable(doc, *p)) return;   // (drawings and linked pictures only)
        const QRectF vis = shownPart(*p);
        if (kind == PictureKept::FilterOriginals ? blipEffectsChange(blipFilters(p->blipEffects))
            : kind == PictureKept::RemovedBackgrounds ? p->removal.isValid()
                                                      : !p->imgRect.isEmpty() && (vis.width() < p->imgRect.width() - 1.5 || vis.height() < p->imgRect.height() - 1.5)) ++n;
    });
    return n;
}

int picturesWithEffectsLeftOut(const Document &doc)
{
    int n = 0;
    doc.forEachItem([&](Item *it, int, const QString &) {
        const auto *p = dynamic_cast<const PictureItem *>(it);
        if (p && bakeable(doc, *p) && (blipFiltersLeftOut(qint64(doc.imageSize(p->imageId).width()) * doc.imageSize(p->imageId).height(), p->blipEffects) > 0 || blipColorEffectsLeftOut(qint64(doc.imageSize(p->imageId).width()) * doc.imageSize(p->imageId).height(), p->blipEffects))) ++n;
    });
    return n;
}

int removeKeptPictureParts(Editor *ed, PictureKept kind)
{
    QVector<PictureItem *> pics;
    CutPlans cuts;
    if (kind == PictureKept::CroppedAreas) cuts = cutPlans(*ed->doc());
    else ed->doc()->forEachItem([&](Item *it, int, const QString &) {
        if (auto *p = dynamic_cast<PictureItem *>(it); p && keeps(*ed->doc(), *p, kind)) pics << p;
    });
    int n = 0;
    const QString step = kind == PictureKept::FilterOriginals ? QCoreApplication::translate("jp::PictureTools", "Remove Original Pictures")
                       : kind == PictureKept::RemovedBackgrounds ? QCoreApplication::translate("jp::PictureTools", "Remove Pictures Under Removed Backgrounds")
                                                                 : QCoreApplication::translate("jp::PictureTools", "Remove Cropped Areas");
    ed->change(step, [&] {
        for (PictureItem *p : pics)
            if (bakePicture(*ed->doc(), *p, kind)) ++n;
        QHash<QString, QString> images;   // (the pictures that hold one picture are cut to one picture)
        for (const CutPlan &plan : cuts.plans) {
            if (cutPicture(*ed->doc(), *plan.pic, plan, images)) ++n;
        }
    });
    return n;
}

QRect pictureShownPixels(const PictureItem &p, const QSize &px) { return shownPixels(p, px); }
bool pictureHasContentOutside(const QImage &img, const QRect &keep) { return hasContentOutside(img, keep); }
QImage pictureClearedOutside(const QImage &in, const QRect &keep) { return clearedOutside(in, keep); }

InspectItem pictureKeptInspectRow(PictureKept kind, const std::function<int()> &count, const std::function<int()> &remove, int notChanged, int leftAsIs)
{
    InspectItem item;
    switch (kind) {
    case PictureKept::FilterOriginals:
        item.title = QCoreApplication::translate("jp::PictureTools", "Original pictures kept under picture effects");
        item.detail = QCoreApplication::translate("jp::PictureTools", "A picture effect such as Blur or Mosaic changes how a picture looks, but the original picture stays in the file, and anyone who gets the file can take it out. Removing it keeps only the finished picture: Reset Picture can then no longer bring the original back.");
        item.action = QCoreApplication::translate("jp::PictureTools", "Remove Originals");
        break;
    case PictureKept::RemovedBackgrounds:
        item.title = QCoreApplication::translate("jp::PictureTools", "Whole pictures kept under removed backgrounds");
        item.detail = QCoreApplication::translate("jp::PictureTools", "When you remove the background of a picture, the whole original picture stays in the file. Removing it keeps only the picture without its background: Remove Background can then no longer bring the background back.");
        item.action = QCoreApplication::translate("jp::PictureTools", "Remove Originals");
        break;
    case PictureKept::CroppedAreas:
        item.title = QCoreApplication::translate("jp::PictureTools", "Cropped-away parts of pictures");
        item.detail = QCoreApplication::translate("jp::PictureTools", "A cropped picture still holds the parts you cropped away, and anyone who gets the file can see them. Removing them clears each picture outside what shows (a thin border around it stays), so that the page looks exactly as before: the crop can then no longer be undone by dragging its edges out. A picture with a picture effect, such as Blur, is first made into its finished picture, so Reset Picture can no longer bring its original back. The picture file may get larger.");
        item.action = QCoreApplication::translate("jp::PictureTools", "Remove Cropped Parts");
        break;
    }
    if (notChanged > 0)
        item.detail += QLatin1Char(' ') + QCoreApplication::translate("jp::PictureTools", "%n picture is a drawing or a linked picture, which cannot be changed here.", nullptr, notChanged);
    if (kind == PictureKept::CroppedAreas && leftAsIs > 0)
        item.detail += QLatin1Char(' ') + QCoreApplication::translate("jp::PictureTools", "%n picture is left as it is, because another object shows more of the same picture.", nullptr, leftAsIs);
    item.count = count;
    item.remove = remove;
    return item;
}

QVector<InspectItem> pictureInspectItems(Editor *ed)
{
    // (a drawing or a linked picture, and a crop that would look different if it were cut, are told and left as they are: never skipped silently)
    auto row = [ed](PictureKept kind) {
        return pictureKeptInspectRow(kind, [ed, kind] { return picturesKeeping(*ed->doc(), kind); }, [ed, kind] { return removeKeptPictureParts(ed, kind); }, picturesNotChanged(*ed->doc(), kind),
                                     kind == PictureKept::CroppedAreas ? picturesCroppedAndLeft(*ed->doc()) : 0);
    };
    QVector<InspectItem> rows{row(PictureKept::FilterOriginals), row(PictureKept::RemovedBackgrounds), row(PictureKept::CroppedAreas)};
    // (only a file can hold more effects than can be worked out: said, never left out silently)
    if (picturesWithEffectsLeftOut(*ed->doc()) > 0) {
        InspectItem left;
        left.title = QCoreApplication::translate("jp::PictureTools", "Picture effects that are left out");
        left.detail = QCoreApplication::translate("jp::PictureTools", "A picture in this file has more effects than can be worked out. It shows the first ones, and the rest are left out. Take effects off the picture to see it as it should look.");
        left.count = [ed] { return picturesWithEffectsLeftOut(*ed->doc()); };
        left.remove = [] { return 0; };
        left.removable = false;
        rows.push_back(left);
    }
    return rows;
}

} // namespace jp
