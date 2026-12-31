#include "app/writeformatpane.h"

#include "app/icons.h"
#include "app/paneframe.h"
#include "app/propertyeditors.h"
#include "app/widgets.h"
#include "core/color.h"
#include "core/fill.h"
#include "core/style.h"
#include "core/writedoc.h"

#include <QCoreApplication>
#include <QFormLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <cmath>

namespace jp {

namespace {

// The words are the Format pane's of the other programs, so that they are translated once.
QString word(const char *text) { return QCoreApplication::translate("jp::FormatPane", text); }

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
    m_frame->setTitle(word("Format Shape"));
    m_frame->setAccessibleName(word("Format pane"));
    connect(m_frame, &PaneFrame::closeRequested, this, &WriteFormatPane::closeRequested);
    connect(m_frame, &PaneFrame::escaped, this, &WriteFormatPane::escaped);

    // ---- Fill & Line
    PanePage *fillPage = m_frame->addPage(QStringLiteral("fill"), icon(QStringLiteral("paint-bucket")), word("Fill & Line"));
    PaneSection *fillSection = fillPage->addSection(word("Fill"), true, QStringLiteral("fill"));
    m_fill = new FillEditor(fillSection->bodyWidget());
    m_fill->setBasicOnly(true);
    fillSection->body()->addWidget(m_fill);
    m_fillSection = fillSection;
    PaneSection *lineSection = fillPage->addSection(word("Line"), true, QStringLiteral("line"));
    m_line = new LineEditor(lineSection->bodyWidget());
    m_line->setBasicOnly(true);
    lineSection->body()->addWidget(m_line);

    connect(m_fill, &FillEditor::changed, this, [this](const FillChange &change) {
        if (m_loading) return;
        if (!m_fillEdited) m_fillWant = m_fillNow;
        m_fillEdited = true;
        change(m_fillWant);
    });
    connect(m_fill, &FillEditor::finished, this, [this] { commitFill(); });
    connect(m_line, &LineEditor::changed, this, [this](const StrokeChange &change) {
        if (m_loading) return;
        if (!m_lineEdited) m_lineWant = m_lineNow;
        m_lineEdited = true;
        change(m_lineWant);
    });
    connect(m_line, &LineEditor::finished, this, [this] { commitLine(); });

    // ---- Picture
    PanePage *picturePage = m_frame->addPage(QStringLiteral("picture"), icon(QStringLiteral("image")), word("Picture"));
    PaneSection *corrections = picturePage->addSection(word("Picture Corrections"), true, QStringLiteral("corrections"));
    auto *form = new QFormLayout();
    form->setContentsMargins(0, 0, 0, 0);
    m_brightness = percent(corrections->bodyWidget(), "imageBrightness");
    m_contrast = percent(corrections->bodyWidget(), "imageContrast");
    form->addRow(word("Brightness"), m_brightness);
    form->addRow(word("Contrast"), m_contrast);
    corrections->body()->addLayout(form);
    connect(m_brightness, &NumberField::edited, this, [this](double value) {
        if (m_loading) return;
        if (!m_correctionsEdited) m_contrastWant = m_contrastNow;
        m_correctionsEdited = true;
        m_brightnessWant = value / 100;
    });
    connect(m_contrast, &NumberField::edited, this, [this](double value) {
        if (m_loading) return;
        if (!m_correctionsEdited) m_brightnessWant = m_brightnessNow;
        m_correctionsEdited = true;
        m_contrastWant = value / 100;
    });
    connect(m_brightness, &NumberField::finished, this, [this] { commitCorrections(); });
    connect(m_contrast, &NumberField::finished, this, [this] { commitCorrections(); });
    reload();
}

QString WriteFormatPane::title() const { return m_frame->title(); }

void WriteFormatPane::reload()
{
    const write::PictureInfo info = m_host.info ? m_host.info() : write::PictureInfo();
    const ColorScheme scheme = m_host.colors ? m_host.colors() : ColorScheme();
    m_valid = info.valid && info.editable && !info.keptModel && (info.kind == write::DrawnKind::Picture || info.kind == write::DrawnKind::Shape || info.kind == write::DrawnKind::TextBox || info.kind == write::DrawnKind::Line);
    m_fillEdited = m_lineEdited = m_correctionsEdited = false;
    if (!m_valid) {
        m_frame->setMessage(word("Select a shape, text box, line, or picture to format it."));
        m_frame->setPageVisible(0, false);
        m_frame->setPageVisible(1, false);
        return;
    }
    m_frame->setMessage(QString());
    const bool picture = info.kind == write::DrawnKind::Picture, line = info.kind == write::DrawnKind::Line;
    m_frame->setTitle(picture ? word("Format Picture") : word("Format Shape"));
    m_frame->setPageVisible(0, !picture);
    m_frame->setPageVisible(1, picture);
    if (m_frame->currentPage() != (picture ? 1 : 0)) m_frame->setCurrentPage(picture ? 1 : 0);
    m_loading = true;
    // What the object has now, in the shared drawing model's terms. (A gradient or a picture as a fill is shown as no choice: the pane has no setting for either.)
    m_fillNow = Fill();
    if (info.pictureFill) m_fillNow.type = Fill::Picture;
    else if (!info.gradientFrom.isEmpty()) {
        m_fillNow.type = Fill::Gradient;
        m_fillNow.color = ColorRef::rgb(QColor(QLatin1Char('#') + info.gradientFrom));
    } else if (!info.fillColor.isEmpty()) {
        m_fillNow = Fill::solid(ColorRef::rgb(QColor(QLatin1Char('#') + info.fillColor)), info.fillTransparency);
    }
    m_lineNow = Stroke();
    m_lineNow.width = info.lineWeight > 0 ? info.lineWeight : 0.75;
    if (!info.lineColor.isEmpty()) m_lineNow.color = ColorRef::rgb(QColor(QLatin1Char('#') + info.lineColor));
    m_lineNow.dash = Stroke::Dash(dashIndex(info.lineDash));
    m_lineNow.transparency = info.lineTransparency;
    m_lineNow.cap = info.lineCap;
    m_lineNow.join = info.lineJoin;
    m_lineNow.compound = Stroke::Compound(std::clamp(info.lineCompound, 0, 4));
    m_lineNow.startArrow = info.arrowStart ? Arrow::Triangle : Arrow::None;
    m_lineNow.endArrow = info.arrowEnd ? Arrow::Triangle : Arrow::None;
    m_brightnessNow = info.brightness;
    m_contrastNow = info.contrast;
    m_fill->setScheme(scheme);
    m_fill->setFills({m_fillNow});
    m_line->setScheme(scheme);
    m_line->setArrowsShown(line);
    m_line->setStrokes({m_lineNow});
    m_fillSection->setVisible(!line);
    {
        QSignalBlocker a(m_brightness), b(m_contrast);
        m_brightness->setValue(std::round(info.brightness * 100));
        m_contrast->setValue(std::round(info.contrast * 100));
    }
    m_loading = false;
}

void WriteFormatPane::commitFill()
{
    if (!m_fillEdited || !m_host.change) return;
    m_fillEdited = false;
    const Fill want = m_fillWant, now = m_fillNow;
    const ColorScheme scheme = m_host.colors ? m_host.colors() : ColorScheme();
    const QString rgb = want.isNone() ? QString() : hexOf(want.color, scheme);
    const QString before = now.type == Fill::Solid && !now.color.isNone() ? hexOf(now.color, scheme) : QString();
    const double clear = want.isNone() || want.type != Fill::Solid ? 0 : std::clamp(want.transparency, 0.0, 1.0);
    m_host.change([=](write::WriteDoc &doc, int position) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, word("Fill"));
        bool any = false;
        const bool colorChanged = rgb != before || now.type != Fill::Solid;
        if (colorChanged && (want.type == Fill::Solid || want.isNone())) any = write::setShapeFill(doc, position, rgb) || any;
        // (a new color of the fill is written without the see-through share: it is put back)
        if (!rgb.isEmpty() && (!same(clear, now.type == Fill::Solid ? now.transparency : 0) || (colorChanged && clear > 0))) any = write::setShapeFillTransparency(doc, position, clear) || any;
        return any;
    });
    reload();
}

