// The Layout and Design dialogs: More Columns, Line Numbers, and Page Borders (the work on the document is core/layoutops.h).

#include "app/uistyle.h"
#include "app/writedialogs.h"

#include "app/widgets.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/dropcapops.h"
#include "core/layoutops.h"
#include "core/pagenumbering.h"
#include "core/proofops.h"
#include "text/textengine.h"
#include "text/textprops.h"
#include "core/watermarkops.h"
#include "app/pageview.h"

#include <QCheckBox>
#include <QDateTime>
#include <QListWidget>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QLineEdit>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

namespace jp::write {

namespace {


MeasureSpin *measure(QWidget *parent, const char *name, double points)
{
    auto *s = new MeasureSpin(parent);
    s->setObjectName(QString::fromLatin1(name));
    s->setPoints(points);
    s->setValue(points);
    return s;
}

QComboBox *scopeBox(QWidget *parent)
{
    auto *scope = new QComboBox(parent);
    scope->setObjectName(QStringLiteral("scope"));
    scope->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "This section"));
    scope->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Whole document"));
    return scope;
}

} // namespace

bool columnsDialog(QWidget *parent, WriteDoc *doc, int section)
{
    if (!doc) return false;
    section = std::clamp(section, 0, doc->sectionCount() - 1);
    const ColumnSetup before = columnSetupOf(doc->sectionProps(section));
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("columnsDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Columns"));
    auto *v = new QVBoxLayout(&dlg);
    auto *presets = new QHBoxLayout;
    v->addLayout(presets);
    auto *count = new QSpinBox(&dlg);
    count->setObjectName(QStringLiteral("count"));
    count->setRange(1, kMostColumnsSet);
    count->setValue(before.count);
    auto *equal = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Equal column width"), &dlg);
    equal->setObjectName(QStringLiteral("equal"));
    equal->setChecked(before.equal);
    auto *line = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Line between"), &dlg);
    line->setObjectName(QStringLiteral("line"));
    line->setChecked(before.line);
    auto *form = new QFormLayout;
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Number of columns"), count);
    form->addRow(line);
    form->addRow(equal);
    v->addLayout(form);
    // One row for each column: its width, and the space after it (the equal ones share the first row's space).
    auto *grid = new QGridLayout;
    grid->addWidget(new QLabel(QCoreApplication::translate("jp::write::LayoutDialogs", "Column"), &dlg), 0, 0);
    grid->addWidget(new QLabel(QCoreApplication::translate("jp::write::LayoutDialogs", "Width"), &dlg), 0, 1);
    grid->addWidget(new QLabel(QCoreApplication::translate("jp::write::LayoutDialogs", "Spacing"), &dlg), 0, 2);
    QVector<MeasureSpin *> widths, spaces;
    auto *rows = new QGroupBox(&dlg);
    rows->setLayout(grid);
    for (int i = 0; i < kMostColumnsSet; ++i) {
        auto *label = new QLabel(QString::number(i + 1), rows);
        auto *w = measure(rows, ("width" + std::to_string(i + 1)).c_str(), i < before.widths.size() ? before.widths[i] : 100);
        w->setAccessibleName(QCoreApplication::translate("ScreenReader", "Width of column %1").arg(i + 1));
        auto *s = measure(rows, ("space" + std::to_string(i + 1)).c_str(), i < before.spaces.size() ? before.spaces[i] : before.space);
        grid->addWidget(label, i + 1, 0);
        grid->addWidget(w, i + 1, 1);
        grid->addWidget(s, i + 1, 2);
        widths << w;
        spaces << s;
    }
    auto *scroll = new QScrollArea(&dlg);
    scroll->setWidgetResizable(true);
    scroll->setWidget(rows);
    scroll->setMinimumHeight(220);
    v->addWidget(scroll, 1);
    auto *scope = scopeBox(&dlg);
    auto *scopeForm = new QFormLayout;
    scopeForm->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Apply to"), scope);
    v->addLayout(scopeForm);
    // The rows shown are the columns there are; for equal columns only the spacing is free, the first row's, which all the others copy.
    auto refresh = [=] {
        const bool eq = equal->isChecked();
        for (int i = 0; i < kMostColumnsSet; ++i) {
            const bool shown = i < count->value();
            const QList<QWidget *> cells = {widths[i], spaces[i]};
            for (QWidget *w : cells) w->setVisible(shown);
            grid->itemAtPosition(i + 1, 0)->widget()->setVisible(shown);
            widths[i]->setEnabled(!eq);
            spaces[i]->setEnabled(eq ? i == 0 : i + 1 < count->value());
        }
        line->setEnabled(count->value() > 1);
    };
    auto shareSpace = [=] {
        if (!equal->isChecked()) return;
        for (int i = 1; i < kMostColumnsSet; ++i) spaces[i]->setValue(spaces[0]->value());
    };
    QObject::connect(count, &QSpinBox::valueChanged, &dlg, refresh);
    QObject::connect(equal, &QCheckBox::toggled, &dlg, [=](bool) { refresh(); shareSpace(); });
    QObject::connect(spaces[0], &QDoubleSpinBox::valueChanged, &dlg, shareSpace);
    // The presets: One, Two, Three, Left (a narrow column and a wide one), and Right.
    auto preset = [=, &dlg](const QString &name, int n, double first, double second) {
        auto *b = new QPushButton(name, &dlg);
        b->setObjectName(QStringLiteral("preset") + name);
        presets->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, &dlg, [=] {
            const QSignalBlocker block(count);
            count->setValue(n);
            const double text = std::max(1.0, 468.0 - spaces[0]->value() * (n - 1));
            if (first > 0) {
                equal->setChecked(false);
                widths[0]->setValue(text * first);
                widths[1]->setValue(text * second);
                spaces[0]->setValue(spaces[0]->value());
            } else {
                equal->setChecked(true);
            }
            refresh();
        });
    };
    preset(QCoreApplication::translate("jp::write::LayoutDialogs", "One"), 1, 0, 0);
    preset(QCoreApplication::translate("jp::write::LayoutDialogs", "Two"), 2, 0, 0);
    preset(QCoreApplication::translate("jp::write::LayoutDialogs", "Three"), 3, 0, 0);
    preset(QCoreApplication::translate("jp::write::LayoutDialogs", "Left"), 2, 1.0 / 3, 2.0 / 3);
    preset(QCoreApplication::translate("jp::write::LayoutDialogs", "Right"), 2, 2.0 / 3, 1.0 / 3);
    refresh();
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    ColumnSetup after;
    after.count = count->value();
    after.equal = equal->isChecked();
    after.space = spaces[0]->value();
    after.line = line->isChecked();
    for (int i = 0; i < after.count; ++i) {
        after.widths << widths[i]->value();
        after.spaces << spaces[i]->value();
    }
    after = normalized(after);
    return applyToSections(*doc, section, scope->currentIndex() == 1, [after](office::wml::SectionProps *p) { setColumnSetup(p, after); }) > 0;
}

