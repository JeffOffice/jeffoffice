#include "app/printpage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QGuiApplication>
#include <QPrintDialog>
#include <QPrinter>
#include <QPrinterInfo>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include "app/filedialogs.h"
#include "app/help.h"
#include "app/plaintext.h"
#include "app/printerpapers.h"
#include "app/settings.h"
#include "app/uistyle.h"
#include "app/icons.h"
#include <QSpinBox>
#include <algorithm>
#include <cmath>

namespace jp {

namespace {
constexpr int kIsFileRole = Qt::UserRole + 1;   // set on the entry that makes a PDF file
std::function<void(const QString &, const QString &)> g_noticeStandIn;
std::function<QStringList()> g_printersStandIn;
std::function<bool()> g_propertiesStandIn;
}

bool tooManyToSend(qint64 sheets, qint64 copies) { return sheets * std::max<qint64>(1, copies) > kMaxSentSheets; }

void setPrintNoticeStandIn(const std::function<void(const QString &, const QString &)> &standIn) { g_noticeStandIn = standIn; }

void printNotice(QWidget *parent, const QString &title, const QString &text)
{
    if (g_noticeStandIn) g_noticeStandIn(title, text);
    else plainWarning(parent, title, text);
}

void setPrinterNamesStandIn(const std::function<QStringList()> &standIn) { g_printersStandIn = standIn; }

QStringList printerNames()
{
    if (g_printersStandIn) return g_printersStandIn();
    QStringList names;
    const PrinterQuery gate;
    for (const QPrinterInfo &info : QPrinterInfo::availablePrinters()) names << info.printerName();
    return names;
}

bool printerExists(const QString &name)
{
    if (name.isEmpty()) return true;
    return printerNames().contains(name);
}

QVector<int> sheetOrder(const QVector<int> &pages, int copies, bool collate)
{
    copies = std::max(1, copies);
    QVector<int> out;
    if (collate) {
        for (int c = 0; c < copies; ++c) out += pages;
    } else {
        for (int page : pages)
            for (int c = 0; c < copies; ++c) out << page;
    }
    return out;
}

QVector<int> inPrintOrder(QVector<int> pages, bool reverse)
{
    if (reverse) std::reverse(pages.begin(), pages.end());
    return pages;
}

void fillPrinterBox(QComboBox *box, const QStringList &printers, const QString &current)
{
    box->clear();
    for (const QString &name : printers) box->addItem(name, name);
    box->addItem(QCoreApplication::translate("Print", "Save as PDF"), QString());
    box->setItemData(box->count() - 1, true, kIsFileRole);
    const int at = printers.indexOf(current);
    if (at >= 0) box->setCurrentIndex(at);
    else if (printers.isEmpty()) box->setCurrentIndex(0);
}

PrinterChoice printerChoice(const QComboBox *box)
{
    PrinterChoice choice;
    if (box->currentIndex() < 0) return choice;
    choice.toFile = box->currentData(kIsFileRole).toBool();
    if (!choice.toFile) choice.printer = box->currentData(Qt::UserRole).toString();
    return choice;
}

void followPrinterChoice(QComboBox *box)
{
    // (the printer the person chose is the one whose paper sizes the Size menus and Page Setup lists show; a PDF file is no printer: the computer's default one is asked then)
    // (the choice the box has now is told at once: a printer remembered from last time is the one the menus use before the person touches the box)
    QObject::connect(box, &QComboBox::currentIndexChanged, box, [box] { setSelectedPrinter(printerChoice(box).printer); });
    setSelectedPrinter(printerChoice(box).printer, false);
}

QComboBox *makePrinterBox(QWidget *parent)
{
    auto *printer = new QComboBox(parent);
    printer->setObjectName(QStringLiteral("printPrinter"));
    printer->setAccessibleName(QCoreApplication::translate("Print", "Printer"));
    const QStringList names = printerNames();
    fillPrinterBox(printer, names, systemDefaultPrinterName());
    followPrinterChoice(printer);
    return printer;
}

QSpinBox *makeCopiesBox(QWidget *parent)
{
    auto *copies = new QSpinBox(parent);
    copies->setObjectName(QStringLiteral("printCopies"));
    copies->setRange(1, 999);
    copies->setAccessibleName(QCoreApplication::translate("Print", "Copies"));
    return copies;
}

QCheckBox *makeCollateBox(QWidget *parent, const QString &tip)
{
    auto *collate = new QCheckBox(QCoreApplication::translate("Print", "Collated"), parent);
    collate->setObjectName(QStringLiteral("printCollate"));
    collate->setChecked(true);
    // plain: reviewed, the callers give their own tr() text
    collate->setToolTip(tip);
    return collate;
}

QCheckBox *makeReverseBox(QWidget *parent)
{
    auto *reverse = new QCheckBox(QCoreApplication::translate("Print", "Last page first"), parent);
    reverse->setObjectName(QStringLiteral("printReverse"));
    reverse->setToolTip(QCoreApplication::translate("Print", "Print the pages in reverse order, so the stack comes out in order."));
    return reverse;
}

QCheckBox *makeGrayscaleBox(QWidget *parent)
{
    auto *gray = new QCheckBox(QCoreApplication::translate("Print", "Grayscale"), parent);
    gray->setObjectName(QStringLiteral("printGray"));
    gray->setToolTip(QCoreApplication::translate("Print", "Print in shades of gray, whatever the colors are."));
    return gray;
}

QComboBox *makeColorModeBox(QWidget *parent)
{
    auto *color = new QComboBox(parent);
    color->setObjectName(QStringLiteral("printColor"));
    color->setAccessibleName(QCoreApplication::translate("Print", "Color"));
    color->addItem(QCoreApplication::translate("Print", "Color"), int(PrintColor::Color));
    color->addItem(QCoreApplication::translate("Print", "Grayscale"), int(PrintColor::Grayscale));
    color->addItem(QCoreApplication::translate("Print", "Pure Black and White"), int(PrintColor::BlackAndWhite));
    color->setToolTip(jp::plainToolTip(QCoreApplication::translate("Print", "Color as it is, shades of gray, or black and white alone (every point is black or white).")));
    return color;
}

QComboBox *makeMarkupBox(QWidget *parent)
{
    auto *box = new QComboBox(parent);
    box->setObjectName(QStringLiteral("printMarkup"));
    box->setAccessibleName(QCoreApplication::translate("Print", "What prints"));
    box->addItem(QCoreApplication::translate("Print", "Print Markup"), 1);
    box->addItem(QCoreApplication::translate("Print", "Without Markup"), 0);
    box->addItem(QCoreApplication::translate("Print", "List of Markup"), 2);
    box->setToolTip(jp::plainToolTip(QCoreApplication::translate("Print", "Print Markup puts the tracked changes and the comments on the paper as the screen shows them, the comments in the margin. Without Markup prints the text as if every change were accepted, with no comments. List of Markup prints only a list of the changes and comments, with the page, the person, the date, and the words of each.")));
    return box;
}

QCheckBox *makeHiddenTextBox(QWidget *parent)
{
    auto *box = new QCheckBox(QCoreApplication::translate("Print", "Hidden text"), parent);
    box->setObjectName(QStringLiteral("printHidden"));
    box->setToolTip(QCoreApplication::translate("Print", "Print the text that is formatted as hidden."));
    return box;
}

QCheckBox *makeBackgroundBox(QWidget *parent)
{
    auto *box = new QCheckBox(QCoreApplication::translate("Print", "Background colors"), parent);
    box->setObjectName(QStringLiteral("printBackground"));
    box->setToolTip(QCoreApplication::translate("Print", "Print the color of the page. Paper is left white unless this is on."));
    return box;
}

QCheckBox *makeFieldCodesBox(QWidget *parent)
{
    auto *box = new QCheckBox(QCoreApplication::translate("Print", "Field codes"), parent);
    box->setObjectName(QStringLiteral("printFieldCodes"));
    box->setToolTip(QCoreApplication::translate("Print", "Print the code of each field in place of what it shows. The document is not changed."));
    return box;
}

QCheckBox *makeDrawingsBox(QWidget *parent)
{
    auto *box = new QCheckBox(QCoreApplication::translate("Print", "Drawings"), parent);
    box->setObjectName(QStringLiteral("printDrawings"));
    box->setToolTip(QCoreApplication::translate("Print", "Print the shapes, text boxes, and pictures that float over the text. Turn this off to leave them out; the text stays where it is."));
    return box;
}

QCheckBox *makeDocPropertiesBox(QWidget *parent)
{
    auto *box = new QCheckBox(QCoreApplication::translate("Print", "Document properties"), parent);
    box->setObjectName(QStringLiteral("printDocProperties"));
    box->setToolTip(QCoreApplication::translate("Print", "Print a page after the last one that lists the document's properties, such as its title and author. The document is not changed."));
    return box;
}

QComboBox *makeOrientationBox(QWidget *parent, const QString &asSet)
{
    auto *orientation = new QComboBox(parent);
    orientation->setObjectName(QStringLiteral("printOrientation"));
    orientation->setAccessibleName(QCoreApplication::translate("Print", "Which way the paper turns"));
    orientation->addItem(asSet, int(PrintTurn::AsSet));
    orientation->addItem(QCoreApplication::translate("Print", "Tall"), int(PrintTurn::Tall));
    orientation->addItem(QCoreApplication::translate("Print", "Wide"), int(PrintTurn::Wide));
    return orientation;
}

QSizeF turnedSheet(const QSizeF &size, PrintTurn turn)
{
    if (turn == PrintTurn::Tall && size.width() > size.height()) return size.transposed();
    if (turn == PrintTurn::Wide && size.width() < size.height()) return size.transposed();
    return size;
}

QComboBox *makePaperBox(QWidget *parent, const QString &asSet)
{
    auto *paper = new QComboBox(parent);
    paper->setObjectName(QStringLiteral("printPaper"));
    paper->setAccessibleName(QCoreApplication::translate("Print", "Paper size"));
    paper->addItem(asSet, -1);
    for (QPageSize::PageSizeId id : {QPageSize::Letter, QPageSize::Legal, QPageSize::Tabloid, QPageSize::A3, QPageSize::A4, QPageSize::A5}) paper->addItem(QPageSize::name(id), int(id));
    return paper;
}

QSizeF paperChoiceSize(const QComboBox *box)
{
    const int id = box->currentData().toInt();
    return id < 0 ? QSizeF() : QPageSize(QPageSize::PageSizeId(id)).size(QPageSize::Point);
}

QPushButton *makePrinterPropertiesButton(QWidget *parent)
{
    auto *button = new QPushButton(QCoreApplication::translate("Print", "Printer Properties…"), parent);
    button->setObjectName(QStringLiteral("printPrinterSettings"));
    button->setAccessibleName(QCoreApplication::translate("Print", "Printer Properties"));
    button->setToolTip(QCoreApplication::translate("Print", "Opens the printer's own settings window."));
    return button;
}

void setPrinterPropertiesStandIn(const std::function<bool()> &standIn) { g_propertiesStandIn = standIn; }

bool printerPropertiesOffered(const PrinterChoice &choice)
{
    if (choice.toFile) return false;
    if (g_propertiesStandIn) return g_propertiesStandIn();
    // (the screens that have no window of the system's: the test display and the minimal one)
    const QString platform = QGuiApplication::platformName();
    if (platform == QLatin1String("offscreen") || platform == QLatin1String("minimal")) return false;
    return !printerNames().isEmpty();
}

void updatePrinterPropertiesButton(QPushButton *button, const QComboBox *printerBox)
{
    if (button && printerBox) button->setVisible(printerPropertiesOffered(printerChoice(printerBox)));
}

bool showPrinterProperties(QWidget *parent, QPrinter &p, const PrinterControls &c)
{
    const PrinterChoice choice = printerChoice(c.printer);
    if (!choice.toFile && !choice.printer.isEmpty()) {
        // (a printer kept from a job that made a file is a printer again)
        p.setOutputFileName(QString());
        useNativeOutput(p);
        useNamedPrinter(p, choice.printer);
    }
    p.setCopyCount(c.copies->value());
    p.setCollateCopies(c.collate->isChecked());
    const bool grayWanted = c.color ? c.color->currentData().toInt() != int(PrintColor::Color) : c.gray && c.gray->isChecked();
    {
        const PrinterQuery gate;
        p.setColorMode(grayWanted ? QPrinter::GrayScale : QPrinter::Color);
    }
    const QString before = p.printerName();
    const QPageSize sizeBefore = p.pageLayout().pageSize();
    const QPageLayout::Orientation turnBefore = p.pageLayout().orientation();
    // (the dialog asks the system for its printers itself, outside the gate: it is made under it, and execPrintDialog lets a lookup of ours end before it opens)
    const auto made = [&] {
        const PrinterQuery gate;
        return std::make_unique<QPrintDialog>(&p, parent);
    }();
    QPrintDialog &dialog = *made;
    if (execPrintDialog(dialog) != QDialog::Accepted) return false;
    const int at = p.printerName() != before ? c.printer->findData(p.printerName(), Qt::UserRole) : -1;
    if (at >= 0 && !p.printerName().isEmpty()) c.printer->setCurrentIndex(at);
    c.copies->setValue(std::max(1, p.copyCount()));
    c.collate->setChecked(p.collateCopies());
    const bool gray = p.colorMode() == QPrinter::GrayScale;
    if (c.color) {
        // (the window has the two colors of a printer: a choice of black and white stays one while the printer is gray)
        if (gray && c.color->currentData().toInt() == int(PrintColor::Color)) c.color->setCurrentIndex(c.color->findData(int(PrintColor::Grayscale)));
        else if (!gray) c.color->setCurrentIndex(c.color->findData(int(PrintColor::Color)));
    } else if (c.gray) {
        c.gray->setChecked(gray);
    }
    if (c.paper) {
        const int sized = c.paper->findData(int(p.pageLayout().pageSize().id()));
        if (sized >= 0) c.paper->setCurrentIndex(sized);
    }
    // (a page that scales to a paper, and the way the paper turns: only what the window changed comes back, so that "as each section says" is not made a choice by a window that was only closed)
    const QPageSize sizeNow = p.pageLayout().pageSize();
    if (c.scaleTo && sizeNow.id() != sizeBefore.id()) {
        const QSizeF now = sizeNow.size(QPageSize::Point);
        for (int i = 0; i < c.scaleTo->count(); ++i) {
            const QSizeF entry = c.scaleTo->itemData(i).toSizeF();
            if (entry.isEmpty()) continue;
            if (std::abs(entry.width() - std::min(now.width(), now.height())) < 2 && std::abs(entry.height() - std::max(now.width(), now.height())) < 2) c.scaleTo->setCurrentIndex(i);
        }
    }
    if (c.turn && p.pageLayout().orientation() != turnBefore) {
        const int at = c.turn->findData(int(p.pageLayout().orientation() == QPageLayout::Landscape ? PrintTurn::Wide : PrintTurn::Tall));
        if (at >= 0) c.turn->setCurrentIndex(at);
    }
    return true;
}

QCheckBox *makeOpenPdfBox(QWidget *parent, const QString &objectName)
{
    auto *box = new QCheckBox(QCoreApplication::translate("Print", "Open the PDF after saving"), parent);
    box->setObjectName(objectName);
    box->setToolTip(QCoreApplication::translate("Print", "Opens the file in the program your computer uses for PDF files."));
    box->setChecked(openPdfAfterSaving());
    QObject::connect(box, &QCheckBox::toggled, box, [](bool on) { setOpenPdfAfterSaving(on); });
    return box;
}

bool openPdfAfterSaving() { return Settings::get().value(QStringLiteral("pdf/openAfterSaving"), false).toBool(); }
void setOpenPdfAfterSaving(bool on) { Settings::get().setValue(QStringLiteral("pdf/openAfterSaving"), on); }
bool openSavedPdf(const QString &path) { return help::openUrl(QUrl::fromLocalFile(path)); }

QComboBox *makeZoomBox(QWidget *parent)
{
    auto *zoom = new QComboBox(parent);
    zoom->setObjectName(QStringLiteral("printZoom"));
    zoom->setAccessibleName(QCoreApplication::translate("Print", "Zoom"));
    zoom->addItem(QCoreApplication::translate("Print", "Fit"), 100);
    zoom->addItem(QCoreApplication::translate("Print", "150%"), 150);
    zoom->addItem(QCoreApplication::translate("Print", "200%"), 200);
    zoom->addItem(QCoreApplication::translate("Print", "300%"), 300);
    return zoom;
}

double zoomFactor(const QComboBox *box) { return box->currentData().toInt() / 100.0; }

void PreviewLabel::resizeEvent(QResizeEvent *e)
{
    QLabel::resizeEvent(e);
    if (resized) resized();
}

PrintColumn::PrintColumn(QWidget *page) : m_page(page), m_column(new QVBoxLayout())
{
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(8);
}

QString PrintColumn::printerHeading() { return QCoreApplication::translate("Print", "Printer"); }
QString PrintColumn::pagesHeading() { return QCoreApplication::translate("Print", "Pages"); }
QString PrintColumn::layoutHeading() { return QCoreApplication::translate("Print", "Layout"); }
QString PrintColumn::whatPrintsHeading() { return QCoreApplication::translate("Print", "What prints"); }
QString PrintColumn::paperHeading() { return QCoreApplication::translate("Print", "Paper"); }

void PrintColumn::top(QPushButton *print, QSpinBox *copies)
{
    print->setProperty("primary", true);
    print->setMinimumHeight(40);
    print->setMinimumWidth(120);
    print->setCursor(Qt::PointingHandCursor);
    auto *row = new QHBoxLayout();
    row->setSpacing(12);
    row->addWidget(print);
    auto *label = new QLabel(QCoreApplication::translate("Print", "Copies"), m_page);
    label->setBuddy(copies);
    row->addWidget(label);
    row->addWidget(copies);
    row->addStretch(1);
    m_column->addLayout(row);
    m_column->addSpacing(8);
}

void PrintColumn::group(const QString &heading, const QString &note)
{
    if (!m_first) m_column->addSpacing(8);
    m_first = false;
    auto *row = new QHBoxLayout();
    row->setSpacing(8);
    row->addWidget(sectionHeading(heading, m_page));
    if (!note.isEmpty()) {
        QLabel *n = noteLabel(note, m_page);
        n->setWordWrap(true);
        QFont f = n->font();
        f.setPixelSize(11);
        n->setFont(f);
        row->addWidget(n, 1);   // (the note takes the rest of the line, so that it wraps only where it must, not in a narrow column beside the heading)
    } else {
        row->addStretch(1);
    }
    m_column->addLayout(row);
}

void PrintColumn::field(const QString &label, QWidget *a)
{
    if (label.isEmpty()) m_column->addWidget(a);
    else m_column->addWidget(labeled(label, a, m_page));
}

void PrintColumn::pair(const QString &labelA, QWidget *a, const QString &labelB, QWidget *b)
{
    if (!b) field(labelA, a);
    else m_column->addWidget(twoUp(labelA, a, labelB, b, m_page));
}

void PrintColumn::checks(QWidget *a, QWidget *b)
{
    if (!b) m_column->addWidget(a);
    else m_column->addWidget(checkPair(a, b, m_page));
}

void PrintColumn::wide(QWidget *w) { m_column->addWidget(w); }

void PrintColumn::link(QPushButton *button)
{
    button->setProperty("link", true);
    button->setFlat(true);
    button->setCursor(Qt::PointingHandCursor);
    QPalette p = button->palette();
    p.setColor(QPalette::ButtonText, uiAccent());
    button->setPalette(p);
    m_column->addSpacing(8);
    m_column->addWidget(button, 0, Qt::AlignLeft);
}

} // namespace jp