void WriteFormatPane::commitLine()
{
    if (!m_lineEdited || !m_host.change) return;
    m_lineEdited = false;
    const Stroke want = m_lineWant, now = m_lineNow;
    const ColorScheme scheme = m_host.colors ? m_host.colors() : ColorScheme();
    const bool wantNone = want.isNone(), nowNone = now.isNone();
    const QString rgb = wantNone ? QString() : hexOf(want.color, scheme);
    const QString dash = QLatin1String(kDashNames[std::clamp(int(want.dash), 0, 7)]);
    m_host.change([=](write::WriteDoc &doc, int position) {
        const write::WriteDoc::StepGroup together(doc);
        const write::WriteDoc::StepName name(doc, word("Line"));
        bool any = false;
        const bool drawn = rgb != hexOf(now.color, scheme) || !same(want.width, now.width) || want.dash != now.dash || wantNone != nowNone;
        if (drawn) any = write::setShapeLine(doc, position, rgb, want.width, dash) || any;
        if (wantNone) return any;
        // (a line that was written again has none of the settings it had: each that differs from the default is put back)
        const bool rewritten = drawn;
        if (!same(want.transparency, now.transparency) || (rewritten && want.transparency > 0)) any = write::setShapeLineTransparency(doc, position, want.transparency) || any;
        if (want.cap != now.cap || (rewritten && want.cap != Qt::FlatCap)) any = write::setShapeLineCap(doc, position, want.cap) || any;
        if (want.join != now.join || (rewritten && want.join != Qt::MiterJoin)) any = write::setShapeLineJoin(doc, position, want.join) || any;
        if (want.compound != now.compound || (rewritten && want.compound != Stroke::Single)) any = write::setShapeLineCompound(doc, position, int(want.compound)) || any;
        const bool start = want.startArrow != Arrow::None, end = want.endArrow != Arrow::None;
        if (start != (now.startArrow != Arrow::None) || end != (now.endArrow != Arrow::None)) any = write::setShapeLineEnds(doc, position, start, end) || any;
        return any;
    });
    reload();
}

void WriteFormatPane::commitCorrections()
{
    if (!m_correctionsEdited || !m_host.change) return;
    m_correctionsEdited = false;
    const double brightness = std::clamp(m_brightnessWant, -1.0, 1.0), contrast = std::clamp(m_contrastWant, -1.0, 1.0);
    m_host.change([=](write::WriteDoc &doc, int position) {
        const write::WriteDoc::StepName name(doc, word("Picture Corrections"));
        return write::setPictureCorrections(doc, position, brightness, contrast);
    });
    reload();
}

} // namespace jp