bool alignmentTabDialog(QWidget *parent, QString *alignment, QString *relativeTo, QString *leader)
{
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("alignmentTabDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Alignment Tab"));
    auto *form = new QFormLayout(&dlg);
    auto choice = [&dlg](const char *name, const QList<std::pair<QString, QString>> &items, const QString &current) {
        auto *box = new QComboBox(&dlg);
        box->setObjectName(QString::fromLatin1(name));
        for (const auto &item : items) box->addItem(item.first, item.second);
        box->setCurrentIndex(std::max(0, box->findData(current)));
        return box;
    };
    auto *where = choice("alignment", {{QCoreApplication::translate("jp::write::LayoutDialogs", "Left"), QStringLiteral("left")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Center"), QStringLiteral("center")},
                                       {QCoreApplication::translate("jp::write::LayoutDialogs", "Right"), QStringLiteral("right")}}, *alignment);
    auto *from = choice("relativeTo", {{QCoreApplication::translate("jp::write::LayoutDialogs", "Margin"), QStringLiteral("margin")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Indent"), QStringLiteral("indent")}}, *relativeTo);
    auto *lead = choice("leader", {{QCoreApplication::translate("jp::write::LayoutDialogs", "None"), QStringLiteral("none")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Dots"), QStringLiteral("dot")},
                                   {QCoreApplication::translate("jp::write::LayoutDialogs", "Dashes"), QStringLiteral("hyphen")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Line"), QStringLiteral("underscore")},
                                   {QCoreApplication::translate("jp::write::LayoutDialogs", "Middle dots"), QStringLiteral("middleDot")}}, *leader);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Alignment"), where);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Align relative to"), from);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Leader"), lead);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    *alignment = where->currentData().toString();
    *relativeTo = from->currentData().toString();
    *leader = lead->currentData().toString();
    return true;
}

bool hyphenationDialog(QWidget *parent, double *zone, int *limit)
{
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("hyphenationDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Hyphenation Options"));
    auto *form = new QFormLayout(&dlg);
    auto *z = new QDoubleSpinBox(&dlg);
    z->setObjectName(QStringLiteral("hyphenationZone"));
    z->setRange(0.05, 1584);
    z->setDecimals(2);
    z->setSuffix(QCoreApplication::translate("jp::write::LayoutDialogs", " pt"));
    z->setValue(*zone);
    auto *n = new QSpinBox(&dlg);
    n->setObjectName(QStringLiteral("hyphenLimit"));
    n->setRange(0, 1000);
    n->setSpecialValueText(QCoreApplication::translate("jp::write::LayoutDialogs", "No limit"));
    n->setValue(*limit);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Hyphenation zone"), z);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Limit consecutive hyphens to"), n);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    *zone = z->value();
    *limit = n->value();
    return true;
}

