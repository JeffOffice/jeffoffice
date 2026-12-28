#include "app/deckdialogs.h"
#include "app/linktargetpicker.h"
#include "app/printerpapers.h"
#include "app/soundchoice.h"
#include "app/uistyle.h"

#include "app/widgets.h"
#include "io/odpexport.h"
#include "io/pptxexport.h"
#include "io/presentationdefaults.h"
#include "office/hyperlink.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace jp {

namespace {
// The row of buttons that end the Apply and Apply to All dialogs.
QDialogButtonBox *applyButtons(QDialog *dlg, bool *all)
{
    auto *box = new jp::ButtonBox(dlg);
    QPushButton *apply = box->addButton(QCoreApplication::translate("DeckDialogs", "Apply"), QDialogButtonBox::AcceptRole);
    QPushButton *applyAll = box->addButton(QCoreApplication::translate("DeckDialogs", "Apply to All"), QDialogButtonBox::AcceptRole);
    box->addButton(QDialogButtonBox::Cancel);
    apply->setObjectName(QStringLiteral("apply"));
    applyAll->setObjectName(QStringLiteral("applyToAll"));
    apply->setDefault(true);
    QObject::connect(apply, &QPushButton::clicked, dlg, [dlg, all] { *all = false; dlg->accept(); });
    QObject::connect(applyAll, &QPushButton::clicked, dlg, [dlg, all] { *all = true; dlg->accept(); });
    QObject::connect(box, &QDialogButtonBox::rejected, dlg, &QDialog::reject);
    return box;
}
} // namespace

HeaderFooterDialog::HeaderFooterDialog(const deck::FooterOptions &o, QWidget *parent, const deck::PrintHeaderFooter *print, const deck::PrintHeaderFooter *handouts)
    : QDialog(parent), m_start(o)
{
    setWindowTitle(tr("Header & Footer"));
    setObjectName(QStringLiteral("headerFooterDialog"));
    auto *outer = new QVBoxLayout(this);
    auto *lay = new QVBoxLayout();
    lay->addWidget(new QLabel(tr("Include on slide")));
    m_date = new QCheckBox(tr("Date and time"));
    m_date->setObjectName(QStringLiteral("date"));
    m_number = new QCheckBox(tr("Slide number"));
    m_number->setObjectName(QStringLiteral("slideNumber"));
    m_footer = new QCheckBox(tr("Footer"));
    m_footer->setObjectName(QStringLiteral("footer"));
    m_text = new QLineEdit(o.footerText);
    m_text->setObjectName(QStringLiteral("footerText"));
    m_text->setAccessibleName(tr("Footer text"));
    m_text->setMinimumWidth(280);
    m_skipTitle = new QCheckBox(tr("Don't show on title slide"));
    m_skipTitle->setObjectName(QStringLiteral("skipTitle"));
    m_date->setChecked(o.date);
    m_number->setChecked(o.slideNumber);
    m_footer->setChecked(o.footer);
    m_skipTitle->setChecked(o.skipTitleSlide);
    m_text->setEnabled(o.footer);
    connect(m_footer, &QCheckBox::toggled, m_text, &QWidget::setEnabled);
    lay->addWidget(m_date);
    lay->addWidget(m_number);
    auto *footerRow = new QHBoxLayout();
    footerRow->addWidget(m_footer);
    footerRow->addWidget(m_text, 1);
    lay->addLayout(footerRow);
    lay->addSpacing(6);
    lay->addWidget(m_skipTitle);
    if (print) {
        auto *tabs = new QTabWidget(this);
        tabs->setObjectName(QStringLiteral("headerFooterTabs"));
        auto *slidePage = new QWidget(tabs);
        slidePage->setLayout(lay);
        tabs->addTab(slidePage, tr("Slide"));
        if (handouts && !(*handouts == *print)) {
            // Each set stays as it is unless it is changed here: two sets, not one written over both.
            auto *both = new QTabWidget(tabs);
            both->setObjectName(QStringLiteral("headerFooterNotesAndHandouts"));
            m_print = new PrintHeaderFooterPanel(*print, both);
            m_printHandouts = new PrintHeaderFooterPanel(*handouts, both);
            both->addTab(m_print, tr("Notes pages"));
            both->addTab(m_printHandouts, tr("Handouts"));
            tabs->addTab(both, tr("Notes and Handouts"));
        } else {
            m_print = new PrintHeaderFooterPanel(*print, tabs);
            tabs->addTab(m_print, tr("Notes and Handouts"));
        }
        outer->addWidget(tabs);
    } else {
        outer->addLayout(lay);
    }
    outer->addWidget(applyButtons(this, &m_all));
}

