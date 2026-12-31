#include "app/writeformatpane.h"

#include "app/icons.h"
#include "app/paneframe.h"
#include "app/propertyeditors.h"
#include "app/widgets.h"
#include "core/color.h"
#include "core/fill.h"
#include "core/style.h"
#include "core/writedoc.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <cmath>

namespace jp {

namespace {

// The names the drawing format gives the dashes, in the order of Stroke::Dash.
const char *const kDashNames[] = {"solid", "dot", "sysDot", "dash", "dashDot", "lgDash", "lgDashDot", "lgDashDotDot"};

QString hexOf(const ColorRef &c, const ColorScheme &scheme) { return c.isNone() ? QString() : c.resolve(scheme).name(QColor::HexRgb).mid(1).toUpper(); }

int dashIndex(const QString &name)
{
    for (int i = 0; i < 8; ++i)
        if (name == QLatin1String(kDashNames[i])) return i;
    return 0;
}

bool same(double a, double b) { return std::abs(a - b) < 1e-6; }

// What the model keeps of a line's width, in points.
constexpr double kLeastWidth = 0.25, kMostWidth = 100;
// What the model keeps of a size, in points (the Size boxes of the ribbon hold the same).
constexpr double kLeastSize = write::kLeastPictureSize, kMostSize = write::kMostPictureSize;

NumberField *percent(QWidget *parent, const char *name)
{
    auto *f = new NumberField(parent);
    f->setObjectName(QLatin1String(name));
    f->setRange(-100, 100);
    f->setDecimals(0);
    f->setSuffix(QStringLiteral("%"));
    f->setSlider(true);
    return f;
}

} // namespace

WriteFormatPane::WriteFormatPane(const Host &host, QWidget *parent) : QWidget(parent), m_host(host)
{
    setObjectName(QStringLiteral("writeFormatPane"));
    // (every color button of the pane offers the colors of the document being formatted)
    ColorButton::setSchemeSource(this, [this] { return m_host.colors ? m_host.colors() : ColorScheme(); });
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    m_frame = new PaneFrame(this);
    v->addWidget(m_frame);
    m_frame->setTitle(QCoreApplication::translate("jp::FormatPane", "Format Shape"));
    m_frame->setAccessibleName(QCoreApplication::translate("jp::FormatPane", "Format pane"));
    connect(m_frame, &PaneFrame::closeRequested, this, &WriteFormatPane::closeRequested);
    connect(m_frame, &PaneFrame::escaped, this, &WriteFormatPane::escaped);

    // ---- Fill & Line
    PanePage *fillPage = m_frame->addPage(QStringLiteral("fill"), icon(QStringLiteral("paint-bucket")), QCoreApplication::translate("jp::FormatPane", "Fill & Line"));
    PaneSection *fillSection = fillPage->addSection(QCoreApplication::translate("jp::FormatPane", "Fill"), true, QStringLiteral("fill"));
    m_fill = new FillEditor(fillSection->bodyWidget());
    m_fill->setBasicOnly(true);
    fillSection->body()->addWidget(m_fill);
    m_fillSection = fillSection;
    PaneSection *lineSection = fillPage->addSection(QCoreApplication::translate("jp::FormatPane", "Line"), true, QStringLiteral("line"));
    m_line = new LineEditor(lineSection->bodyWidget());
    m_line->setBasicOnly(true);
    // (The file keeps a line of 0.25 to 100 points; none is the choice of No line.)
    m_line->setWidthRange(0.25, 100);
    lineSection->body()->addWidget(m_line);

    // (Edits are made to a copy of what each object has, one for each, and written when the control is done.)
    connect(m_fill, &FillEditor::changed, this, [this](const FillChange &change) {
        if (m_loading) return;
        if (!m_fillEdited) {
            m_fillWant.clear();
            for (const Look &l : shapes()) m_fillWant << l.fill;
        }
        m_fillEdited = true;
        for (Fill &f : m_fillWant) change(f);
    });
    connect(m_fill, &FillEditor::finished, this, [this] { commitFill(); });
    connect(m_line, &LineEditor::changed, this, [this](const StrokeChange &change) {
        if (m_loading) return;
        if (!m_lineEdited) {
            m_lineWant.clear();
            for (const Look &l : shapes()) m_lineWant << l.line;
        }
        m_lineEdited = true;
        for (Stroke &st : m_lineWant) change(st);
    });
    connect(m_line, &LineEditor::finished, this, [this] { commitLine(); });

    // ---- Size & Properties
    PanePage *sizePage = m_frame->addPage(QStringLiteral("size"), icon(QStringLiteral("scaling")), QCoreApplication::translate("jp::FormatPane", "Size & Properties"));
    PaneSection *sizeSection = sizePage->addSection(QCoreApplication::translate("jp::FormatPane", "Size"), true, QStringLiteral("size"));
    auto *sizeForm = new QFormLayout();
    sizeForm->setContentsMargins(0, 0, 0, 0);
    auto sizeBox = [&](const char *name) {
        auto *f = new NumberField(sizeSection->bodyWidget());
        f->setObjectName(QLatin1String(name));
        f->setMeasure(true);
        f->setRange(0, kMostSize);
        return f;
    };
    m_height = sizeBox("sizeHeight");
    m_width = sizeBox("sizeWidth");
    m_rotation = new NumberField(sizeSection->bodyWidget());
    m_rotation->setObjectName(QStringLiteral("sizeRotation"));
    m_rotation->setRange(0, 359.9);
    m_rotation->setDecimals(1);
    m_rotation->setStep(1);
    m_rotation->setSuffix(QStringLiteral("°"));
    m_lock = new QCheckBox(QCoreApplication::translate("jp::FormatPane", "Lock aspect ratio"), sizeSection->bodyWidget());
    m_lock->setObjectName(QStringLiteral("lockAspect"));
    sizeForm->addRow(QCoreApplication::translate("jp::FormatPane", "Height"), m_height);
    sizeForm->addRow(QCoreApplication::translate("jp::FormatPane", "Width"), m_width);
    sizeForm->addRow(QCoreApplication::translate("jp::FormatPane", "Rotation"), m_rotation);
    sizeSection->body()->addLayout(sizeForm);
    sizeSection->body()->addWidget(m_lock);
    connect(m_height, &NumberField::edited, this, [this](double v) {
        if (m_loading) return;
        m_heightEdited = true;
        m_heightWant = v;
    });
    connect(m_width, &NumberField::edited, this, [this](double v) {
        if (m_loading) return;
        m_widthEdited = true;
        m_widthWant = v;
    });
    connect(m_rotation, &NumberField::edited, this, [this](double v) {
        if (m_loading) return;
        m_rotationEdited = true;
        m_rotationWant = v;
    });
    connect(m_height, &NumberField::finished, this, [this] { commitSize(); });
    connect(m_width, &NumberField::finished, this, [this] { commitSize(); });
    connect(m_rotation, &NumberField::finished, this, [this] { commitRotation(); });
    connect(m_lock, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_loading && m_host.setLockAspect) m_host.setLockAspect(on);
    });

    // ---- Picture
    PanePage *picturePage = m_frame->addPage(QStringLiteral("picture"), icon(QStringLiteral("image")), QCoreApplication::translate("jp::FormatPane", "Picture"));
    PaneSection *corrections = picturePage->addSection(QCoreApplication::translate("jp::FormatPane", "Picture Corrections"), true, QStringLiteral("corrections"));
    auto *form = new QFormLayout();
    form->setContentsMargins(0, 0, 0, 0);
    m_brightness = percent(corrections->bodyWidget(), "imageBrightness");
    m_contrast = percent(corrections->bodyWidget(), "imageContrast");
    form->addRow(QCoreApplication::translate("jp::FormatPane", "Brightness"), m_brightness);
    form->addRow(QCoreApplication::translate("jp::FormatPane", "Contrast"), m_contrast);
    corrections->body()->addLayout(form);
    connect(m_brightness, &NumberField::edited, this, [this](double value) {
        if (m_loading) return;
        m_brightnessEdited = true;
        m_brightnessWant = value / 100;
    });
    connect(m_contrast, &NumberField::edited, this, [this](double value) {
        if (m_loading) return;
        m_contrastEdited = true;
        m_contrastWant = value / 100;
    });
    connect(m_brightness, &NumberField::finished, this, [this] { commitCorrections(); });
    connect(m_contrast, &NumberField::finished, this, [this] { commitCorrections(); });
    reload();
}