bool lineNumbersDialog(QWidget *parent, WriteDoc *doc, int section)
{
    if (!doc) return false;
    section = std::clamp(section, 0, doc->sectionCount() - 1);
    const LineNumberSetup before = lineNumbersOf(doc->sectionProps(section));
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("lineNumbersDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Line Numbers"));
    auto *v = new QVBoxLayout(&dlg);
    auto *on = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Add line numbering"), &dlg);
    on->setObjectName(QStringLiteral("on"));
    on->setChecked(before.countBy > 0);
    v->addWidget(on);
    auto *form = new QFormLayout;
    auto *start = new QSpinBox(&dlg);
    start->setObjectName(QStringLiteral("start"));
    start->setRange(1, 32768);
    start->setValue(before.start);
    auto *by = new QSpinBox(&dlg);
    by->setObjectName(QStringLiteral("countBy"));
    by->setRange(1, 1000);
    by->setValue(std::max(1, before.countBy));
    auto *distance = measure(&dlg, "distance", before.distance);
    auto *restart = new QComboBox(&dlg);
    restart->setObjectName(QStringLiteral("restart"));
    restart->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Restart each page"));
    restart->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Restart each section"));
    restart->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Continuous"));
    restart->setCurrentIndex(int(before.restart));
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Start at"), start);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "From text"), distance);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Count by"), by);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Numbering"), restart);
    auto *scope = scopeBox(&dlg);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Apply to"), scope);
    v->addLayout(form);
    auto enable = [=] {
        for (QWidget *w : {static_cast<QWidget *>(start), static_cast<QWidget *>(by), static_cast<QWidget *>(distance), static_cast<QWidget *>(restart)}) w->setEnabled(on->isChecked());
    };
    QObject::connect(on, &QCheckBox::toggled, &dlg, enable);
    enable();
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    LineNumberSetup after;
    after.countBy = on->isChecked() ? by->value() : 0;
    after.start = start->value();
    after.distance = distance->value();
    after.restart = LineNumberSetup::Restart(restart->currentIndex());
    return applyToSections(*doc, section, scope->currentIndex() == 1, [after](office::wml::SectionProps *p) { setLineNumbers(p, after); }) > 0;
}

