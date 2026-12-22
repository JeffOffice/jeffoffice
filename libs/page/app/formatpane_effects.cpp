// The Effects page of the Format pane: shadow, reflection, glow, and soft edges.
#include "app/formatpane_p.h"
#include "app/formatpresets.h"
#include "app/paneframe.h"
#include "office/drawingml_table.h"

#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace jp::format {

namespace {

using std::nullopt;

NumberField *field(QWidget *parent, const char *name, double lo, double hi, int decimals, const QString &suffix, bool slider, double step = 1)
{
    auto *f = new NumberField(parent);
    f->setObjectName(QLatin1String(name));
    f->setRange(lo, hi);
    f->setDecimals(decimals);
    f->setStep(step);
    f->setSuffix(suffix);
    f->setSlider(slider);
    return f;
}

// A table keeps its effects in an effect list a file may have as a set of linked effects (a graph), which an effect set here would replace: its shadow can change when the graph
// holds nothing but shadows (and a shadow set here takes the file's own off, as Table Design's Shadow does), and its glow, reflection, and soft edges when it has no graph.
bool canChange(const Item &it, bool shadow)
{
    if (it.type() != ItemType::Table) return true;
    const auto &t = static_cast<const TableItem &>(it);
    return shadow ? office::tableShadowCanChange(t) : !office::tableHasEffectGraph(t);
}

// A box of presets: choosing one applies it and leaves the box as it was (it shows "Presets" until another is chosen).
QComboBox *presets(FormatPane *pane, QWidget *parent, const char *name, const QStringList &names, const std::function<void(Effects &, int)> &apply)
{
    auto *box = new QComboBox(parent);
    box->setObjectName(QLatin1String(name));
    box->addItems(names);
    box->setPlaceholderText(FormatPane::tr("Presets"));
    box->setCurrentIndex(-1);
    ignoreWheelUnlessFocused(box);
    FormatSession *s = pane->session();
    QObject::connect(box, &QComboBox::currentIndexChanged, pane, [=](int i) {
        if (i < 0) return;
        s->apply(FormatPane::tr("Effects"), [=](Item &it) {
            office::changeEffectsOf(it, [=](Effects &fx) { apply(fx, i); });
        }, Scope::Leaves);
        const QSignalBlocker block(box);
        box->setCurrentIndex(-1);
    });
    return box;
}

} // namespace