deck::PrintHeaderFooter HeaderFooterDialog::printChoice(deck::PrintedPages pages) const
{
    if (pages == deck::PrintedPages::Handouts && m_printHandouts) return m_printHandouts->choice();
    return m_print ? m_print->choice() : deck::PrintHeaderFooter();
}

PrintHeaderFooterPanel::PrintHeaderFooterPanel(const deck::PrintHeaderFooter &start, QWidget *parent) : QWidget(parent)
{
    auto *lay = new QVBoxLayout(this);
    lay->addWidget(new QLabel(tr("Include on notes pages and handouts")));
    auto *form = new QFormLayout();
    auto row = [&](QCheckBox *&box, QLineEdit *&text, const char *boxName, const char *textName, const QString &label, const QString &about, bool on, const QString &typed) {
        box = new QCheckBox(label, this);
        box->setObjectName(QString::fromLatin1(boxName));
        box->setChecked(on);
        text = new QLineEdit(typed, this);
        text->setObjectName(QString::fromLatin1(textName));
        text->setAccessibleName(about);
        text->setMinimumWidth(280);
        text->setEnabled(on);
        connect(box, &QCheckBox::toggled, text, &QWidget::setEnabled);
        form->addRow(box, text);
    };
    row(m_date, m_dateText, "hfDate", "hfDateText", tr("Date"), tr("Date text"), start.date, start.dateText);
    m_dateText->setPlaceholderText(tr("Today's date, when this is empty"));
    row(m_header, m_headerText, "hfHeader", "hfHeaderText", tr("Header"), tr("Header text"), start.header, start.headerText);
    row(m_footer, m_footerText, "hfFooter", "hfFooterText", tr("Footer"), tr("Footer text"), start.footer, start.footerText);
    lay->addLayout(form);
    m_number = new QCheckBox(tr("Page number"), this);
    m_number->setObjectName(QStringLiteral("hfPageNumber"));
    m_number->setChecked(start.pageNumber);
    lay->addWidget(m_number);
}

deck::PrintHeaderFooter PrintHeaderFooterPanel::choice() const
{
    deck::PrintHeaderFooter hf;
    hf.date = m_date->isChecked();
    hf.dateText = m_dateText->text();
    hf.header = m_header->isChecked();
    hf.headerText = m_headerText->text();
    hf.footer = m_footer->isChecked();
    hf.footerText = m_footerText->text();
    hf.pageNumber = m_number->isChecked();
    return hf;
}

PrintHeaderFooterDialog::PrintHeaderFooterDialog(const deck::PrintHeaderFooter &start, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Header & Footer"));
    setObjectName(QStringLiteral("printHeaderFooterDialog"));
    auto *lay = new QVBoxLayout(this);
    m_panel = new PrintHeaderFooterPanel(start, this);
    lay->addWidget(m_panel);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
}

deck::FooterOptions HeaderFooterDialog::options() const
{
    deck::FooterOptions o = m_start;
    o.date = m_date->isChecked();
    o.slideNumber = m_number->isChecked();
    o.footer = m_footer->isChecked();
    o.footerText = m_text->text();
    o.skipTitleSlide = m_skipTitle->isChecked();
    return o;
}

