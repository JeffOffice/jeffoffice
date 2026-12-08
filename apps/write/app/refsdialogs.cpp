// The dialogs of the References tab beyond those of fields: Mark Entry for a table of contents, Insert Caption, Insert Table of Figures, Mark Entry and Insert Index, Mark Citation and
// Insert Table of Authorities, Insert Citation, and Manage Sources (the work on the document is core/captionops.h, core/indexops.h, core/citeops.h, and core/tocops.h).

#include "app/writedialogs.h"
#include "text/numbersystems.h"

#include "app/pageview.h"
#include "app/plaintext.h"
#include "app/textdialogs.h"
#include "core/captionops.h"
#include "core/citeops.h"
#include "core/editops.h"
#include "core/indexops.h"
#include "core/refops.h"
#include "core/tocops.h"
#include "core/writedoc.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace jp::write {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("jp::write::RefsDialogs", text); }

QComboBox *leaderBox(QDialog *dlg, const char *name)
{
    auto *leader = new QComboBox(dlg);
    leader->setObjectName(QString::fromLatin1(name));
    leader->setAccessibleName(QCoreApplication::translate("ScreenReader", "Tab leader"));
    leader->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "(none)")), QStringLiteral("none"));
    leader->addItem(QStringLiteral("......."), QStringLiteral("dot"));
    leader->addItem(QStringLiteral("-------"), QStringLiteral("hyphen"));
    leader->addItem(QStringLiteral("_______"), QStringLiteral("underscore"));
    leader->setCurrentIndex(1);
    return leader;
}

QDialogButtonBox *okCancel(QDialog *dlg)
{
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dlg);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dlg, &QDialog::reject);
    return buttons;
}

} // namespace

bool tocEntryDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("tocEntryDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Mark Table of Contents Entry")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *entry = new QLineEdit(view->cursor().selectedText().simplified(), &dlg);
    entry->setObjectName(QStringLiteral("tocEntryText"));
    auto *level = new QSpinBox(&dlg);
    level->setObjectName(QStringLiteral("tocEntryLevel"));
    level->setRange(1, 9);
    auto *type = new QLineEdit(&dlg);
    type->setObjectName(QStringLiteral("tocEntryType"));
    type->setMaxLength(1);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Entry:")), entry);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Level:")), level);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Table identifier (a letter, or none):")), type);
    v->addLayout(form);
    auto *noPage = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Leave out the page number")), &dlg);
    noPage->setObjectName(QStringLiteral("tocEntryNoPage"));
    v->addWidget(noPage);
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    QTextCursor c = view->cursor();
    const bool ok = markTocEntry(*doc, c, entry->text(), level->value(), type->text(), noPage->isChecked());
    if (ok) view->showCursor(c);
    return ok;
}

bool captionDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("captionDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Insert Caption")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *label = new QComboBox(&dlg);
    label->setObjectName(QStringLiteral("captionLabel"));
    label->setEditable(true);
    label->addItems(captionLabelChoices(*doc));
    auto *text = new QLineEdit(&dlg);
    text->setObjectName(QStringLiteral("captionText"));
    auto *position = new QComboBox(&dlg);
    position->setObjectName(QStringLiteral("captionPosition"));
    position->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Below the selection")), false);
    position->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Above the selection")), true);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Label:")), label);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Text after the number (such as \": Sales\"):")), text);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Position:")), position);
    v->addLayout(form);
    auto *exclude = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Do not show the label in the caption")), &dlg);
    exclude->setObjectName(QStringLiteral("captionExclude"));
    v->addWidget(exclude);
    auto *chapter = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Include the chapter number")), &dlg);
    chapter->setObjectName(QStringLiteral("captionChapter"));
    v->addWidget(chapter);
    auto *chapterForm = new QFormLayout;
    auto *level = new QSpinBox(&dlg);
    level->setObjectName(QStringLiteral("captionChapterLevel"));
    level->setRange(1, 9);
    level->setEnabled(false);
    auto *separator = new QLineEdit(QStringLiteral("-"), &dlg);
    separator->setObjectName(QStringLiteral("captionSeparator"));
    separator->setMaxLength(3);
    separator->setEnabled(false);
    chapterForm->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Chapter starts with heading level:")), level);
    chapterForm->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Separator:")), separator);
    v->addLayout(chapterForm);
    QObject::connect(chapter, &QCheckBox::toggled, level, &QWidget::setEnabled);
    QObject::connect(chapter, &QCheckBox::toggled, separator, &QWidget::setEnabled);
    auto *problem = new QLabel(&dlg);
    problem->setStyleSheet(QStringLiteral("color: #b00020"));
    v->addWidget(problem);
    auto *buttons = okCancel(&dlg);
    v->addWidget(buttons);
    bool done = false;
    QObject::disconnect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        CaptionOptions o;
        o.label = label->currentText();
        o.text = text->text();
        o.above = position->currentData().toBool();
        o.excludeLabel = exclude->isChecked();
        o.chapterLevel = chapter->isChecked() ? level->value() : 0;
        o.separator = separator->text();
        QString why;
        QTextCursor c = view->cursor();
        if (insertCaption(*doc, c, o, &why)) {
            view->showCursor(c);
            done = true;
            dlg.accept();
        } else {
            problem->setText(why);
        }
    });
    dlg.exec();
    return done;
}