QString WriteFormatPane::title() const { return m_frame->title(); }

QVector<WriteFormatPane::Look> WriteFormatPane::shapes() const
{
    QVector<Look> out;
    for (const Look &l : m_now)
        if (!l.picture) out << l;
    return out;
}

QVector<WriteFormatPane::Look> WriteFormatPane::pictures() const
{
    QVector<Look> out;
    for (const Look &l : m_now)
        if (l.picture) out << l;
    return out;
}

namespace {
// A number the objects share, or blank where they differ.
void showShared(NumberField *field, const QVector<double> &values)
{
    bool agree = true;
    for (const double v : values) agree = agree && same(v, values.first());
    if (agree) field->setValue(values.first());
    else field->setMixed(true);
}
} // namespace

void WriteFormatPane::reload()
{
    const QVector<Target> targets = m_host.targets ? m_host.targets() : QVector<Target>();
    const ColorScheme scheme = m_host.colors ? m_host.colors() : ColorScheme();
    // (Other objects than the ones of a control part way through its change: that change says no more, and is not made to them.)
    bool unchanged = targets.size() == m_now.size();
    for (int i = 0; unchanged && i < targets.size(); ++i) unchanged = targets[i].position == m_now[i].position;
    if (!unchanged)
        for (NumberField *f : findChildren<NumberField *>()) f->abandon();
    m_fillEdited = m_lineEdited = m_brightnessEdited = m_contrastEdited = false;
    m_heightEdited = m_widthEdited = m_rotationEdited = false;
    m_now.clear();
    for (const Target &t : targets) {
        const write::PictureInfo &info = t.info;
        Look look;
        look.position = t.position;
        look.picture = info.kind == write::DrawnKind::Picture;
        // What the object has now, in the shared drawing model's terms. (A gradient or a picture as a fill is shown as no choice: the pane has no setting for either.)
        if (info.pictureFill) look.fill.type = Fill::Picture;
        else if (!info.gradientFrom.isEmpty()) {
            look.fill.type = Fill::Gradient;
            look.fill.color = ColorRef::rgb(QColor(QLatin1Char('#') + info.gradientFrom));
        } else if (!info.fillColor.isEmpty()) {
            look.fill = Fill::solid(ColorRef::rgb(QColor(QLatin1Char('#') + info.fillColor)), info.fillTransparency);
        }
        look.line.width = info.lineWeight > 0 ? info.lineWeight : 0.75;
        if (!info.lineColor.isEmpty()) look.line.color = ColorRef::rgb(QColor(QLatin1Char('#') + info.lineColor));
        look.line.dash = Stroke::Dash(dashIndex(info.lineDash));
        look.line.transparency = info.lineTransparency;
        look.line.cap = info.lineCap;
        look.line.join = info.lineJoin;
        look.line.compound = Stroke::Compound(std::clamp(info.lineCompound, 0, 4));
        look.line.startArrow = info.arrowStart ? Arrow::Triangle : Arrow::None;
        look.line.endArrow = info.arrowEnd ? Arrow::Triangle : Arrow::None;
        look.width = info.width;
        look.height = info.height;
        look.rotation = info.rotation;
        look.brightness = info.brightness;
        look.contrast = info.contrast;
        m_now << look;
    }
    if (m_now.isEmpty()) {
        m_frame->setMessage(QCoreApplication::translate("jp::FormatPane", "Select a shape, text box, line, or picture to format it."));
        m_frame->setPageVisible(0, false);
        m_frame->setPageVisible(1, false);
        m_frame->setPageVisible(2, false);
        return;
    }
    m_frame->setMessage(QString());
    const QVector<Look> shape = shapes(), picture = pictures();
    const bool onlyPictures = shape.isEmpty();
    // (arrowheads and no fill: only when every shape of the selection is a line)
    bool onlyLines = true;
    for (const Target &t : targets)
        if (t.info.kind != write::DrawnKind::Picture) onlyLines = onlyLines && t.info.kind == write::DrawnKind::Line;
    m_frame->setTitle(onlyPictures ? QCoreApplication::translate("jp::FormatPane", "Format Picture") : QCoreApplication::translate("jp::FormatPane", "Format Shape"));
    m_frame->setPageVisible(0, !onlyPictures);
    m_frame->setPageVisible(1, true);
    m_frame->setPageVisible(2, onlyPictures);
    if (m_frame->currentPage() != 1 && m_frame->currentPage() != (onlyPictures ? 2 : 0)) m_frame->setCurrentPage(onlyPictures ? 2 : 0);   // (the Size page stays while it is the one being used)
    m_loading = true;
    QVector<Fill> fills;
    QVector<Stroke> strokes;
    for (const Look &l : shape) {
        fills << l.fill;
        strokes << l.line;
    }
    m_fill->setScheme(scheme);
    m_fill->setFills(fills);
    m_line->setScheme(scheme);
    m_line->setArrowsShown(!shape.isEmpty() && onlyLines);
    m_line->setStrokes(strokes);
    m_fillSection->setVisible(!onlyLines);
    {
        QSignalBlocker a(m_height), b(m_width), c(m_rotation), d(m_lock);
        QVector<double> hs, ws, rs;
        for (const Look &l : m_now) {
            hs << l.height;
            ws << l.width;
            rs << std::round(l.rotation * 10) / 10;
        }
        showShared(m_height, hs);
        showShared(m_width, ws);
        showShared(m_rotation, rs);
        m_lock->setChecked(!m_host.lockAspect || m_host.lockAspect());
    }
    {
        QSignalBlocker a(m_brightness), b(m_contrast);
        QVector<double> bs, cs;
        for (const Look &l : picture) {
            bs << std::round(l.brightness * 100);
            cs << std::round(l.contrast * 100);
        }
        if (!picture.isEmpty()) {
            showShared(m_brightness, bs);
            showShared(m_contrast, cs);
        }
    }
    m_loading = false;
}