bool pageBordersDialog(QWidget *parent, WriteDoc *doc, int section)
{
    if (!doc) return false;
    section = std::clamp(section, 0, doc->sectionCount() - 1);
    const PageBorderSetup before = pageBordersOf(doc->sectionProps(section));
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("pageBordersDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Page Borders"));
    auto *v = new QVBoxLayout(&dlg);
    auto *sides = new jp::Section(QCoreApplication::translate("jp::write::LayoutDialogs", "Setting"), &dlg);
    auto *sv = new QHBoxLayout(sides);
    auto side = [&](const char *name, const QString &text, bool on) {
        auto *c = new QCheckBox(text, sides);
        c->setObjectName(QString::fromLatin1(name));
        c->setChecked(on);
        sv->addWidget(c);
        return c;
    };
    QCheckBox *top = side("top", QCoreApplication::translate("jp::write::LayoutDialogs", "Top"), before.top), *left = side("left", QCoreApplication::translate("jp::write::LayoutDialogs", "Left"), before.left), *bottom = side("bottom", QCoreApplication::translate("jp::write::LayoutDialogs", "Bottom"), before.bottom),
              *right = side("right", QCoreApplication::translate("jp::write::LayoutDialogs", "Right"), before.right);
    auto *all = new QPushButton(QCoreApplication::translate("jp::write::LayoutDialogs", "Box"), sides);
    all->setObjectName(QStringLiteral("box"));
    auto *none = new QPushButton(QCoreApplication::translate("jp::write::LayoutDialogs", "None"), sides);
    none->setObjectName(QStringLiteral("none"));
    sv->addWidget(all);
    sv->addWidget(none);
    QObject::connect(all, &QPushButton::clicked, &dlg, [=] { for (QCheckBox *c : {top, left, bottom, right}) c->setChecked(true); });
    QObject::connect(none, &QPushButton::clicked, &dlg, [=] { for (QCheckBox *c : {top, left, bottom, right}) c->setChecked(false); });
    v->addWidget(sides);
    auto *form = new QFormLayout;
    auto *style = new QComboBox(&dlg);
    style->setObjectName(QStringLiteral("style"));
    const QList<QPair<QString, QString>> styles = {{QCoreApplication::translate("jp::write::LayoutDialogs", "Single line"), QStringLiteral("single")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Thick line"), QStringLiteral("thick")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Double line"), QStringLiteral("double")},
                                                   {QCoreApplication::translate("jp::write::LayoutDialogs", "Dotted"), QStringLiteral("dotted")}, {QCoreApplication::translate("jp::write::LayoutDialogs", "Dashed"), QStringLiteral("dashed")}};
    for (const auto &s : styles) style->addItem(s.first, s.second);
    // A kind this box has no name for (little pictures, waves, a triple line), or sides that differ: the box says they are as in the file, and OK leaves them so.
    if (before.kindHidden) style->insertItem(0, QCoreApplication::translate("jp::write::LayoutDialogs", "As in the file"), QStringLiteral("keep"));
    style->setCurrentIndex(before.kindHidden ? 0 : std::max(0, style->findData(before.style)));
    const QString shownStyle = style->currentData().toString();
    auto *width = new QDoubleSpinBox(&dlg);
    width->setObjectName(QStringLiteral("width"));
    width->setRange(0.25, 12);
    width->setSingleStep(0.25);
    width->setSuffix(QStringLiteral(" pt"));
    width->setValue(before.width);
    const double shownWidth = width->value();
    QColor chosen = before.color;
    auto *color = new QPushButton(&dlg);
    color->setObjectName(QStringLiteral("color"));
    auto paintColor = [=](const QColor &c) { color->setStyleSheet(QStringLiteral("background-color: %1; min-width: 48px;").arg(c.name())); };
    paintColor(chosen);
    auto picked = std::make_shared<QColor>(chosen);
    QObject::connect(color, &QPushButton::clicked, &dlg, [=, &dlg] {
        const QColor c = QColorDialog::getColor(*picked, &dlg);
        if (!c.isValid()) return;
        *picked = c;
        paintColor(c);
    });
    auto *space = new QSpinBox(&dlg);
    space->setObjectName(QStringLiteral("space"));
    space->setRange(0, 31);
    space->setSuffix(QStringLiteral(" pt"));
    space->setValue(int(before.space));
    const int shownSpace = space->value();
    auto *from = new QComboBox(&dlg);
    from->setObjectName(QStringLiteral("measureFrom"));
    from->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Text"));
    from->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Edge of page"));
    from->setCurrentIndex(before.fromPage ? 1 : 0);
    auto *show = new QComboBox(&dlg);
    show->setObjectName(QStringLiteral("show"));
    show->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Whole document"), QStringLiteral("all"));
    show->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "This section, first page only"), QStringLiteral("firstPage"));
    show->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "This section, all except first page"), QStringLiteral("notFirstPage"));
    show->setCurrentIndex(std::max(0, show->findData(before.display)));
    // Shadow and 3-D are one or the other (a 3-D border is its own kind of line, so the style box is not used with it).
    auto *effects = new QWidget(&dlg);
    auto *ev = new QHBoxLayout(effects);
    ev->setContentsMargins(0, 0, 0, 0);
    auto *shadow = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Shadow"), effects);
    shadow->setObjectName(QStringLiteral("shadow"));
    shadow->setChecked(before.shadow);
    auto *threeD = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "3-D"), effects);
    threeD->setObjectName(QStringLiteral("threeD"));
    threeD->setChecked(before.threeD);
    ev->addWidget(shadow);
    ev->addWidget(threeD);
    ev->addStretch();
    style->setEnabled(!before.threeD);
    // A shadow that no side shows (none of the sides it reaches to has a line) is not made: the box is off for such a choice of sides.
    auto syncShadow = [=](bool byPerson) {
        const bool shows = before.shadowShows(top->isChecked(), left->isChecked(), bottom->isChecked(), right->isChecked());
        shadow->setEnabled(shows);
        if (!shows && byPerson) shadow->setChecked(false);
    };
    for (QCheckBox *c : {top, left, bottom, right}) QObject::connect(c, &QCheckBox::toggled, &dlg, [=] { syncShadow(true); });
    syncShadow(false);
    QObject::connect(shadow, &QCheckBox::toggled, &dlg, [=](bool on) { if (on) threeD->setChecked(false); });
    QObject::connect(threeD, &QCheckBox::toggled, &dlg, [=](bool on) {
        if (on) shadow->setChecked(false);
        style->setEnabled(!on);
    });
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Style"), style);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Effect"), effects);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Width"), width);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Color"), color);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Distance"), space);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Measure from"), from);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Pages"), show);
    auto *scope = scopeBox(&dlg);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Apply to"), scope);
    v->addLayout(form);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    PageBorderSetup after;
    after.top = top->isChecked();
    after.left = left->isChecked();
    after.bottom = bottom->isChecked();
    after.right = right->isChecked();
    after.threeD = threeD->isChecked();
    after.shadow = shadow->isChecked();
    // (A 3-D border the file already has keeps its own kind; a new one is raised.) What the person left as the dialog showed it stays as each side of the file has it.
    const QString chosenKind = style->currentData().toString();
    if (after.threeD) {
        after.style = before.threeD ? before.style : QStringLiteral("threeDEmboss");
        after.styleChanged = !before.threeD;
    } else {
        after.style = chosenKind == QLatin1String("keep") ? (before.threeD ? QStringLiteral("single") : before.style) : chosenKind;
        after.styleChanged = before.threeD || chosenKind != shownStyle;
    }
    after.width = width->value();
    after.widthChanged = after.width != shownWidth;
    after.color = *picked;
    after.colorChanged = after.color != before.color;
    after.space = space->value();
    after.spaceChanged = space->value() != shownSpace;
    after.shadowChanged = after.shadow != before.shadow;
    for (int i = 0; i < 4; ++i) after.sideAttributes[i] = before.sideAttributes[i];
    after.shadowMark = before.shadowMark;
    after.fromPage = from->currentIndex() == 1;
    after.display = show->currentData().toString();
    return applyToSections(*doc, section, scope->currentIndex() == 1, [after](office::wml::SectionProps *p) { setPageBorders(p, after); }) > 0;
}

