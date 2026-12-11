#include "app/bodyoptionsdialog.h"
#include "app/plaintext.h"
#include "app/uistyle.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QVBoxLayout>

namespace jp {

namespace {

QDoubleSpinBox *lengthBox(QDialog *d, const char *name, const QString &label, double points)
{
    auto *box = new QDoubleSpinBox(d);
    box->setObjectName(QString::fromLatin1(name));
    box->setRange(0, office::kMaxBodyLength);
    box->setDecimals(1);
    box->setSuffix(QCoreApplication::translate("jp::TextOptions", " pt"));
    box->setValue(points);
    box->setAccessibleName(fieldName(label));
    return box;
}

} // namespace

bool textOptionsDialog(QWidget *parent, office::TextBodyOptions *options)
{
    using office::TextBodyOptions;
    QDialog d(parent);
    d.setObjectName(QStringLiteral("textOptionsDialog"));
    d.setWindowTitle(QCoreApplication::translate("jp::TextOptions", "Text Options"));
    auto *layout = new QVBoxLayout(&d);
    auto *form = new QFormLayout;
    auto *anchor = new QComboBox(&d);
    anchor->setObjectName(QStringLiteral("textAnchor"));
    anchor->addItems({QCoreApplication::translate("jp::TextOptions", "Top"), QCoreApplication::translate("jp::TextOptions", "Middle"), QCoreApplication::translate("jp::TextOptions", "Bottom")});
    anchor->setCurrentIndex(options->anchor);
    anchor->setAccessibleName(fieldName(QCoreApplication::translate("jp::TextOptions", "Up and down")));
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Up and down"), anchor);
    auto *fit = new QComboBox(&d);
    fit->setObjectName(QStringLiteral("textFit"));
    fit->addItems({QCoreApplication::translate("jp::TextOptions", "Leave the text as it is"), QCoreApplication::translate("jp::TextOptions", "Shrink the text to fit the shape")});
    // (A file that makes the shape fit its words keeps saying so, but neither app resizes a shape as the words change: the choice is shown only for a file that has it, and says what is so.)
    if (options->fit == TextBodyOptions::Fit::Grow) fit->addItem(QCoreApplication::translate("jp::TextOptions", "Make the shape fit the text (the file says so; not done here)"));
    fit->setCurrentIndex(int(options->fit));
    fit->setAccessibleName(fieldName(QCoreApplication::translate("jp::TextOptions", "When the text doesn't fit")));
    form->addRow(QCoreApplication::translate("jp::TextOptions", "When the text doesn't fit"), fit);
    auto *wrap = new QCheckBox(QCoreApplication::translate("jp::TextOptions", "Break lines at the sides of the shape"), &d);
    wrap->setObjectName(QStringLiteral("textWrap"));
    wrap->setChecked(options->wrap);
    form->addRow(wrap);
    QDoubleSpinBox *left = lengthBox(&d, "marginLeft", QCoreApplication::translate("jp::TextOptions", "Left margin"), options->insets.left());
    QDoubleSpinBox *right = lengthBox(&d, "marginRight", QCoreApplication::translate("jp::TextOptions", "Right margin"), options->insets.right());
    QDoubleSpinBox *top = lengthBox(&d, "marginTop", QCoreApplication::translate("jp::TextOptions", "Top margin"), options->insets.top());
    QDoubleSpinBox *bottom = lengthBox(&d, "marginBottom", QCoreApplication::translate("jp::TextOptions", "Bottom margin"), options->insets.bottom());
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Left margin"), left);
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Right margin"), right);
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Top margin"), top);
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Bottom margin"), bottom);
    auto *columns = new QSpinBox(&d);
    columns->setObjectName(QStringLiteral("textColumns"));
    columns->setRange(1, office::kMaxBodyColumns);
    columns->setValue(options->columns);
    columns->setAccessibleName(fieldName(QCoreApplication::translate("jp::TextOptions", "Columns")));
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Columns"), columns);
    QDoubleSpinBox *spacing = lengthBox(&d, "columnSpacing", QCoreApplication::translate("jp::TextOptions", "Space between columns"), options->columnSpacing);
    spacing->setEnabled(options->columns > 1);
    QObject::connect(columns, &QSpinBox::valueChanged, spacing, [spacing](int n) { spacing->setEnabled(n > 1); });
    form->addRow(QCoreApplication::translate("jp::TextOptions", "Space between columns"), spacing);
    layout->addLayout(form);
    auto *buttons = new ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted) return false;
    options->anchor = anchor->currentIndex();
    options->fit = TextBodyOptions::Fit(fit->currentIndex());
    options->wrap = wrap->isChecked();
    options->insets = QMarginsF(left->value(), top->value(), right->value(), bottom->value());
    options->columns = columns->value();
    options->columnSpacing = spacing->value();
    return true;
}

} // namespace jp