void buildEffectsPage(FormatPane *pane, PanePage *page)
{
    FormatSession *s = pane->session();
    using namespace formatpresets;
    const QString P = QStringLiteral(" pt"), Pct = QStringLiteral("%");

    // What a table's effects from its file leave to change is told in a note at the top of the page, and the boxes it takes away are off.
    QComboBox *shadowPreset = nullptr, *reflectionPreset = nullptr, *glowPreset = nullptr, *softEdgePreset = nullptr;
    QLabel *note = nullptr;

    // ---- shadow
    PaneSection *shadow = page->addSection(FormatPane::tr("Shadow"), true, QStringLiteral("shadow"));
    {
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        QWidget *w = shadow->bodyWidget();
        auto *on = new QCheckBox(FormatPane::tr("Show shadow"), w);
        on->setObjectName(QStringLiteral("shadowOn"));
        note = new QLabel(page);
        note->setObjectName(QStringLiteral("tableEffectsNote"));
        note->setWordWrap(true);
        note->setTextFormat(Qt::PlainText);
        note->hide();
        // (above the sections, so that it shows while the Shadow section is folded)
        if (auto *lay = qobject_cast<QVBoxLayout *>(page->layout())) lay->insertWidget(0, note);
        shadow->body()->addWidget(on);
        QStringList names;
        for (int i = 0; i < shadowCount(); ++i) names << shadowName(i);
        shadowPreset = presets(pane, w, "shadowPreset", names, [](Effects &fx, int i) { applyShadow(fx, i); });
        form->addRow(FormatPane::tr("Presets"), shadowPreset);
        auto *color = new ColorButton(QString(), FormatPane::tr("Shadow color"), false, QString(), w);
        color->setObjectName(QStringLiteral("shadowColor"));
        color->setPopupMode(QToolButton::InstantPopup);
        color->setWell(true);
        form->addRow(FormatPane::tr("Color"), color);
        auto *transparency = field(w, "shadowTransparency", 0, 100, 0, Pct, true);
        auto *size = field(w, "shadowSize", 1, 200, 0, Pct, true);
        auto *blur = field(w, "shadowBlur", 0, 100, 1, P, true, 0.5);
        auto *angle = field(w, "shadowAngle", 0, 359, 0, QStringLiteral("°"), false);
        auto *distance = field(w, "shadowDistance", 0, 200, 1, P, true, 0.5);
        form->addRow(FormatPane::tr("Transparency"), transparency);
        form->addRow(FormatPane::tr("Size"), size);
        form->addRow(FormatPane::tr("Blur"), blur);
        form->addRow(FormatPane::tr("Angle"), angle);
        form->addRow(FormatPane::tr("Distance"), distance);
        shadow->body()->addLayout(form);
        const QString label = FormatPane::tr("Shadow");
        bindCheck(pane, on, label, [](const Item &it) -> std::optional<bool> { return canChange(it, true) ? std::optional<bool>(it.fx.shadow.on) : nullopt; },
                  [](Item &it, bool v) {
                      if (!v) {
                          office::changeEffectsOf(it, [](Effects &fx) { fx.shadow.on = false; });
                          return;
                      }
                      if (it.type() == ItemType::Table) office::takeShadowOffTable(static_cast<TableItem &>(it));
                      it.fx.shadow.on = true;
                  }, Scope::Leaves);
        auto when = [](auto get) { return [get](const Item &it) -> std::optional<double> { return it.fx.shadow.on && canChange(it, true) ? std::optional<double>(get(it.fx.shadow)) : nullopt; }; };
        bindColor(pane, color, label, [](const Item &it) -> std::optional<ColorRef> { return it.fx.shadow.on && canChange(it, true) ? std::optional<ColorRef>(it.fx.shadow.color) : nullopt; },
                  [](Item &it, const ColorRef &c) { it.fx.shadow.color = c; }, Scope::Leaves);
        bindNumber(pane, transparency, label, when([](const ShadowFx &x) { return x.transparency * 100; }), [](Item &it, double v) { it.fx.shadow.transparency = v / 100; }, Scope::Leaves);
        bindNumber(pane, size, label, when([](const ShadowFx &x) { return x.size; }), [](Item &it, double v) { it.fx.shadow.size = v; }, Scope::Leaves);
        bindNumber(pane, blur, label, when([](const ShadowFx &x) { return x.blur; }), [](Item &it, double v) { it.fx.shadow.blur = v; }, Scope::Leaves);
        bindNumber(pane, angle, label, when([](const ShadowFx &x) { return x.angle; }), [](Item &it, double v) { it.fx.shadow.angle = v; }, Scope::Leaves);
        bindNumber(pane, distance, label, when([](const ShadowFx &x) { return x.distance; }), [](Item &it, double v) { it.fx.shadow.distance = v; }, Scope::Leaves);
    }

    // ---- reflection
    PaneSection *reflection = page->addSection(FormatPane::tr("Reflection"), false, QStringLiteral("reflection"));
    {
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        QWidget *w = reflection->bodyWidget();
        auto *on = new QCheckBox(FormatPane::tr("Show reflection"), w);
        on->setObjectName(QStringLiteral("reflectionOn"));
        reflection->body()->addWidget(on);
        QStringList names;
        for (int i = 0; i < reflectionCount(); ++i) names << reflectionName(i);
        reflectionPreset = presets(pane, w, "reflectionPreset", names, [](Effects &fx, int i) { applyReflection(fx, i); });
        form->addRow(FormatPane::tr("Presets"), reflectionPreset);
        auto *transparency = field(w, "reflectionTransparency", 0, 100, 0, Pct, true);
        auto *size = field(w, "reflectionSize", 0, 100, 0, Pct, true);
        auto *distance = field(w, "reflectionDistance", 0, 200, 1, P, true, 0.5);
        auto *blur = field(w, "reflectionBlur", 0, 100, 1, P, true, 0.5);
        form->addRow(FormatPane::tr("Transparency"), transparency);
        form->addRow(FormatPane::tr("Size"), size);
        form->addRow(FormatPane::tr("Distance"), distance);
        form->addRow(FormatPane::tr("Blur"), blur);
        reflection->body()->addLayout(form);
        const QString label = FormatPane::tr("Reflection");
        bindCheck(pane, on, label, [](const Item &it) -> std::optional<bool> { return canChange(it, false) ? std::optional<bool>(it.fx.reflection.on) : nullopt; }, [](Item &it, bool v) { if (v) it.fx.reflection.on = true; else office::changeEffectsOf(it, [](Effects &fx) { fx.reflection.on = false; }); }, Scope::Leaves);
        auto when = [](auto get) { return [get](const Item &it) -> std::optional<double> { return it.fx.reflection.on && canChange(it, false) ? std::optional<double>(get(it.fx.reflection)) : nullopt; }; };
        bindNumber(pane, transparency, label, when([](const ReflectionFx &x) { return x.transparency * 100; }), [](Item &it, double v) { it.fx.reflection.transparency = v / 100; }, Scope::Leaves);
        bindNumber(pane, size, label, when([](const ReflectionFx &x) { return x.size * 100; }), [](Item &it, double v) { it.fx.reflection.size = v / 100; }, Scope::Leaves);
        bindNumber(pane, distance, label, when([](const ReflectionFx &x) { return x.distance; }), [](Item &it, double v) { it.fx.reflection.distance = v; }, Scope::Leaves);
        bindNumber(pane, blur, label, when([](const ReflectionFx &x) { return x.blur; }), [](Item &it, double v) { it.fx.reflection.blur = v; }, Scope::Leaves);
    }

    // ---- glow
    PaneSection *glow = page->addSection(FormatPane::tr("Glow"), false, QStringLiteral("glow"));
    {
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        QWidget *w = glow->bodyWidget();
        auto *on = new QCheckBox(FormatPane::tr("Show glow"), w);
        on->setObjectName(QStringLiteral("glowOn"));
        glow->body()->addWidget(on);
        QStringList names;
        for (int i = 0; i < glowCount(); ++i) names << glowName(i);
        glowPreset = presets(pane, w, "glowPreset", names, [](Effects &fx, int i) { applyGlow(fx, i, ColorRef::scheme(Accent1)); });
        form->addRow(FormatPane::tr("Presets"), glowPreset);
        auto *color = new ColorButton(QString(), FormatPane::tr("Glow color"), false, QString(), w);
        color->setObjectName(QStringLiteral("glowColor"));
        color->setPopupMode(QToolButton::InstantPopup);
        color->setWell(true);
        form->addRow(FormatPane::tr("Color"), color);
        auto *size = field(w, "glowSize", 0, 150, 1, P, true, 0.5);
        auto *transparency = field(w, "glowTransparency", 0, 100, 0, Pct, true);
        form->addRow(FormatPane::tr("Size"), size);
        form->addRow(FormatPane::tr("Transparency"), transparency);
        glow->body()->addLayout(form);
        const QString label = FormatPane::tr("Glow");
        bindCheck(pane, on, label, [](const Item &it) -> std::optional<bool> { return canChange(it, false) ? std::optional<bool>(it.fx.glow.on) : nullopt; }, [](Item &it, bool v) { if (v) it.fx.glow.on = true; else office::changeEffectsOf(it, [](Effects &fx) { fx.glow.on = false; }); }, Scope::Leaves);
        auto when = [](auto get) { return [get](const Item &it) -> std::optional<double> { return it.fx.glow.on && canChange(it, false) ? std::optional<double>(get(it.fx.glow)) : nullopt; }; };
        bindColor(pane, color, label, [](const Item &it) -> std::optional<ColorRef> { return it.fx.glow.on && canChange(it, false) ? std::optional<ColorRef>(it.fx.glow.color) : nullopt; },
                  [](Item &it, const ColorRef &c) { it.fx.glow.color = c; }, Scope::Leaves);
        bindNumber(pane, size, label, when([](const GlowFx &x) { return x.size; }), [](Item &it, double v) { it.fx.glow.size = v; }, Scope::Leaves);
        bindNumber(pane, transparency, label, when([](const GlowFx &x) { return x.transparency * 100; }), [](Item &it, double v) { it.fx.glow.transparency = v / 100; }, Scope::Leaves);
    }

    // ---- soft edges
    PaneSection *soft = page->addSection(FormatPane::tr("Soft Edges"), false, QStringLiteral("softEdges"));
    {
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        QWidget *w = soft->bodyWidget();
        QStringList names;
        for (int i = 0; i < softEdgeCount(); ++i) names << softEdgeName(i);
        softEdgePreset = presets(pane, w, "softEdgePreset", names, [](Effects &fx, int i) { applySoftEdge(fx, i); });
        form->addRow(FormatPane::tr("Presets"), softEdgePreset);
        auto *size = field(w, "softEdgeSize", 0, 100, 1, P, true, 0.5);
        form->addRow(FormatPane::tr("Size"), size);
        soft->body()->addLayout(form);
        bindNumber(pane, size, FormatPane::tr("Soft Edges"), [](const Item &it) -> std::optional<double> { return canChange(it, false) ? std::optional<double>(it.fx.softEdge) : nullopt; }, [](Item &it, double v) { if (v > 0) it.fx.softEdge = v; else office::changeEffectsOf(it, [](Effects &fx) { fx.softEdge = 0; }); }, Scope::Leaves);
    }

    // A line is drawn with its shadow and no other effect.
    s->enroll([=] {
        bool others = false;
        for (const Item *it : s->leaves()) others = others || it->type() != ItemType::Line;
        reflection->setVisible(others);
        glow->setVisible(others);
        soft->setVisible(others);
        // A table whose file has its effects as a graph (or a shadow in one) keeps them: the boxes that would replace them are off, and the note says why.
        // (a preset is set on the objects that can take it: its box is off only when none can)
        bool noShadow = false, noEffects = false, anyShadow = false, anyEffects = false;
        for (const Item *it : s->leaves()) {
            noShadow = noShadow || !canChange(*it, true);
            noEffects = noEffects || !canChange(*it, false);
            anyShadow = anyShadow || canChange(*it, true);
            anyEffects = anyEffects || canChange(*it, false);
        }
        shadowPreset->setEnabled(anyShadow);
        for (QComboBox *box : {reflectionPreset, glowPreset, softEdgePreset}) box->setEnabled(anyEffects);
        note->setVisible(noEffects);
        note->setText(noShadow ? FormatPane::tr("This table has a set of linked effects from its file, and an effect set here would replace them. To change its effects, take those off in the program that made the file.")
                               : FormatPane::tr("This table has a shadow in a set of linked effects from its file, and a glow, reflection, or soft edge set here would replace it. To use them, choose No Shadow on the Table Design tab first."));
    });
}

} // namespace jp::format