bool tableOfFiguresDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("tableOfFiguresDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Table of Figures")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *label = new QComboBox(&dlg);
    label->setObjectName(QStringLiteral("figuresLabel"));
    label->addItems(captionLabelChoices(*doc));
    auto *leader = leaderBox(&dlg, "figuresLeader");
    auto *style = new QComboBox(&dlg);
    style->setObjectName(QStringLiteral("figuresStyle"));
    style->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "(none: use the caption label)")), QString());
    for (const QString &name : paragraphStyleNames(*doc)) style->addItem(name, name);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Caption label:")), label);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Or the paragraphs of the style:")), style);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Tab leader:")), leader);
    v->addLayout(form);
    // (A style chosen takes the place of the label: the label and the label-and-number choice then do nothing.)
    QObject::connect(style, &QComboBox::currentIndexChanged, &dlg, [label](int i) { label->setEnabled(i <= 0); });
    auto *includeLabel = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Include label and number")), &dlg);
    includeLabel->setObjectName(QStringLiteral("figuresIncludeLabel"));
    includeLabel->setChecked(true);
    auto *pages = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Show page numbers")), &dlg);
    pages->setObjectName(QStringLiteral("figuresPages"));
    pages->setChecked(true);
    auto *right = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Right align page numbers")), &dlg);
    right->setObjectName(QStringLiteral("figuresRight"));
    right->setChecked(true);
    auto *links = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Use hyperlinks")), &dlg);
    links->setObjectName(QStringLiteral("figuresLinks"));
    links->setChecked(true);
    for (QWidget *w : {static_cast<QWidget *>(includeLabel), static_cast<QWidget *>(pages), static_cast<QWidget *>(right), static_cast<QWidget *>(links)}) v->addWidget(w);
    QObject::connect(pages, &QCheckBox::toggled, &dlg, [&](bool on) {
        right->setEnabled(on);
        leader->setEnabled(on && right->isChecked());
    });
    QObject::connect(right, &QCheckBox::toggled, &dlg, [&](bool on) { leader->setEnabled(on && pages->isChecked()); });
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    FiguresOptions o;
    o.label = label->currentText();
    o.includeLabel = includeLabel->isChecked();
    o.pageNumbers = pages->isChecked();
    o.rightAlign = right->isChecked();
    o.leader = leader->currentData().toString();
    o.hyperlinks = links->isChecked();
    o.style = style->currentData().toString();
    QTextCursor c = view->cursor();
    const bool ok = insertTableOfFigures(*doc, c, o);
    if (ok) view->showCursor(c);
    return ok;
}

bool markIndexEntryDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("markIndexDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Mark Index Entry")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *mainEntry = new QLineEdit(view->cursor().selectedText().simplified(), &dlg);
    mainEntry->setObjectName(QStringLiteral("indexMain"));
    auto *sub = new QLineEdit(&dlg);
    sub->setObjectName(QStringLiteral("indexSub"));
    auto *type = new QLineEdit(&dlg);
    type->setObjectName(QStringLiteral("indexType"));
    type->setMaxLength(1);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Main entry:")), mainEntry);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Subentry:")), sub);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Index identifier (a letter, or none):")), type);
    v->addLayout(form);
    auto *current = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Current page")), &dlg);
    current->setObjectName(QStringLiteral("indexCurrent"));
    current->setChecked(true);
    auto *range = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Page range, from the bookmark:")), &dlg);
    range->setObjectName(QStringLiteral("indexRange"));
    auto *bookmark = new QComboBox(&dlg);
    bookmark->setObjectName(QStringLiteral("indexBookmark"));
    bookmark->setAccessibleName(QCoreApplication::translate("ScreenReader", "Bookmark"));
    for (const BookmarkItem &b : bookmarkList(*doc)) bookmark->addItem(b.name);
    bookmark->setEnabled(false);
    auto *cross = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Cross-reference:")), &dlg);
    cross->setObjectName(QStringLiteral("indexCross"));
    auto *crossText = new QLineEdit(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "See ")), &dlg);
    crossText->setObjectName(QStringLiteral("indexCrossText"));
    crossText->setAccessibleName(QCoreApplication::translate("ScreenReader", "Cross-reference text"));
    crossText->setEnabled(false);
    QObject::connect(range, &QRadioButton::toggled, bookmark, &QWidget::setEnabled);
    QObject::connect(cross, &QRadioButton::toggled, crossText, &QWidget::setEnabled);
    v->addWidget(current);
    v->addWidget(range);
    v->addWidget(bookmark);
    v->addWidget(cross);
    v->addWidget(crossText);
    auto *bold = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Bold page number")), &dlg);
    bold->setObjectName(QStringLiteral("indexBold"));
    auto *italic = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Italic page number")), &dlg);
    italic->setObjectName(QStringLiteral("indexItalic"));
    v->addWidget(bold);
    v->addWidget(italic);
    auto *buttons = new jp::ButtonBox(&dlg);
    auto *mark = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Mark")), QDialogButtonBox::AcceptRole);
    auto *markAll = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Mark All")), QDialogButtonBox::ActionRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    v->addWidget(buttons);
    int choice = 0;
    QObject::connect(mark, &QPushButton::clicked, &dlg, [&] { choice = 1; dlg.accept(); });
    QObject::connect(markAll, &QPushButton::clicked, &dlg, [&] { choice = 2; dlg.accept(); });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted || choice == 0) return false;
    IndexMark m;
    m.main = mainEntry->text();
    m.sub = sub->text();
    m.type = type->text();
    m.bold = bold->isChecked();
    m.italic = italic->isChecked();
    if (range->isChecked()) {
        m.page = IndexMark::Range;
        m.bookmark = bookmark->currentText();
    } else if (cross->isChecked()) {
        m.page = IndexMark::CrossReference;
        m.crossReference = crossText->text();
    }
    bool ok;
    if (choice == 2) {
        ok = markAllIndexEntries(*doc, m) > 0;
    } else {
        QTextCursor c = view->cursor();
        ok = markIndexEntry(*doc, c, m);
        if (ok) view->showCursor(c);
    }
    return ok;
}