bool pageNumberFormatDialog(QWidget *parent, WriteDoc *doc, int section)
{
    if (!doc) return false;
    section = std::clamp(section, 0, doc->sectionCount() - 1);
    const PageNumbering before = pageNumberingOf(doc->sectionProps(section));
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("pageNumberFormatDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Page Number Format"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *format = new QComboBox(&dlg);
    format->setObjectName(QStringLiteral("numberFormat"));
    format->setAccessibleName(QCoreApplication::translate("jp::write::LayoutDialogs", "Number format"));
    for (const auto &f : pageNumberFormats()) format->addItem(f.second, f.first);
    format->setCurrentIndex(std::max(0, format->findData(before.format)));
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Number format"), format);
    v->addLayout(form);
    auto *chapter = new jp::Section(QCoreApplication::translate("jp::write::LayoutDialogs", "Include chapter number"), &dlg);
    chapter->setObjectName(QStringLiteral("chapter"));
    chapter->setCheckable(true);
    chapter->setChecked(before.chapterStyle > 0);
    auto *chapterForm = new QFormLayout(chapter);
    auto *style = new QComboBox(chapter);
    style->setObjectName(QStringLiteral("chapterStyle"));
    style->setAccessibleName(QCoreApplication::translate("jp::write::LayoutDialogs", "Chapter starts with style"));
    for (int level = 1; level <= 9; ++level) style->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Heading %1").arg(level), level);
    style->setCurrentIndex(std::max(0, std::max(1, before.chapterStyle) - 1));
    auto *separator = new QComboBox(chapter);
    separator->setObjectName(QStringLiteral("chapterSeparator"));
    separator->setAccessibleName(QCoreApplication::translate("jp::write::LayoutDialogs", "Separator"));
    separator->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "- (hyphen)"), QStringLiteral("hyphen"));
    separator->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", ". (period)"), QStringLiteral("period"));
    separator->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", ": (colon)"), QStringLiteral("colon"));
    separator->addItem(QString(QChar(0x2014)) + QCoreApplication::translate("jp::write::LayoutDialogs", " (em dash)"), QStringLiteral("emDash"));
    separator->addItem(QString(QChar(0x2013)) + QCoreApplication::translate("jp::write::LayoutDialogs", " (en dash)"), QStringLiteral("enDash"));
    separator->setCurrentIndex(std::max(0, separator->findData(before.chapterSeparator)));
    chapterForm->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Chapter starts with style"), style);
    chapterForm->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Use separator"), separator);
    v->addWidget(chapter);
    auto *numbering = new jp::Section(QCoreApplication::translate("jp::write::LayoutDialogs", "Page numbering"), &dlg);
    auto *numberingLayout = new QVBoxLayout(numbering);
    auto *carry = new QRadioButton(QCoreApplication::translate("jp::write::LayoutDialogs", "Continue from previous section"), numbering);
    carry->setObjectName(QStringLiteral("continue"));
    auto *startAt = new QRadioButton(QCoreApplication::translate("jp::write::LayoutDialogs", "Start at:"), numbering);
    startAt->setObjectName(QStringLiteral("startAt"));
    auto *start = new QSpinBox(numbering);
    start->setObjectName(QStringLiteral("start"));
    start->setAccessibleName(QCoreApplication::translate("jp::write::LayoutDialogs", "Start at"));
    start->setRange(0, 100000);
    start->setValue(before.startAt);
    auto *startRow = new QHBoxLayout;
    startRow->addWidget(startAt);
    startRow->addWidget(start);
    startRow->addStretch();
    numberingLayout->addWidget(carry);
    numberingLayout->addLayout(startRow);
    carry->setChecked(before.continueFromPrevious);
    startAt->setChecked(!before.continueFromPrevious);
    start->setEnabled(!before.continueFromPrevious);
    QObject::connect(startAt, &QRadioButton::toggled, start, &QSpinBox::setEnabled);
    v->addWidget(numbering);
    auto *scopeRow = new QFormLayout;
    auto *scope = scopeBox(&dlg);
    scopeRow->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Apply to"), scope);
    v->addLayout(scopeRow);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    PageNumbering after;
    after.format = format->currentData().toString();
    after.chapterStyle = chapter->isChecked() ? style->currentData().toInt() : 0;
    after.chapterSeparator = separator->currentData().toString();
    after.continueFromPrevious = carry->isChecked();
    after.startAt = start->value();
    return applyPageNumbering(*doc, section, scope->currentIndex() == 1, after) > 0;
}