BackgroundDialog::BackgroundDialog(const QColor &current, const ColorScheme &scheme, QWidget *parent)
    : BackgroundDialog(Fill::solid(ColorRef::rgb(current)), scheme, {}, {}, parent)
{
}

BackgroundDialog::BackgroundDialog(const Fill &current, const ColorScheme &scheme, const ImageLookup &images, const std::function<QString()> &pickPicture, QWidget *parent)
    : QDialog(parent), m_fill(current), m_pick(pickPicture)
{
    setWindowTitle(tr("Format Background"));
    setObjectName(QStringLiteral("backgroundDialog"));
    auto *lay = new QVBoxLayout(this);
    m_editor = new FillEditor(this);
    m_editor->setObjectName(QStringLiteral("backgroundFill"));
    m_editor->setScheme(scheme);
    m_editor->setImageProvider(images);
    m_editor->setFills({m_fill});
    lay->addWidget(m_editor);
    m_hide = new QCheckBox(tr("Hide background graphics"));
    m_hide->setObjectName(QStringLiteral("hideGraphics"));
    lay->addWidget(m_hide);
    connect(m_editor, &FillEditor::changed, this, [this](const FillChange &change) {
        change(m_fill);
        m_editor->setFills({m_fill});
    });
    connect(m_editor, &FillEditor::pictureRequested, this, [this] {
        const QString id = m_pick ? m_pick() : QString();
        if (id.isEmpty()) return;
        const double t = m_fill.transparency;
        if (m_fill.type != Fill::Picture && m_fill.type != Fill::Texture) m_fill = Fill();
        m_fill.type = m_fill.type == Fill::Texture ? Fill::Texture : Fill::Picture;
        m_fill.imageId = id;
        m_fill.transparency = t;
        m_fill.blipEffects.clear();
        m_editor->setFills({m_fill});
    });
    lay->addSpacing(6);
    QDialogButtonBox *buttons = applyButtons(this, &m_all);
    QPushButton *reset = buttons->addButton(tr("Reset Background"), QDialogButtonBox::ResetRole);
    reset->setObjectName(QStringLiteral("resetBackground"));
    reset->setAutoDefault(false);
    connect(reset, &QPushButton::clicked, this, [this] {
        m_reset = true;
        accept();
    });
    lay->addWidget(buttons);
}

void BackgroundDialog::setHideGraphics(bool hide) { m_hide->setChecked(hide); }
bool BackgroundDialog::hideGraphics() const { return m_hide->isChecked(); }