bool indexDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("indexDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Index")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *columns = new QSpinBox(&dlg);
    columns->setObjectName(QStringLiteral("indexColumns"));
    columns->setRange(1, 4);
    columns->setValue(2);
    auto *leader = leaderBox(&dlg, "indexLeader");
    auto *type = new QLineEdit(&dlg);
    type->setObjectName(QStringLiteral("indexIdentifier"));
    type->setMaxLength(1);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Columns:")), columns);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Tab leader:")), leader);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Index identifier (a letter, or none):")), type);
    v->addLayout(form);
    auto *right = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Right align page numbers")), &dlg);
    right->setObjectName(QStringLiteral("indexRight"));
    right->setChecked(true);
    auto *headings = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Put a letter above each group")), &dlg);
    headings->setObjectName(QStringLiteral("indexHeadings"));
    headings->setChecked(true);
    auto *indented = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Indented: each subentry on its own line")), &dlg);
    indented->setObjectName(QStringLiteral("indexIndented"));
    indented->setChecked(true);
    auto *runIn = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Run-in: subentries follow the entry on one line")), &dlg);
    runIn->setObjectName(QStringLiteral("indexRunIn"));
    v->addWidget(right);
    v->addWidget(headings);
    v->addWidget(indented);
    v->addWidget(runIn);
    QObject::connect(runIn, &QRadioButton::toggled, right, [&](bool on) { if (on) right->setChecked(false); });
    QObject::connect(right, &QCheckBox::toggled, leader, &QWidget::setEnabled);
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    IndexOptions o;
    o.columns = columns->value();
    o.rightAlign = right->isChecked();
    o.leader = leader->currentData().toString();
    o.runIn = runIn->isChecked();
    o.headings = headings->isChecked();
    o.type = type->text();
    QTextCursor c = view->cursor();
    const bool ok = insertIndex(*doc, c, o);
    if (ok) view->showCursor(c);
    return ok;
}

bool markCitationDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("markCitationDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Mark Citation")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    const QString selected = view->cursor().selectedText().simplified();
    auto *longCite = new QLineEdit(selected, &dlg);
    longCite->setObjectName(QStringLiteral("citationLong"));
    auto *shortCite = new QLineEdit(&dlg);
    shortCite->setObjectName(QStringLiteral("citationShort"));
    auto *category = new QComboBox(&dlg);
    category->setObjectName(QStringLiteral("citationCategory"));
    for (int i = 1; i <= 16; ++i) category->addItem(authorityCategoryName(i), i);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Long citation:")), longCite);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Short citation:")), shortCite);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Category:")), category);
    v->addLayout(form);
    auto *bold = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Bold page number")), &dlg);
    bold->setObjectName(QStringLiteral("citationBold"));
    auto *italic = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Italic page number")), &dlg);
    italic->setObjectName(QStringLiteral("citationItalic"));
    v->addWidget(bold);
    v->addWidget(italic);
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    AuthorityMark m;
    m.longCitation = longCite->text();
    m.shortCitation = shortCite->text();
    m.category = category->currentData().toInt();
    m.bold = bold->isChecked();
    m.italic = italic->isChecked();
    QTextCursor c = view->cursor();
    const bool ok = markAuthority(*doc, c, m);
    if (ok) view->showCursor(c);
    return ok;
}

bool tableOfAuthoritiesDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("authoritiesDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Table of Authorities")));
    auto *v = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *category = new QComboBox(&dlg);
    category->setObjectName(QStringLiteral("authoritiesCategory"));
    category->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "All")), 0);
    for (int i = 1; i <= 16; ++i) category->addItem(authorityCategoryName(i), i);
    auto *leader = leaderBox(&dlg, "authoritiesLeader");
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Category:")), category);
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Tab leader:")), leader);
    v->addLayout(form);
    auto *passim = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Use passim for five or more pages")), &dlg);
    passim->setObjectName(QStringLiteral("authoritiesPassim"));
    passim->setChecked(true);
    auto *headings = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Put the category's name above its citations")), &dlg);
    headings->setObjectName(QStringLiteral("authoritiesHeadings"));
    headings->setChecked(true);
    v->addWidget(passim);
    v->addWidget(headings);
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    AuthoritiesOptions o;
    o.category = category->currentData().toInt();
    o.passim = passim->isChecked();
    o.headings = headings->isChecked();
    o.leader = leader->currentData().toString();
    QTextCursor c = view->cursor();
    const bool ok = insertTableOfAuthorities(*doc, c, o);
    if (ok) view->showCursor(c);
    return ok;
}

// ---- sources