bool dropCapDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor)
{
    if (!doc || !cursor) return false;
    const DropCapSetup before = dropCapOf(cursor->block());
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("dropCapDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Drop Cap"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *position = new QComboBox(&dlg);
    position->setObjectName(QStringLiteral("position"));
    position->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "None"));
    position->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Dropped"));
    position->setCurrentIndex(before.lines > 0 ? 1 : 0);
    auto *font = new QFontComboBox(&dlg);
    font->setObjectName(QStringLiteral("font"));
    font->setAccessibleName(QCoreApplication::translate("jp::write::LayoutDialogs", "Use a font of its own"));
    auto *useFont = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Use a font of its own"), &dlg);
    useFont->setObjectName(QStringLiteral("useFont"));
    useFont->setChecked(!before.font.isEmpty());
    if (!before.font.isEmpty()) font->setCurrentFont(QFont(before.font));
    font->setEnabled(useFont->isChecked());
    QObject::connect(useFont, &QCheckBox::toggled, font, &QWidget::setEnabled);
    auto *lines = new QSpinBox(&dlg);
    lines->setObjectName(QStringLiteral("lines"));
    lines->setRange(1, kMostDropCapLines);
    lines->setValue(before.lines > 0 ? before.lines : 3);
    auto *letters = new QSpinBox(&dlg);
    letters->setObjectName(QStringLiteral("letters"));
    letters->setRange(1, kMostDropCapChars);
    letters->setValue(before.chars);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Position"), position);
    form->addRow(useFont, font);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Lines to drop"), lines);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Letters"), letters);
    v->addLayout(form);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    DropCapSetup after;
    after.lines = position->currentIndex() == 1 ? lines->value() : 0;
    after.chars = letters->value();
    if (useFont->isChecked()) after.font = font->currentFont().family();
    return setDropCap(*doc, *cursor, after);
}

