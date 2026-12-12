#include "app/textimportdialog.h"
#include "app/plaintext.h"

#include "sheet/csv.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace jp {

using namespace jp::office::sheet;

namespace {

enum EncodingChoice { Detect, Utf8, Utf8Mark, Utf16Le, Utf16Be, Win1252, Win1250, Win1251, Win1253, Win1254, Iso1, Iso2, Iso5, Iso7, Iso9, Iso15, MacRoman, Shift932, Gb936, Euc949, Big950 };

struct Code {
    EncodingChoice id;
    const char *label;
    CsvEncoding encoding;
    int codePage;
};

const Code kCodes[] = {
    {Utf8, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Unicode (UTF-8)"), CsvEncoding::Utf8, 65001},
    {Utf8Mark, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Unicode (UTF-8 with a mark)"), CsvEncoding::Utf8Bom, 65001},
    {Utf16Le, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Unicode (UTF-16, little end first)"), CsvEncoding::Utf16Le, 1200},
    {Utf16Be, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Unicode (UTF-16, big end first)"), CsvEncoding::Utf16Be, 1201},
    {Win1252, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Western European (1252)"), CsvEncoding::Legacy, 1252},
    {Win1250, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Central European (1250)"), CsvEncoding::Legacy, 1250},
    {Win1251, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Cyrillic (1251)"), CsvEncoding::Legacy, 1251},
    {Win1253, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Greek (1253)"), CsvEncoding::Legacy, 1253},
    {Win1254, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Turkish (1254)"), CsvEncoding::Legacy, 1254},
    {Iso1, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Western European (ISO 8859-1)"), CsvEncoding::Legacy, 28591},
    {Iso2, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Central European (ISO 8859-2)"), CsvEncoding::Legacy, 28592},
    {Iso5, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Cyrillic (ISO 8859-5)"), CsvEncoding::Legacy, 28595},
    {Iso7, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Greek (ISO 8859-7)"), CsvEncoding::Legacy, 28597},
    {Iso9, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Turkish (ISO 8859-9)"), CsvEncoding::Legacy, 28599},
    {Iso15, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Western European (ISO 8859-15)"), CsvEncoding::Legacy, 28605},
    {MacRoman, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Mac Roman"), CsvEncoding::Legacy, 10000},
    {Shift932, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Japanese (932)"), CsvEncoding::Legacy, 932},
    {Gb936, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Chinese, simplified (936)"), CsvEncoding::Legacy, 936},
    {Euc949, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Korean (949)"), CsvEncoding::Legacy, 949},
    {Big950, QT_TRANSLATE_NOOP("jp::TextImportDialog", "Chinese, traditional (950)"), CsvEncoding::Legacy, 950},
};

CsvColumn textColumn()
{
    CsvColumn k;
    k.kind = CsvColumn::Kind::Text;
    return k;
}

} // namespace

TextImportDialog::TextImportDialog(const TextImportRequest &request, QWidget *parent) : QDialog(parent), m_request(request)
{
    setObjectName(QStringLiteral("textImportDialog"));
    setWindowTitle(request.title.isEmpty() ? tr("Open a Text File") : request.title);
    resize(820, 700);   // (Nov 16: at 560 the preview showed one row)
    auto *layout = new QVBoxLayout(this);
    // (text that came from a paste has no file: it is named as pasted text)
    auto *name = plainLabel(new QLabel(request.path.isEmpty() ? tr("Pasted text (%1 bytes)").arg(QLocale().toString(request.size))
                                                              : tr("%1 (%2 bytes)").arg(QFileInfo(request.path).fileName(), QLocale().toString(request.size)), this));
    name->setObjectName(QStringLiteral("textImportName"));
    layout->addWidget(name);
    auto *form = new QFormLayout;
    m_encoding = new QComboBox(this);
    m_encoding->setObjectName(QStringLiteral("textImportEncoding"));
    m_encoding->setAccessibleName(tr("Text encoding"));
    m_encoding->addItem(tr("Detect it"), int(Detect));
    for (const Code &c : kCodes) m_encoding->addItem(QCoreApplication::translate("jp::TextImportDialog", c.label), int(c.id));
    form->addRow(tr("Text encoding"), m_encoding);
    auto *separators = new QHBoxLayout;
    separators->setSpacing(16);   // (Nov 16: the choices ran into each other, "Comma[ ]Semicolon")
    auto box = [&](const QString &label, const QString &id, bool on) {
        auto *b = new QCheckBox(label, this);
        b->setObjectName(id);
        b->setChecked(on);
        separators->addWidget(b);
        return b;
    };
    // what the file is found to use
    CsvForm found;
    csvPreview(request.head, request.path, CsvImport(), request.locale, &found);
    const QString use = request.choices.separators.isEmpty() ? QString(found.delimiter) : request.choices.separators;
    m_comma = box(tr("Comma"), QStringLiteral("sepComma"), use.contains(QLatin1Char(',')));
    m_semicolon = box(tr("Semicolon"), QStringLiteral("sepSemicolon"), use.contains(QLatin1Char(';')));
    m_tab = box(tr("Tab"), QStringLiteral("sepTab"), use.contains(QLatin1Char('\t')));
    m_space = box(tr("Space"), QStringLiteral("sepSpace"), use.contains(QLatin1Char(' ')));
    m_pipe = box(tr("Bar (|)"), QStringLiteral("sepPipe"), use.contains(QLatin1Char('|')));
    m_other = new QLineEdit(this);
    m_other->setObjectName(QStringLiteral("sepOther"));
    m_other->setAccessibleName(tr("Another separator"));
    m_other->setMaxLength(4);
    m_other->setMaximumWidth(60);
    QString others = use;
    for (const QChar c : QStringLiteral(",;\t |")) others.remove(c);
    m_other->setText(others);
    separators->addWidget(new QLabel(tr("Other"), this));
    separators->addWidget(m_other);
    separators->addStretch(1);
    form->addRow(tr("Fields are separated by"), separators);
    m_merge = new QCheckBox(tr("Count several separators in a row as one"), this);
    m_merge->setObjectName(QStringLiteral("sepMerge"));
    m_merge->setChecked(request.choices.mergeSeparators);
    form->addRow(QString(), m_merge);
    m_quote = new QComboBox(this);
    m_quote->setObjectName(QStringLiteral("textImportQuote"));
    m_quote->setAccessibleName(tr("Text quote"));
    m_quote->addItem(tr("Double quote (\")"), int('"'));
    m_quote->addItem(tr("Single quote (')"), int('\''));
    m_quote->addItem(tr("None"), 0);
    m_quote->setCurrentIndex(std::max(0, m_quote->findData(request.choices.quote.unicode())));
    form->addRow(tr("Text is in"), m_quote);
    m_fixed = new QCheckBox(tr("The columns have a fixed width"), this);
    m_fixed->setObjectName(QStringLiteral("textImportFixed"));
    m_fixed->setChecked(request.choices.fixedWidth);
    form->addRow(QString(), m_fixed);
    m_breaks = new QLineEdit(this);
    m_breaks->setObjectName(QStringLiteral("textImportBreaks"));
    m_breaks->setAccessibleName(tr("Where the columns begin"));
    m_breaks->setPlaceholderText(tr("Characters where a column begins, such as 10, 25, 40"));
    QStringList places;
    for (const int b : request.choices.breaks) places << QString::number(b + 1);
    m_breaks->setText(places.join(QStringLiteral(", ")));
    form->addRow(tr("Columns begin at"), m_breaks);
    m_ruler = new QPlainTextEdit(this);
    m_ruler->setObjectName(QStringLiteral("textImportRuler"));
    m_ruler->setAccessibleName(QCoreApplication::translate("ScreenReader", "Preview of the file"));
    m_ruler->setAccessibleDescription(tr("The first lines of the file. Click between two characters to start or end a column."));
    m_ruler->setReadOnly(true);
    m_ruler->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_ruler->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_ruler->setMaximumHeight(110);
    m_ruler->viewport()->installEventFilter(this);
    form->addRow(tr("Click to split"), m_ruler);
    m_decimal = new QComboBox(this);
    m_decimal->setObjectName(QStringLiteral("textImportDecimal"));
    m_decimal->setAccessibleName(tr("Decimal mark"));
    m_decimal->addItem(tr("My language's"), 0);
    m_decimal->addItem(tr("Point (.)"), int('.'));
    m_decimal->addItem(tr("Comma (,)"), int(','));
    m_decimal->setCurrentIndex(std::max(0, m_decimal->findData(request.choices.decimalMark.unicode())));
    m_thousands = new QComboBox(this);
    m_thousands->setObjectName(QStringLiteral("textImportThousands"));
    m_thousands->setAccessibleName(tr("Thousands mark"));
    m_thousands->addItem(tr("My language's"), 0);
    m_thousands->addItem(tr("Comma (,)"), int(','));
    m_thousands->addItem(tr("Point (.)"), int('.'));
    m_thousands->addItem(tr("Space"), int(' '));
    m_thousands->addItem(tr("Apostrophe (')"), int('\''));
    m_thousands->setCurrentIndex(std::max(0, m_thousands->findData(request.choices.thousandsMark.unicode())));
    auto *marks = new QHBoxLayout;
    marks->setSpacing(12);
    marks->addWidget(m_decimal);
    marks->addWidget(new QLabel(tr("Thousands"), this));
    marks->addWidget(m_thousands);
    m_minus = new QCheckBox(tr("A minus sign may come after the number"), this);
    m_minus->setObjectName(QStringLiteral("textImportTrailingMinus"));
    m_minus->setChecked(request.choices.trailingMinus);
    marks->addWidget(m_minus);
    marks->addStretch(1);
    form->addRow(tr("Decimal mark"), marks);
    if (!request.marks) form->setRowVisible(marks, false);
    m_formulas = new QCheckBox(tr("Read formulas"), this);
    m_formulas->setObjectName(QStringLiteral("textImportReadFormulas"));
    m_formulas->setToolTip(tr("A field that begins with an equals sign becomes a formula instead of text, and a formula can make a link that opens when you click it. A file that came from the internet opens for reading only while this is ticked."));
    m_formulas->setChecked(request.choices.readFormulas);
    form->addRow(QString(), m_formulas);
    m_start = new QSpinBox(this);
    m_start->setObjectName(QStringLiteral("textImportStart"));
    m_start->setAccessibleName(tr("First row to bring in"));
    m_start->setRange(1, 1000000);
    m_start->setValue(request.choices.firstRow + 1);
    form->addRow(tr("Begin at row"), m_start);
    if (request.guessKinds) {
        m_names = new QCheckBox(tr("The first row has column names"), this);
        m_names->setObjectName(QStringLiteral("textImportNames"));
        m_names->setToolTip(tr("The row of names is not used to guess what the columns hold."));
        form->addRow(QString(), m_names);
    }
    layout->addLayout(form);
    m_note = plainLabel(new QLabel(this));
    m_note->setObjectName(QStringLiteral("textImportNote"));
    m_note->setWordWrap(true);
    layout->addWidget(m_note);
    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("textImportPreview"));
    m_table->setAccessibleName(tr("Preview of the first rows"));
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setMinimumHeight(170);   // (several rows of the preview, whatever the form above takes)
    layout->addWidget(m_table, 1);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    m_columns = request.choices.columns;
    m_chosen = QVector<bool>(m_columns.size(), true);   // (what the caller gave is a choice)
    auto again = [this] { refresh(); };
    for (QCheckBox *b : {m_comma, m_semicolon, m_tab, m_space, m_pipe, m_merge}) connect(b, &QCheckBox::toggled, this, again);
    connect(m_other, &QLineEdit::textChanged, this, again);
    connect(m_encoding, &QComboBox::currentIndexChanged, this, again);
    connect(m_quote, &QComboBox::currentIndexChanged, this, again);
    connect(m_start, &QSpinBox::valueChanged, this, again);
    connect(m_decimal, &QComboBox::currentIndexChanged, this, again);
    connect(m_thousands, &QComboBox::currentIndexChanged, this, again);
    connect(m_minus, &QCheckBox::toggled, this, again);
    connect(m_formulas, &QCheckBox::toggled, this, again);
    connect(m_fixed, &QCheckBox::toggled, this, again);
    connect(m_breaks, &QLineEdit::textChanged, this, again);
    if (m_names) {
        // (the names are found from the first rows as the file is split now; the person may change the box)
        m_names->setChecked(guessCsvColumns(request.head, request.path, choices(), EntryLocale(request.locale), false).namesFound);
        connect(m_names, &QCheckBox::toggled, this, again);
    }
    refresh();
}

CsvImport TextImportDialog::choices() const
{
    CsvImport c = m_request.choices;
    QString sep;
    if (m_comma->isChecked()) sep += QLatin1Char(',');
    if (m_semicolon->isChecked()) sep += QLatin1Char(';');
    if (m_tab->isChecked()) sep += QLatin1Char('\t');
    if (m_space->isChecked()) sep += QLatin1Char(' ');
    if (m_pipe->isChecked()) sep += QLatin1Char('|');
    for (const QChar ch : m_other->text())
        if (!sep.contains(ch) && !ch.isSpace()) sep += ch;
    // (no separator at all: the whole of a line is one field)
    c.separators = sep.isEmpty() ? QString(QChar(0x1F)) : sep;
    c.mergeSeparators = m_merge->isChecked();
    c.quote = QChar(ushort(m_quote->currentData().toInt()));
    c.firstRow = m_start->value() - 1;
    const int enc = m_encoding->currentData().toInt();
    c.encodingSet = enc != Detect;
    for (const Code &code : kCodes)
        if (int(code.id) == enc) {
            c.encoding = code.encoding;
            c.codePage = code.codePage;
        }
    c.columns = m_columns;
    if (m_request.guessKinds) c.rest = textColumn();   // (the columns past the ones shown are not looked at: text, so that nothing in them is damaged)
    if (m_request.marks) {
        c.decimalMark = QChar(ushort(m_decimal->currentData().toInt()));
        c.thousandsMark = QChar(ushort(m_thousands->currentData().toInt()));
        c.trailingMinus = m_minus->isChecked();
    } else {
        c.decimalMark = c.thousandsMark = QChar();
        c.trailingMinus = false;
    }
    c.readFormulas = m_formulas->isChecked();
    c.fixedWidth = m_fixed->isChecked();
    c.breaks.clear();
    if (c.fixedWidth) {
        for (const QString &part : m_breaks->text().split(QRegularExpression(QStringLiteral("[^0-9]+")), Qt::SkipEmptyParts)) {
            bool ok = false;
            const int place = part.toInt(&ok);
            if (ok && place > 1 && place < 100000 && !c.breaks.contains(place - 1) && c.breaks.size() < kMaxCsvBreaks) c.breaks.append(place - 1);
        }
        std::sort(c.breaks.begin(), c.breaks.end());
    }
    return c;
}

// The first lines of the file as they are (whole lines, with a bar where a column begins), for choosing where the columns begin.
void TextImportDialog::fillRuler()
{
    const bool fixed = m_fixed->isChecked();
    m_breaks->setEnabled(fixed);
    m_ruler->setEnabled(fixed);
    if (!fixed) {
        m_ruler->clear();
        return;
    }
    CsvImport raw = choices();
    raw.fixedWidth = false;
    raw.separators = QString(QChar(0x1F));
    raw.quote = QChar();
    raw.mergeSeparators = false;
    raw.columns.clear();
    raw.firstRow = m_start->value() - 1;
    const QVector<QStringList> lines = csvPreview(m_request.head, m_request.path, raw, m_request.locale);
    const QVector<int> breaks = choices().breaks;
    QStringList shown;
    for (int r = 0; r < lines.size() && r < 25; ++r) {
        QString line = lines[r].isEmpty() ? QString() : lines[r].first();
        line.replace(QLatin1Char('\t'), QLatin1Char(' '));
        for (int i = int(breaks.size()) - 1; i >= 0; --i)
            if (breaks[i] <= line.size()) line.insert(breaks[i], QChar(0x2502));
        shown << line;
    }
    m_ruler->setPlainText(shown.join(QLatin1Char('\n')));
}

// A click between two characters of the first lines starts a column there, or takes the start away.
void TextImportDialog::toggleBreak(int column)
{
    if (column < 1) return;
    QVector<int> breaks = choices().breaks;
    if (breaks.contains(column)) breaks.removeAll(column);
    else if (breaks.size() < kMaxCsvBreaks) breaks.append(column);
    std::sort(breaks.begin(), breaks.end());
    QStringList places;
    for (const int b : breaks) places << QString::number(b + 1);
    m_breaks->setText(places.join(QStringLiteral(", ")));
}

bool TextImportDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_ruler->viewport() && event->type() == QEvent::MouseButtonPress && m_fixed->isChecked()) {
        const QPoint at = static_cast<QMouseEvent *>(event)->position().toPoint();
        const QTextCursor cursor = m_ruler->cursorForPosition(at);
        const QString line = cursor.block().text();
        const int shownColumn = cursor.positionInBlock();
        // (the bars are not characters of the file: the place in the file is what is left when they are not counted)
        int bars = 0;
        for (int i = 0; i < shownColumn && i < line.size(); ++i)
            if (line[i] == QChar(0x2502)) ++bars;
        toggleBreak(shownColumn - bars);
        return true;
    }
    return QDialog::eventFilter(watched, event);
}

int TextImportDialog::previewRows() const { return std::max(0, m_table->rowCount() - 1); }
int TextImportDialog::previewColumns() const { return m_table->columnCount(); }

void TextImportDialog::refresh()
{
    if (m_filling) return;
    m_filling = true;
    if (m_request.guessKinds) guessKinds(choices());
    const CsvImport c = choices();
    for (QWidget *w : std::initializer_list<QWidget *>{m_comma, m_semicolon, m_tab, m_space, m_pipe, m_merge, m_other, m_quote}) w->setEnabled(!c.fixedWidth);
    fillRuler();
    int columns = 0;
    const QVector<QStringList> rows = csvPreview(m_request.head, m_request.path, c, m_request.locale, nullptr, &columns);
    m_table->clear();
    m_table->setRowCount(int(rows.size()) + 1);
    m_table->setColumnCount(columns);
    m_kinds.clear();
    m_table->setVerticalHeaderItem(0, new QTableWidgetItem(tr("Read as")));
    for (int r = 0; r < rows.size(); ++r) m_table->setVerticalHeaderItem(r + 1, new QTableWidgetItem(QString::number(c.firstRow + r + 1)));
    QStringList heads;
    for (int col = 0; col < columns; ++col) heads << columnName(quint32(col));
    m_table->setHorizontalHeaderLabels(heads);
    for (int r = 0; r < rows.size(); ++r)
        for (int col = 0; col < rows[r].size(); ++col) {
            auto *item = new QTableWidgetItem(rows[r][col]);
            if (col < c.columns.size() && c.columns[col].kind == CsvColumn::Kind::Skip) item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
            m_table->setItem(r + 1, col, item);
        }
    fillKinds();
    m_table->resizeColumnsToContents();
    for (int col = 0; col < columns; ++col) m_table->setColumnWidth(col, std::min(m_table->columnWidth(col), 220));
    const bool bounded = m_request.size > kCsvPreviewBytes || rows.size() >= kCsvPreviewRows;
    QStringList notes;
    if (bounded) notes << tr("The preview shows the first %1 rows of the file. The whole file is opened.").arg(rows.size());
    if (m_request.guessKinds) {
        notes << tr("What each column holds is guessed from its first %1 rows. Change any column above before you open the file.").arg(kCsvGuessRows);
        if (!m_unclearDates.isEmpty()) notes << tr("Columns that could be dates, but not for certain, are not read as dates until you choose an order: %1.").arg(m_unclearDates.join(QStringLiteral(", ")));
        if (m_columnsCut) notes << tr("The columns after the first %1 are brought in as text.").arg(kCsvPreviewColumns);
    }
    m_note->setText(notes.join(QLatin1Char('\n')));
    m_filling = false;
}

// Proposes the kind of each column the person has not set, from the first rows as the choices now split them. A column the person set keeps its kind, whatever the separators, marks, or first
// row are changed to afterward (the preview's note says the rest is guessed). Columns past the end of the file's width that were only guessed go.
void TextImportDialog::guessKinds(const CsvImport &now)
{
    const CsvGuess g = guessCsvColumns(m_request.head, m_request.path, now, EntryLocale(m_request.locale), m_names && m_names->isChecked());
    m_columnsCut = g.columnsCut;
    while (m_columns.size() < g.columns.size()) m_columns.append(CsvColumn());
    m_chosen.resize(m_columns.size());
    m_unclearDates.clear();
    for (int col = 0; col < g.columns.size(); ++col) {
        if (m_chosen[col]) continue;
        m_columns[col] = g.columns[col];
        if (g.dateOrderUnclear.value(col)) m_unclearDates << columnName(quint32(col));
    }
    while (m_columns.size() > g.columns.size() && !m_chosen.last()) {
        m_columns.removeLast();
        m_chosen.removeLast();
    }
}

// The box above each column that says how it is read.
void TextImportDialog::fillKinds()
{
    const int columns = m_table->columnCount();
    while (m_columns.size() < columns) m_columns.append(CsvColumn());
    m_chosen.resize(m_columns.size());
    for (int col = 0; col < columns; ++col) {
        auto *box = new QComboBox;
        box->setObjectName(QStringLiteral("columnKind%1").arg(col));
        box->setAccessibleName(tr("How column %1 is read").arg(columnName(quint32(col))));
        box->addItem(tr("As typed"), 0);
        box->addItem(tr("Text"), 1);
        box->addItem(tr("Date: month, day, year"), 2);
        box->addItem(tr("Date: day, month, year"), 3);
        box->addItem(tr("Date: year, month, day"), 4);
        box->addItem(tr("Leave out"), 5);
        const CsvColumn &k = m_columns[col];
        int index = 0;
        switch (k.kind) {
        case CsvColumn::Kind::General: index = 0; break;
        case CsvColumn::Kind::Text: index = 1; break;
        case CsvColumn::Kind::Date: index = k.dateOrder == QLatin1String("DMY") ? 3 : k.dateOrder == QLatin1String("YMD") ? 4 : 2; break;
        case CsvColumn::Kind::Skip: index = 5; break;
        }
        box->setCurrentIndex(index);
        connect(box, &QComboBox::currentIndexChanged, this, [this, col](int i) {
            if (m_filling) return;
            CsvColumn k;
            switch (i) {
            case 1: k.kind = CsvColumn::Kind::Text; break;
            case 2: k.kind = CsvColumn::Kind::Date; k.dateOrder = QStringLiteral("MDY"); break;
            case 3: k.kind = CsvColumn::Kind::Date; k.dateOrder = QStringLiteral("DMY"); break;
            case 4: k.kind = CsvColumn::Kind::Date; k.dateOrder = QStringLiteral("YMD"); break;
            case 5: k.kind = CsvColumn::Kind::Skip; break;
            default: break;
            }
            m_columns[col] = k;
            m_chosen[col] = true;   // (the person's: no later guess replaces it)
            QMetaObject::invokeMethod(this, [this] { refresh(); }, Qt::QueuedConnection);   // (the boxes are made again: not while one is telling us)
        });
        m_table->setCellWidget(0, col, box);
        m_kinds.push_back(box);
    }
    m_table->setRowHeight(0, 28);
}

} // namespace jp
