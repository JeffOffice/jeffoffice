#include "app/framedialog.h"

#include "app/plaintext.h"
#include "app/uistyle.h"
#include "app/widgets.h"
#include "core/frameops.h"
#include "core/writedoc.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTextCursor>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace jp::write {

namespace {

using office::wml::FrameProps;
using F = FrameProps;

QString tr(const char *text) { return QCoreApplication::translate("jp::write::FrameDialogs", text); }

constexpr int kDistance = 100;   // (the choice that is a typed distance)
// What a measure can be, in points: the most a frame keeps (office/wml/frameprops.h), and the least of a size.
constexpr double kMostPoints = office::wml::kMostFrameTwips / 20.0;
constexpr double kLeastSize = 1.0;
constexpr double kBlank = -kMostPoints - 1.0;   // (what a box that the paragraphs do not agree on holds: below every length, shown blank)

int wrapKind(const F &f) { return f.wrap == F::Wrap::NotBeside || f.wrap == F::Wrap::None ? 0 : 1; }
int heightKindOf(const F &f) { return f.hRule == F::Rule::Auto ? 0 : f.hRule == F::Rule::Exact ? 2 : f.hRule == F::Rule::AtLeast ? 1 : f.h ? 1 : 0; }
int acrossKind(const F &f)
{
    switch (f.xAlign) {
    case F::XAlign::Left: return 0;
    case F::XAlign::Center: return 1;
    case F::XAlign::Right: return 2;
    case F::XAlign::Inside: return 3;
    case F::XAlign::Outside: return 4;
    default: return kDistance;
    }
}
int downKind(const F &f)
{
    switch (f.yAlign) {
    case F::YAlign::Top: return 0;
    case F::YAlign::Center: return 1;
    case F::YAlign::Bottom: return 2;
    case F::YAlign::Inside: return 3;
    case F::YAlign::Outside: return 4;
    default: return kDistance;
    }
}
int acrossFrom(const F &f) { return f.hAnchor == F::Anchor::Margin ? 0 : f.hAnchor == F::Anchor::Page ? 1 : 2; }
int downFrom(const F &f) { return f.vAnchor == F::Anchor::Margin ? 0 : f.vAnchor == F::Anchor::Page ? 1 : 2; }
double points(const std::optional<double> &twips) { return twips ? std::clamp(*twips / 20.0, -kMostPoints, kMostPoints) : 0.0; }

// Whether the frames do not all give the same value.
template <class Get>
bool mixedOf(const QVector<F> &frames, Get get)
{
    for (int i = 1; i < frames.size(); ++i)
        if (!(get(frames[i]) == get(frames[0]))) return true;
    return false;
}

QComboBox *choice(QDialog *dlg, const char *name, const QString &accessible, const QList<std::pair<QString, int>> &items, int current, bool mixed)
{
    auto *box = new QComboBox(dlg);
    box->setObjectName(QLatin1String(name));
    box->setAccessibleName(accessible);
    for (const auto &item : items) box->addItem(item.first, item.second);
    box->setCurrentIndex(mixed ? -1 : std::max(0, box->findData(current)));
    box->setProperty("shown", box->currentIndex());
    return box;
}

// A measure in the document's unit, held to what a frame keeps. A box the paragraphs do not agree on shows blank (its value is `kBlank`) until the person types.
MeasureSpin *measure(QDialog *dlg, const char *name, const QString &accessible, double least, double pointsNow, bool mixed)
{
    auto *spin = new MeasureSpin(dlg);
    spin->setObjectName(QLatin1String(name));
    spin->setAccessibleName(accessible);
    spin->setProperty("least", least);
    if (mixed) {
        spin->setRange(kBlank, kMostPoints);
        spin->setSpecialValueText(QStringLiteral(" "));
        spin->setValue(kBlank);
    } else {
        spin->setRange(least, kMostPoints);
        spin->setPoints(std::clamp(pointsNow, least, kMostPoints));
    }
    // (What the box shows of a value is rounded to its unit: a value the person left alone is kept as the file has it.)
    spin->setProperty("shown", spin->text());
    QObject::connect(spin, &QDoubleSpinBox::editingFinished, spin, [spin] {
        const double v = spin->value();
        if (v <= kBlank) return;
        spin->setValue(std::clamp(std::round(v * 20) / 20, spin->property("least").toDouble(), kMostPoints));
    });
    return spin;
}
bool touched(const QDoubleSpinBox *spin) { return spin->text() != spin->property("shown").toString(); }
bool blank(const QDoubleSpinBox *spin) { return !spin->specialValueText().isEmpty() && spin->value() <= kBlank; }
bool changed(const QComboBox *box) { return box->currentIndex() >= 0 && box->currentIndex() != box->property("shown").toInt(); }
// The value of a box in twentieths of a point, and `otherwise` where it is blank.
double twipsOf(const QDoubleSpinBox *spin, double otherwise)
{
    return blank(spin) ? otherwise : std::round(std::clamp(spin->value(), spin->property("least").toDouble(), kMostPoints) * 20.0);
}

} // namespace