bool watermarkDialog(QWidget *parent, WriteDoc *doc)
{
    if (!doc) return false;
    const WatermarkSetup before = watermarkOf(*doc).value_or(WatermarkSetup{});
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("watermarkDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Custom Watermark"));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *text = new QComboBox(&dlg);
    text->setObjectName(QStringLiteral("text"));
    text->setEditable(true);
    text->addItems(builtInWatermarks());
    text->setCurrentText(before.text);
    text->lineEdit()->setMaxLength(kMostWatermarkText);
    auto *font = new QFontComboBox(&dlg);
    font->setObjectName(QStringLiteral("font"));
    font->setCurrentFont(QFont(before.font));
    auto *size = new QComboBox(&dlg);
    size->setObjectName(QStringLiteral("size"));
    size->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Auto"), 0);
    for (int pt : {36, 48, 54, 66, 72, 80, 96, 120}) size->addItem(QStringLiteral("%1 pt").arg(pt), pt);
    size->setCurrentIndex(std::max(0, size->findData(int(before.size))));
    auto picked = std::make_shared<QColor>(before.color);
    auto *color = new QPushButton(&dlg);
    color->setObjectName(QStringLiteral("color"));
    auto paintColor = [=](const QColor &c) { color->setStyleSheet(QStringLiteral("background-color: %1; min-width: 48px;").arg(c.name())); };
    paintColor(*picked);
    QObject::connect(color, &QPushButton::clicked, &dlg, [=, &dlg] {
        const QColor c = QColorDialog::getColor(*picked, &dlg);
        if (!c.isValid()) return;
        *picked = c;
        paintColor(c);
    });
    auto *light = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Semitransparent"), &dlg);
    light->setObjectName(QStringLiteral("semitransparent"));
    light->setChecked(before.semitransparent);
    auto *layout = new QComboBox(&dlg);
    layout->setObjectName(QStringLiteral("layout"));
    layout->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Diagonal"));
    layout->addItem(QCoreApplication::translate("jp::write::LayoutDialogs", "Horizontal"));
    layout->setCurrentIndex(before.diagonal ? 0 : 1);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Text"), text);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Font"), font);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Size"), size);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Color"), color);
    form->addRow(QString(), light);
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Layout"), layout);
    v->addLayout(form);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return false;
    WatermarkSetup after;
    after.text = text->currentText().trimmed();
    after.font = font->currentFont().family();
    after.size = size->currentData().toInt();
    after.color = *picked;
    after.semitransparent = light->isChecked();
    after.diagonal = layout->currentIndex() == 0;
    return insertWatermark(*doc, after) > 0;
}

