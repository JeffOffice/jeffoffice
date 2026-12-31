// The window of a mail merge's recipients that every app with a mail merge shares: the table of the list (a row each, checked to be included), a filter, new and deleted entries, columns,
// finding repeats, and checking the addresses.

#include "app/mergedialogs.h"

#include "app/editor.h"
#include "app/filedialogs.h"
#include "app/uistyle.h"
#include "text/mergeformat.h"
#include "text/textprops.h"
#include "app/plaintext.h"
#include "core/mergeextras.h"
#include "core/mergesource.h"

#include <QBrush>
#include <algorithm>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSet>
#include <QTableWidget>
#include <QVBoxLayout>

namespace jp {

namespace {

struct Dlg {
    QDialog d;
    QVBoxLayout *v;
    QDialogButtonBox *bb;
    explicit Dlg(QWidget *p, const QString &title, QDialogButtonBox::StandardButtons buttons = QDialogButtonBox::Ok | QDialogButtonBox::Cancel) : d(p)
    {
        d.setWindowTitle(title);
        v = new QVBoxLayout(&d);
        bb = new jp::ButtonBox(buttons, &d);
        QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    }
    bool exec()
    {
        v->addWidget(bb);
        return d.exec() == QDialog::Accepted;
    }
};

} // namespace

// ---------------- Mail merge recipients ----------------
namespace {
constexpr int kPlaceRole = Qt::UserRole + 1;
}

bool editRecipientList(QWidget *p, MergeSource &m, bool typeNew)
{
    if (typeNew && m.isEmpty()) {
        m.fields = {"Title", "First Name", "Last Name", "Company Name", "Address Line 1", "Address Line 2", "City", "State", "ZIP Code", "Country or Region", "Home Phone", "Work Phone", "Email Address"};
        m.rows << QStringList(m.fields.size());
        m.include << true;
    }
    if (m.isEmpty()) {
        jp::plainInformation(p, QCoreApplication::translate("Dialogs", "Mail Merge Recipients"), QCoreApplication::translate("Dialogs", "Select a recipient list first (Mailings > Select Recipients)."));
        return false;
    }
    Dlg dlg(p, typeNew ? QCoreApplication::translate("Dialogs", "New Address List") : QCoreApplication::translate("Dialogs", "Mail Merge Recipients"));
    dlg.d.setObjectName(QStringLiteral("mergeRecipientsDialog"));
    dlg.d.resize(900, 520);
    auto *search = new QLineEdit(&dlg.d);
    search->setPlaceholderText(QCoreApplication::translate("Dialogs", "Filter recipients"));
    search->setAccessibleName(search->placeholderText());
    dlg.v->addWidget(search);
    // Which column tells one recipient from another, for remembering who is left out when the list is read again (none: by place in the list).
    auto *keyRow = new QHBoxLayout();
    auto *keyLabel = new QLabel(QCoreApplication::translate("Dialogs", "Tell recipients apart by"), &dlg.d);
    auto *keyBox = new QComboBox(&dlg.d);
    keyBox->setObjectName(QStringLiteral("mergeKeyColumn"));
    keyBox->addItem(QCoreApplication::translate("Dialogs", "Place in the list"));
    keyBox->addItems(m.fields);
    keyBox->setCurrentIndex(m.keyColumn.isEmpty() ? 0 : std::max(0, int(m.fields.indexOf(m.keyColumn)) + 1));
    auto *keyNote = new QLabel(&dlg.d);
    keyNote->setObjectName(QStringLiteral("mergeKeyNote"));
    keyNote->setTextFormat(Qt::PlainText);
    keyRow->addWidget(keyLabel);
    keyRow->addWidget(keyBox);
    keyRow->addWidget(keyNote, 1);
    dlg.v->addLayout(keyRow);
    auto *table = new QTableWidget(m.rows.size(), m.fields.size() + 1, &dlg.d);
    QStringList headers{QString()};
    headers << m.fields;
    table->setHorizontalHeaderLabels(headers);
    for (int r = 0; r < m.rows.size(); ++r) {
        auto *check = new QTableWidgetItem();
        check->setCheckState(m.include.value(r, true) ? Qt::Checked : Qt::Unchecked);
        // (where the row was in the list as read: it goes with the row when the box is sorted, and is what a place is)
        check->setData(kPlaceRole, m.place.size() == m.rows.size() ? m.place[r] : r);
        table->setItem(r, 0, check);
        for (int c = 0; c < m.fields.size(); ++c) table->setItem(r, c + 1, new QTableWidgetItem(m.rows[r].value(c)));
    }
    table->setSortingEnabled(true);
    table->setAccessibleName(QCoreApplication::translate("Dialogs", "Mail Merge Recipients"));
    dlg.v->addWidget(table, 1);
    auto checkKey = [=] {
        const int c = keyBox->currentIndex();
        QSet<QString> seen;
        bool repeats = false;
        for (int r = 0; r < table->rowCount() && !repeats && c > 0; ++r)
            if (table->item(r, c)) {
                const QString v = table->item(r, c)->text().trimmed().toLower();
                repeats = seen.contains(v);
                seen.insert(v);
            }
        keyNote->setText(repeats ? QCoreApplication::translate("Dialogs", "Some recipients have the same value in this column, so they can't be told apart later.") : QString());
    };
    QObject::connect(keyBox, &QComboBox::currentIndexChanged, &dlg.d, [=](int) { checkKey(); });
    checkKey();
    auto *row = new QHBoxLayout();
    auto *add = new QPushButton(QCoreApplication::translate("Dialogs", "New Entry"), &dlg.d);
    auto *del = new QPushButton(QCoreApplication::translate("Dialogs", "Delete Entry"), &dlg.d);
    auto *addField = new QPushButton(QCoreApplication::translate("Dialogs", "Customize Columns…"), &dlg.d);
    auto *dups = new QPushButton(QCoreApplication::translate("Dialogs", "Find Duplicates"), &dlg.d);
    auto *validate = new QPushButton(QCoreApplication::translate("Dialogs", "Validate Addresses"), &dlg.d);
    row->addWidget(add);
    row->addWidget(del);
    row->addWidget(addField);
    row->addWidget(dups);
    row->addWidget(validate);
    row->addStretch(1);
    dlg.v->addLayout(row);
    QObject::connect(search, &QLineEdit::textChanged, &dlg.d, [=](const QString &q) {
        for (int r = 0; r < table->rowCount(); ++r) {
            bool match = q.isEmpty();
            for (int c = 1; c < table->columnCount() && !match; ++c)
                if (table->item(r, c) && table->item(r, c)->text().contains(q, Qt::CaseInsensitive)) match = true;
            table->setRowHidden(r, !match);
        }
    });
    QObject::connect(add, &QPushButton::clicked, &dlg.d, [=] {
        table->setSortingEnabled(false);
        const int r = table->rowCount();
        table->insertRow(r);
        auto *check = new QTableWidgetItem();
        check->setCheckState(Qt::Checked);
        check->setData(kPlaceRole, -1);   // (a new entry was never in the list as read)
        table->setItem(r, 0, check);
        for (int c = 1; c < table->columnCount(); ++c) table->setItem(r, c, new QTableWidgetItem());
        table->setCurrentCell(r, 1);
        table->editItem(table->item(r, 1));
        table->setSortingEnabled(true);
    });
    QObject::connect(del, &QPushButton::clicked, &dlg.d, [=] { if (table->currentRow() >= 0) table->removeRow(table->currentRow()); });
    QObject::connect(addField, &QPushButton::clicked, &dlg.d, [=] {
        bool ok = false;
        const QString n = QInputDialog::getText(table, QCoreApplication::translate("Dialogs", "Add Field"), QCoreApplication::translate("Dialogs", "Field name:"), QLineEdit::Normal, QString(), &ok);
        if (!ok || n.trimmed().isEmpty()) return;
        const int c = table->columnCount();
        table->insertColumn(c);
        table->setHorizontalHeaderItem(c, new QTableWidgetItem(n.trimmed()));
    });
    QObject::connect(dups, &QPushButton::clicked, &dlg.d, [=] {
        QHash<QString, int> seen;
        int n = 0;
        for (int r = 0; r < table->rowCount(); ++r) {
            QString key;
            for (int c = 1; c < table->columnCount(); ++c) key += (table->item(r, c) ? table->item(r, c)->text().trimmed().toLower() : QString()) + '|';
            if (seen.contains(key)) { table->item(r, 0)->setCheckState(Qt::Unchecked); ++n; }
            else seen.insert(key, r);
        }
        jp::plainInformation(table, QCoreApplication::translate("Dialogs", "Find Duplicates"), QCoreApplication::translate("Dialogs", "Unchecked %1 duplicate entries.").arg(n));
    });
    QObject::connect(validate, &QPushButton::clicked, &dlg.d, [=] {
        int bad = 0;
        int zipCol = -1, addrCol = -1;
        for (int c = 1; c < table->columnCount(); ++c) {
            const QString h = table->horizontalHeaderItem(c)->text().toLower();
            if (h.contains("zip") || h.contains("postal")) zipCol = c;
            if (h.contains("address") && addrCol < 0) addrCol = c;
        }
        for (int r = 0; r < table->rowCount(); ++r) {
            const QString zip = zipCol > 0 && table->item(r, zipCol) ? table->item(r, zipCol)->text().trimmed() : QString();
            const QString addr = addrCol > 0 && table->item(r, addrCol) ? table->item(r, addrCol)->text().trimmed() : QString();
            const bool ok = !addr.isEmpty() && (zip.isEmpty() || QRegularExpression("^\\d{5}(-\\d{4})?$").match(zip).hasMatch() || zip.size() >= 3);
            for (int c = 1; c < table->columnCount(); ++c)
                if (table->item(r, c)) table->item(r, c)->setBackground(ok ? QBrush() : QBrush(QColor(255, 220, 200)));
            bad += !ok;
        }
        jp::plainInformation(table, QCoreApplication::translate("Dialogs", "Validate Addresses"), bad ? QCoreApplication::translate("Dialogs", "%1 entries have a missing address or a ZIP code that doesn't look right (highlighted).").arg(bad)
                                                                                  : QCoreApplication::translate("Dialogs", "All entries have an address and a well-formed ZIP code."));
    });
    if (!dlg.exec()) return false;
    MergeSource out;
    out.path = m.path;
    out.pick = m.pick;
    out.pictureField = m.pictureField;
    out.keyColumn = keyBox->currentIndex() > 0 ? keyBox->currentText() : QString();
    for (int c = 1; c < table->columnCount(); ++c) out.fields << table->horizontalHeaderItem(c)->text();
    for (int r = 0; r < table->rowCount(); ++r) {
        QStringList rowv;
        bool any = false;
        for (int c = 1; c < table->columnCount(); ++c) {
            const QString v = table->item(r, c) ? table->item(r, c)->text() : QString();
            any |= !v.isEmpty();
            rowv << v;
        }
        if (!any) continue;
        out.rows << rowv;
        out.include << (table->item(r, 0) && table->item(r, 0)->checkState() == Qt::Checked);
        out.place << (table->item(r, 0) ? table->item(r, 0)->data(kPlaceRole).toInt() : -1);
    }
    // (rows still in the order they were read in need no places)
    bool inOrder = true;
    for (int r = 0; r < out.place.size() && inOrder; ++r) inOrder = out.place[r] == r;
    if (inOrder) out.place.clear();
    if (typeNew) {
        const QString path = askSavePath(p, QCoreApplication::translate("Dialogs", "Save Address List"), QStringLiteral("Recipients.csv"), QCoreApplication::translate("Dialogs", "CSV (*.csv)"));
        if (!path.isEmpty()) { saveMergeCsv(out, path); out.path = path; }
    }
    m = out;
    return true;
}

bool mergeFieldFormatDialog(QWidget *p, Editor *ed)
{
    if (!ed->mergeFieldAtCaret()) return false;
    enum Kind { AsIs, Number, Currency, Percent, Date, Time };
    static const char *const dateStyles[] = {"short", "long", "iso", "monthday", "monthyear"};
    static const char *const timeStyles[] = {"short", "12", "24"};
    QDialog d(p);
    d.setObjectName(QStringLiteral("mergeFormatDialog"));
    d.setWindowTitle(QCoreApplication::translate("MergeDialogs", "Format Merge Field"));
    auto *v = new QVBoxLayout(&d);
    auto *form = new QFormLayout();
    auto *kind = new QComboBox(&d);
    kind->setObjectName(QStringLiteral("mergeFormatKind"));
    kind->addItems({QCoreApplication::translate("MergeDialogs", "As it is in the list"), QCoreApplication::translate("MergeDialogs", "Number"), QCoreApplication::translate("MergeDialogs", "Currency"),
                    QCoreApplication::translate("MergeDialogs", "Percent"), QCoreApplication::translate("MergeDialogs", "Date"), QCoreApplication::translate("MergeDialogs", "Time")});
    auto *places = new QSpinBox(&d);
    places->setObjectName(QStringLiteral("mergeFormatPlaces"));
    places->setRange(0, 4);
    places->setValue(2);
    auto *style = new QComboBox(&d);
    style->setObjectName(QStringLiteral("mergeFormatStyle"));
    auto *sample = new QLabel(&d);
    sample->setObjectName(QStringLiteral("mergeFormatSample"));
    sample->setTextFormat(Qt::PlainText);
    form->addRow(QCoreApplication::translate("MergeDialogs", "Show the value as"), kind);
    form->addRow(QCoreApplication::translate("MergeDialogs", "Decimal places"), places);
    form->addRow(QCoreApplication::translate("MergeDialogs", "Style"), style);
    form->addRow(QCoreApplication::translate("MergeDialogs", "Sample"), sample);
    v->addLayout(form);
    auto format = [&] {
        switch (kind->currentIndex()) {
        case Number: return QStringLiteral("number:%1").arg(places->value());
        case Currency: return places->value() == 2 ? QStringLiteral("currency") : QStringLiteral("currency:%1").arg(places->value());
        case Percent: return QStringLiteral("percent:%1").arg(places->value());
        case Date: return QStringLiteral("date:") + QLatin1String(dateStyles[std::clamp(style->currentIndex(), 0, 4)]);
        case Time: return QStringLiteral("time:") + QLatin1String(timeStyles[std::clamp(style->currentIndex(), 0, 2)]);
        default: return QString();
        }
    };
    auto fillStyles = [&] {
        const QSignalBlocker block(style);
        style->clear();
        if (kind->currentIndex() == Date)
            style->addItems({QCoreApplication::translate("MergeDialogs", "Short"), QCoreApplication::translate("MergeDialogs", "Long"), QCoreApplication::translate("MergeDialogs", "Year, month, day"),
                             QCoreApplication::translate("MergeDialogs", "Month and day"), QCoreApplication::translate("MergeDialogs", "Month and year")});
        else if (kind->currentIndex() == Time)
            style->addItems({QCoreApplication::translate("MergeDialogs", "Short"), QCoreApplication::translate("MergeDialogs", "12-hour"), QCoreApplication::translate("MergeDialogs", "24-hour")});
    };
    const QString language = ed->currentCharFormat().stringProperty(tp::Language);   // (the sample reads and shows by the language of the text at the field)
    auto refresh = [&] {
        const int k = kind->currentIndex();
        places->setEnabled(k == Number || k == Currency || k == Percent);
        style->setEnabled(k == Date || k == Time);
        const QString value = k == Date ? QStringLiteral("2026-11-20") : k == Time ? QStringLiteral("15:45") : QStringLiteral("1234.5");
        sample->setText(k == AsIs ? QCoreApplication::translate("MergeDialogs", "The value is shown as the list holds it.") : formatMergeValue(value, format(), language));
    };
    QObject::connect(kind, &QComboBox::currentIndexChanged, &d, [=](int) { fillStyles(); refresh(); });
    QObject::connect(places, &QSpinBox::valueChanged, &d, [=](int) { refresh(); });
    QObject::connect(style, &QComboBox::currentIndexChanged, &d, [=](int) { refresh(); });
    // The format the field has now.
    bool mixed = false;
    const QString now = ed->mergeFieldFormat(&mixed);
    if (!mixed && isMergeFormat(now)) {
        const QString what = now.section(QLatin1Char(':'), 0, 0), detail = now.section(QLatin1Char(':'), 1);
        const int k = what == QLatin1String("number") ? Number : what == QLatin1String("currency") ? Currency : what == QLatin1String("percent") ? Percent : what == QLatin1String("date") ? Date : Time;
        kind->setCurrentIndex(k);
        fillStyles();
        if (k == Date || k == Time) {
            for (int i = 0; i < (k == Date ? 5 : 3); ++i)
                if (detail == QLatin1String(k == Date ? dateStyles[i] : timeStyles[i])) style->setCurrentIndex(i);
        } else places->setValue(detail.isEmpty() ? 2 : detail.toInt());
    }
    refresh();
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    v->addWidget(bb);
    if (d.exec() != QDialog::Accepted) return false;
    return ed->setMergeFieldFormat(format());
}

// ---------------- What to read of a workbook ----------------
// The place of a name in a list by the whole name, with the case rule the reader uses (-1: not there).
static int indexOfName(const QStringList &list, const QString &name)
{
    const QString key = name.toCaseFolded();
    for (int i = 0; i < list.size(); ++i)
        if (list[i].toCaseFolded() == key) return i;
    return -1;
}

bool chooseWorkbookSource(QWidget *p, const QString &path, SheetPick *pick)
{
    WorkbookParts parts;
    QString why;
    if (!listWorkbookParts(path, &parts, &why)) {
        // (a workbook the reader still has a way to read, whole, goes on with the default: there is nothing to choose in it; any other is refused with the reader's own words)
        QVector<QStringList> rows;
        if (pick->sheet.isEmpty() && pick->range.isEmpty() && pick->name.isEmpty() && readSpreadsheetRows(path, &rows, &why)) return true;
        jp::plainWarning(p, QCoreApplication::translate("MergeDialogs", "Select What to Read"), why);
        return false;
    }
    QDialog d(p);
    d.setObjectName(QStringLiteral("workbookSourceDialog"));
    d.setWindowTitle(QCoreApplication::translate("MergeDialogs", "Select What to Read"));
    auto *v = new QVBoxLayout(&d);
    v->addWidget(new QLabel(QCoreApplication::translate("MergeDialogs", "Choose the part of the workbook the list is read from."), &d));
    auto *form = new QFormLayout();
    auto *sheet = new QComboBox(&d);
    sheet->setObjectName(QStringLiteral("workbookSheet"));
    sheet->addItems(parts.sheets);
    form->addRow(QCoreApplication::translate("MergeDialogs", "Sheet:"), sheet);
    v->addLayout(form);
    auto *whole = new QRadioButton(QCoreApplication::translate("MergeDialogs", "The whole sheet"), &d);
    whole->setObjectName(QStringLiteral("workbookWhole"));
    auto *cells = new QRadioButton(QCoreApplication::translate("MergeDialogs", "A range of cells on the sheet:"), &d);
    cells->setObjectName(QStringLiteral("workbookCells"));
    auto *range = new QLineEdit(&d);
    range->setObjectName(QStringLiteral("workbookRange"));
    range->setPlaceholderText(QCoreApplication::translate("MergeDialogs", "A1:F200"));
    range->setAccessibleName(QCoreApplication::translate("MergeDialogs", "Range of cells"));
    auto *named = new QRadioButton(QCoreApplication::translate("MergeDialogs", "A named range:"), &d);
    named->setObjectName(QStringLiteral("workbookNamed"));
    auto *names = new QComboBox(&d);
    names->setObjectName(QStringLiteral("workbookNames"));
    names->addItems(parts.names);
    auto *table = new QRadioButton(QCoreApplication::translate("MergeDialogs", "A table:"), &d);
    table->setObjectName(QStringLiteral("workbookTable"));
    auto *tables = new QComboBox(&d);
    tables->setObjectName(QStringLiteral("workbookTables"));
    tables->addItems(parts.tables);
    named->setEnabled(!parts.names.isEmpty());
    names->setEnabled(false);
    table->setEnabled(!parts.tables.isEmpty());
    tables->setEnabled(false);
    range->setEnabled(false);
    auto *headers = new QCheckBox(QCoreApplication::translate("MergeDialogs", "First row has column headers"), &d);
    headers->setObjectName(QStringLiteral("workbookHeaders"));
    headers->setChecked(pick->firstRowHeaders);
    auto *group = new QButtonGroup(&d);
    for (QRadioButton *b : {whole, cells, named, table}) group->addButton(b);
    auto *rangeRow = new QHBoxLayout();
    rangeRow->addWidget(cells);
    rangeRow->addWidget(range, 1);
    auto *nameRow = new QHBoxLayout();
    nameRow->addWidget(named);
    nameRow->addWidget(names, 1);
    auto *tableRow = new QHBoxLayout();
    tableRow->addWidget(table);
    tableRow->addWidget(tables, 1);
    v->addWidget(whole);
    v->addLayout(rangeRow);
    v->addLayout(nameRow);
    v->addLayout(tableRow);
    v->addWidget(headers);
    auto sync = [=] {
        sheet->setEnabled(whole->isChecked() || cells->isChecked());
        range->setEnabled(cells->isChecked());
        names->setEnabled(named->isChecked());
        tables->setEnabled(table->isChecked());
    };
    for (QRadioButton *b : {whole, cells, named, table}) QObject::connect(b, &QRadioButton::toggled, &d, [=](bool) { sync(); });
    // What the box starts with: the stored name or sheet, found by the whole name (the way the reader finds it), never by a part of one.
    auto *lost = new QLabel(&d);
    lost->setObjectName(QStringLiteral("workbookNotFound"));
    lost->setWordWrap(true);
    lost->hide();
    v->insertWidget(1, lost);
    auto sayLost = [&] {
        lost->setText(QCoreApplication::translate("MergeDialogs", "%1 was chosen before, and is not in this workbook. Choose what to read again.").arg(pick->label()));
        lost->show();
    };
    whole->setChecked(true);
    if (!pick->name.isEmpty()) {
        const int t = pick->sheet.isEmpty() ? indexOfName(parts.tables, pick->name) : -1;
        // (a name of one sheet is found with its sheet; one kept with no sheet is the whole workbook's, else the first of that name)
        auto same = [](const QString &x, const QString &y) { return x.toCaseFolded() == y.toCaseFolded(); };
        int n = -1;
        for (int i = 0; i < parts.nameBare.size() && n < 0; ++i)
            if (same(parts.nameBare[i], pick->name) && same(parts.nameSheets[i], pick->sheet)) n = i;
        for (int i = 0; i < parts.nameBare.size() && n < 0 && pick->sheet.isEmpty(); ++i)
            if (same(parts.nameBare[i], pick->name)) n = i;
        if (t >= 0) { table->setChecked(true); tables->setCurrentIndex(t); }
        else if (n >= 0) { named->setChecked(true); names->setCurrentIndex(n); }
        else sayLost();
    } else {
        if (!pick->sheet.isEmpty()) {
            const int s = indexOfName(parts.sheets, pick->sheet);
            if (s >= 0) sheet->setCurrentIndex(s);
            else sayLost();
        }
        if (!pick->range.isEmpty()) {
            cells->setChecked(true);
            range->setText(pick->range);
        }
    }
    sync();
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
        if (cells->isChecked() && normalizedRangeText(range->text()).isEmpty()) {
            jp::plainWarning(&d, d.windowTitle(), QCoreApplication::translate("MergeDialogs", "Type a range like A1:F200."));
            range->setFocus();
            return;
        }
        d.accept();
    });
    v->addWidget(bb);
    if (d.exec() != QDialog::Accepted) return false;
    if (cells->isChecked() && normalizedRangeText(range->text()).isEmpty()) return false;
    SheetPick chosen;
    chosen.firstRowHeaders = headers->isChecked();
    // (the first sheet whole is the default: it is not named, so a list kept that way reads the first sheet whatever it is called later)
    if (named->isChecked()) {
        chosen.name = parts.nameBare.value(names->currentIndex());
        chosen.sheet = parts.nameSheets.value(names->currentIndex());
    }
    else if (table->isChecked()) chosen.name = tables->currentText();
    else {
        if (sheet->currentIndex() > 0 || cells->isChecked()) chosen.sheet = sheet->currentText();
        if (cells->isChecked()) chosen.range = normalizedRangeText(range->text());
    }
    *pick = chosen;
    return true;
}

} // namespace jp