bool frameDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, QString *report)
{
    if (!doc || !cursor) return false;
    const QVector<QTextBlock> blocks = frameableBlocks(*doc, *cursor);
    if (blocks.isEmpty()) return false;
    QVector<F> frames;
    bool anyFramed = false, anyOwn = false;
    for (const QTextBlock &b : blocks) {
        frames.push_back(frameOf(*doc, b));
        anyFramed = anyFramed || !frames.last().raw.isEmpty();
        anyOwn = anyOwn || !ownFrameOf(b).raw.isEmpty();
    }
    // A selection with no frame in it shows what Insert Frame makes; a paragraph in none, among some that are, is made that frame with the changes over it.
    const F base = defaultFrame(frameColumnPoints(*doc, *cursor));
    if (!anyFramed) frames = {base};

    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("frameDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Frame")));
    auto *v = new QVBoxLayout(&dlg);
    const F &first = frames.first();

    // Text wrapping
    auto *wrapSection = new jp::Section(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Text wrapping")), &dlg);
    auto *wf = new QFormLayout(wrapSection);
    auto *wrapping = choice(&dlg, "frameWrapping", QCoreApplication::translate("ScreenReader", "Text wrapping"),
                            {{tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "None")), 0}, {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Around")), 1}}, wrapKind(first),
                            mixedOf(frames, wrapKind));
    wf->addRow(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Text wrapping")), wrapping);
    v->addWidget(wrapSection);

    // Size
    auto *sizeSection = new jp::Section(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Size")), &dlg);
    auto *sf = new QFormLayout(sizeSection);
    auto *widthKind = choice(&dlg, "frameWidthKind", QCoreApplication::translate("ScreenReader", "Width"), {{tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Auto")), 0}, {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Exactly")), 1}},
                             first.w ? 1 : 0, mixedOf(frames, [](const F &f) { return f.w.has_value(); }));
    auto *width = measure(&dlg, "frameWidth", QCoreApplication::translate("ScreenReader", "Width measure"), kLeastSize, first.w ? points(first.w) : 72.0, mixedOf(frames, [](const F &f) { return f.w.value_or(-1); }));
    auto *widthRow = new QHBoxLayout;
    widthRow->addWidget(widthKind);
    widthRow->addWidget(width);
    sf->addRow(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Width")), widthRow);
    auto *heightKind = choice(&dlg, "frameHeightKind", QCoreApplication::translate("ScreenReader", "Height"),
                              {{tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Auto")), 0}, {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "At least")), 1}, {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Exactly")), 2}},
                              heightKindOf(first), mixedOf(frames, heightKindOf));
    auto *height = measure(&dlg, "frameHeight", QCoreApplication::translate("ScreenReader", "Height measure"), kLeastSize, first.h ? points(first.h) : 72.0, mixedOf(frames, [](const F &f) { return f.h.value_or(-1); }));
    auto *heightRow = new QHBoxLayout;
    heightRow->addWidget(heightKind);
    heightRow->addWidget(height);
    sf->addRow(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Height")), heightRow);
    v->addWidget(sizeSection);
    // (A measure is typed for a size that is not Auto; with the kinds not agreed on, it is typed once one is chosen.)
    auto showSizes = [=] {
        width->setEnabled(widthKind->currentData().toInt() == 1);
        height->setEnabled(heightKind->currentIndex() >= 0 && heightKind->currentData().toInt() != 0);
    };
    showSizes();
    QObject::connect(widthKind, &QComboBox::currentIndexChanged, &dlg, showSizes);
    QObject::connect(heightKind, &QComboBox::currentIndexChanged, &dlg, showSizes);

    // Horizontal and Vertical
    const QString positionWords[5][2] = {{tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Left")), tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Top"))},
                                         {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Center")), tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Center"))},
                                         {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Right")), tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Bottom"))},
                                         {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Inside")), tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Inside"))},
                                         {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Outside")), tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Outside"))}};
    struct Axis {
        QComboBox *position, *from;
        MeasureSpin *distance, *space;
    };
    auto axis = [&](bool across) {
        const char *title = across ? QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Horizontal") : QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Vertical");
        auto *section = new jp::Section(tr(title), &dlg);
        auto *form = new QFormLayout(section);
        const QString namePosition = across ? QCoreApplication::translate("ScreenReader", "Horizontal position") : QCoreApplication::translate("ScreenReader", "Vertical position");
        const QString nameDistance = across ? QCoreApplication::translate("ScreenReader", "Horizontal distance") : QCoreApplication::translate("ScreenReader", "Vertical distance");
        const QString nameRelative = across ? QCoreApplication::translate("ScreenReader", "Horizontal position relative to") : QCoreApplication::translate("ScreenReader", "Vertical position relative to");
        const QString nameSpace = across ? QCoreApplication::translate("ScreenReader", "Horizontal distance from text") : QCoreApplication::translate("ScreenReader", "Vertical distance from text");
        QList<std::pair<QString, int>> words;
        for (int i = 0; i < 5; ++i) words.append({positionWords[i][across ? 0 : 1], i});
        words.append({tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Distance")), kDistance});
        Axis a;
        a.position = choice(&dlg, across ? "frameHorizontalPosition" : "frameVerticalPosition", namePosition, words, across ? acrossKind(first) : downKind(first),
                            across ? mixedOf(frames, acrossKind) : mixedOf(frames, downKind));
        a.distance = measure(&dlg, across ? "frameHorizontalDistance" : "frameVerticalDistance", nameDistance, -kMostPoints,
                             points(across ? first.x : first.y), across ? mixedOf(frames, [](const F &f) { return f.x.value_or(0); }) : mixedOf(frames, [](const F &f) { return f.y.value_or(0); }));
        auto *row = new QHBoxLayout;
        row->addWidget(a.position);
        row->addWidget(a.distance);
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Position")), row);
        a.from = choice(&dlg, across ? "frameHorizontalRelativeTo" : "frameVerticalRelativeTo", nameRelative,
                        {{tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Margin")), 0}, {tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Page")), 1},
                         {across ? tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Column")) : tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Paragraph")), 2}},
                        across ? acrossFrom(first) : downFrom(first), across ? mixedOf(frames, acrossFrom) : mixedOf(frames, downFrom));
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Relative to")), a.from);
        a.space = measure(&dlg, across ? "frameHorizontalSpace" : "frameVerticalSpace", nameSpace, 0, points(across ? first.hSpace : first.vSpace),
                          across ? mixedOf(frames, [](const F &f) { return f.hSpace.value_or(0); }) : mixedOf(frames, [](const F &f) { return f.vSpace.value_or(0); }));
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Distance from text")), a.space);
        v->addWidget(section);
        // (A distance is typed for the choice Distance; with the choices not agreed on, it is typed once one is chosen.)
        auto showDistance = [a] { a.distance->setEnabled(a.position->currentIndex() >= 0 && a.position->currentData().toInt() == kDistance); };
        showDistance();
        QObject::connect(a.position, &QComboBox::currentIndexChanged, a.position, showDistance);
        return a;
    };
    const Axis h = axis(true), vt = axis(false);

    // Move with text is measuring from the paragraph (the choice and the box say the same thing); Lock anchor is its own setting.
    auto *moves = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Move with text")), &dlg);
    moves->setObjectName(QStringLiteral("frameMoveWithText"));
    moves->setAccessibleName(QCoreApplication::translate("ScreenReader", "Move with text"));
    auto *lock = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Lock anchor")), &dlg);
    lock->setObjectName(QStringLiteral("frameLockAnchor"));
    lock->setAccessibleName(QCoreApplication::translate("ScreenReader", "Lock anchor"));
    const bool lockMixed = mixedOf(frames, [](const F &f) { return f.anchorLock.value_or(false); });
    lock->setChecked(first.anchorLock.value_or(false));
    if (lockMixed) {
        lock->setTristate(true);
        lock->setCheckState(Qt::PartiallyChecked);
    }
    lock->setProperty("shown", int(lock->checkState()));
    v->addWidget(moves);
    v->addWidget(lock);
    auto syncMoves = [=] {
        const QSignalBlocker block(moves);
        if (vt.from->currentIndex() < 0) {
            moves->setTristate(true);
            moves->setCheckState(Qt::PartiallyChecked);
        } else {
            moves->setTristate(false);
            moves->setChecked(vt.from->currentData().toInt() == 2);
        }
    };
    syncMoves();
    QObject::connect(vt.from, &QComboBox::currentIndexChanged, &dlg, syncMoves);
    QObject::connect(moves, &QCheckBox::checkStateChanged, &dlg, [=](Qt::CheckState state) {
        if (state == Qt::PartiallyChecked) return;
        const bool on = state == Qt::Checked;
        if (vt.from->currentIndex() >= 0 && on == (vt.from->currentData().toInt() == 2)) return;
        moves->setTristate(false);
        vt.from->setCurrentIndex(vt.from->findData(on ? 2 : 0));   // (off: the margin, the choice the window starts with)
    });
    QObject::connect(lock, &QCheckBox::checkStateChanged, lock, [lock](Qt::CheckState state) {
        if (state != Qt::PartiallyChecked) lock->setTristate(false);
    });

    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    auto *remove = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Remove Frame")), QDialogButtonBox::DestructiveRole);
    remove->setObjectName(QStringLiteral("frameRemoveButton"));
    remove->setAccessibleName(QCoreApplication::translate("ScreenReader", "Remove frame"));
    remove->setEnabled(anyOwn);
    if (!anyOwn) {
        remove->setToolTip(jp::plainToolTip(anyFramed ? tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "The frame comes from the paragraph style. To take it away, change the style or choose another one."))
                                                      : tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "The selected paragraphs are not in a frame."))));
    }
    bool removing = false;
    QObject::connect(remove, &QPushButton::clicked, &dlg, [&dlg, &removing] {
        removing = true;
        dlg.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted) return false;

    if (removing) {
        const bool done = removeFrame(*doc, *cursor);
        // (A paragraph whose style gives the frame stays in it.)
        if (done && report)
            for (const QTextBlock &b : frameableBlocks(*doc, *cursor))
                if (!frameOf(*doc, b).raw.isEmpty()) {
                    *report = tr(QT_TRANSLATE_NOOP("jp::write::FrameDialogs", "Some of the paragraphs are in a frame that their style gives, so it was not removed from them. To take it away, change the style or choose another one."));
                    break;
                }
        return done;
    }

    // What the person changed. Where no paragraph was in a frame, a change makes a frame of everything the window shows.
    const bool all = !anyFramed;
    F made;
    office::wml::FrameFields changes = 0;
    bool any = false;
    auto take = [&](bool was, office::wml::FrameFields fields) {
        if (was) any = true;
        if (was || all) changes |= fields;
        return was || all;
    };
    if (take(changed(wrapping), office::wml::FrameWrap)) made.wrap = wrapping->currentData().toInt() == 0 ? F::Wrap::NotBeside : F::Wrap::Around;
    {
        const bool kind = changed(widthKind);
        if (take(kind || touched(width), office::wml::FrameW) && widthKind->currentData().toInt() == 1) made.w = twipsOf(width, 72.0 * 20.0);
    }
    {
        const bool kind = changed(heightKind);
        if (take(kind, office::wml::FrameHRule)) {
            const int k = heightKind->currentData().toInt();
            made.hRule = k == 0 ? F::Rule::Auto : k == 1 ? F::Rule::AtLeast : F::Rule::Exact;
        }
        if (take((kind || touched(height)) && heightKind->currentIndex() >= 0, office::wml::FrameH) && heightKind->currentData().toInt() != 0) made.h = twipsOf(height, 72.0 * 20.0);
    }
    for (int across = 1; across >= 0; --across) {
        const Axis &a = across ? h : vt;
        const int kind = a.position->currentIndex() >= 0 ? a.position->currentData().toInt() : -1;
        const bool kindChanged = changed(a.position);
        const auto alignField = across ? office::wml::FrameXAlign : office::wml::FrameYAlign;
        const auto offsetField = across ? office::wml::FrameX : office::wml::FrameY;
        // (A distance typed where the file had an alignment the window shows as Distance, inline or one this program does not know, takes that alignment away: the file then means what the window shows.)
        if (take(kindChanged, alignField | offsetField) || (kind == kDistance && take(touched(a.distance), alignField | offsetField))) {
            if (kind == kDistance) {
                (across ? made.x : made.y) = twipsOf(a.distance, 0);
            } else if (kind >= 0) {
                if (across) made.xAlign = F::XAlign(int(F::XAlign::Left) + kind);
                else made.yAlign = F::YAlign(int(F::YAlign::Top) + kind);
            }
        }
        if (take(changed(a.from), across ? office::wml::FrameHAnchor : office::wml::FrameVAnchor)) {
            const int f = a.from->currentData().toInt();
            (across ? made.hAnchor : made.vAnchor) = f == 0 ? F::Anchor::Margin : f == 1 ? F::Anchor::Page : F::Anchor::Text;
        }
        if (take(touched(a.space), across ? office::wml::FrameHSpace : office::wml::FrameVSpace)) (across ? made.hSpace : made.vSpace) = twipsOf(a.space, 0);
    }
    if (take(int(lock->checkState()) != lock->property("shown").toInt() && lock->checkState() != Qt::PartiallyChecked, office::wml::FrameAnchorLock)) {
        if (lock->isChecked() || !all) made.anchorLock = lock->isChecked();
    }
    if (!any) return false;
    return setFrame(*doc, *cursor, made, changes, report, &base);
}

} // namespace jp::write