bool dateTimeDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    struct Form {
        const char *picture, *qt;   // the field's date picture, and the same for Qt
        bool time;
    };
    static const Form forms[] = {{"M/d/yyyy", "M/d/yyyy", false}, {"dddd, MMMM d, yyyy", "dddd, MMMM d, yyyy", false}, {"MMMM d, yyyy", "MMMM d, yyyy", false},
                                 {"d MMMM yyyy", "d MMMM yyyy", false}, {"yyyy-MM-dd", "yyyy-MM-dd", false}, {"MMM d, yyyy", "MMM d, yyyy", false},
                                 {"M/d/yyyy h:mm AM/PM", "M/d/yyyy h:mm AP", true}, {"h:mm AM/PM", "h:mm AP", true}, {"HH:mm", "HH:mm", true}, {"HH:mm:ss", "HH:mm:ss", true}};
    const QDateTime now = jp::fieldNow();
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("dateTimeDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::write::LayoutDialogs", "Date and Time"));
    auto *v = new QVBoxLayout(&dlg);
    // The language of the names: the text's own where the list has it (a field in another language keeps it, as the file's language of its runs).
    auto *language = new QComboBox(&dlg);
    language->setObjectName(QStringLiteral("language"));
    for (const jp::DateLanguage &l : jp::dateLanguages()) language->addItem(l.name, l.tag);
    QString here = view->cursor().charFormat().stringProperty(tp::Language);
    if (here.isEmpty()) here = doc->proofingLanguage();
    QString start = jp::dateLanguageFor(here);
    if (start.isEmpty() && !here.isEmpty() && QLocale(here).language() != QLocale::C) {
        const QLocale l(here);
        language->insertItem(0, l.nativeLanguageName() + QStringLiteral(" (") + l.nativeTerritoryName() + QLatin1Char(')'), here);
        start = here;
    }
    if (start.isEmpty()) start = QStringLiteral("en-US");
    language->setCurrentIndex(language->findData(start));
    auto *form = new QFormLayout();
    form->addRow(QCoreApplication::translate("jp::write::LayoutDialogs", "Language"), language);
    v->addLayout(form);
    v->addWidget(new QLabel(QCoreApplication::translate("jp::write::LayoutDialogs", "Available formats"), &dlg));
    auto *list = new QListWidget(&dlg);
    list->setObjectName(QStringLiteral("formats"));
    auto fill = [list, language, now] {
        const QString before = list->currentItem() ? list->currentItem()->data(Qt::UserRole + 1).toString() : QString();
        const QString tag = language->currentData().toString();
        list->clear();
        auto add = [&](const QString &qt, const QString &picture, bool time) {
            auto *item = new QListWidgetItem(jp::dateFieldText(QStringLiteral("datetime"), qt, tag, now), list);
            item->setData(Qt::UserRole, picture);
            item->setData(Qt::UserRole + 1, qt);
            item->setData(Qt::UserRole + 2, time);
        };
        for (const QString &f : jp::dateNativeFormats(tag)) {
            QString picture = f;
            picture.replace(QLatin1String("AP"), QLatin1String("AM/PM"));
            add(f, picture, jp::dateFieldKindOf(f) != QLatin1String("date"));
        }
        for (const Form &f : forms) add(QLatin1String(f.qt), QString::fromLatin1(f.picture), f.time);
        int row = 0;
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->data(Qt::UserRole + 1).toString() == before) row = i;
        list->setCurrentRow(row);
    };
    fill();
    QObject::connect(language, &QComboBox::currentIndexChanged, &dlg, fill);
    v->addWidget(list);
    auto *update = new QCheckBox(QCoreApplication::translate("jp::write::LayoutDialogs", "Update automatically"), &dlg);
    update->setObjectName(QStringLiteral("update"));
    update->setChecked(true);
    v->addWidget(update);
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(list, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    if (dlg.exec() != QDialog::Accepted || !list->currentItem()) return false;
    const QListWidgetItem *chosen = list->currentItem();
    const QString tag = language->currentData().toString();
    const QString text = jp::dateFieldText(QStringLiteral("datetime"), chosen->data(Qt::UserRole + 1).toString(), tag, jp::fieldNow());
    QTextCursor &c = view->cursor();
    const WriteDoc::StepGroup group(*doc);
    if (!update->isChecked()) {
        insertText(*doc, c, text);
        return true;
    }
    if (!insertField(*doc, c, QStringLiteral("%1 \\@ \"%2\"").arg(chosen->data(Qt::UserRole + 2).toBool() ? QStringLiteral("TIME") : QStringLiteral("DATE"), chosen->data(Qt::UserRole).toString()), text)) return false;
    // A field in a language other than the text's has its own (the field is the one character before the caret).
    if (tag != start) {
        QTextCursor atom(c.document());
        atom.setPosition(c.position() - 1);
        atom.setPosition(c.position(), QTextCursor::KeepAnchor);
        setProofingLanguage(*doc, atom, tag);
        updateFieldsAt(*doc, atom);   // (its result, in that language)
    }
    return true;
}

} // namespace jp::write