LinkDialog::LinkDialog(const QString &current, int slides, const QVector<QPair<int, QString>> &shows, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Insert Link"));
    setObjectName(QStringLiteral("linkDialog"));
    auto *lay = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    m_display = new QLineEdit(this);
    m_display->setObjectName(QStringLiteral("linkText"));
    m_displayLabel = new QLabel(tr("Text to display"), this);
    form->addRow(m_displayLabel, m_display);
    lay->addLayout(form);
    m_picker = new LinkTargetPicker(this);
    m_picker->setPlaceNames(tr("Place in this presentation"), tr("Place"));
    QVector<LinkPlace> places = {{tr("Next slide"), QStringLiteral("#next")}, {tr("Previous slide"), QStringLiteral("#previous")}, {tr("First slide"), QStringLiteral("#first")},
                                 {tr("Last slide"), QStringLiteral("#last")}, {tr("Last slide viewed"), QStringLiteral("#lastviewed")}};
    for (int i = 1; i <= slides && places.size() <= kMostLinkPlaces; ++i) places.push_back({tr("Slide %1").arg(i), office::slideLink(i)});
    for (const auto &show : shows) {
        if (places.size() > kMostLinkPlaces) break;
        places.push_back({tr("Custom show: %1").arg(show.second), office::customShowLink(show.first, false)});
        places.push_back({tr("Custom show, then back: %1").arg(show.second), office::customShowLink(show.first, true)});
    }
    places.push_back({tr("End show"), QStringLiteral("#end")});
    // The place the link has now is always in the list (first), so editing it never sends it somewhere else.
    LinkPlace here;
    const office::LinkTarget now = office::parseLink(current);
    switch (now.kind) {
    case office::LinkKind::Mail: case office::LinkKind::File: case office::LinkKind::Deck: case office::LinkKind::None: case office::LinkKind::Web: break;
    default: {
        here.value = now.kind == office::LinkKind::Slide ? office::slideLink(now.slide) : now.kind == office::LinkKind::CustomShow ? office::customShowLink(now.slide, now.back) : current.trimmed().toLower();
        bool listed = false;
        for (const LinkPlace &p : places) listed |= p.value == here.value;
        if (!listed) here.label = now.kind == office::LinkKind::Slide ? tr("Slide %1").arg(now.slide) : tr("Current link: %1").arg(current.trimmed().left(120));
        else here = LinkPlace();
    }
    }
    m_picker->setPlaces(places, here);
    m_picker->enableAppDocument(tr("Another presentation"), tr("Presentations (*.pptx *.ppsx *.pptm *.ppsm *.ppt *.pps *.odp)"));
    m_picker->enableNewDocument(tr("Presentations (*.pptx)"), {QStringLiteral("pptx"), QStringLiteral("odp")}, [](const QString &path, QString *why) {
        QString error;
        const auto blank = deck::newDefaultPresentation();
        const QByteArray bytes = path.endsWith(QLatin1String(".odp"), Qt::CaseInsensitive) ? deck::exportOdp(*blank, false, &error) : deck::exportPresentation(*blank, &error);
        QFile f(path);
        if (bytes.isEmpty() || !f.open(QIODevice::WriteOnly | QIODevice::NewOnly) || f.write(bytes) != bytes.size()) {
            if (why) *why = tr("The new presentation could not be written there.");
            return false;
        }
        return true;
    });
    lay->addWidget(m_picker);
    m_problem = new QLabel(this);
    m_problem->setObjectName(QStringLiteral("linkProblem"));
    m_problem->setWordWrap(true);
    m_problem->setTextFormat(Qt::PlainText);
    lay->addWidget(m_problem);
    m_playSound = new QCheckBox(tr("Play sound"), this);
    m_playSound->setObjectName(QStringLiteral("linkPlaySound"));
    m_soundList = new SoundChoice(true, this);
    m_soundList->setObjectName(QStringLiteral("linkSound"));
    m_soundList->setAccessibleName(QCoreApplication::translate("jp::AnimationOptionsDialog", "Sound"));
    m_soundList->setEnabled(false);
    auto *soundRow = new QHBoxLayout();
    soundRow->addWidget(m_playSound);
    soundRow->addWidget(m_soundList, 1);
    lay->addLayout(soundRow);
    m_playSound->hide();
    m_soundList->hide();
    // Checking the box asks for a file when there is none yet, and stays unchecked when none is picked.
    connect(m_playSound, &QCheckBox::clicked, this, [this](bool on) {
        if (on && m_soundList->kind() == deck::SoundKind::None && !m_soundList->chooseFile()) m_playSound->setChecked(false);
        m_soundList->setEnabled(m_playSound->isChecked());
    });
    setDisplayShown(QString(), false);
    switch (now.kind) {
    case office::LinkKind::Mail: m_picker->setKind(LinkTargetPicker::Email); m_picker->setAddress(now.address.mid(7)); break;
    case office::LinkKind::File: m_picker->setKind(LinkTargetPicker::File); m_picker->setAddress(now.address); break;
    case office::LinkKind::Deck: m_picker->setKind(LinkTargetPicker::AppDocument); m_picker->setAddress(now.address); break;
    case office::LinkKind::None:
        if (!current.trimmed().isEmpty()) m_picker->setAddress(current.trimmed());
        break;
    case office::LinkKind::Web: m_picker->setAddress(now.address); break;
    default:
        m_picker->setKind(LinkTargetPicker::Place);
        m_picker->setPlaceValue(now.kind == office::LinkKind::Slide ? office::slideLink(now.slide) : now.kind == office::LinkKind::CustomShow ? office::customShowLink(now.slide, now.back) : current.trimmed().toLower());
        break;
    }
    // (A file chosen here is a path on this computer; one typed may be anywhere, and is never looked for.)
    auto *box = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *remove = box->addButton(tr("Remove Link"), QDialogButtonBox::ResetRole);
    connect(remove, &QPushButton::clicked, this, [this] {
        m_removed = true;
        QDialog::accept();
    });
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);
}