void WriteFormatPane::commitFill()
{
    if (!m_fillEdited || !m_host.change) return;
    m_fillEdited = false;
    const QVector<Look> now = shapes();
    const QVector<Fill> want = m_fillWant;
    if (want.size() != now.size()) return;
    const ColorScheme scheme = m_host.colors ? m_host.colors() : ColorScheme();
    m_host.change([=](write::WriteDoc &doc, const QVector<int> &picked) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, QCoreApplication::translate("jp::FormatPane", "Fill"));
        bool any = false;
        for (int i = 0; i < now.size(); ++i) {
            if (!picked.contains(now[i].position)) continue;
            const int position = now[i].position;
            const Fill &w = want[i], &n = now[i].fill;
            const QString rgb = w.isNone() ? QString() : hexOf(w.color, scheme);
            const QString before = n.type == Fill::Solid && !n.color.isNone() ? hexOf(n.color, scheme) : QString();
            const double clear = w.isNone() || w.type != Fill::Solid ? 0 : std::clamp(w.transparency, 0.0, 1.0);
            const bool colorChanged = rgb != before || n.type != Fill::Solid;
            if (colorChanged && (w.type == Fill::Solid || w.isNone())) any = write::setShapeFill(doc, position, rgb) || any;
            // (a new color of the fill is written without the see-through share: it is put back)
            if (!rgb.isEmpty() && (!same(clear, n.type == Fill::Solid ? n.transparency : 0) || (colorChanged && clear > 0))) any = write::setShapeFillTransparency(doc, position, clear) || any;
        }
        return any;
    });
    reload();
}