bool sourceDialog(QWidget *parent, Source *source, const QVector<Source> &others)
{
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("sourceDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Source")));
    auto *v = new QVBoxLayout(&dlg);
    auto *top = new QFormLayout;
    auto *type = new QComboBox(&dlg);
    type->setObjectName(QStringLiteral("sourceType"));
    for (const QString &t : sourceTypes()) type->addItem(sourceTypeLabel(t), t);
    type->setCurrentIndex(std::max(0, int(sourceTypes().indexOf(source->type))));
    auto *authors = new QPlainTextEdit(&dlg);
    authors->setObjectName(QStringLiteral("sourceAuthors"));
    authors->setMaximumHeight(72);
    QStringList lines;
    for (const Person &p : source->authors) lines << (p.last + QStringLiteral(", ") + p.first + (p.middle.isEmpty() ? QString() : QLatin1Char(' ') + p.middle)).trimmed();
    authors->setPlainText(lines.join(QLatin1Char('\n')));
    auto *corporate = new QLineEdit(source->corporateAuthor, &dlg);
    corporate->setObjectName(QStringLiteral("sourceCorporate"));
    top->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Type of source:")), type);
    top->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Authors (one a line, as \"Last, First Middle\"):")), authors);
    top->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Organization as the author:")), corporate);
    v->addLayout(top);
    auto *fieldsForm = new QFormLayout;
    v->addLayout(fieldsForm);
    auto *tag = new QLineEdit(source->tag, &dlg);
    tag->setObjectName(QStringLiteral("sourceTag"));
    auto *tagForm = new QFormLayout;
    tagForm->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Tag name:")), tag);
    v->addLayout(tagForm);
    QMap<QString, QLineEdit *> edits;
    QMap<QString, QString> keep = source->fields;
    auto rebuild = [&] {
        for (auto it = edits.cbegin(); it != edits.cend(); ++it) keep.insert(it.key(), it.value()->text());
        while (fieldsForm->rowCount() > 0) fieldsForm->removeRow(0);
        edits.clear();
        for (const QString &f : sourceFieldsFor(type->currentData().toString())) {
            auto *e = new QLineEdit(keep.value(f), &dlg);
            e->setObjectName(QStringLiteral("sourceField_") + f);
            edits.insert(f, e);
            fieldsForm->addRow(sourceFieldLabel(f) + QLatin1Char(':'), e);
        }
    };
    QObject::connect(type, &QComboBox::currentIndexChanged, &dlg, rebuild);
    rebuild();
    auto *problem = new QLabel(&dlg);
    problem->setStyleSheet(QStringLiteral("color: #b00020"));
    v->addWidget(problem);
    auto *buttons = okCancel(&dlg);
    v->addWidget(buttons);
    bool done = false;
    QObject::disconnect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        Source s = *source;
        s.type = type->currentData().toString();
        s.authors.clear();
        for (const QString &line : authors->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            Person p;
            const int comma = int(line.indexOf(QLatin1Char(',')));
            if (comma < 0) {
                p.last = line.trimmed();
            } else {
                p.last = line.left(comma).trimmed();
                const QStringList rest = line.mid(comma + 1).simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
                p.first = rest.value(0);
                p.middle = rest.mid(1).join(QLatin1Char(' '));
            }
            if (!p.last.isEmpty() && s.authors.size() < 50) s.authors.push_back(p);
        }
        s.corporateAuthor = corporate->text().trimmed();
        for (auto it = edits.cbegin(); it != edits.cend(); ++it) keep.insert(it.key(), it.value()->text().trimmed());
        s.fields = keep;
        for (auto it = s.fields.begin(); it != s.fields.end();)
            it = it.value().isEmpty() ? s.fields.erase(it) : std::next(it);
        s.tag = tag->text().trimmed();
        if (s.tag.isEmpty()) s.tag = newSourceTag(s, others);
        for (const Source &o : others)
            if (o.tag.compare(s.tag, Qt::CaseInsensitive) == 0) {
                problem->setText(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Another source has that tag name. Give this one a different tag.")));
                return;
            }
        *source = s;
        done = true;
        dlg.accept();
    });
    dlg.exec();
    return done;
}