void LinkDialog::offerClickSound(const QString &media, const QString &name, bool stops, const std::function<bool(deck::Anim *)> &chooser)
{
    m_soundList->setChooser(chooser);
    // (a click that stops the sounds and plays one shows the one it plays; left alone, it keeps both)
    m_soundList->setSound(!media.isEmpty() ? deck::SoundKind::File : stops ? deck::SoundKind::StopPrevious : deck::SoundKind::None, media, name);
    m_soundWas = m_soundList->media();
    m_stopsWas = m_soundList->kind() == deck::SoundKind::StopPrevious;
    m_playSound->setChecked(!m_soundWas.isEmpty() || m_stopsWas);
    m_soundList->setEnabled(m_playSound->isChecked());
    m_playSound->show();
    m_soundList->show();
}

QString LinkDialog::clickSoundMedia() const { return m_playSound->isChecked() ? m_soundList->media() : QString(); }   // (empty for No Sound too)
QString LinkDialog::clickSoundName() const { return m_playSound->isChecked() ? m_soundList->name() : QString(); }
bool LinkDialog::clickStopsSound() const { return m_playSound->isChecked() && m_soundList->kind() == deck::SoundKind::StopPrevious; }
bool LinkDialog::clickSoundChanged() const { return clickSoundMedia() != m_soundWas || clickStopsSound() != m_stopsWas; }

// A new presentation is made when OK is pressed (never over a file that is there); the box stays open, saying why, when it can't be.
void LinkDialog::accept()
{
    QString why;
    if (!m_picker->prepare(&why)) {
        m_problem->setText(why);
        return;
    }
    QDialog::accept();
}

QString LinkDialog::link() const
{
    switch (m_picker->kind()) {
    case LinkTargetPicker::Place: return m_picker->placeValue();
    case LinkTargetPicker::Email: return m_picker->target();
    case LinkTargetPicker::AppDocument: return m_picker->target().isEmpty() ? QString() : office::presentationLink(m_picker->target());
    case LinkTargetPicker::NewDocument: return m_picker->target().isEmpty() ? QString() : office::presentationLink(m_picker->target());
    default: break;
    }
    const QString text = m_picker->target();
    if (text.isEmpty()) return QString();
    // A web address typed without its scheme is one; a file is as typed, and is never looked for.
    if (m_picker->kind() == LinkTargetPicker::Web && !text.contains(QLatin1String("://"))) return QStringLiteral("https://") + text;
    return text;
}

QString LinkDialog::displayText() const { return m_display->text(); }

void LinkDialog::setDisplayShown(const QString &text, bool shown)
{
    m_display->setText(text);
    m_display->setVisible(shown);
    m_displayLabel->setVisible(shown);
}

constexpr double kLeastInches = 0.5, kMostInches = 56;

