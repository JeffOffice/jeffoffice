#include "app/bodyoptionsdialog.h"
#include "app/plaintext.h"
#include "app/widgets.h"
#include "app/uistyle.h"
#include "core/textdirection.h"

#include <algorithm>
#include <cmath>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMenu>
#include <QActionGroup>
#include <QStandardItemModel>
#include <QSpinBox>
#include <QVBoxLayout>

namespace jp {

#define TO(text) QCoreApplication::translate("jp::TextOptions", text)

namespace {

// A length in points, shown in the unit the program is set to measure in (inches, centimeters, and so on) where the program follows that setting, else in points.
QDoubleSpinBox *lengthBox(QDialog *d, const char *name, const QString &label, double points, bool inUnits)
{
    QDoubleSpinBox *box = nullptr;
    if (inUnits) {
        box = new MeasureSpin(d);
        box->setFixedWidth(110);
    } else {
        box = new QDoubleSpinBox(d);
        box->setDecimals(1);
        box->setSuffix(TO(" pt"));
    }
    box->setObjectName(QString::fromLatin1(name));
    box->setRange(0, office::kMaxBodyLength);
    box->setValue(points);
    box->setAccessibleName(fieldName(label));
    return box;
}

void enableChoice(QComboBox *box, int index, bool on)
{
    if (auto *model = qobject_cast<QStandardItemModel *>(box->model())) model->item(index)->setEnabled(on);
}

} // namespace

QString textOptionsWhyText(TextOptionsWhy why)
{
    switch (why) {
    case TextOptionsWhy::None: return {};
    case TextOptionsWhy::NoShapeResize: return QCoreApplication::translate("jp::TextOptions", "This program keeps a shape the size you gave it, so it can't make the shape fit the text.");
    case TextOptionsWhy::ShapeNoShrink: return QCoreApplication::translate("jp::TextOptions", "Here, shrinking the text to fit works for text boxes, not for shapes.");
    case TextOptionsWhy::BestFitBoxesOnly: return QCoreApplication::translate("jp::TextOptions", "Best Fit is only for text boxes in JeffPub.");
    case TextOptionsWhy::ShapeRunsAcross: return QCoreApplication::translate("jp::TextOptions", "The words of a shape always run straight across it. Only a text box can turn them.");
    case TextOptionsWhy::NoBlockCenter: return QCoreApplication::translate("jp::TextOptions", "This program can't center the block of words as a whole.");
    }
    return {};
}

QString textFitChoiceName(int choice)
{
    switch (choice) {
    case 0: return TO("Leave the text as it is");
    case 1: return TO("Shrink the text to fit the shape");
    case 2: return TO("Make the shape fit the text");
    default: return TO("Best Fit: the biggest text that fits");
    }
}

QMenu *addTextFitMenu(QMenu *menu, const TextFitChoices &choices, const std::function<void(int)> &pick)
{
    QMenu *fits = menu->addMenu(QCoreApplication::translate("jp::TextOptions", "Text Fit"));
    fits->menuAction()->setObjectName(QStringLiteral("text.fit"));
    auto *group = new QActionGroup(fits);
    for (int how = 0; how < 4; ++how) {
        if (!choices.can[how]) continue;
        QAction *a = fits->addAction(textFitChoiceName(how), fits, [pick, how] { pick(how); });
        a->setObjectName(QStringLiteral("text.fit%1").arg(how));
        a->setCheckable(true);
        a->setChecked(choices.current == how);
        group->addAction(a);
    }
    return fits;
}

bool textOptionsDialog(QWidget *parent, office::TextBodyOptions *options, const TextOptionsAbilities &abilities, TextOptionFields mixed, TextOptionFields *touchedOut)
{
    using office::TextBodyOptions;
    using Why = TextOptionsWhy;
    QDialog d(parent);
    d.setObjectName(QStringLiteral("textOptionsDialog"));
    d.setWindowTitle(TO("Text Options"));
    auto *layout = new QVBoxLayout(&d);
    auto *form = new QFormLayout;
    auto *anchor = new QComboBox(&d);
    anchor->setObjectName(QStringLiteral("textAnchor"));
    anchor->addItems({TO("Top"), TO("Middle"), TO("Bottom")});
    anchor->setCurrentIndex(options->anchor);
    anchor->setAccessibleName(fieldName(TO("Up and down")));
    form->addRow(TO("Up and down"), anchor);
    TextOptionFields touched = 0;
    auto isMixed = [&](TextOptionField f) { return (mixed & f) != 0; };
    auto watchCombo = [&](QComboBox *box, TextOptionField f) {
        if (isMixed(f)) box->setCurrentIndex(-1);
        QObject::connect(box, &QComboBox::currentIndexChanged, box, [&touched, f](int i) { if (i >= 0) touched |= f; });
    };
    auto watchCheck = [&](QCheckBox *box, TextOptionField f) {
        if (isMixed(f)) {
            box->setTristate(true);
            box->setCheckState(Qt::PartiallyChecked);
        }
        QObject::connect(box, &QCheckBox::stateChanged, box, [&touched, f](int) { touched |= f; });
    };
    watchCombo(anchor, FieldAnchor);
    auto *center = new QCheckBox(TO("Center the block of words in the shape"), &d);
    center->setObjectName(QStringLiteral("textCenterBlock"));
    center->setChecked(options->centerBlock);
    center->setEnabled(abilities.centerBlock == Why::None || options->centerBlock);
    form->addRow(center);
    watchCheck(center, FieldCenterBlock);
    auto *direction = new QComboBox(&d);
    direction->setObjectName(QStringLiteral("textDirection"));
    for (TextDirection dir : {TextDirection::Horizontal, TextDirection::Rotate90, TextDirection::Rotate270}) direction->addItem(textDirectionName(dir));
    direction->setCurrentIndex(std::clamp(options->direction, 0, 2));
    direction->setAccessibleName(fieldName(TO("Text direction")));
    direction->setEnabled(abilities.direction == Why::None);
    form->addRow(TO("Text direction"), direction);
    watchCombo(direction, FieldDirection);
    auto *fit = new QComboBox(&d);
    fit->setObjectName(QStringLiteral("textFit"));
    const int now = int(options->fit);
    // (the four choices in the order of TextBodyOptions::Fit; a choice that is off is still the file's when the options say it now)
    struct Choice { const char *name; Why why; };
    const Choice choices[] = {{QT_TRANSLATE_NOOP("jp::TextOptions", "Leave the text as it is"), Why::None},
                              {QT_TRANSLATE_NOOP("jp::TextOptions", "Shrink the text to fit the shape"), abilities.shrink},
                              {QT_TRANSLATE_NOOP("jp::TextOptions", "Make the shape fit the text"), abilities.grow},
                              {QT_TRANSLATE_NOOP("jp::TextOptions", "Best Fit: the biggest text that fits"), abilities.best}};
    QStringList whys;
    for (int i = 0; i < 4; ++i) {
        QString text = QCoreApplication::translate("jp::TextOptions", choices[i].name);
        const bool kept = choices[i].why != Why::None && now == i;
        if (kept) text = TO("%1 (the file says so)").arg(text);
        fit->addItem(text);
        enableChoice(fit, i, choices[i].why == Why::None || kept);
        if (choices[i].why != Why::None && !kept) whys << textOptionsWhyText(choices[i].why);
    }
    fit->setCurrentIndex(now);
    fit->setAccessibleName(fieldName(TO("When the text doesn't fit")));
    form->addRow(TO("When the text doesn't fit"), fit);
    watchCombo(fit, FieldFit);
    auto *why = new QLabel(&d);
    why->setObjectName(QStringLiteral("textOptionsWhy"));
    why->setWordWrap(true);
    QStringList notes = whys;
    if (abilities.direction != Why::None) notes << textOptionsWhyText(abilities.direction);
    if (abilities.centerBlock != Why::None && !options->centerBlock) notes << textOptionsWhyText(abilities.centerBlock);
    notes.removeDuplicates();
    why->setText(notes.join(QLatin1Char('\n')));
    why->setVisible(!notes.isEmpty());
    auto *wrap = new QCheckBox(TO("Break lines at the sides of the shape"), &d);
    wrap->setObjectName(QStringLiteral("textWrap"));
    wrap->setChecked(options->wrap);
    form->addRow(wrap);
    watchCheck(wrap, FieldWrap);
    QDoubleSpinBox *left = lengthBox(&d, "marginLeft", TO("Left margin"), options->insets.left(), abilities.inUnits);
    QDoubleSpinBox *right = lengthBox(&d, "marginRight", TO("Right margin"), options->insets.right(), abilities.inUnits);
    QDoubleSpinBox *top = lengthBox(&d, "marginTop", TO("Top margin"), options->insets.top(), abilities.inUnits);
    QDoubleSpinBox *bottom = lengthBox(&d, "marginBottom", TO("Bottom margin"), options->insets.bottom(), abilities.inUnits);
    form->addRow(TO("Left margin"), left);
    form->addRow(TO("Right margin"), right);
    form->addRow(TO("Top margin"), top);
    form->addRow(TO("Bottom margin"), bottom);
    // (a length that the boxes do not agree on shows blank, as the least value the box has, which is below any length)
    auto watchLength = [&](QDoubleSpinBox *box, TextOptionField f) {
        if (isMixed(f)) {
            box->setRange(-1, office::kMaxBodyLength);
            box->setSpecialValueText(QStringLiteral(" "));
            box->setValue(-1);
        }
        QObject::connect(box, &QDoubleSpinBox::valueChanged, box, [&touched, f](double v) { if (v >= 0) touched |= f; });
    };
    watchLength(left, FieldMarginLeft);
    watchLength(right, FieldMarginRight);
    watchLength(top, FieldMarginTop);
    watchLength(bottom, FieldMarginBottom);
    auto *columns = new QSpinBox(&d);
    columns->setObjectName(QStringLiteral("textColumns"));
    columns->setRange(1, std::max(abilities.maxColumns, options->columns));
    columns->setValue(options->columns);
    columns->setAccessibleName(fieldName(TO("Columns")));
    form->addRow(TO("Columns"), columns);
    if (isMixed(FieldColumns)) {
        columns->setRange(0, std::max(abilities.maxColumns, options->columns));
        columns->setSpecialValueText(QStringLiteral(" "));
        columns->setValue(0);
    }
    QObject::connect(columns, &QSpinBox::valueChanged, columns, [&touched](int v) { if (v >= 1) touched |= FieldColumns; });
    QDoubleSpinBox *spacing = lengthBox(&d, "columnSpacing", TO("Space between columns"), options->columnSpacing, abilities.inUnits);
    spacing->setEnabled(options->columns > 1 || isMixed(FieldColumns) || isMixed(FieldColumnSpacing));
    QObject::connect(columns, &QSpinBox::valueChanged, spacing, [spacing](int n) { spacing->setEnabled(n > 1); });
    form->addRow(TO("Space between columns"), spacing);
    watchLength(spacing, FieldColumnSpacing);
    layout->addLayout(form);
    layout->addWidget(why);
    auto *buttons = new ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted) return false;
    // (a choice the boxes disagreed on is left as it was unless the person set it)
    auto take = [&](TextOptionField f) { return !isMixed(f) || (touched & f); };
    if (take(FieldAnchor)) options->anchor = anchor->currentIndex();
    if (take(FieldCenterBlock)) options->centerBlock = center->isChecked();
    if (take(FieldDirection)) options->direction = direction->currentIndex();
    if (take(FieldFit)) options->fit = TextBodyOptions::Fit(fit->currentIndex());
    if (take(FieldWrap)) options->wrap = wrap->isChecked();
    // (a box shows a length to a tenth of a point: one left as it was keeps its exact value, so that OK on a box with no change changes nothing)
    const auto kept = [](const QDoubleSpinBox *box, double was) { return std::abs(box->value() - was) <= 0.05 + 1e-9 ? was : box->value(); };
    QMarginsF m = options->insets;
    if (take(FieldMarginLeft)) m.setLeft(kept(left, options->insets.left()));
    if (take(FieldMarginTop)) m.setTop(kept(top, options->insets.top()));
    if (take(FieldMarginRight)) m.setRight(kept(right, options->insets.right()));
    if (take(FieldMarginBottom)) m.setBottom(kept(bottom, options->insets.bottom()));
    options->insets = m;
    if (take(FieldColumns)) options->columns = columns->value();
    if (take(FieldColumnSpacing)) options->columnSpacing = kept(spacing, options->columnSpacing);
    if (touchedOut) *touchedOut = touched;
    return true;
}

#undef TO

} // namespace jp