bool manageSourcesDialog(QWidget *parent, WriteDoc *doc)
{
    if (!doc) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("manageSourcesDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Source Manager")));
    dlg.resize(760, 420);
    QVector<Source> master = masterSources(), current = documentSources(*doc);
    auto *v = new QVBoxLayout(&dlg);
    auto *row = new QHBoxLayout;
    auto column = [&](const QString &title, const char *name, QListWidget **list) {
        auto *col = new QVBoxLayout;
        col->addWidget(jp::plainLabel(new QLabel(title, &dlg)));
        *list = new QListWidget(&dlg);
        (*list)->setObjectName(QString::fromLatin1(name));
        (*list)->setAccessibleName(jp::fieldName(title));
        col->addWidget(*list);
        return col;
    };
    QListWidget *masterList = nullptr, *currentList = nullptr;
    row->addLayout(column(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Master list (shared by your documents):")), "masterSources", &masterList), 1);
    auto *mid = new QVBoxLayout;
    mid->addStretch();
    auto *copyTo = new QPushButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Copy >>")), &dlg);
    copyTo->setObjectName(QStringLiteral("sourcesCopyTo"));
    auto *copyFrom = new QPushButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "<< Copy")), &dlg);
    copyFrom->setObjectName(QStringLiteral("sourcesCopyFrom"));
    auto *remove = new QPushButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Delete")), &dlg);
    remove->setObjectName(QStringLiteral("sourcesDelete"));
    auto *edit = new QPushButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Edit...")), &dlg);
    edit->setObjectName(QStringLiteral("sourcesEdit"));
    auto *add = new QPushButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "New...")), &dlg);
    add->setObjectName(QStringLiteral("sourcesNew"));
    for (QPushButton *b : {copyTo, copyFrom, remove, edit, add}) mid->addWidget(b);
    mid->addStretch();
    row->addLayout(mid);
    row->addLayout(column(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Current list (in this document):")), "currentSources", &currentList), 1);
    v->addLayout(row);
    auto *preview = new QLabel(&dlg);
    preview->setWordWrap(true);
    v->addWidget(preview);
    auto *close = new jp::ButtonBox(QDialogButtonBox::Close, &dlg);
    QObject::connect(close, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    QObject::connect(close, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    v->addWidget(close);
    auto fill = [&] {
        masterList->clear();
        for (const Source &s : std::as_const(master)) masterList->addItem(sourceSummary(s));
        currentList->clear();
        for (const Source &s : std::as_const(current)) currentList->addItem(sourceSummary(s));
    };
    auto selected = [&](QListWidget *list, QVector<Source> **vec) { *vec = list == masterList ? &master : &current; return list->currentRow(); };
    auto copy = [&](QListWidget *from, QVector<Source> *to, const QVector<Source> *src) {
        const int r = from->currentRow();
        if (r < 0 || r >= src->size() || to->size() >= kMostSources) return;
        Source s = (*src)[r];
        for (const Source &o : std::as_const(*to))
            if (o.tag.compare(s.tag, Qt::CaseInsensitive) == 0) {
                if (o == s) return;
                s.tag = newSourceTag(s, *to);
                break;
            }
        to->push_back(s);
        fill();
    };
    QObject::connect(copyTo, &QPushButton::clicked, &dlg, [&] { copy(currentList, &master, &current); });
    QObject::connect(copyFrom, &QPushButton::clicked, &dlg, [&] { copy(masterList, &current, &master); });
    auto active = [&]() { return masterList->hasFocus() || (masterList->currentRow() >= 0 && !currentList->hasFocus()) ? masterList : currentList; };
    QObject::connect(remove, &QPushButton::clicked, &dlg, [&] {
        QVector<Source> *vec;
        QListWidget *l = active();
        const int r = selected(l, &vec);
        if (r >= 0 && r < vec->size()) vec->removeAt(r);
        fill();
    });
    QObject::connect(edit, &QPushButton::clicked, &dlg, [&] {
        QVector<Source> *vec;
        QListWidget *l = active();
        const int r = selected(l, &vec);
        if (r < 0 || r >= vec->size()) return;
        Source s = (*vec)[r];
        QVector<Source> others = *vec;
        others.removeAt(r);
        if (sourceDialog(&dlg, &s, others)) (*vec)[r] = s;
        fill();
    });
    QObject::connect(add, &QPushButton::clicked, &dlg, [&] {
        Source s;
        if (current.size() >= kMostSources) return;
        if (sourceDialog(&dlg, &s, current)) current.push_back(s);
        fill();
    });
    auto showPreview = [&] {
        QVector<Source> *vec;
        QListWidget *l = active();
        const int r = selected(l, &vec);
        if (r < 0 || r >= vec->size()) {
            preview->clear();
            return;
        }
        QString text;
        for (const GenRun &run : bibliographyEntry((*vec)[r], documentCitationStyle(*doc), 1)) text += run.text;
        preview->setText(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Preview (%1): %2")).arg(documentCitationStyle(*doc), text));
    };
    QObject::connect(masterList, &QListWidget::currentRowChanged, &dlg, showPreview);
    QObject::connect(currentList, &QListWidget::currentRowChanged, &dlg, showPreview);
    fill();
    const QVector<Source> before = current;
    dlg.exec();
    setMasterSources(master);
    if (current != before) {
        setDocumentSources(*doc, current);
        UpdateOptions u;
        u.skip = [](const QString &name) { return name != QLatin1String("CITATION") && name != QLatin1String("BIBLIOGRAPHY"); };
        updateFields(*doc, u);
        return true;
    }
    return false;
}

bool insertCitationDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("insertCitationDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Insert Citation")));
    auto *v = new QVBoxLayout(&dlg);
    v->addWidget(new QLabel(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Cite which source:")), &dlg));
    auto *list = new QListWidget(&dlg);
    list->setObjectName(QStringLiteral("citeSources"));
    list->setAccessibleName(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Sources")));
    v->addWidget(list);
    auto *form = new QFormLayout;
    auto *pages = new QLineEdit(&dlg);
    pages->setObjectName(QStringLiteral("citePages"));
    form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Pages:")), pages);
    v->addLayout(form);
    auto *noAuthor = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Leave out the author")), &dlg);
    noAuthor->setObjectName(QStringLiteral("citeNoAuthor"));
    auto *noYear = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Leave out the year")), &dlg);
    noYear->setObjectName(QStringLiteral("citeNoYear"));
    auto *withTitle = new QCheckBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Show the title")), &dlg);
    withTitle->setObjectName(QStringLiteral("citeTitle"));
    for (QCheckBox *b : {noAuthor, noYear, withTitle}) v->addWidget(b);
    auto *buttons = new jp::ButtonBox(&dlg);
    auto *insert = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Insert")), QDialogButtonBox::AcceptRole);
    auto *newSource = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "New Source...")), QDialogButtonBox::ActionRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    v->addWidget(buttons);
    QVector<Source> sources = documentSources(*doc);
    const QVector<Source> master = masterSources();
    auto fill = [&] {
        list->clear();
        for (const Source &s : std::as_const(sources)) list->addItem(sourceSummary(s));
        if (list->count() > 0 && list->currentRow() < 0) list->setCurrentRow(list->count() - 1);
        insert->setEnabled(list->count() > 0);
    };
    fill();
    bool changed = false;
    QObject::connect(newSource, &QPushButton::clicked, &dlg, [&] {
        Source s;
        if (sources.size() >= kMostSources || !sourceDialog(&dlg, &s, sources)) return;
        sources.push_back(s);
        changed = true;
        QVector<Source> shared = masterSources();
        bool have = false;
        for (const Source &m : std::as_const(shared)) have = have || m.tag.compare(s.tag, Qt::CaseInsensitive) == 0;
        if (!have) {
            shared.push_back(s);
            setMasterSources(shared);
        }
        fill();
        list->setCurrentRow(list->count() - 1);
    });
    Q_UNUSED(master);
    QObject::connect(insert, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    const bool accepted = dlg.exec() == QDialog::Accepted && list->currentRow() >= 0;
    if (changed) setDocumentSources(*doc, sources);
    if (!accepted) return changed;
    CitationOptions o;
    o.pages = pages->text();
    o.suppressAuthor = noAuthor->isChecked();
    o.suppressYear = noYear->isChecked();
    o.suppressTitle = !withTitle->isChecked();
    QTextCursor c = view->cursor();
    const bool ok = insertCitation(*doc, c, sources[list->currentRow()].tag, o);
    if (ok) view->showCursor(c);
    return ok;
}

bool citationStyleDialog(QWidget *parent, WriteDoc *doc)
{
    if (!doc) return false;
    const QStringList styles = citationStyles();
    QStringList labels;
    for (const QString &s : styles) labels << citationStyleLabel(s);
    bool ok = false;
    const QString picked = QInputDialog::getItem(parent, tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Citation Style")), tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Show citations and the bibliography in the style:")), labels, std::max(0, int(styles.indexOf(documentCitationStyle(*doc)))), false, &ok);
    const QString chosen = styles.value(int(labels.indexOf(picked)));
    if (!ok || chosen.isEmpty() || chosen == documentCitationStyle(*doc)) return false;
    setDocumentCitationStyle(*doc, chosen);
    return true;
}

bool notesOptionsDialog(QWidget *parent, WriteDoc *doc, bool *endnotesChanged, NoteInsertion *insertion)
{
    if (!doc) return false;
    if (endnotesChanged) *endnotesChanged = false;
    if (!doc->noteSettingsCanBeSaved()) {
        jp::plainWarning(parent, tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Footnote and Endnote")), tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "The settings of this file can't be read, so a change to how notes are numbered could not be saved with it. Nothing was changed.")));
        return false;
    }
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("notesOptionsDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Footnote and Endnote")));
    auto *v = new QVBoxLayout(&dlg);
    struct Box {
        QComboBox *position = nullptr, *format = nullptr, *restart = nullptr;
        QSpinBox *start = nullptr, *columns = nullptr;
        int formatAt = 0, restartAt = 0, positionAt = 0, startWas = 1, columnsWas = 1;   // (what the boxes showed when the dialog opened: only what is changed from it is written back)
    };
    auto formats = [&](QComboBox *c) {
        c->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "1, 2, 3, ...")), QStringLiteral("decimal"));
        c->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "a, b, c, ...")), QStringLiteral("lowerLetter"));
        c->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "A, B, C, ...")), QStringLiteral("upperLetter"));
        c->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "i, ii, iii, ...")), QStringLiteral("lowerRoman"));
        c->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "I, II, III, ...")), QStringLiteral("upperRoman"));
        c->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "*, \u2020, \u2021, \u00A7, ...")), QStringLiteral("chicago"));
        for (const QString &format : jp::numsys::offeredFormats()) c->addItem(jp::numsys::formatLabel(format), format);
    };
    auto makeBox = [&](const QString &title, bool endnotes) {
        auto *group = new jp::Section(title, &dlg);
        group->setObjectName(endnotes ? QStringLiteral("endnoteOptions") : QStringLiteral("footnoteOptions"));
        auto *form = new QFormLayout(group);
        Box b;
        b.position = new QComboBox(group);
        b.position->setObjectName(endnotes ? QStringLiteral("endnotePosition") : QStringLiteral("footnotePosition"));
        if (endnotes) {
            b.position->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "End of section")), QStringLiteral("sectEnd"));
            b.position->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "End of document")), QStringLiteral("docEnd"));
        } else {
            b.position->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Bottom of page")), QStringLiteral("pageBottom"));
            b.position->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Below text")), QStringLiteral("beneathText"));
        }
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Location")), b.position);
        b.format = new QComboBox(group);
        b.format->setObjectName(endnotes ? QStringLiteral("endnoteFormat") : QStringLiteral("footnoteFormat"));
        formats(b.format);
        b.start = new QSpinBox(group);
        b.start->setObjectName(endnotes ? QStringLiteral("endnoteStart") : QStringLiteral("footnoteStart"));
        b.start->setRange(1, 32767);
        b.restart = new QComboBox(group);
        b.restart->setObjectName(endnotes ? QStringLiteral("endnoteRestart") : QStringLiteral("footnoteRestart"));
        b.restart->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Continuous")), QStringLiteral("continuous"));
        b.restart->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Restart each section")), QStringLiteral("eachSect"));
        if (!endnotes) b.restart->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Restart each page")), QStringLiteral("eachPage"));
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Number format")), b.format);
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Start at")), b.start);
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Numbering")), b.restart);
        if (!endnotes) {
            b.columns = new QSpinBox(group);
            b.columns->setObjectName(QStringLiteral("footnoteColumns"));
            b.columns->setRange(1, office::wml::kMaxFootnoteColumns);
            form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Columns")), b.columns);
        }
        // (the footnote and the endnote group hold the same fields: each says which group it is in)
        for (QWidget *w : {static_cast<QWidget *>(b.position), static_cast<QWidget *>(b.format), static_cast<QWidget *>(b.start), static_cast<QWidget *>(b.restart), static_cast<QWidget *>(b.columns)})
            if (w) {
                QString label;
                if (auto *l = qobject_cast<QLabel *>(form->labelForField(w))) label = jp::fieldName(l->text());
                w->setAccessibleName(jp::fieldName(title) + QStringLiteral(", ") + label);
            }
        const WriteDoc::NoteSettings now = doc->noteSettings(endnotes);
        b.format->setCurrentIndex(std::max(0, b.format->findData(now.format)));
        b.start->setValue(now.start);
        b.restart->setCurrentIndex(std::max(0, b.restart->findData(now.restart)));
        if (b.position) b.position->setCurrentIndex(std::max(0, b.position->findData(now.position.isEmpty() ? (endnotes ? QStringLiteral("docEnd") : QStringLiteral("pageBottom")) : now.position)));
        if (b.columns) b.columns->setValue(now.columns);
        b.formatAt = b.format->currentIndex();
        b.restartAt = b.restart->currentIndex();
        b.positionAt = b.position->currentIndex();
        b.startWas = b.start->value();
        b.columnsWas = b.columns ? b.columns->value() : 1;
        v->addWidget(group);
        return b;
    };
    const Box foot = makeBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Footnotes")), false), end = makeBox(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Endnotes")), true);
    QRadioButton *newEndnote = nullptr;
    QLineEdit *newMark = nullptr;
    if (insertion) {
        auto *group = new jp::Section(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "New note")), &dlg);
        group->setObjectName(QStringLiteral("newNote"));
        auto *form = new QFormLayout(group);
        auto *kinds = new QWidget(group);
        auto *kindRow = new QHBoxLayout(kinds);
        kindRow->setContentsMargins(0, 0, 0, 0);
        auto *newFootnote = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Footnote")), kinds);
        newFootnote->setObjectName(QStringLiteral("newFootnote"));
        newFootnote->setChecked(true);
        newEndnote = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Endnote")), kinds);
        newEndnote->setObjectName(QStringLiteral("newEndnote"));
        kindRow->addWidget(newFootnote);
        kindRow->addWidget(newEndnote);
        kindRow->addStretch(1);
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Insert")), kinds);
        auto *markRow = new QWidget(group);
        auto *markLayout = new QHBoxLayout(markRow);
        markLayout->setContentsMargins(0, 0, 0, 0);
        newMark = new QLineEdit(markRow);
        newMark->setObjectName(QStringLiteral("noteCustomMark"));
        newMark->setMaxLength(16);
        auto *symbol = new QPushButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Symbol…")), markRow);
        symbol->setObjectName(QStringLiteral("noteSymbol"));
        QObject::connect(symbol, &QPushButton::clicked, &dlg, [&dlg, mark = newMark] {
            symbolDialog(&dlg, [mark](QWidget *, const QString &ch, const QString &) {
                mark->setText(mark->text() + ch);
                return true;
            });
        });
        markLayout->addWidget(newMark, 1);
        markLayout->addWidget(symbol);
        form->addRow(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Custom mark")), markRow);
        form->addRow(jp::noteLabel(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Leave the custom mark empty to number the note.")), group));
        v->addWidget(group);
    }
    bool insertChosen = false;
    if (insertion) {
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Cancel, &dlg);
        auto *apply = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Apply")), QDialogButtonBox::ActionRole);
        apply->setObjectName(QStringLiteral("applyNotes"));
        auto *insert = buttons->addButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Insert")), QDialogButtonBox::AcceptRole);
        insert->setObjectName(QStringLiteral("insertNote"));
        QObject::connect(apply, &QPushButton::clicked, &dlg, &QDialog::accept);
        QObject::connect(insert, &QPushButton::clicked, &dlg, [&] {
            insertChosen = true;
            dlg.accept();
        });
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        v->addWidget(buttons);
    } else
        v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    WriteDoc::NoteSettings f = doc->noteSettings(false), e = doc->noteSettings(true);
    const WriteDoc::NoteSettings f0 = f, e0 = e;
    // (A box left as it opened writes nothing: what the file has that no choice of the box shows, or more than it can hold, stays.)
    if (foot.format->currentIndex() != foot.formatAt) f.format = foot.format->currentData().toString();
    if (foot.start->value() != foot.startWas) f.start = foot.start->value();
    if (foot.restart->currentIndex() != foot.restartAt) f.restart = foot.restart->currentData().toString();
    if (foot.columns->value() != foot.columnsWas) f.columns = foot.columns->value();
    if (foot.position->currentIndex() != foot.positionAt) f.position = foot.position->currentData().toString();
    if (end.format->currentIndex() != end.formatAt) e.format = end.format->currentData().toString();
    if (end.start->value() != end.startWas) e.start = end.start->value();
    if (end.restart->currentIndex() != end.restartAt) e.restart = end.restart->currentData().toString();
    if (end.position->currentIndex() != end.positionAt) e.position = end.position->currentData().toString();
    const bool footChanged = !(f == f0), endChanged = !(e == e0);
    if (footChanged) doc->setNoteSettings(false, f);
    if (endChanged) doc->setNoteSettings(true, e);
    if (endnotesChanged) *endnotesChanged = endChanged;
    if (insertion && insertChosen) {
        insertion->insert = true;
        insertion->endnote = newEndnote->isChecked();
        insertion->mark = newMark->text().trimmed();
    }
    return footChanged || endChanged;
}