SlideSizeDialog::SlideSizeDialog(const QSizeF &current, bool notesPortrait, int firstNumber, QWidget *parent) : QDialog(parent), m_was(current)
{
    setWindowTitle(tr("Slide Size"));
    setObjectName(QStringLiteral("slideSizeDialog"));
    auto *lay = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    m_preset = new QComboBox(this);
    m_preset->setObjectName(QStringLiteral("slideSizePreset"));
    for (const deck::SlideSizePreset &p : deck::slideSizePresets()) {
        const QString text = p.name == QLatin1String("Standard") ? tr("Standard (4:3)") : p.name == QLatin1String("Widescreen") ? tr("Widescreen (16:9)") : p.name == QLatin1String("Banner") ? tr("Banner")
                           : p.name == QLatin1String("35mm Slides") ? tr("35mm Slides") : p.name.startsWith(QLatin1String("On-screen")) ? tr("On-screen Show (16:10)")
                           : p.name == QLatin1String("Letter Paper") ? tr("Letter Paper") : p.name == QLatin1String("Ledger Paper") ? tr("Ledger Paper") : p.name == QLatin1String("A3 Paper") ? tr("A3 Paper")
                           : p.name == QLatin1String("A4 Paper") ? tr("A4 Paper") : p.name == QLatin1String("B4 (ISO) Paper") ? tr("B4 (ISO) Paper") : tr("B5 (ISO) Paper");
        m_preset->addItem(text, p.key);
    }
    // (the selected printer's own sizes, after a separator, before Custom)
    followPrinterPaperItems(m_preset, [] { return deck::slideSizeStandardList(); }, kMostPaperSide, true, QVariant(), -1, true);   // (as slides: the longer side first, the way the size is applied)
    m_preset->addItem(tr("Custom"), QString());
    m_width = new QDoubleSpinBox(this);
    m_width->setObjectName(QStringLiteral("slideWidth"));
    m_height = new QDoubleSpinBox(this);
    m_height->setObjectName(QStringLiteral("slideHeight"));
    for (QDoubleSpinBox *b : {m_width, m_height}) {
        b->setRange(kLeastInches, kMostInches);
        b->setDecimals(3);
        b->setSuffix(tr(" in"));
    }
    m_landscape = new QRadioButton(tr("Landscape"), this);
    m_landscape->setObjectName(QStringLiteral("slideLandscape"));
    m_portrait = new QRadioButton(tr("Portrait"), this);
    m_portrait->setObjectName(QStringLiteral("slidePortrait"));
    form->addRow(tr("Slides sized for"), m_preset);
    form->addRow(tr("Width"), m_width);
    form->addRow(tr("Height"), m_height);
    auto *orient = new QHBoxLayout();
    orient->addWidget(m_landscape);
    orient->addWidget(m_portrait);
    form->addRow(tr("Orientation"), orient);
    m_notesPortrait = new QRadioButton(tr("Portrait"), this);
    m_notesPortrait->setObjectName(QStringLiteral("notesPortrait"));
    m_notesLandscape = new QRadioButton(tr("Landscape"), this);
    m_notesLandscape->setObjectName(QStringLiteral("notesLandscape"));
    (notesPortrait ? m_notesPortrait : m_notesLandscape)->setChecked(true);
    auto *notes = new QHBoxLayout();
    notes->addWidget(m_notesPortrait);
    notes->addWidget(m_notesLandscape);
    form->addRow(tr("Notes pages"), notes);
    m_first = new QSpinBox(this);
    m_first->setObjectName(QStringLiteral("slideFirstNumber"));
    m_first->setRange(PageSetup::kFirstSlideMin, PageSetup::kFirstSlideMax);
    m_first->setValue(firstNumber);
    form->addRow(tr("Number slides from"), m_first);
    // Each pair is a choice of its own.
    auto *slidesGroup = new QButtonGroup(this);
    slidesGroup->addButton(m_landscape);
    slidesGroup->addButton(m_portrait);
    auto *notesGroup = new QButtonGroup(this);
    notesGroup->addButton(m_notesPortrait);
    notesGroup->addButton(m_notesLandscape);
    lay->addLayout(form);
    m_loading = true;
    m_width->setValue(current.width() / 72);
    m_height->setValue(current.height() / 72);
    m_portrait->setChecked(current.height() > current.width());
    m_landscape->setChecked(!m_portrait->isChecked());
    // The list shows the preset the size is, in either orientation.
    int at = m_preset->count() - 1;
    for (int i = 0; i < deck::slideSizePresets().size(); ++i) {
        const QSizeF p = deck::slideSizePresets()[i].size;
        if ((std::abs(p.width() - current.width()) < 0.5 && std::abs(p.height() - current.height()) < 0.5) || (std::abs(p.height() - current.width()) < 0.5 && std::abs(p.width() - current.height()) < 0.5)) at = i;
    }
    if (at == m_preset->count() - 1)
        for (int i = int(deck::slideSizePresets().size()); i < m_preset->count() - 1; ++i) {
            QSizeF own;
            if (printerPaperOfItem(m_preset, i, &own) && samePaper(own, current)) at = i;
        }
    m_preset->setCurrentIndex(at);
    m_loading = false;
    connect(m_preset, &QComboBox::currentIndexChanged, this, [this](int i) { showPreset(i); });
    connect(m_portrait, &QRadioButton::toggled, this, [this](bool on) { orientationChosen(on); });
    auto custom = [this] {
        if (m_loading) return;
        m_exact = QSizeF();
        m_preset->setCurrentIndex(m_preset->count() - 1);
    };
    connect(m_width, &QDoubleSpinBox::editingFinished, this, custom);
    connect(m_height, &QDoubleSpinBox::editingFinished, this, custom);
    auto *box = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);
}