void WriteFormatPane::commitLine()
{
    if (!m_lineEdited || !m_host.change) return;
    m_lineEdited = false;
    const QVector<Look> now = shapes();
    const QVector<Stroke> want = m_lineWant;
    if (want.size() != now.size()) return;
    const ColorScheme scheme = m_host.colors ? m_host.colors() : ColorScheme();
    m_host.change([=](write::WriteDoc &doc, const QVector<int> &picked) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, QCoreApplication::translate("jp::FormatPane", "Line"));
        bool any = false;
        for (int i = 0; i < now.size(); ++i) {
            if (!picked.contains(now[i].position)) continue;
            const int position = now[i].position;
            const Stroke &w = want[i], &n = now[i].line;
            const bool wantNone = w.isNone(), nowNone = n.isNone();
            const QString rgb = wantNone ? QString() : hexOf(w.color, scheme);
            const QString dash = QLatin1String(kDashNames[std::clamp(int(w.dash), 0, 7)]);
            // (the file keeps 0.25 to 100 points; a line of none is the choice of No line, never a width)
            const double width = std::clamp(w.width, kLeastWidth, kMostWidth);
            const bool drawn = wantNone != nowNone || (!wantNone && (rgb != hexOf(n.color, scheme) || !same(width, n.width) || w.dash != n.dash));
            if (drawn) any = write::setShapeLine(doc, position, rgb, width, dash) || any;
            if (wantNone) continue;
            // (a line that was written again has none of the settings it had: each that differs from the default is put back)
            const bool rewritten = drawn;
            if (!same(w.transparency, n.transparency) || (rewritten && w.transparency > 0)) any = write::setShapeLineTransparency(doc, position, w.transparency) || any;
            if (w.cap != n.cap || (rewritten && w.cap != Qt::FlatCap)) any = write::setShapeLineCap(doc, position, w.cap) || any;
            if (w.join != n.join || (rewritten && w.join != Qt::MiterJoin)) any = write::setShapeLineJoin(doc, position, w.join) || any;
            if (w.compound != n.compound || (rewritten && w.compound != Stroke::Single)) any = write::setShapeLineCompound(doc, position, int(w.compound)) || any;
            const bool start = w.startArrow != Arrow::None, end = w.endArrow != Arrow::None;
            if (start != (n.startArrow != Arrow::None) || end != (n.endArrow != Arrow::None)) any = write::setShapeLineEnds(doc, position, start, end) || any;
        }
        return any;
    });
    reload();
}