bool convertNotesDialog(QWidget *parent, WriteDoc *doc, PageView *view)
{
    if (!doc || !view) return false;
    // The note the caret is in, if it is in one: a footnote's story, or the words of an endnote.
    int inFootnote = 0, inEndnote = 0;
    if (view->cursor().document() != doc->story()) {
        doc->footnoteIdOf(view->cursor().document(), &inFootnote);
    } else {
        doc->endnoteIdOf(view->cursor().block(), &inEndnote);
    }
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("convertNotesDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Convert Notes")));
    auto *v = new QVBoxLayout(&dlg);
    auto *toEnd = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Convert all footnotes to endnotes")), &dlg);
    toEnd->setObjectName(QStringLiteral("convertToEndnotes"));
    auto *toFoot = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Convert all endnotes to footnotes")), &dlg);
    toFoot->setObjectName(QStringLiteral("convertToFootnotes"));
    auto *swap = new QRadioButton(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Swap footnotes and endnotes")), &dlg);
    swap->setObjectName(QStringLiteral("convertSwap"));
    auto *one = new QRadioButton(inFootnote ? tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Convert this footnote to an endnote")) : (inEndnote ? tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Convert this endnote to a footnote")) : tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Convert only the note the caret is in"))), &dlg);
    one->setObjectName(QStringLiteral("convertOne"));
    one->setEnabled(inFootnote || inEndnote);
    toEnd->setChecked(!one->isEnabled());
    one->setChecked(one->isEnabled());
    for (QRadioButton *r : {toEnd, toFoot, swap, one}) v->addWidget(r);
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    QTextCursor keep = view->cursor();
    int done = 0;
    if (one->isChecked()) done = inFootnote ? convertNotes(*doc, NoteConversion::FootnotesToEndnotes, inFootnote) : convertNotes(*doc, NoteConversion::EndnotesToFootnotes, 0, inEndnote);
    else done = convertNotes(*doc, toEnd->isChecked() ? NoteConversion::FootnotesToEndnotes : (toFoot->isChecked() ? NoteConversion::EndnotesToFootnotes : NoteConversion::Swap));
    if (done) {
        // (The caret was in a note that is no more: it goes to the text's start.)
        QTextCursor c(doc->story());
        view->showCursor(keep.document() == doc->story() ? keep : c);
    }
    return done > 0;
}