void SlideSizeDialog::showPreset(int index)
{
    if (m_loading) return;
    QSizeF own;
    const bool printers = printerPaperOfItem(m_preset, index, &own);
    if (!printers && (index < 0 || index >= deck::slideSizePresets().size())) return;
    // (a slide is wider than it is high unless the person turns it; a printer's size comes upright)
    QSizeF s = printers ? QSizeF(std::max(own.width(), own.height()), std::min(own.width(), own.height())) : deck::slideSizePresets()[index].size;
    if (m_portrait->isChecked()) s = s.transposed();
    m_exact = printers ? s : QSizeF();
    m_loading = true;
    m_width->setValue(s.width() / 72);
    m_height->setValue(s.height() / 72);
    m_loading = false;
}

// Turning the slide turns the size (the longer side goes across for landscape, up for portrait).
void SlideSizeDialog::orientationChosen(bool portrait)
{
    if (m_loading) return;
    const double w = m_width->value(), h = m_height->value();
    if ((portrait && w > h) || (!portrait && h > w)) {
        m_loading = true;
        m_width->setValue(h);
        m_height->setValue(w);
        m_loading = false;
        if (!m_exact.isEmpty()) m_exact = m_exact.transposed();
    }
}

// A width or height left as it was is the size it was, not the rounded one the box shows (13.333 inches is not 960 points).
QSizeF SlideSizeDialog::size() const
{
    auto side = [](const QDoubleSpinBox *box, double was) { return std::abs(box->value() * 72 - was) < 0.05 ? was : box->value() * 72; };
    // (a printer's paper chosen from the list is its exact size, not the one the boxes round to)
    if (!m_exact.isEmpty() && std::abs(m_width->value() * 72 - m_exact.width()) < 0.05 && std::abs(m_height->value() * 72 - m_exact.height()) < 0.05) return m_exact;
    return QSizeF(side(m_width, m_was.width()), side(m_height, m_was.height()));
}
bool SlideSizeDialog::isPortrait() const { return m_portrait->isChecked(); }

TableSizeDialog::TableSizeDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Insert Table"));
    auto *lay = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    m_cols = new QSpinBox();
    m_cols->setRange(1, 30);
    m_cols->setValue(5);
    m_rows = new QSpinBox();
    m_rows->setRange(1, 100);
    m_rows->setValue(2);
    form->addRow(tr("Number of &columns"), m_cols);
    form->addRow(tr("Number of &rows"), m_rows);
    lay->addLayout(form);
    auto *box = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);
}

int TableSizeDialog::rows() const { return m_rows->value(); }
int TableSizeDialog::columns() const { return m_cols->value(); }

} // namespace jp