void WriteFormatPane::commitSize()
{
    if (!(m_heightEdited || m_widthEdited) || !m_host.change) return;
    const QVector<Look> now = m_now;
    const bool heightSet = m_heightEdited, widthSet = m_widthEdited;
    // (a typed number is held to what the model keeps before the other side follows it, so that a locked ratio stays)
    const double height = std::clamp(m_heightWant, kLeastSize, kMostSize), width = std::clamp(m_widthWant, kLeastSize, kMostSize);
    const bool lock = m_lock->isChecked();
    m_heightEdited = m_widthEdited = false;
    m_host.change([=](write::WriteDoc &doc, const QVector<int> &picked) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, QCoreApplication::translate("jp::FormatPane", "Size"));
        bool any = false;
        for (const Look &l : now) {
            if (!picked.contains(l.position)) continue;
            // (as the ribbon's Size boxes: with the ratio locked the other side follows, and the limits hold the size as a whole)
            double w = l.width, h = l.height;
            if (lock && (l.width <= 0 || l.height <= 0)) continue;
            if (heightSet) {
                h = height;
                if (lock) w = l.width * height / l.height;
            }
            if (widthSet) {
                w = width;
                if (lock) h = l.height * width / l.width;
            }
            if (lock) write::clampKeepingRatio(&w, &h);
            if (same(w, l.width) && same(h, l.height)) continue;
            any = write::setPictureSize(doc, l.position, w, h) || any;
        }
        return any;
    });
    reload();
}

void WriteFormatPane::commitRotation()
{
    if (!m_rotationEdited || !m_host.change) return;
    const QVector<Look> now = m_now;
    const double degrees = m_rotationWant;
    m_rotationEdited = false;
    m_host.change([=](write::WriteDoc &doc, const QVector<int> &picked) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, QCoreApplication::translate("jp::FormatPane", "Rotation"));
        bool any = false;
        for (const Look &l : now)
            if (picked.contains(l.position)) any = write::setShapeRotation(doc, l.position, degrees) || any;
        return any;
    });
    reload();
}

void WriteFormatPane::commitCorrections()
{
    if (!(m_brightnessEdited || m_contrastEdited) || !m_host.change) return;
    const QVector<Look> now = pictures();
    const bool brightnessSet = m_brightnessEdited, contrastSet = m_contrastEdited;
    const double brightness = std::clamp(m_brightnessWant, -1.0, 1.0), contrast = std::clamp(m_contrastWant, -1.0, 1.0);
    m_brightnessEdited = m_contrastEdited = false;
    m_host.change([=](write::WriteDoc &doc, const QVector<int> &picked) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, QCoreApplication::translate("jp::FormatPane", "Picture Corrections"));
        bool any = false;
        // (what one of them has that was not set stays as it is)
        for (const Look &l : now)
            if (picked.contains(l.position)) any = write::setPictureCorrections(doc, l.position, brightnessSet ? brightness : l.brightness, contrastSet ? contrast : l.contrast) || any;
        return any;
    });
    reload();
}

} // namespace jp