bool noteSeparatorsDialog(QWidget *parent, WriteDoc *doc, bool *endnotesChanged)
{
    if (!doc) return false;
    if (endnotesChanged) *endnotesChanged = false;
    if (!doc->noteSettingsCanBeSaved()) {
        jp::plainWarning(parent, tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Note Separators")), tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "The settings of this file can't be read, so a change to the separators could not be saved with it. Nothing was changed.")));
        return false;
    }
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("noteSeparatorsDialog"));
    dlg.setWindowTitle(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Note Separators")));
    auto *v = new QVBoxLayout(&dlg);
    struct Row {
        bool endnotes = false;
        QString type;
        QComboBox *kind = nullptr;
        QLineEdit *text = nullptr;
        WriteDoc::NoteSeparator was;
    };
    QVector<Row> rows;
    bool any = false;
    for (const bool endnotes : {false, true}) {
        auto *group = new jp::Section(endnotes ? tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Endnotes")) : tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Footnotes")), &dlg);
        group->setObjectName(endnotes ? QStringLiteral("endnoteSeparators") : QStringLiteral("footnoteSeparators"));
        auto *form = new QFormLayout(group);
        const bool has = doc->hasNotesOfKind(endnotes);
        any = any || has;
        group->setEnabled(has);
        if (!has) form->addRow(new QLabel(endnotes ? tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "The document has no endnotes.")) : tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "The document has no footnotes.")), group));
        const struct {
            const char *type;
            QString label;
        } kinds[] = {{"separator", tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Separator (between the text and the notes):"))},
                     {"continuationSeparator", tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Continuation separator (above a note that goes on):"))},
                     {"continuationNotice", tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Continuation notice (below a note that goes on):"))}};
        for (const auto &k : kinds) {
            // (Endnotes run on in the text like the paragraphs around them: no page breaks one off its notice or its continuation line, so only the separator is a choice there.)
            if (endnotes && QLatin1String(k.type) != QLatin1String("separator")) continue;
            Row r;
            r.endnotes = endnotes;
            r.type = QLatin1String(k.type);
            r.was = doc->noteSeparator(endnotes, r.type);
            const QString name = QLatin1String(endnotes ? "end" : "foot") + r.type;
            r.kind = new QComboBox(group);
            r.kind->setObjectName(name + QStringLiteral("Kind"));
            if (r.type != QLatin1String("continuationNotice")) r.kind->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Line")), int(WriteDoc::NoteSeparator::Line));
            r.kind->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Text")), int(WriteDoc::NoteSeparator::Text));
            r.kind->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Nothing")), int(WriteDoc::NoteSeparator::None));
            if (r.was.kind == WriteDoc::NoteSeparator::Kept) r.kind->addItem(tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "As in the file")), int(WriteDoc::NoteSeparator::Kept));
            r.kind->setCurrentIndex(std::max(0, r.kind->findData(int(r.was.kind))));
            r.text = new QLineEdit(r.was.text, group);
            r.text->setObjectName(name + QStringLiteral("Text"));
            r.text->setEnabled(r.was.kind == WriteDoc::NoteSeparator::Text);
            auto *line = new QHBoxLayout;
            line->addWidget(r.kind);
            line->addWidget(r.text, 1);
            form->addRow(k.label, line);
            QObject::connect(r.kind, &QComboBox::currentIndexChanged, r.text, [kind = r.kind, text = r.text] { text->setEnabled(kind->currentData().toInt() == int(WriteDoc::NoteSeparator::Text)); });
            rows.push_back(r);
        }
        v->addWidget(group);
    }
    if (!any) {
        jp::plainInformation(parent, tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "Note Separators")), tr(QT_TRANSLATE_NOOP("jp::write::RefsDialogs", "The document has no footnotes or endnotes yet.")));
        return false;
    }
    v->addWidget(okCancel(&dlg));
    if (dlg.exec() != QDialog::Accepted) return false;
    bool changed = false;
    for (const Row &r : rows) {
        if (!doc->hasNotesOfKind(r.endnotes)) continue;
        WriteDoc::NoteSeparator now;
        now.kind = WriteDoc::NoteSeparator::Kind(r.kind->currentData().toInt());
        if (now.kind == WriteDoc::NoteSeparator::Text) now.text = r.text->text();
        if (now == r.was || now.kind == WriteDoc::NoteSeparator::Kept) continue;
        if (doc->setNoteSeparator(r.endnotes, r.type, now)) {
            changed = true;
            if (r.endnotes && endnotesChanged) *endnotesChanged = true;
        }
    }
    return changed;
}

} // namespace jp::write
