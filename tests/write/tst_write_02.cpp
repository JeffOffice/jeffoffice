#include "../withdialog.h"
#include "../zoomboxchecks.h"
#include "../printpaperchecks.h"
#include "core/booklet.h"
#include "core/datafolder.h"
#include "tst_write.h"
#include "text/dictionaries.h"
#include "../pdfmarkcheck.h"
#include "render/pdfpage.h"
#include "app/theme.h"
#include "app/papertray.h"


void WriteTests::thePaperIsDescribedAsTheSectionSetsIt()
{
    QCOMPARE(paperDescription(QSizeF(612, 792)), QStringLiteral("Letter, portrait"));
    QCOMPARE(paperDescription(QSizeF(792, 612)), QStringLiteral("Letter, landscape"));
    QCOMPARE(paperDescription(QSizeF(595.3, 841.9)), QStringLiteral("A4, portrait"));
    QVERIFY(paperDescription(QSizeF(500, 300)).endsWith(QStringLiteral(", landscape")));
    QVERIFY(paperDescription(QSizeF(500, 300)).contains(QLatin1Char('x')));
}


void WriteTests::thePrintScreenHasThePrinterCopiesCollateRangeAndPreview()
{
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(150), kStyles)), QString());
    w.show();
    QCOMPARE(w.act("file.print")->shortcut(), QKeySequence(QKeySequence::Print));
    w.act("file.print")->trigger();
    auto *printer = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
    auto *copies = w.findChild<QSpinBox *>(QStringLiteral("printCopies"));
    auto *collate = w.findChild<QCheckBox *>(QStringLiteral("printCollate"));
    auto *paper = w.findChild<QLabel *>(QStringLiteral("printPaper"));
    auto *page = w.findChild<QLabel *>(QStringLiteral("printPage"));
    auto *text = w.findChild<QLineEdit *>(QStringLiteral("printRangeText"));
    auto *print = w.findChild<QPushButton *>(QStringLiteral("printButton"));
    QVERIFY(printer && copies && collate && paper && page && text && print);
    QVERIFY(printer->findText(QStringLiteral("Save as PDF")) >= 0);
    QCOMPARE(copies->value(), 1);
    QVERIFY(!collate->isEnabled());   // (one copy has nothing to collate)
    copies->setValue(3);
    QVERIFY(collate->isEnabled() && collate->isChecked());
    // The paper is the document's: its size and way up.
    QVERIFY(paper->text().endsWith(QStringLiteral("portrait")));
    // A range typed is chosen, and the preview and the count follow it.
    w.findChild<QRadioButton *>(QStringLiteral("printRangePages"))->click();
    text->setText(QStringLiteral("2-3"));
    QVERIFY(w.findChild<QRadioButton *>(QStringLiteral("printRangePages"))->isChecked());
    QTRY_VERIFY(page->text().startsWith(QStringLiteral("Page 2 of ")));
    QVERIFY(print->isEnabled());
    text->setText(QStringLiteral("x"));
    QVERIFY(!print->isEnabled());
    QVERIFY(page->text().contains(QStringLiteral("page numbers")));
}


// The Print page's groups: PRINTER, PAGES, LAYOUT, PAPER, and WHAT PRINTS under small headings; Collated and Last page first on one line (docs/design/STYLE.md).
void WriteTests::theWritePrintPageIsInFourGroups()
{
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(20), kStyles)), QString());
    w.resize(1300, 1100);
    w.show();
    w.act("file.print")->trigger();
    auto at = [&](const char *name) {
        QWidget *c = w.findChild<QWidget *>(QString::fromLatin1(name));
        if (!c) qWarning("no control named %s", name);
        return c;
    };
    for (const char *name : {"printButton", "printCopies", "printPrinter", "printCollate", "printReverse", "printSides", "printDuplex", "printPerSheet", "printScaleTo", "printOrientation", "printPaper",
                             "printGray", "printMarkup", "printHidden", "printBackground", "printRangeAll", "printRangeCurrent", "printRangeSelection", "printRangePages", "printRangeText", "printPreview"})
        QVERIFY2(at(name), name);
    QTRY_VERIFY(at("printGray")->isVisible());
    auto pos = [&](const char *name) { return at(name)->mapTo(&w, QPoint(0, 0)); };
    QList<QPair<int, QString>> found;
    for (QLabel *l : w.findChildren<QLabel *>())
        if (l->property("sectionHeading").toBool() && l->isVisible() && l->mapTo(&w, QPoint(0, 0)).x() > 200) found << qMakePair(l->mapTo(&w, QPoint(0, 0)).y(), l->text());
    std::sort(found.begin(), found.end());
    QStringList headings;
    for (const auto &f : found) headings << f.second;
    QCOMPARE(headings, (QStringList{QStringLiteral("PRINTER"), QStringLiteral("PAGES"), QStringLiteral("LAYOUT"), QStringLiteral("PAPER"), QStringLiteral("WHAT PRINTS")}));
    QVERIFY(qAbs(pos("printButton").y() - pos("printCopies").y()) < 30);
    auto sameRow = [&](const char *a, const char *b) { QVERIFY2(qAbs(pos(a).y() - pos(b).y()) < 6 && pos(a).x() < pos(b).x(), a); };
    sameRow("printSides", "printDuplex");
    sameRow("printCollate", "printReverse");
    sameRow("printPerSheet", "printScaleTo");
    sameRow("printOrientation", "printPaper");
    sameRow("printHidden", "printBackground");
    QVERIFY(pos("printPrinter").y() < pos("printRangeAll").y() && pos("printReverse").y() < pos("printPerSheet").y() && pos("printScaleTo").y() < pos("printOrientation").y());
}

// The Paper group of the Print page: its note is on the heading's line in one line (not a narrow wrapped column), and the paper the document has is a box the height and the row of
// the Turned box, with its own words under it when the sections differ.
void WriteTests::theWritePrintPaperGroupIsNotSqueezed()
{
    if (!qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) jp::applyUiTheme(1);   // (before the window, for the picture)
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(20), kStyles)), QString());
    w.resize(1300, 1100);
    w.show();
    w.act("file.print")->trigger();
    printpaper::checkTheNoteIsOnTheHeadingsLine(&w, QStringLiteral("(as each section says unless changed)"));
    if (QTest::currentTestFailed()) return;
    printpaper::checkThePaperIsABoxBesideTurned(&w);
    if (QTest::currentTestFailed()) return;
    if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) return;
    QTRY_VERIFY(w.findChild<QWidget *>(QStringLiteral("printGray"))->isVisible());
    QTRY_VERIFY(!w.findChild<QLabel *>(QStringLiteral("printPreview"))->pixmap().isNull());
    shotOf(&w, QStringLiteral("write-print-page"));
}

// Closing a window with changes asks with the shared box (red triangle, the question, the grey line, Don't Save at the left, Cancel and Save at the right); Cancel keeps the window.
void WriteTests::theCloseBoxAsksToSaveChanges()
{
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(3), kStyles)), QString());
    w.show();
    w.document()->setModified(true);
    for (const CloseHow how : {CloseHow::Press, CloseHow::Escape, CloseHow::CloseX}) {
        const QString problems = answerCloseBox([&] { w.close(); }, w.displayName(), QMessageBox::Cancel, how);
        QVERIFY2(problems.isEmpty(), qPrintable(problems));
        QVERIFY(w.isVisible());
    }
    // Enter presses Save (here it saves to a file of the test's own)
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("close.docx"));
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    QVERIFY(!QFileInfo::exists(target));
    const QString problems = answerCloseBox([&] { w.close(); }, w.displayName(), QMessageBox::Save, CloseHow::Enter);
    QVERIFY2(problems.isEmpty(), qPrintable(problems));
    QTRY_VERIFY(QFileInfo(target).size() > 0);   // (Enter saved: the file is there and has something in it)
    w.document()->setModified(false);
}

namespace {
// Printers that can and can't print on both sides, for a test: the names say which.
struct DuplexStandIn {
    QVector<QPrinter::DuplexMode> asked;   // what the jobs asked the printer for, in order (a machine with no printers has a printer that keeps nothing, so this is where to look)
    DuplexStandIn()
    {
        setDuplexRecorder([this](QPrinter::DuplexMode mode) { asked << mode; });
        setDuplexSupportStandIn([](const QString &name) {
            if (name == QLatin1String("simplex printer")) return QList<QPrinter::DuplexMode>{QPrinter::DuplexNone};
            return QList<QPrinter::DuplexMode>{QPrinter::DuplexNone, QPrinter::DuplexLongSide, QPrinter::DuplexShortSide};
        });
    }
    ~DuplexStandIn()
    {
        setDuplexSupportStandIn(nullptr);
        setDuplexRecorder(nullptr);
    }
};

// The Print page, with the two printers a test needs put in front of "Save as PDF" (once, however often the page is opened).
QComboBox *openPrintPage(WriteWindow &w)
{
    w.show();
    w.act("file.print")->trigger();
    auto *printer = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
    if (!printer) return nullptr;
    if (printer->findText(QStringLiteral("duplex printer")) < 0) {
        printer->insertItem(0, QStringLiteral("simplex printer"), QStringLiteral("simplex printer"));
        printer->insertItem(0, QStringLiteral("duplex printer"), QStringLiteral("duplex printer"));
        printer->setCurrentIndex(0);
    }
    return printer;
}
}


void WriteTests::thePrintPageSidesChoiceSetsTheDuplexModeOfTheJob()
{
    const DuplexStandIn standIn;
    WriteWindow w;
    QComboBox *printer = openPrintPage(w);
    QVERIFY(printer);
    auto *sides = w.findChild<QComboBox *>(QStringLiteral("printDuplex"));
    QVERIFY(sides);
    QCOMPARE(sides->count(), 4);
    QCOMPARE(sides->itemText(0), QStringLiteral("Print on one side"));
    QCOMPARE(sides->itemText(1), QStringLiteral("Print on both sides, flip on long edge"));
    QCOMPARE(sides->itemText(2), QStringLiteral("Print on both sides, flip on short edge"));
    QCOMPARE(sides->itemText(3), QStringLiteral("Print on both sides by hand"));
    QCOMPARE(sides->currentIndex(), 0);   // (one side is where it starts)
    // the odd and even pages stay a choice of their own
    QVERIFY(w.findChild<QComboBox *>(QStringLiteral("printSides")));
    QTemporaryDir dir;
    QVector<QPrinter::DuplexMode> seen;
    w.setPrinterPreparer([&](QPrinter &p) {
        seen << (standIn.asked.isEmpty() ? QPrinter::DuplexNone : standIn.asked.last());
        p.setOutputFormat(QPrinter::PdfFormat);
        p.setOutputFileName(dir.filePath(QStringLiteral("p%1.pdf").arg(seen.size())));
    });
    const QVector<QPrinter::DuplexMode> wanted = {QPrinter::DuplexNone, QPrinter::DuplexLongSide, QPrinter::DuplexShortSide};
    for (int i = 0; i < 3; ++i) {
        QVERIFY(openPrintPage(w));
        sides = w.findChild<QComboBox *>(QStringLiteral("printDuplex"));
        QVERIFY(sides);
        sides->setCurrentIndex(i);
        w.findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QCOMPARE(seen.size(), i + 1);
        QCOMPARE(seen.last(), wanted[i]);
    }
    // what was chosen last is on the page when it is opened again
    QVERIFY(openPrintPage(w));
    QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("printDuplex"))->currentIndex(), 2);
    w.findChild<QComboBox *>(QStringLiteral("printDuplex"))->setCurrentIndex(0);
}


namespace {
// What a job asks the printer for as the tray, in order (a machine with no printers has a printer that keeps nothing, so this is where to look), on a system that can or can't choose a tray
// for each page.
struct TrayStandIn {
    QVector<std::optional<int>> asked;
    explicit TrayStandIn(TrayReach reach)
    {
        setTrayRecorder([this](std::optional<int> tray) { asked << tray; });
        setTrayReachStandIn([reach] { return reach; });
    }
    ~TrayStandIn()
    {
        setTrayReachStandIn(nullptr);
        setTrayRecorder(nullptr);
    }
};
}

// A print job asks the printer for the tray of each page: a section's first-page tray for the page it begins on and its other pages' tray for the rest, where the system can choose a tray
// for each page; else the first section's other pages' tray once, for the job. A document that asks for no tray, and a file, ask for none. (No printer is used: the job's printer writes a file.)
void WriteTests::aPrintJobAsksThePrinterForTheTrayOfEachPage()
{
    jp::initCore();
    const QByteArray pageBreak = "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
    auto body = [&](const QByteArray &firstSect) { return plainP("a") + pageBreak + plainP("b") + "<w:p><w:pPr>" + firstSect + "</w:pPr></w:p>" + plainP("c") + pageBreak + plainP("d"); };
    const QByteArray trays0 = sectionXml(12240, 15840, 1440, QByteArray(), QByteArray(), "<w:paperSrc w:first=\"2\" w:other=\"3\"/>");
    const QByteArray trays1 = sectionXml(12240, 15840, 1440, QByteArray(), QByteArray(), "<w:paperSrc w:first=\"7\" w:other=\"-8\"/>");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    int jobs = 0;
    auto run = [&](const QByteArray &docx, TrayReach reach, bool toFile, int *pages = nullptr) {
        const TrayStandIn standIn(reach);
        WriteWindow w;
        w.setDocument(open(docx), QString());
        if (!toFile)
            w.setPrinterPreparer([&](QPrinter &p) {
                p.setOutputFormat(QPrinter::PdfFormat);
                p.setOutputFileName(dir.filePath(QStringLiteral("job%1.pdf").arg(++jobs)));
            });
        w.view()->paginateAll();
        if (pages) *pages = w.view()->pageCount();
        WriteOutputOptions o;
        o.toFile = toFile;
        if (toFile) w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("file%1.pdf").arg(++jobs)); });
        QStringList said;
        setPrintNoticeStandIn([&](const QString &, const QString &text) { said << text; });
        w.setNotifier([&](const QString &, const QString &text) { said << text; });
        const bool printed = w.printOutput(o);
        setPrintNoticeStandIn(nullptr);
        if (!printed) qWarning("the job failed: %s", qPrintable(said.join(QLatin1Char('|'))));
        return standIn.asked;
    };
    using Asked = QVector<std::optional<int>>;
    int pages = 0;
    // Where each page can be asked: the four pages are the two sections' first and other pages.
    QCOMPARE(run(makeDocxWithParts(body(trays0), trays1, {}), TrayReach::PerPage, false, &pages), (Asked{2, 3, 7, -8}));
    QCOMPARE(pages, 4);
    // Where only the job can be: the first section's other pages' tray, once.
    QCOMPARE(run(makeDocxWithParts(body(trays0), trays1, {}), TrayReach::None, false), (Asked{3}));
    // Only a first-page tray: the other pages are left to the printer (asked as none), on every page after it.
    QCOMPARE(run(makeDocxWithParts(body(sectionXml(12240, 15840, 1440, QByteArray(), QByteArray(), "<w:paperSrc w:first=\"4\"/>")), sectionXml(12240, 15840, 1440), {}), TrayReach::PerPage, false),
             (Asked{4, std::nullopt, std::nullopt, std::nullopt}));
    // No tray anywhere, or a file: the printer is not asked.
    QVERIFY(run(makeDocxWithParts(body(sectionXml(12240, 15840, 1440)), sectionXml(12240, 15840, 1440), {}), TrayReach::PerPage, false).isEmpty());
    QVERIFY(run(makeDocxWithParts(body(trays0), trays1, {}), TrayReach::PerPage, true).isEmpty());
    // (a tray no standard names is sent as the printer's pick; what was asked is what the file says)
    QCOMPARE(run(makeDocxWithParts(plainP("x"), sectionXml(12240, 15840, 1440, QByteArray(), QByteArray(), "<w:paperSrc w:first=\"7777\" w:other=\"7777\"/>"), {}), TrayReach::PerPage, false), (Asked{7777}));
}


void WriteTests::thePrintPageSidesChoiceByHandPrintsTwoRuns()
{
    const DuplexStandIn standIn;
    WriteWindow w;
    w.setDocument(WriteDoc::blank(), QString());
    for (int i = 0; i < 4; ++i) {
        typeText(*w.document(), w.view()->cursor(), QStringLiteral("page text"));
        insertPageBreak(*w.document(), w.view()->cursor());
    }
    QVERIFY(openPrintPage(w));
    auto *sides = w.findChild<QComboBox *>(QStringLiteral("printDuplex"));
    QVERIFY(sides);
    sides->setCurrentIndex(3);
    QTemporaryDir dir;
    QStringList order;
    QVector<QPrinter::DuplexMode> modes;
    w.setPrinterPreparer([&](QPrinter &p) {
        order << QStringLiteral("print");
        modes << (standIn.asked.isEmpty() ? QPrinter::DuplexNone : standIn.asked.last());
        p.setOutputFormat(QPrinter::PdfFormat);
        p.setOutputFileName(dir.filePath(QStringLiteral("h%1.pdf").arg(order.size())));
    });
    w.setStackTurner([&] {
        order << QStringLiteral("turn");
        return true;
    });
    w.findChild<QPushButton *>(QStringLiteral("printButton"))->click();
    QCOMPARE(order, (QStringList{QStringLiteral("print"), QStringLiteral("turn"), QStringLiteral("print")}));
    QCOMPARE(modes, (QVector<QPrinter::DuplexMode>{QPrinter::DuplexNone, QPrinter::DuplexNone}));
    // five pages: three sheets first, then a blank sheet (the back of the fifth page), then pages 4 and 2
    auto pagesIn = [](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return -1;
        const QByteArray pdf = f.readAll();
        int pages = 0;
        for (qsizetype at = pdf.indexOf("/Type /Page"); at >= 0; at = pdf.indexOf("/Type /Page", at + 1))
            if (at + 11 >= pdf.size() || pdf[at + 11] != 's') ++pages;
        return pages;
    };
    QCOMPARE(pagesIn(dir.filePath(QStringLiteral("h1.pdf"))), 3);
    QCOMPARE(pagesIn(dir.filePath(QStringLiteral("h3.pdf"))), 3);
    // the old check box is gone
    QVERIFY(!w.findChild<QCheckBox *>(QStringLiteral("printByHand")));
    QVERIFY(openPrintPage(w));
    w.findChild<QComboBox *>(QStringLiteral("printDuplex"))->setCurrentIndex(0);
}


void WriteTests::thePrintPageSidesChoiceFollowsThePrinterAndTheFileTarget()
{
    const DuplexStandIn standIn;
    WriteWindow w;
    w.setDocument(WriteDoc::blank(), QString());
    QComboBox *printer = openPrintPage(w);
    QVERIFY(printer);
    auto *sides = w.findChild<QComboBox *>(QStringLiteral("printDuplex"));
    QVERIFY(sides);
    auto enabled = [&](int i) { return sides->model()->flags(sides->model()->index(i, 0)).testFlag(Qt::ItemIsEnabled); };
    // a printer that can print on both sides
    QVERIFY(sides->isEnabled());
    QVERIFY(enabled(0) && enabled(1) && enabled(2) && enabled(3));
    sides->setCurrentIndex(1);
    // one that can't: the two automatic choices are off, with a reason, and by hand is not
    printer->setCurrentIndex(printer->findText(QStringLiteral("simplex printer")));
    QVERIFY(sides->isEnabled());
    QVERIFY(enabled(0) && !enabled(1) && !enabled(2) && enabled(3));
    QVERIFY(!sides->itemData(1, Qt::ToolTipRole).toString().isEmpty());
    QVERIFY(!sides->itemData(2, Qt::ToolTipRole).toString().isEmpty());
    QCOMPARE(sides->currentIndex(), 0);
    // back to the first, and the person's choice is back
    printer->setCurrentIndex(printer->findText(QStringLiteral("duplex printer")));
    QCOMPARE(sides->currentIndex(), 1);
    // a PDF file has no sides: the choice is off, and the job goes out with none
    sides->setCurrentIndex(2);
    printer->setCurrentIndex(printer->count() - 1);
    QVERIFY(!sides->isEnabled());
    QTemporaryDir dir;
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("file.pdf")); });
    int prepared = 0;
    const int askedBefore = standIn.asked.size();
    w.setPrinterPreparer([&](QPrinter &) { ++prepared; });
    w.findChild<QPushButton *>(QStringLiteral("printButton"))->click();
    QCOMPARE(prepared, 1);
    QCOMPARE(standIn.asked.size(), askedBefore);   // (a file is never asked for sides)
    QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("file.pdf"))));
    // and it is back on with a printer
    QVERIFY(openPrintPage(w));
    printer = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
    sides = w.findChild<QComboBox *>(QStringLiteral("printDuplex"));
    printer->setCurrentIndex(0);
    QVERIFY(sides->isEnabled());
    QCOMPARE(sides->currentIndex(), 2);
    sides->setCurrentIndex(0);
}


void WriteTests::printingGoesThroughThePainterThePdfExportUses()
{
    QTemporaryDir dir;
    WriteWindow w;
    // Two sections: a portrait page, then landscape ones.
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        typeText(*doc, c, QStringLiteral("first section"));
        insertSectionBreak(*doc, c);
        typeText(*doc, c, QStringLiteral("a landscape page"));
        wml::SectionProps s = doc->sectionProps(1);
        s.pageW = 15840;
        s.pageH = 12240;
        s.orient = QStringLiteral("landscape");
        doc->setSectionProps(1, s);
        w.setDocument(std::move(doc), QString());
    }
    w.view()->paginateAll();
    QCOMPARE(w.view()->pageCount(), 2);
    struct Drawn {
        int number;
        bool output;
        TextOutput text;
        int pageCount;
        bool operator==(const Drawn &o) const { return number == o.number && output == o.output && text == o.text && pageCount == o.pageCount; }
    };
    QVector<Drawn> exported, printed;
    QVector<Drawn> *into = &exported;
    const ObserverGuard observer;
    write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &d) { *into << Drawn{page.number, d.output, d.textOutput, d.pageCount}; });
    const QString pdfPath = dir.filePath(QStringLiteral("export.pdf")), printPath = dir.filePath(QStringLiteral("print.pdf"));
    QString next = pdfPath;
    w.setSavePathChooser([&](const QString &, const QString &) { return next; });
    QVERIFY(w.exportPdf());
    into = &printed;
    next = printPath;
    WriteOutputOptions o;
    o.toFile = true;
    QVERIFY(w.printOutput(o));
    write::setPaintObserver(nullptr);
    // The same pages, drawn for output; a printer's text is a printer's, a PDF export's a PDF's.
    QCOMPARE(exported.size(), 2);
    QCOMPARE(printed.size(), 2);
    for (int i = 0; i < 2; ++i) {
        QCOMPARE(printed[i].number, exported[i].number);
        QVERIFY(printed[i].output && exported[i].output);
        QCOMPARE(printed[i].pageCount, exported[i].pageCount);
        QCOMPARE(exported[i].text, TextOutput::Pdf);
        QCOMPARE(printed[i].text, TextOutput::Print);
    }
    // Each sheet is the size of its section's page, the landscape one turned.
    auto boxes = [](const QString &path) {
        QFile f(path);
        f.open(QIODevice::ReadOnly);
        const QByteArray pdf = f.readAll();
        QList<QSizeF> sizes;
        static const QRegularExpression box(QStringLiteral("/MediaBox\\s*\\[\\s*0\\s+0\\s+([0-9.]+)\\s+([0-9.]+)\\s*\\]"));
        auto it = box.globalMatch(QString::fromLatin1(pdf));
        while (it.hasNext()) {
            const auto m = it.next();
            sizes << QSizeF(m.captured(1).toDouble(), m.captured(2).toDouble());
        }
        return sizes;
    };
    const QList<QSizeF> a = boxes(pdfPath), b = boxes(printPath);
    QCOMPARE(a.size(), 2);
    QCOMPARE(b.size(), 2);
    for (int i = 0; i < 2; ++i) {
        QVERIFY2(qAbs(a[i].width() - b[i].width()) < 1 && qAbs(a[i].height() - b[i].height()) < 1, qPrintable(QStringLiteral("%1x%2 or %3x%4").arg(a[i].width()).arg(a[i].height()).arg(b[i].width()).arg(b[i].height())));
    }
    QVERIFY(b[0].height() > b[0].width());
    QVERIFY(b[1].width() > b[1].height());
}


void WriteTests::printingTakesThePagesOfTheRangeInTheOrderGiven()
{
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(150), kStyles)), QString());
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("range.pdf")); });
    QVector<int> numbers;
    const ObserverGuard observer;
    write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &) { numbers << page.number; });
    WriteOutputOptions o;
    o.toFile = true;
    o.range = WriteOutputOptions::Range::Pages;
    o.pages = QStringLiteral("3, 1-2");
    QVERIFY(w.printOutput(o));
    write::setPaintObserver(nullptr);
    QCOMPARE(numbers, (QVector<int>{3, 1, 2}));
    QFile f(dir.filePath(QStringLiteral("range.pdf")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray pdf = f.readAll();
    int pages = 0;
    for (qsizetype at = pdf.indexOf("/Type /Page\n"); at >= 0; at = pdf.indexOf("/Type /Page\n", at + 1)) ++pages;
    QCOMPARE(pages, 3);
    // A range that names no page prints nothing.
    o.pages = QStringLiteral("9999");
    QVERIFY(!w.printOutput(o));
}


// Pages on a sheet: four pages of the range share one sheet, two share one turned on its side, and a page scaled to a paper size makes a sheet of that size.
void WriteTests::severalPagesShareASheetAndAPageCanBeScaledToAPaperSize()
{
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(150), kStyles)), QString());
    QString target;
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    auto boxes = [](const QString &path) {
        QFile f(path);
        f.open(QIODevice::ReadOnly);
        const QByteArray pdf = f.readAll();
        QList<QSizeF> sizes;
        static const QRegularExpression box(QStringLiteral("/MediaBox\\s*\\[\\s*0\\s+0\\s+([0-9.]+)\\s+([0-9.]+)\\s*\\]"));
        auto it = box.globalMatch(QString::fromLatin1(pdf));
        while (it.hasNext()) {
            const auto m = it.next();
            sizes << QSizeF(m.captured(1).toDouble(), m.captured(2).toDouble());
        }
        return sizes;
    };
    WriteOutputOptions o;
    o.toFile = true;
    o.range = WriteOutputOptions::Range::Pages;
    o.pages = QStringLiteral("1-3");
    target = dir.filePath(QStringLiteral("one.pdf"));
    QVERIFY(w.printOutput(o));
    const QList<QSizeF> single = boxes(target);
    QCOMPARE(single.size(), 3);
    QVERIFY(single[0].height() > single[0].width());
    o.perSheet = 4;
    target = dir.filePath(QStringLiteral("four.pdf"));
    QVERIFY(w.printOutput(o));
    const QList<QSizeF> four = boxes(target);
    QCOMPARE(four.size(), 1);
    QVERIFY(qAbs(four[0].width() - single[0].width()) < 1 && qAbs(four[0].height() - single[0].height()) < 1);
    o.perSheet = 2;
    target = dir.filePath(QStringLiteral("two.pdf"));
    QVERIFY(w.printOutput(o));
    const QList<QSizeF> two = boxes(target);
    QCOMPARE(two.size(), 2);
    QVERIFY(two[0].width() > two[0].height());
    // The four on a sheet are drawn: the observer sees the three pages of the range, once each.
    QVector<int> numbers;
    {
        const ObserverGuard observer;
        write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &) { numbers << page.number; });
        o.perSheet = 4;
        target = dir.filePath(QStringLiteral("four2.pdf"));
        QVERIFY(w.printOutput(o));
        write::setPaintObserver(nullptr);
    }
    QCOMPARE(numbers, (QVector<int>{1, 2, 3}));
    o.perSheet = 1;
    o.scaleTo = QSizeF(419.528, 595.276);   // (A5)
    target = dir.filePath(QStringLiteral("a5.pdf"));
    QVERIFY(w.printOutput(o));
    const QList<QSizeF> small = boxes(target);
    QCOMPARE(small.size(), 3);
    QVERIFY2(qAbs(small[0].width() - 419.5) < 1.5 && qAbs(small[0].height() - 595.3) < 1.5, qPrintable(QStringLiteral("%1x%2").arg(small[0].width()).arg(small[0].height())));
}


void WriteTests::aPrinterNamedPdfIsAPrinterAndTheFileEntryIsFoundByItsRole()
{
    QComboBox box;
    fillPrinterBox(&box, QStringList{QStringLiteral("Front Desk"), QStringLiteral("pdf"), QStringLiteral("Save as PDF")}, QStringLiteral("Front Desk"));
    QCOMPARE(box.count(), 4);
    QCOMPARE(printerChoice(&box).printer, QStringLiteral("Front Desk"));   // (the one to start on)
    for (int i = 0; i < 3; ++i) {
        box.setCurrentIndex(i);
        const PrinterChoice choice = printerChoice(&box);
        QVERIFY(!choice.toFile);
        QCOMPARE(choice.printer, box.itemText(i));   // (a printer called "pdf", or "Save as PDF", is a printer)
    }
    box.setCurrentIndex(3);
    QVERIFY(printerChoice(&box).toFile);
    QVERIFY(printerChoice(&box).printer.isEmpty());
    // With no printer there is the file alone.
    QComboBox none;
    fillPrinterBox(&none, QStringList(), QString());
    QCOMPARE(none.count(), 1);
    QVERIFY(printerChoice(&none).toFile);
}


void WriteTests::savingAsPdfThroughPrintLeavesAnExistingFileWholeUntilTheNewOneIsDone()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("old.pdf"));
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("the old file");
    }
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(60), kStyles)), QString());
    w.setSavePathChooser([&](const QString &, const QString &) { return path; });
    int drawn = 0, changed = 0;
    const ObserverGuard observer;
    write::setPaintObserver([&](const flow::MaterializedPage &, const write::PageDrawing &) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly) || f.readAll() != QByteArray("the old file")) ++changed;
        ++drawn;
    });
    WriteOutputOptions o;
    o.toFile = true;
    QVERIFY(w.printOutput(o));
    write::setPaintObserver(nullptr);
    QVERIFY(drawn > 1);
    QCOMPARE(changed, 0);   // (the file is not touched while the pages are being made)
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.readAll().startsWith("%PDF"));
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 1);   // (and nothing is left beside it)
}


void WriteTests::copiesAndCollateReachAPrinterThatCannotMakeThem()
{
    QTemporaryDir dir;
    {
        QPrinter probe;
        probe.setOutputFormat(QPrinter::PdfFormat);
        if (probe.supportsMultipleCopies()) QSKIP("this printer engine makes copies itself, so the pages are not sent again");
    }
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(150), kStyles)), QString());
    // A printer that writes to a file stands in for a real one: the window's own way with a printer (not the file entry) is what runs.
    int made = 0;
    w.setPrinterPreparer([&](QPrinter &printer) {
        ++made;
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(dir.filePath(QStringLiteral("copies%1.pdf").arg(made)));
    });
    QVector<int> numbers;
    const ObserverGuard observer;
    write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &) { numbers << page.number; });
    WriteOutputOptions o;
    o.printer = QStringLiteral("a printer");
    o.range = WriteOutputOptions::Range::Pages;
    o.pages = QStringLiteral("1-3");
    o.copies = 2;
    o.collate = true;
    QVERIFY(w.printOutput(o));
    QCOMPARE(numbers, (QVector<int>{1, 2, 3, 1, 2, 3}));
    numbers.clear();
    o.collate = false;
    QVERIFY(w.printOutput(o));
    QCOMPARE(numbers, (QVector<int>{1, 1, 2, 2, 3, 3}));
    numbers.clear();
    o.copies = 1;
    QVERIFY(w.printOutput(o));
    QCOMPARE(numbers, (QVector<int>{1, 2, 3}));
    // A PDF file is made once whatever the copies.
    numbers.clear();
    w.setPrinterPreparer(nullptr);
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("file.pdf")); });
    o.toFile = true;
    o.copies = 3;
    QVERIFY(w.printOutput(o));
    QCOMPARE(numbers, (QVector<int>{1, 2, 3}));
}


namespace {
// How many pixels of the picture have a color (their red, green, and blue are far apart), and how many are dark.
struct Ink {
    int colored = 0, dark = 0;
};
Ink inkOf(const QImage &image)
{
    Ink ink;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            if (std::max({c.red(), c.green(), c.blue()}) - std::min({c.red(), c.green(), c.blue()}) > 60) ++ink.colored;
            if (qGray(c.rgb()) < 128) ++ink.dark;
        }
    return ink;
}
// Opens the Print page, picks "Save as PDF", lets `choose` set the rest, and prints to `path`; the PDF that was made.
QByteArray printToPdf(WriteWindow &w, const QString &path, const std::function<void(QWidget *page)> &choose)
{
    w.setSavePathChooser([&](const QString &, const QString &) { return path; });
    w.show();
    w.act("file.print")->trigger();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
    auto *printer = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
    if (!printer) return {};
    printer->setCurrentIndex(printer->count() - 1);   // (Save as PDF is the last)
    choose(printer->window());
    w.findChild<QPushButton *>(QStringLiteral("printButton"))->click();
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
} // namespace


// Grayscale: the pages come out in shades of gray, in the PDF that Print to PDF makes and in the preview beside the choices.
void WriteTests::theGrayscaleChoiceMakesThePrintedPagesAndThePreviewGray()
{
    QTemporaryDir dir;
    const QByteArray body = "<w:p><w:r><w:rPr><w:color w:val=\"FF0000\"/><w:sz w:val=\"200\"/></w:rPr><w:t>Red words</w:t></w:r></w:p>";
    WriteWindow w;
    w.setDocument(open(makeDocx(body, kStyles)), QString());
    auto render = [](const QByteArray &pdf) {
        const jp::PdfDocument doc(pdf);
        return doc.isValid() ? doc.render(0, QSize(612, 792)) : QImage();
    };
    // in color, as it is
    QImage preview;
    const QByteArray color = printToPdf(w, dir.filePath(QStringLiteral("color.pdf")), [&](QWidget *page) {
        auto *gray = page->findChild<QCheckBox *>(QStringLiteral("printGray"));
        QVERIFY(gray);
        QCOMPARE(gray->text(), QStringLiteral("Grayscale"));
        QVERIFY(!gray->isChecked());
        auto *shown = page->findChild<QLabel *>(QStringLiteral("printPreview"));
        QTRY_VERIFY(!shown->pixmap().isNull());
        preview = shown->pixmap().toImage();
    });
    QVERIFY(!color.isEmpty());
    QVERIFY2(inkOf(preview).colored > 50, qPrintable(QString::number(inkOf(preview).colored)));
    QVERIFY2(inkOf(render(color)).colored > 50, qPrintable(QString::number(inkOf(render(color)).colored)));
    // in gray
    const QByteArray gray = printToPdf(w, dir.filePath(QStringLiteral("gray.pdf")), [&](QWidget *page) {
        auto *check = page->findChild<QCheckBox *>(QStringLiteral("printGray"));
        QVERIFY(check);
        check->setChecked(true);
        auto *shown = page->findChild<QLabel *>(QStringLiteral("printPreview"));
        QTRY_VERIFY(!shown->pixmap().isNull());
        QTRY_COMPARE(inkOf(shown->pixmap().toImage()).colored, 0);
        QVERIFY(inkOf(shown->pixmap().toImage()).dark > 50);   // (the words are there)
    });
    QVERIFY(!gray.isEmpty());
    const Ink printed = inkOf(render(gray));
    QCOMPARE(printed.colored, 0);
    QVERIFY2(printed.dark > 50, qPrintable(QString::number(printed.dark)));
}


namespace {
// A document under review: kept words, a long insertion and a long deletion (each of Ann's), and a comment on the first words; the window shows All Markup, comments, and changes inline.
struct ReviewedWindow {
    WriteWindow w;
    explicit ReviewedWindow(const QByteArray &more = QByteArray())
    {
        const QByteArray stamp = " w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"";
        const QByteArray body = "<w:p><w:r><w:t>Kept words stay. </w:t></w:r><w:ins w:id=\"1\"" + stamp + "><w:r><w:t>" + QByteArray("added words ").repeated(40) + "</w:t></w:r></w:ins>"
                                "<w:del w:id=\"2\"" + stamp + "><w:r><w:delText>" + QByteArray("removed words ").repeated(40) + "</w:delText></w:r></w:del><w:r><w:t>tail.</w:t></w:r></w:p>" + more;
        auto doc = open(makeDocx(body, kStyles));
        doc->setReviewer(QStringLiteral("Ann Bee"), QStringLiteral("AB"));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.setPosition(4, QTextCursor::KeepAnchor);
        addComment(*doc, c, QStringLiteral("Please check"));
        w.setDocument(std::move(doc), QString());
        w.setReviewView(WriteWindow::ReviewView::AllMarkup);
        w.view()->paginateAll();
    }
};
struct MarkupGuard {
    ~MarkupGuard() { write::setMarkupObserver(nullptr); }
};
// The keys of what prints are put back as they were found, so that a test leaves the settings alone.
struct PrintKeysGuard {
    QVector<QPair<QString, QVariant>> kept;
    PrintKeysGuard()
    {
        for (const QString &key : {write::printMarkupKey(), write::printHiddenKey(), write::printBackgroundKey(), write::printFieldCodesKey(), write::printDrawingsKey(), write::printDocPropertiesKey()}) {
            kept.push_back({key, Settings::get().value(key)});
            Settings::get().remove(key);
        }
    }
    ~PrintKeysGuard()
    {
        for (const auto &k : kept) {
            if (k.second.isValid()) Settings::get().setValue(k.first, k.second);
            else Settings::get().remove(k.first);
        }
    }
};
} // namespace

// Print Markup puts the tracked changes and the comments on the paper as the screen shows them (bars by the changed lines, a box in the margin for a comment); Without Markup is the text as it stands, with neither.
void WriteTests::printMarkupDrawsTheChangesAndCommentsAndWithoutLeavesThemOut()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    ReviewedWindow r;
    WriteWindow &w = r.w;
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("out.pdf")); });
    const int screenView = w.document()->revisionView();
    QVERIFY(screenView != 0);
    const MarkupGuard guard;
    struct Seen {
        int bars = 0, comments = 0, calls = 0, lines = 0, view = -1;
    };
    auto printed = [&](bool markup) {
        Seen seen;
        write::setMarkupObserver([&](int, const write::MarkupCounts &c) {
            seen.bars += c.bars;
            seen.comments += c.comments;
            ++seen.calls;
        });
        const ObserverGuard observer;
        write::setPaintObserver([&](const flow::MaterializedPage &, const write::PageDrawing &) {
            seen.lines = int(w.document()->pager().lines(0).size());
            seen.view = w.document()->revisionView();
        });
        WriteOutputOptions o;
        o.toFile = true;
        o.markup = markup;
        const bool ok = w.printOutput(o);
        write::setPaintObserver(nullptr);
        write::setMarkupObserver(nullptr);
        return ok ? seen : Seen{-1, -1, -1, -1, -1};
    };
    const Seen with = printed(true);
    QVERIFY2(with.calls >= 1 && with.bars >= 1, "the changes have no bars");
    QCOMPARE(with.comments, 1);
    QCOMPARE(with.view, screenView);
    const Seen without = printed(false);
    QCOMPARE(without.calls, 0);   // (no marks are drawn at all)
    QCOMPARE(without.view, 0);
    // (the removed words are left out of the lines, so the page has fewer of them)
    QVERIFY2(without.lines < with.lines, qPrintable(QStringLiteral("%1 against %2 lines").arg(without.lines).arg(with.lines)));
    // The window is as it was.
    QCOMPARE(w.document()->revisionView(), screenView);
    QVERIFY(w.view()->reviewMarks().comments);
}

// Hidden text prints only when asked, and the screen's own choice to show it is neither read nor changed by a job.
void WriteTests::hiddenTextPrintsOnlyWhenAskedFor()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    const QByteArray secret = QByteArray("secret words ").repeated(60);
    w.setDocument(open(makeDocx("<w:p><w:r><w:t>shown </w:t></w:r><w:r><w:rPr><w:vanish/></w:rPr><w:t>" + secret + "</w:t></w:r><w:r><w:t>end</w:t></w:r></w:p>", kStyles)), QString());
    w.view()->paginateAll();
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("out.pdf")); });
    const ObserverGuard observer;
    auto linesWhenPrinted = [&](bool hidden) {
        int lines = -1;
        write::setPaintObserver([&](const flow::MaterializedPage &, const write::PageDrawing &) { lines = int(w.document()->pager().lines(0).size()); });
        WriteOutputOptions o;
        o.toFile = true;
        o.hidden = hidden;
        const bool ok = w.printOutput(o);
        write::setPaintObserver(nullptr);
        return ok ? lines : -1;
    };
    QCOMPARE(linesWhenPrinted(false), 1);
    QVERIFY2(linesWhenPrinted(true) > 3, "the hidden text is not printed");
    QVERIFY(!w.document()->showsHiddenText());
    QCOMPARE(w.document()->pager().lines(0).size(), 1);
}

// The page's color is on the paper when asked for, whether the job is a printer's file or a PDF export, and without it when it is not; with nothing said a PDF has it and a printer is not sent it.
void WriteTests::theBackgroundColorIsOnThePaperWhenAskedFor()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocxWithBackground("<w:background w:color=\"00B8FF\"/>")), QString());
    w.view()->paginateAll();
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("out.pdf")); });
    const ObserverGuard observer;
    auto colored = [&](bool exported, std::optional<bool> background) {
        QVector<bool> has;
        write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &) {
            bool found = false;
            for (const auto &item : page.doc->pages[0]->items) found |= item->id.startsWith(QLatin1String("flow-page-color-"));
            has << found;
        });
        WriteOutputOptions o;
        o.toFile = true;
        o.background = background;
        const bool ok = exported ? w.exportPdfPages(o) : w.printOutput(o);
        write::setPaintObserver(nullptr);
        return ok ? has : QVector<bool>{};
    };
    QCOMPARE(colored(false, std::nullopt), QVector<bool>{false});
    QCOMPARE(colored(true, std::nullopt), QVector<bool>{true});
    QCOMPARE(colored(false, true), QVector<bool>{true});
    QCOMPARE(colored(true, false), QVector<bool>{false});
}

// The Print page has the choices (what prints, hidden text, background colors), they are kept in the settings for the next time and for the PDF export, and the preview follows them.
void WriteTests::thePrintPageRemembersWhatPrints()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    ReviewedWindow r;
    WriteWindow &w = r.w;
    w.resize(1300, 1100);
    const MarkupGuard guard;
    auto open_ = [&]() {
        w.act("file.print")->trigger();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *markup = w.findChild<QComboBox *>(QStringLiteral("printMarkup"));
        QVERIFY(markup);
        QVERIFY(w.findChild<QCheckBox *>(QStringLiteral("printHidden")));
        QVERIFY(w.findChild<QCheckBox *>(QStringLiteral("printBackground")));
    };
    open_();
    // Starting out: the markup, no hidden text, no background.
    QVERIFY(w.findChild<QComboBox *>(QStringLiteral("printMarkup"))->currentData().toInt() == 1);
    QVERIFY(!w.findChild<QCheckBox *>(QStringLiteral("printHidden"))->isChecked());
    QVERIFY(!w.findChild<QCheckBox *>(QStringLiteral("printBackground"))->isChecked());
    QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("printMarkup"))->itemText(0), QStringLiteral("Print Markup"));
    w.findChild<QComboBox *>(QStringLiteral("printMarkup"))->setCurrentIndex(1);
    w.findChild<QCheckBox *>(QStringLiteral("printHidden"))->setChecked(true);
    w.findChild<QCheckBox *>(QStringLiteral("printBackground"))->setChecked(true);
    // A page opened again has what was chosen.
    open_();
    QCOMPARE(w.findChild<QComboBox *>(QStringLiteral("printMarkup"))->currentData().toInt(), 0);
    QVERIFY(w.findChild<QCheckBox *>(QStringLiteral("printHidden"))->isChecked());
    QVERIFY(w.findChild<QCheckBox *>(QStringLiteral("printBackground"))->isChecked());
    // Save as PDF (the export) is not the Print page's: it keeps the markup as the screen shows it, whatever the page has kept.
    const WriteOutputOptions fresh;
    QVERIFY(fresh.markup);
    QVERIFY(!fresh.hidden);
    QVERIFY(!fresh.background.has_value());
    int calls = 0;
    write::setMarkupObserver([&](int, const write::MarkupCounts &) { ++calls; });
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("export.pdf")); });
    QVERIFY(w.exportPdf());
    QVERIFY(calls >= 1);
    // The Print to PDF of the page follows the same choice.
    calls = 0;
    w.findChild<QComboBox *>(QStringLiteral("printMarkup"))->setCurrentIndex(1);
    const QByteArray plain = printToPdf(w, dir.filePath(QStringLiteral("plain.pdf")), [](QWidget *) {});
    QVERIFY(!plain.isEmpty());
    QCOMPARE(calls, 0);
    const QByteArray marked = printToPdf(w, dir.filePath(QStringLiteral("marked.pdf")), [](QWidget *page) { page->findChild<QComboBox *>(QStringLiteral("printMarkup"))->setCurrentIndex(0); });
    QVERIFY(!marked.isEmpty());
    QVERIFY(calls >= 1);   // (the marks of the page it was made from were drawn)
}

namespace {
// A paragraph whose one field has a long code and a short result, and a text box that floats beside the words (square wrap) with words of its own.
QByteArray fieldAndBoxBody(bool withField, bool withBox, bool boxTable = false)
{
    const QByteArray codeWords = QByteArray("codewords ").repeated(25);
    QByteArray body = "<w:p><w:r><w:t xml:space=\"preserve\">start </w:t></w:r>";
    if (withBox)
        body += "<w:r><w:drawing xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" "
                "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"><wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"margin\"><wp:posOffset>3000000</wp:posOffset></wp:positionH>"
                "<wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV><wp:extent cx=\"1800000\" cy=\"1800000\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>"
                "<wp:wrapSquare wrapText=\"bothSides\"/><wp:docPr id=\"7\" name=\"Box\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp>"
                "<wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1800000\" cy=\"1800000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"
                "<a:solidFill><a:srgbClr val=\"00B8FF\"/></a:solidFill></wps:spPr><wps:txbx><w:txbxContent><w:p><w:r><w:t>boxedwords</w:t></w:r></w:p>" + QByteArray(boxTable ? "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblBorders><w:top w:val=\"single\" w:sz=\"8\"/><w:left w:val=\"single\" w:sz=\"8\"/><w:bottom w:val=\"single\" w:sz=\"8\"/><w:right w:val=\"single\" w:sz=\"8\"/></w:tblBorders></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>cellwords</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>" : "") + "</w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp>"
                "</a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
    body += "<w:r><w:t xml:space=\"preserve\"> " + QByteArray("plainwords ").repeated(withBox ? 400 : 3) + "end</w:t></w:r></w:p>";
    // (sixty paragraphs of one field each, with a code of a few hundred letters and a short result: the codes are pages long, the results a few lines)
    for (int i = 0; withField && i < 60; ++i)
        body += "<w:p><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> QUOTE \"" + codeWords + "\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>"
                "<w:r><w:t>RESULTWORD</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r></w:p>";
    return body;
}
struct PrintedPages {
    QString text;
    int pages = -1;
    QVector<int> lines;   // the lines of the body on each page, as it was laid out when drawn
};
// Prints to a PDF file with the choices and reads it back (pages -1 when nothing was made).
PrintedPages printedWith(WriteWindow &w, const QString &path, const WriteOutputOptions &choices)
{
    PrintedPages out;
    w.setSavePathChooser([&](const QString &, const QString &) { return path; });
    const ObserverGuard observer;
    write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &) { out.lines << int(w.document()->pager().lines(page.number - 1).size()); });
    WriteOutputOptions o = choices;
    o.toFile = true;
    QFile::remove(path);
    const bool ok = w.printOutput(o);
    write::setPaintObserver(nullptr);
    QFile f(path);
    if (!ok || !f.open(QIODevice::ReadOnly)) return out;
    const jp::PdfDocument doc(f.readAll());
    if (!doc.isValid()) return out;
    out.pages = doc.pageCount();
    for (int i = 0; i < doc.pageCount(); ++i) out.text += doc.text(i);
    return out;
}
} // namespace

// Field codes: on, the printed pages and the preview show each field's code in place of its result and are laid out for it (the page count is the codes'); the document is not changed.
void WriteTests::fieldCodesPrintInPlaceOfTheirResultsAndTheDocumentIsNotChanged()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocx(fieldAndBoxBody(true, false), kStyles)), QString());
    w.view()->paginateAll();
    const QByteArray before = w.document()->toDocx();
    WriteOutputOptions off, on;
    off.fieldCodes = false;
    on.fieldCodes = true;
    const PrintedPages results = printedWith(w, dir.filePath(QStringLiteral("off.pdf")), off);
    const PrintedPages codes = printedWith(w, dir.filePath(QStringLiteral("on.pdf")), on);
    QVERIFY(results.pages >= 1 && codes.pages >= 1);
    QVERIFY(results.text.contains(QStringLiteral("RESULTWORD")) && !results.text.contains(QStringLiteral("codewords")));
    QVERIFY2(codes.text.contains(QStringLiteral("codewords")) && !codes.text.contains(QStringLiteral("RESULTWORD")), qPrintable(QStringLiteral("%1 pages: %2").arg(codes.pages).arg(codes.text.left(300))));
    // The pages are laid out for the codes: more of them, and the count (and the preview) says so.
    QVERIFY2(codes.pages > results.pages, qPrintable(QStringLiteral("%1 against %2; %3 letters, lines %4 against %5; count %6").arg(codes.pages).arg(results.pages).arg(codes.text.size()).arg(codes.lines.value(0)).arg(results.lines.value(0)).arg(w.outputPageCount(on))));
    QCOMPARE(w.outputPageCount(on), codes.pages);
    QCOMPARE(w.outputPageCount(off), results.pages);
    QVERIFY(w.outputPageImage(on, 0, 300) != w.outputPageImage(off, 0, 300));
    // Not set: the fields are shown as the window shows them (as Export to PDF has them).
    const WriteOutputOptions fresh;
    QVERIFY(!fresh.fieldCodes.has_value());
    QCOMPARE(w.outputPageCount(fresh), results.pages);
    // The document is as it was: no codes shown in the window, nothing changed, nothing to undo.
    QVERIFY(!w.document()->allFieldCodesShown());
    QVERIFY(w.document()->shownFieldCodes().isEmpty());
    QVERIFY(!w.document()->isModified());
    QVERIFY(!w.document()->canUndo());
    QCOMPARE(w.document()->toDocx(), before);
    // A window that shows the codes keeps showing them after a job that prints the results, and the job gets the results.
    w.document()->setFieldCodes(true, {});
    const PrintedPages shownOnScreen = printedWith(w, dir.filePath(QStringLiteral("screen.pdf")), off);
    QCOMPARE(shownOnScreen.pages, results.pages);
    QVERIFY(shownOnScreen.text.contains(QStringLiteral("RESULTWORD")));
    QVERIFY(w.document()->allFieldCodesShown());
    QVERIFY(!w.document()->isModified());
}

namespace {
// Three pages (page breaks), with a footer that says how many pages the document has.
std::unique_ptr<write::WriteDoc> threePagesDoc()
{
    const QByteArray body = "<w:p><w:r><w:t>bodyone</w:t></w:r></w:p><w:p><w:pPr><w:pageBreakBefore/></w:pPr><w:r><w:t>bodytwo</w:t></w:r></w:p><w:p><w:pPr><w:pageBreakBefore/></w:pPr><w:r><w:t>bodythree</w:t></w:r></w:p>";
    const QByteArray sect = "<w:sectPr><w:footerReference w:type=\"default\" r:id=\"rIdfooter1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
    const QByteArray footer = headerPart("ftr", {"<w:r><w:t xml:space=\"preserve\">Count </w:t></w:r><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText> NUMPAGES </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"});
    return open(makeDocxWithParts(body, sect, {{QStringLiteral("/word/footer1.xml"), footer}}));
}
// The text of each page of a PDF.
QStringList pageTexts(const QByteArray &bytes)
{
    QStringList out;
    const jp::PdfDocument doc(bytes);
    for (int i = 0; doc.isValid() && i < doc.pageCount(); ++i) out << doc.text(i);
    return out;
}
} // namespace

// Document properties: on, one more page follows the last, headed with the file's name and listing the properties that have a value; the pages before it are as they were, and the document's
// own count (a field in the body) is not changed. The preview has the page too, and the document is not changed.
void WriteTests::documentPropertiesPrintOnAPageAfterTheLastAndNothingElseMoves()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(threePagesDoc(), dir.filePath(QStringLiteral("Quarterly.docx")));
    office::PackageProps props = w.document()->packageProps();
    props.title = QStringLiteral("Plan of Titles");
    props.creator = QStringLiteral("Ada Lovelace");
    props.comments = QStringLiteral("remark ").repeated(400);
    w.document()->setPackageProps(props);
    w.document()->setModified(false);
    w.view()->paginateAll();
    const QByteArray before = w.document()->toDocx();
    WriteOutputOptions off, on;
    on.docProperties = true;
    QVERIFY(!off.docProperties);
    printedWith(w, dir.filePath(QStringLiteral("off.pdf")), off);
    printedWith(w, dir.filePath(QStringLiteral("on.pdf")), on);
    QFile offFile(dir.filePath(QStringLiteral("off.pdf"))), onFile(dir.filePath(QStringLiteral("on.pdf")));
    QVERIFY(offFile.open(QIODevice::ReadOnly) && onFile.open(QIODevice::ReadOnly));
    const QStringList without = pageTexts(offFile.readAll()), with = pageTexts(onFile.readAll());
    QCOMPARE(without.size(), 3);
    QVERIFY2(with.size() >= 4, qPrintable(QString::number(with.size())));
    // The document's pages are the same either way, and its count is its own (3), not the job's.
    for (int i = 0; i < 3; ++i) QCOMPARE(with[i], without[i]);
    QVERIFY2(without[0].contains(QStringLiteral("Count 3")) && with[2].contains(QStringLiteral("Count 3")), qPrintable(without[0]));
    for (const QString &page : without) QVERIFY(!page.contains(QStringLiteral("Ada Lovelace")) && !page.contains(QStringLiteral("Plan of Titles")));
    // After them: the file's name, the properties with a value (and the long one wrapped over the page, or more), and none that has no value.
    const QString last = with.mid(3).join(QLatin1Char('\n'));
    QVERIFY2(last.contains(QStringLiteral("Quarterly")) && last.contains(QStringLiteral("Plan of Titles")) && last.contains(QStringLiteral("Ada Lovelace")), qPrintable(last.left(400)));
    QVERIFY(last.contains(QStringLiteral("Title")) && last.contains(QStringLiteral("Author")) && last.contains(QStringLiteral("Pages")) && last.contains(QStringLiteral("Words")));
    QVERIFY(last.count(QStringLiteral("remark")) >= 300);
    QVERIFY(!last.contains(QStringLiteral("Keywords")) && !last.contains(QStringLiteral("Subject")));
    QVERIFY(!last.contains(QStringLiteral("Count")) && !last.contains(QStringLiteral("bodyone")));
    // The preview has the page too (and not without the choice), and the pages before are the same pictures.
    QCOMPARE(w.outputPageCount(off), 3);
    QCOMPARE(w.outputPageCount(on), with.size());
    QVERIFY(w.outputPageImage(off, 3, 300).isNull());
    const QImage extra = w.outputPageImage(on, 3, 300);
    QVERIFY(!extra.isNull());
    QVERIFY(w.outputPageSize(on, 3).width() > 0);
    QVERIFY(w.outputPageImage(on, 0, 300) == w.outputPageImage(off, 0, 300));
    // The document is as it was.
    QVERIFY(!w.document()->isModified());
    QVERIFY(!w.document()->canUndo());
    QCOMPARE(w.document()->toDocx(), before);
    QCOMPARE(w.document()->packageProps().title, QStringLiteral("Plan of Titles"));
    // Export to PDF is not changed by it.
    QString why;
    const QByteArray exported = w.pdfBytes({0, 1, 2}, &why, false);
    QCOMPARE(pageTexts(exported).size(), 3);
}

// The Print page has Document properties (off at first), keeps it in the settings, and its Save as PDF follows it.
void WriteTests::thePrintPageKeepsDocumentProperties()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(threePagesDoc(), dir.filePath(QStringLiteral("Quarterly.docx")));
    office::PackageProps props = w.document()->packageProps();
    props.creator = QStringLiteral("Ada Lovelace");
    w.document()->setPackageProps(props);
    w.document()->setModified(false);
    w.view()->paginateAll();
    w.resize(1300, 1100);
    w.show();
    auto page = [&]() {
        w.act("file.print")->trigger();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    page();
    auto *box = w.findChild<QCheckBox *>(QStringLiteral("printDocProperties"));
    QVERIFY(box);
    QVERIFY(!box->isChecked());
    QCOMPARE(box->text(), QStringLiteral("Document properties"));
    const QByteArray plain = printToPdf(w, dir.filePath(QStringLiteral("plain.pdf")), [](QWidget *) {});
    QCOMPARE(pageTexts(plain).size(), 3);
    page();
    w.findChild<QCheckBox *>(QStringLiteral("printDocProperties"))->setChecked(true);
    QCOMPARE(Settings::get().value(write::printDocPropertiesKey()).toBool(), true);
    // A page opened again has what was chosen, and its Save as PDF has the page.
    page();
    QVERIFY(w.findChild<QCheckBox *>(QStringLiteral("printDocProperties"))->isChecked());
    const QByteArray chosen = printToPdf(w, dir.filePath(QStringLiteral("chosen.pdf")), [](QWidget *) {});
    const QStringList texts = pageTexts(chosen);
    QCOMPARE(texts.size(), 4);
    QVERIFY(texts.last().contains(QStringLiteral("Ada Lovelace")));
    QVERIFY(!w.document()->isModified());
}

namespace {
// A document under review with a second reviewer's insertion on a later page.
QByteArray bobsInsertion()
{
    return paragraphs(150) + "<w:p><w:r><w:t>Late words. </w:t></w:r><w:ins w:id=\"7\" w:author=\"Bob\" w:date=\"2020-02-02T00:00:00Z\"><w:r><w:t>bobsaddition</w:t></w:r></w:ins></w:p>";
}
} // namespace

// List of Markup: only a list of the changes and comments prints, in place of the document's pages, with the page, the kind, the person, the date, and the words of each.
void WriteTests::listOfMarkupPrintsOnlyAListOfTheChangesAndComments()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    ReviewedWindow r(bobsInsertion());
    WriteWindow &w = r.w;
    office::PackageProps props = w.document()->packageProps();
    props.creator = QStringLiteral("Ada Lovelace");
    w.document()->setPackageProps(props);
    w.document()->setModified(false);
    const QByteArray before = w.document()->toDocx();
    const bool couldUndo = w.document()->canUndo();
    WriteOutputOptions normal, list;
    list.markupList = true;
    const PrintedPages body = printedWith(w, dir.filePath(QStringLiteral("body.pdf")), normal);
    const PrintedPages listed = printedWith(w, dir.filePath(QStringLiteral("list.pdf")), list);
    QVERIFY(body.pages >= 3);
    QVERIFY(body.text.contains(QStringLiteral("Kept words stay")));
    QVERIFY(listed.pages >= 1 && listed.pages < body.pages);
    // Each kind, person, and what was said; none of the document's own words.
    for (const QString &word : {QStringLiteral("Inserted"), QStringLiteral("Deleted"), QStringLiteral("Comment"), QStringLiteral("Ann"), QStringLiteral("Bob"), QStringLiteral("Please check"),
                                QStringLiteral("added words"), QStringLiteral("removed words"), QStringLiteral("bobsaddition"), QStringLiteral("Page 1"), QLocale().toString(QDateTime(QDate(2020, 2, 2), QTime(0, 0), QTimeZone::UTC).toLocalTime().date(), QLocale::ShortFormat)})
        QVERIFY2(listed.text.contains(word), qPrintable(word + QStringLiteral(" / ") + listed.text.left(600)));
    QVERIFY2(!listed.text.contains(QStringLiteral("Kept words stay")) && !listed.text.contains(QStringLiteral("Late words")) && !listed.text.contains(QStringLiteral("Count")), qPrintable(listed.text.left(600)));
    QVERIFY(listed.text.contains(QChar(0x2026)));   // (the long deleted words are cut)
    // Bob's is on a later page than the first.
    QVERIFY(listed.text.indexOf(QStringLiteral("Page 1")) < listed.text.indexOf(QStringLiteral("bobsaddition")));
    const QRegularExpressionMatch bobs = QRegularExpression(QStringLiteral("Page (\\d+),\\s*Inserted,\\s*Bob")).match(listed.text);
    QVERIFY2(bobs.hasMatch() && bobs.captured(1).toInt() >= 2, qPrintable(listed.text.left(600)));
    // In document order: Ann's insertion, then her deletion, then Bob's.
    QVERIFY(listed.text.indexOf(QStringLiteral("added words")) < listed.text.indexOf(QStringLiteral("removed words")) && listed.text.indexOf(QStringLiteral("removed words")) < listed.text.indexOf(QStringLiteral("bobsaddition")));
    // The preview counts the list's pages, and draws them.
    QCOMPARE(w.outputPageCount(list), listed.pages);
    QCOMPARE(w.outputPageCount(normal), body.pages);
    QVERIFY(!w.outputPageImage(list, 0, 300).isNull());
    QVERIFY(w.outputPageImage(list, listed.pages, 300).isNull());
    // With Document properties on, the properties page follows the list.
    WriteOutputOptions both = list;
    both.docProperties = true;
    const PrintedPages withProps = printedWith(w, dir.filePath(QStringLiteral("both.pdf")), both);
    QCOMPARE(withProps.pages, listed.pages + 1);
    QVERIFY(withProps.text.contains(QStringLiteral("Ada Lovelace")) && withProps.text.indexOf(QStringLiteral("bobsaddition")) < withProps.text.indexOf(QStringLiteral("Ada Lovelace")));
    // Export to PDF is as it was (the document's pages), and the document is not changed.
    QString why;
    QVERIFY(pageTexts(w.pdfBytes({0, 1}, &why, false)).size() == 2);
    QVERIFY(!w.document()->isModified());
    QCOMPARE(w.document()->canUndo(), couldUndo);
    QCOMPARE(w.document()->toDocx(), before);
}

// A document with no changes and no comments prints one page that says so.
void WriteTests::listOfMarkupOfADocumentWithNoMarkupSaysSo()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(threePagesDoc(), QString());
    w.document()->setModified(false);
    w.view()->paginateAll();
    WriteOutputOptions list;
    list.markupList = true;
    const PrintedPages listed = printedWith(w, dir.filePath(QStringLiteral("list.pdf")), list);
    QCOMPARE(listed.pages, 1);
    QVERIFY2(listed.text.contains(QStringLiteral("no tracked changes or comments")), qPrintable(listed.text));
    QVERIFY(!listed.text.contains(QStringLiteral("bodyone")));
    QCOMPARE(w.outputPageCount(list), 1);
    QVERIFY(!w.document()->isModified());
}

// The list stops at kMostMarkupListed entries and ends with a line that says more were left out.
void WriteTests::listOfMarkupLeavesOutEntriesPastTheLimitAndSaysSo()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    // (Ann's insertion, her deletion, and a comment, then one more than the limit leaves room for, each an insertion of Bob's)
    QByteArray many = "<w:p>";
    for (int i = 0; i < write::kMostMarkupListed; ++i)
        many += "<w:ins w:id=\"" + QByteArray::number(100 + i) + "\" w:author=\"Bob\" w:date=\"2020-02-02T00:00:00Z\"><w:r><w:t>capins</w:t></w:r></w:ins><w:r><w:t> x </w:t></w:r>";
    many += "</w:p>";
    ReviewedWindow r(many);
    WriteWindow &w = r.w;
    WriteOutputOptions list;
    list.markupList = true;
    const PrintedPages listed = printedWith(w, dir.filePath(QStringLiteral("list.pdf")), list);
    QVERIFY(listed.pages > 5);
    QCOMPARE(listed.text.count(QStringLiteral("capins")), write::kMostMarkupListed - 3);   // (the comment, and Ann's two, come first)
    QVERIFY(listed.text.contains(QStringLiteral("were left out")));
    QVERIFY(w.outputPageCount(list) == listed.pages);
}

// The Print page has List of Markup as a third choice of the markup box, keeps it in the setting, and its Save as PDF follows it; a setting kept as yes or no is read as before.
void WriteTests::thePrintPageKeepsListOfMarkup()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    ReviewedWindow r;
    WriteWindow &w = r.w;
    w.resize(1300, 1100);
    w.show();
    auto page = [&]() {
        w.act("file.print")->trigger();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return w.findChild<QComboBox *>(QStringLiteral("printMarkup"));
    };
    QComboBox *box = page();
    QVERIFY(box);
    QCOMPARE(box->count(), 3);
    QCOMPARE(box->itemText(2), QStringLiteral("List of Markup"));
    QCOMPARE(box->currentData().toInt(), 1);
    box->setCurrentIndex(2);
    QCOMPARE(Settings::get().value(write::printMarkupKey()).toInt(), write::kMarkupList);
    box = page();
    QCOMPARE(box->currentData().toInt(), write::kMarkupList);
    const QByteArray chosen = printToPdf(w, dir.filePath(QStringLiteral("chosen.pdf")), [](QWidget *) {});
    const QString text = pageTexts(chosen).join(QLatin1Char('\n'));
    QVERIFY2(text.contains(QStringLiteral("Please check")) && !text.contains(QStringLiteral("Kept words stay")), qPrintable(text.left(300)));
    // The yes and no it used to keep.
    Settings::get().setValue(write::printMarkupKey(), false);
    QCOMPARE(page()->currentData().toInt(), 0);
    Settings::get().setValue(write::printMarkupKey(), true);
    QCOMPARE(page()->currentData().toInt(), 1);
    QCOMPARE(write::printMarkupChoice(QVariant()), 1);
    QCOMPARE(write::printMarkupChoice(QStringLiteral("false")), 0);
    QCOMPARE(write::printMarkupChoice(QStringLiteral("2")), write::kMarkupList);
}

// Drawings: off, the shapes, text boxes, and pictures that float are left out of the pages and the preview, while the text is laid out round them as before (the same lines and pages).
void WriteTests::drawingsOffLeavesFloatingObjectsOutAndKeepsTheTextWhereItWas()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocx(fieldAndBoxBody(false, true), kStyles)), QString());
    w.view()->paginateAll();
    WriteOutputOptions on, off;
    off.drawings = false;
    QVERIFY(on.drawings);   // (on unless it is turned off)
    const PrintedPages with = printedWith(w, dir.filePath(QStringLiteral("with.pdf")), on);
    const PrintedPages without = printedWith(w, dir.filePath(QStringLiteral("without.pdf")), off);
    QVERIFY(with.pages >= 1 && without.pages >= 1);
    QVERIFY2(with.text.contains(QStringLiteral("boxedwords")), "the text box is not printed");
    QVERIFY2(!without.text.contains(QStringLiteral("boxedwords")), "the text box is printed");
    QVERIFY(with.text.contains(QStringLiteral("plainwords")) && without.text.contains(QStringLiteral("plainwords")));
    // The words are where they were: the same pages, the same lines on each, and the text beside the box is as wrapped as it was.
    QCOMPARE(without.pages, with.pages);
    QCOMPARE(without.lines, with.lines);
    QVERIFY(with.lines.value(0) > 3);
    QCOMPARE(without.text.count(QStringLiteral("plainwords")), with.text.count(QStringLiteral("plainwords")));
    // The preview: the box is in the picture of the page when drawings are on, and not when they are off; the count is the same.
    QCOMPARE(w.outputPageCount(off), w.outputPageCount(on));
    const QImage shown = w.outputPageImage(on, 0, 400), left = w.outputPageImage(off, 0, 400);
    QVERIFY(!shown.isNull() && shown.size() == left.size());
    QVERIFY(shown != left);
    auto blue = [](const QImage &img) {
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) n += qBlue(img.pixel(x, y)) > 200 && qRed(img.pixel(x, y)) < 60;
        return n;
    };
    QVERIFY2(blue(shown) > 200 && blue(left) == 0, qPrintable(QStringLiteral("%1 and %2 pixels").arg(blue(shown)).arg(blue(left))));
    // Asked for again with them on, the box is back (what was left out was only set aside), in the preview and in a file.
    QVERIFY(w.outputPageImage(on, 0, 400) == shown);
    const PrintedPages again = printedWith(w, dir.filePath(QStringLiteral("again.pdf")), on);
    QVERIFY(again.text.contains(QStringLiteral("boxedwords")));
    QVERIFY(!w.document()->isModified());
}

// Drawings off leaves out a table inside a floating text box too (a table is drawn apart from the page's items): its words are in neither the file nor the preview, and are there with Drawings on.
void WriteTests::drawingsOffLeavesOutATableInAFloatingTextBox()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocx(fieldAndBoxBody(false, true, true), kStyles)), QString());
    w.view()->paginateAll();
    WriteOutputOptions on, off;
    off.drawings = false;
    const PrintedPages with = printedWith(w, dir.filePath(QStringLiteral("with.pdf")), on);
    const PrintedPages without = printedWith(w, dir.filePath(QStringLiteral("without.pdf")), off);
    QVERIFY(with.pages >= 1 && without.pages >= 1);
    QVERIFY2(with.text.contains(QStringLiteral("cellwords")), "the table in the box is not printed with Drawings on");
    QVERIFY2(!without.text.contains(QStringLiteral("cellwords")), "the table in the box is printed");
    QVERIFY2(!without.text.contains(QStringLiteral("boxedwords")), "the box is printed");
    QVERIFY(without.text.contains(QStringLiteral("plainwords")));
    // The preview with Drawings off is the page of the same document whose box has no table, drawings off too: nothing of the table (its lines, its words) is in it.
    const QImage shown = w.outputPageImage(on, 0, 400), left = w.outputPageImage(off, 0, 400);
    QVERIFY(!shown.isNull() && shown.size() == left.size());
    QVERIFY(shown != left);
    WriteWindow bare;
    bare.setDocument(open(makeDocx(fieldAndBoxBody(false, true, false), kStyles)), QString());
    bare.view()->paginateAll();
    QVERIFY(bare.outputPageImage(off, 0, 400) == left);
    const PrintedPages again = printedWith(w, dir.filePath(QStringLiteral("again.pdf")), on);
    QVERIFY(again.text.contains(QStringLiteral("cellwords")));
}

// The Print page has Field codes (off at first) and Drawings (on at first), keeps them in the settings, and its Save as PDF follows them.
void WriteTests::thePrintPageKeepsFieldCodesAndDrawings()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(makeDocx(fieldAndBoxBody(true, true), kStyles)), QString());
    w.view()->paginateAll();
    w.resize(1300, 1100);
    w.show();
    auto page = [&]() {
        w.act("file.print")->trigger();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    page();
    auto *codes = w.findChild<QCheckBox *>(QStringLiteral("printFieldCodes"));
    auto *drawings = w.findChild<QCheckBox *>(QStringLiteral("printDrawings"));
    QVERIFY(codes && drawings);
    QVERIFY(!codes->isChecked());
    QVERIFY(drawings->isChecked());
    QCOMPARE(codes->text(), QStringLiteral("Field codes"));
    QCOMPARE(drawings->text(), QStringLiteral("Drawings"));
    codes->setChecked(true);
    drawings->setChecked(false);
    QCOMPARE(Settings::get().value(write::printFieldCodesKey()).toBool(), true);
    QCOMPARE(Settings::get().value(write::printDrawingsKey()).toBool(), false);
    // A page opened again has what was chosen.
    page();
    QVERIFY(w.findChild<QCheckBox *>(QStringLiteral("printFieldCodes"))->isChecked());
    QVERIFY(!w.findChild<QCheckBox *>(QStringLiteral("printDrawings"))->isChecked());
    // The page's own Save as PDF has the codes and not the box.
    const QByteArray chosen = printToPdf(w, dir.filePath(QStringLiteral("chosen.pdf")), [](QWidget *) {});
    const jp::PdfDocument made(chosen);
    QVERIFY(made.isValid());
    QString text;
    for (int i = 0; i < made.pageCount(); ++i) text += made.text(i);
    QVERIFY(text.contains(QStringLiteral("codewords")) && !text.contains(QStringLiteral("RESULTWORD")));
    QVERIFY(!text.contains(QStringLiteral("boxedwords")));
    // And with both turned the other way, the results and the box.
    const QByteArray plain = printToPdf(w, dir.filePath(QStringLiteral("plain.pdf")), [](QWidget *p) {
        p->findChild<QCheckBox *>(QStringLiteral("printFieldCodes"))->setChecked(false);
        p->findChild<QCheckBox *>(QStringLiteral("printDrawings"))->setChecked(true);
    });
    const jp::PdfDocument second(plain);
    QVERIFY(second.isValid());
    text.clear();
    for (int i = 0; i < second.pageCount(); ++i) text += second.text(i);
    QVERIFY(text.contains(QStringLiteral("RESULTWORD")) && !text.contains(QStringLiteral("codewords")));
    QVERIFY(text.contains(QStringLiteral("boxedwords")));
    // Export to PDF is not the Print page's: it is as it was whatever was kept.
    const WriteOutputOptions fresh;
    QVERIFY(!fresh.fieldCodes.has_value());
    QVERIFY(fresh.drawings);
}

// In a tagged PDF the change bars, the balloons, and the "+N more" note are decoration: marked as an Artifact, never as the content of a structure element, so a screen reader does not read them.
void WriteTests::theMarksOfReviewAreArtifactsInATaggedPdf()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    ReviewedWindow r;
    WriteWindow &w = r.w;
    for (int i = 0; i < 300; ++i) {
        QTextCursor c(w.document()->story());
        c.setPosition(0);
        c.setPosition(4, QTextCursor::KeepAnchor);
        QVERIFY(addComment(*w.document(), c, QStringLiteral("Remark %1").arg(i)) >= 0);
    }
    w.document()->pager().invalidateFrom(0);
    w.view()->paginateAll();
    QString target;
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    const MarkupGuard guard;
    write::MarkupCounts drawn;
    write::setMarkupObserver([&](int, const write::MarkupCounts &counts) { drawn.bars += counts.bars; drawn.comments += counts.comments; drawn.more += counts.more; });
    QByteArray bytes[2];
    for (const bool markup : {false, true}) {
        target = dir.filePath(markup ? QStringLiteral("marked.pdf") : QStringLiteral("plain.pdf"));
        WriteOutputOptions o;
        o.pdfTags = true;
        o.markup = markup;
        QVERIFY(w.exportPdfPages(o));
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        bytes[markup] = f.readAll();
        QVERIFY(bytes[markup].contains("/StructTreeRoot"));
    }
    QVERIFY(drawn.bars > 0 && drawn.comments > 0 && drawn.more > 0);   // (the bars, the balloons, and the note were drawn)
    // What is in a structure element, and what is an Artifact, on the pages of each file.
    auto count = [](const QByteArray &pdf, const char *what) {
        int n = 0;
        for (const QByteArray &c : pdfcheck::pageContents(pdf)) n += int(c.count(what));
        return n;
    };
    QVERIFY2(count(bytes[true], "/Artifact") > count(bytes[false], "/Artifact"), "the marks are not marked as an Artifact");
    QCOMPARE(count(bytes[true], "/MCID"), count(bytes[false], "/MCID"));   // (no structure element has a mark as its content)
    for (const QByteArray &pdf : bytes) {
        QCOMPARE(pdfcheck::structureProblems(pdf), QString());
        for (const QByteArray &c : pdfcheck::pageContents(pdf)) QCOMPARE(pdfcheck::drawnOutsideMarkedContent(c), 0);
    }
}

// Save as PDF keeps what it always had, whatever the Print page has kept: the page's color, and the changes as the screen shows them.
void WriteTests::saveAsPdfIsNotChangedByWhatThePrintPageKept()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    ReviewedWindow r(QByteArray("<w:p><w:r><w:rPr><w:vanish/></w:rPr><w:t>hiddensecretwords</w:t></w:r></w:p>"));
    WriteWindow &w = r.w;
    w.document()->flow().pageColor = QColor(0x00, 0xb8, 0xff);
    w.document()->pager().invalidateFrom(0);
    w.view()->paginateAll();
    QString target = dir.filePath(QStringLiteral("base.pdf"));
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    const MarkupGuard guard;
    const ObserverGuard observer;
    int marked = 0, colored = 0, lines = 0;
    write::MarkupCounts counts;
    write::setMarkupObserver([&](int, const write::MarkupCounts &c) { ++marked; counts.bars += c.bars; counts.comments += c.comments; counts.deletions += c.deletions; counts.carets += c.carets; counts.more += c.more; });
    write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &) {
        for (const auto &item : page.doc->pages[0]->items) colored += item->id.startsWith(QLatin1String("flow-page-color-"));
        lines = int(w.document()->pager().lines(0).size());
    });
    auto textOf = [&] {
        QFile f(target);
        return f.open(QIODevice::ReadOnly) ? PdfDocument::shared(f.readAll())->text(0) : QString();
    };
    // The export before the Print page kept anything.
    QVERIFY(w.exportPdf());
    const int baseLines = lines, baseMarked = marked;
    const write::MarkupCounts baseCounts = counts;
    const QString baseText = textOf();
    QVERIFY(baseMarked >= 1 && baseCounts.bars + baseCounts.comments + baseCounts.deletions > 0);
    QVERIFY(!baseText.isEmpty() && !baseText.contains(QStringLiteral("hiddensecretwords")));
    // Then the Print page keeps no markup, no background, and hidden text on: the export is the same.
    Settings::get().setValue(write::printMarkupKey(), false);
    Settings::get().setValue(write::printBackgroundKey(), false);
    Settings::get().setValue(write::printHiddenKey(), true);
    marked = colored = 0;
    counts = write::MarkupCounts();
    target = dir.filePath(QStringLiteral("save.pdf"));
    QVERIFY(w.exportPdf());
    QVERIFY2(marked >= 1, "the changes are not as the screen shows them");
    QCOMPARE(marked, baseMarked);
    QCOMPARE(counts.bars, baseCounts.bars);
    QCOMPARE(counts.comments, baseCounts.comments);
    QCOMPARE(counts.deletions, baseCounts.deletions);
    QCOMPARE(counts.carets, baseCounts.carets);
    QCOMPARE(counts.more, baseCounts.more);
    QCOMPARE(colored, 1);
    QCOMPARE(lines, baseLines);
    QVERIFY(lines > 1);
    // (hidden text stays out of the export: the Print page's choice is for printing)
    const QString text = textOf();
    QVERIFY(!text.contains(QStringLiteral("hiddensecretwords")));
    QCOMPARE(text, baseText);
}

// The Print page counts the pages of the printed view: a document whose changes make more pages when they are shown has the pages of the view that is chosen, in the count, the range, and the preview.
void WriteTests::thePrintPageCountsThePagesOfThePrintedView()
{
    const PrintKeysGuard keys;
    const QByteArray stamp = " w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"";
    const QByteArray breakPara = "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
    const QByteArray body = "<w:p><w:r><w:t>one</w:t></w:r></w:p>" + breakPara + "<w:p><w:r><w:t>two</w:t></w:r></w:p>" + breakPara
                            + "<w:p><w:del w:id=\"2\"" + stamp + "><w:r><w:delText>" + QByteArray("removed words go on and on. ").repeated(900) + "</w:delText></w:r></w:del><w:r><w:t>end</w:t></w:r></w:p>";
    WriteWindow w;
    w.setDocument(open(makeDocx(body, kStyles)), QString());
    w.setReviewView(WriteWindow::ReviewView::AllMarkup);
    w.view()->paginateAll();
    w.resize(1300, 1100);
    WriteOutputOptions with, without;
    without.markup = false;
    const int shown = w.outputPageCount(with), accepted = w.outputPageCount(without);
    QVERIFY2(shown > accepted && accepted == 3, qPrintable(QStringLiteral("%1 against %2").arg(shown).arg(accepted)));
    // A page that only the markup has is no page of the printed view.
    without.range = WriteOutputOptions::Range::Pages;
    without.pages = QString::number(shown);
    QVERIFY(w.outputPages(without).isEmpty());
    with.range = WriteOutputOptions::Range::Pages;
    with.pages = QString::number(shown);
    QCOMPARE(w.outputPages(with), (QVector<int>{shown - 1}));
    QVERIFY(w.outputPageImage(without, shown - 1, 200).isNull());
    // The page says the count of the choice.
    w.act("file.print")->trigger();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    auto *label = w.findChild<QLabel *>(QStringLiteral("printPage"));
    QTRY_COMPARE(label->text(), QStringLiteral("Page 1 of %1").arg(shown));
    w.findChild<QComboBox *>(QStringLiteral("printMarkup"))->setCurrentIndex(1);
    QTRY_COMPARE(label->text(), QStringLiteral("Page 1 of %1").arg(accepted));
    w.findChild<QRadioButton *>(QStringLiteral("printRangePages"))->click();
    w.findChild<QLineEdit *>(QStringLiteral("printRangeText"))->setText(QString::number(shown));
    QTRY_VERIFY(!w.findChild<QPushButton *>(QStringLiteral("printButton"))->isEnabled());
}

// The pages of the printed view are asked for again when the caret moves: "Current page" is the page the caret is on, and the page sizes are the printed view's own.
void WriteTests::thePrintedViewFollowsTheCaretAndSizesItsOwnPages()
{
    const PrintKeysGuard keys;
    const QByteArray stamp = " w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"";
    const QByteArray breakPara = "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
    const QByteArray body = "<w:p><w:r><w:t>one</w:t></w:r></w:p>" + breakPara
                            + "<w:p><w:pPr><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr></w:pPr><w:r><w:t>two</w:t></w:r></w:p>"
                            + "<w:p><w:del w:id=\"2\"" + stamp + "><w:r><w:delText>" + QByteArray("removed words go on and on. ").repeated(900) + "</w:delText></w:r></w:del><w:r><w:t>end</w:t></w:r></w:p>"
                            + "<w:sectPr><w:pgSz w:w=\"15840\" w:h=\"12240\" w:orient=\"landscape\"/></w:sectPr>";
    WriteWindow w;
    w.setDocument(open(makeDocx(body, kStyles)), QString());
    w.setReviewView(WriteWindow::ReviewView::AllMarkup);
    w.view()->paginateAll();
    w.resize(1300, 1100);
    WriteOutputOptions with, without;
    without.markup = false;
    with.range = without.range = WriteOutputOptions::Range::Current;
    const int shown = w.outputPageCount(with);
    QCOMPARE(w.outputPageCount(without), 3);
    QVERIFY(shown > 3);
    // The pages' sizes are the printed view's: the last page of each is in the landscape section, and the markup's extra pages are no pages of the other.
    QVERIFY(w.outputPageSize(with, shown - 1).width() > w.outputPageSize(with, shown - 1).height());
    QVERIFY(w.outputPageSize(without, 2).width() > w.outputPageSize(without, 2).height());
    QVERIFY(w.outputPageSize(without, 1).width() < w.outputPageSize(without, 1).height());
    QVERIFY(w.outputPageSize(without, shown - 1).isEmpty());
    // "Current page" follows the caret, for each view (the view asked for again and again: the pages are kept between the asks).
    for (const bool markup : {false, true}) {
        const WriteOutputOptions &options = markup ? with : without;
        const int last = markup ? shown - 1 : 2;
        w.view()->cursor().setPosition(0);
        QCOMPARE(w.outputPages(options), (QVector<int>{0}));
        w.view()->cursor().setPosition(w.document()->story()->characterCount() - 1);
        QCOMPARE(w.outputPages(options), (QVector<int>{last}));
        w.view()->cursor().setPosition(0);
        QCOMPARE(w.outputPages(options), (QVector<int>{0}));
    }
}

// The preview does not lay the document out again for each repaint: with the choices as they were, the layouts are not counted again.
void WriteTests::thePrintPreviewLaysOutOnlyWhenAChoiceChanges()
{
    const PrintKeysGuard keys;
    ReviewedWindow r;
    WriteWindow &w = r.w;
    w.resize(1300, 1100);
    w.act("file.print")->trigger();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    auto *preview = w.findChild<QLabel *>(QStringLiteral("printPreview"));
    QTRY_VERIFY(!preview->pixmap().isNull());
    auto *gray = w.findChild<QCheckBox *>(QStringLiteral("printGray"));
    auto *orientation = w.findChild<QComboBox *>(QStringLiteral("printOrientation"));
    gray->setChecked(true);   // (a repaint of the page as it is: no new layout)
    QTRY_VERIFY(!preview->pixmap().isNull());
    const int first = w.printedViewLayouts();
    QVERIFY(first >= 1);
    for (int i = 0; i < 4; ++i) {
        gray->setChecked(i % 2 == 1);
        orientation->setCurrentIndex(0);
        QTRY_VERIFY(!preview->pixmap().isNull());
    }
    QCOMPARE(w.printedViewLayouts(), first);
    // A choice of the view is laid out once for it.
    w.findChild<QCheckBox *>(QStringLiteral("printHidden"))->setChecked(true);
    QTRY_VERIFY(w.printedViewLayouts() > first);
    const int second = w.printedViewLayouts();
    QVERIFY(second <= first + 3);
    gray->setChecked(true);
    gray->setChecked(false);
    QCOMPARE(w.printedViewLayouts(), second);
}

// Balloons that do not fit the foot of the page, or a margin too narrow for them, are not drawn past the page: a "+N more" note at its foot says how many were left out.
void WriteTests::commentBalloonsNeverGoPastThePageAndTheOnesLeftOutAreCounted()
{
    const QByteArray narrow = "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"360\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    for (const bool narrowMargin : {false, true}) {
        auto doc = open(makeDocx("<w:p><w:r><w:t>Alpha beta gamma delta.</w:t></w:r></w:p>" + (narrowMargin ? narrow : QByteArray()), kStyles));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Ann Bee"), QStringLiteral("AB"));
        for (int i = 0; i < 500; ++i) {
            QTextCursor c(doc->story());
            c.setPosition(0);
            c.setPosition(5, QTextCursor::KeepAnchor);
            QVERIFY(addComment(*doc, c, QStringLiteral("Remark %1").arg(i)) >= 0);
        }
        doc->pager().paginate(0);
        const auto page = doc->pager().materialize(0);
        QVERIFY(page);
        QImage image(612, 792, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter p(&image);
        LayoutCache cache;
        write::MarkupMarks marks;
        marks.comments = true;
        const write::MarkupCounts drawn = write::paintMarkupMarks(&p, *page, &cache, *doc, marks);
        p.end();
        QVERIFY2(drawn.comments + drawn.more == 500, qPrintable(QStringLiteral("%1 + %2").arg(drawn.comments).arg(drawn.more)));
        QVERIFY(drawn.more > 0);
        QVERIFY2(drawn.lowest <= page->size.height(), "a balloon goes past the page");
        if (narrowMargin) QCOMPARE(drawn.comments, 0);   // (no room beside the text: only the note)
        else QVERIFY(drawn.comments > 0);
    }
}

// Without Markup leaves out the words a change moved away, and the formatting changes show as plain formatting (no marks of them); with the markup the page has them.
void WriteTests::withoutMarkupDropsMovedAwayWordsAndShowsFormattingChangesPlainly()
{
    const PrintKeysGuard keys;
    QTemporaryDir dir;
    const QByteArray stamp = " w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"";
    const QByteArray body = "<w:p><w:r><w:t>Kept. </w:t></w:r><w:moveFrom w:id=\"1\"" + stamp + "><w:r><w:t>" + QByteArray("moved away words ").repeated(40) + "</w:t></w:r></w:moveFrom>"
                            "<w:moveTo w:id=\"2\"" + stamp + "><w:r><w:t>arrived. </w:t></w:r></w:moveTo>"
                            "<w:r><w:rPr><w:b/><w:rPrChange w:id=\"3\"" + stamp + "><w:rPr/></w:rPrChange></w:rPr><w:t>bold now.</w:t></w:r></w:p>";
    WriteWindow w;
    w.setDocument(open(makeDocx(body, kStyles)), QString());
    w.setReviewView(WriteWindow::ReviewView::AllMarkup);
    w.view()->paginateAll();
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("out.pdf")); });
    const ObserverGuard observer;
    const MarkupGuard guard;
    struct Seen {
        int lines = -1, view = -1, marked = 0;
    };
    auto printed = [&](bool markup) {
        Seen seen;
        write::setPaintObserver([&](const flow::MaterializedPage &, const write::PageDrawing &) {
            seen.lines = int(w.document()->pager().lines(0).size());
            seen.view = w.document()->revisionView();
        });
        write::setMarkupObserver([&](int, const write::MarkupCounts &) { ++seen.marked; });
        WriteOutputOptions o;
        o.toFile = true;
        o.markup = markup;
        const bool ok = w.printOutput(o);
        write::setPaintObserver(nullptr);
        write::setMarkupObserver(nullptr);
        if (!ok) seen.lines = -1;
        return seen;
    };
    const Seen with = printed(true), without = printed(false);
    QVERIFY(with.lines > 0 && without.lines > 0);
    QVERIFY2(without.lines < with.lines, "the moved-away words are on the page");
    QCOMPARE(without.view, 0);   // (no marks of the formatting change either)
    QVERIFY(with.view & tp::kRevisionMark);
    QCOMPARE(without.marked, 0);
    // The words are formatted as they are in the text, marks or none.
    QTextCursor c(w.document()->story());
    const QString text = w.document()->story()->toPlainText();
    c.setPosition(int(text.indexOf(QStringLiteral("bold now"))) + 2);
    QVERIFY(c.charFormat().fontWeight() >= QFont::Bold);
}

// A picture of the Print page with its choices of what prints, for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
void WriteTests::thePrintPageWithTheChoicesOfWhatPrintsCanBePhotographed()
{
    const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
    if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
    const PrintKeysGuard keys;
    jp::applyUiTheme(1);
    ReviewedWindow r;
    WriteWindow &w = r.w;
    w.resize(1300, 1100);
    w.show();
    w.act("file.print")->trigger();
    auto *preview = w.findChild<QLabel *>(QStringLiteral("printPreview"));
    QVERIFY(preview);
    QTRY_VERIFY(!preview->pixmap().isNull());
    QTRY_VERIFY(w.findChild<QCheckBox *>(QStringLiteral("printHidden"))->isVisible());
    QVERIFY(w.grab().save(dir + QStringLiteral("/write-print-what-prints.png")));
}


// The way the paper turns: each sheet is made tall or wide whichever way its page is, and the page is scaled to fit it; as the section says is the page's own way.
void WriteTests::thePaperTurnedChoiceTurnsThePrintedSheetsAndThePreview()
{
    QTemporaryDir dir;
    const QByteArray body = "<w:p><w:r><w:t>Turned words</w:t></w:r></w:p>";
    WriteWindow w;
    w.setDocument(open(makeDocx(body, kStyles)), QString());   // (a tall page)
    auto sheetOf = [&](int turn) {
        QString paperSaid;
        const QByteArray pdf = printToPdf(w, dir.filePath(QStringLiteral("turn%1.pdf").arg(turn)), [&](QWidget *page) {
            auto *box = page->findChild<QComboBox *>(QStringLiteral("printOrientation"));
            QVERIFY(box);
            QCOMPARE(box->count(), 3);
            QCOMPARE(box->itemText(0), QStringLiteral("As each section says"));
            QCOMPARE(box->itemText(1), QStringLiteral("Tall"));
            QCOMPARE(box->itemText(2), QStringLiteral("Wide"));
            box->setCurrentIndex(box->findData(turn));
            paperSaid = page->findChild<QLabel *>(QStringLiteral("printPaper"))->text();
            // (the preview shows the sheet: a wide one is wider than tall)
            auto *shown = page->findChild<QLabel *>(QStringLiteral("printPreview"));
            QTRY_VERIFY(!shown->pixmap().isNull());
        });
        const jp::PdfDocument doc(pdf);
        return QPair<QSizeF, QString>(doc.isValid() ? doc.pageSize(0) : QSizeF(), paperSaid);
    };
    const auto asSet = sheetOf(int(PrintTurn::AsSet));
    QVERIFY(asSet.first.height() > asSet.first.width());
    QVERIFY(asSet.second.endsWith(QStringLiteral("portrait")));
    const auto wide = sheetOf(int(PrintTurn::Wide));
    QVERIFY2(wide.first.width() > wide.first.height(), qPrintable(QStringLiteral("%1x%2").arg(wide.first.width()).arg(wide.first.height())));
    QVERIFY(wide.second.endsWith(QStringLiteral("landscape")));
    QVERIFY(qAbs(wide.first.width() - asSet.first.height()) < 2 && qAbs(wide.first.height() - asSet.first.width()) < 2);   // (the same paper, on its side)
    const auto tall = sheetOf(int(PrintTurn::Tall));
    QVERIFY(tall.first.height() > tall.first.width());
    // a wide section turned tall
    WriteWindow landscape;
    const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"15840\" w:h=\"12240\" w:orient=\"landscape\"/></w:sectPr>";
    landscape.setDocument(open(makeDocx(body, kStyles, QByteArray(), sect)), QString());
    QSizeF made;
    const QByteArray pdf = printToPdf(landscape, dir.filePath(QStringLiteral("land.pdf")), [&](QWidget *page) {
        auto *box = page->findChild<QComboBox *>(QStringLiteral("printOrientation"));
        QVERIFY(box);
        box->setCurrentIndex(box->findData(int(PrintTurn::Tall)));
    });
    const jp::PdfDocument doc(pdf);
    QVERIFY(doc.isValid());
    made = doc.pageSize(0);
    QVERIFY(made.height() > made.width());
    QVERIFY(doc.text(0).contains(QStringLiteral("Turned")));   // (its page is scaled onto the sheet, not cut off)
}


namespace {
// A document of one page for each word, each page saying its word.
QByteArray wordPages(const QStringList &words)
{
    QByteArray body;
    for (int i = 0; i < words.size(); ++i) {
        if (i) body += "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
        body += "<w:p><w:r><w:t>" + words[i].toUtf8() + "</w:t></w:r></w:p>";
    }
    return makeDocx(body, kStyles);
}
// What each page of the PDF says, from printing `o` on a printer that writes a file (the way a test stands in for a real one).
QStringList printedPages(WriteWindow &w, const WriteOutputOptions &o, const QString &file)
{
    w.setPrinterPreparer([&](QPrinter &p) {
        p.setOutputFormat(QPrinter::PdfFormat);
        p.setOutputFileName(file);
    });
    QFile::remove(file);
    if (!w.printOutput(o)) return {QStringLiteral("(not printed)")};
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return {QStringLiteral("(no file)")};
    const jp::PdfDocument doc(f.readAll());
    QStringList out;
    for (int i = 0; doc.isValid() && i < doc.pageCount(); ++i) out << doc.text(i).trimmed();
    return out;
}
// Of what each printed page says, the words it has (Alpha, Bravo, ...) or "" for a blank one, joined.
QString printedWords(const QStringList &pages)
{
    QStringList out;
    for (const QString &p : pages) {
        QStringList has;
        for (const QString &word : {QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie"), QStringLiteral("Delta")})
            if (p.contains(word)) has << word.left(1);
        out << has.join(QLatin1Char('+'));
    }
    return out.join(QLatin1Char(' '));
}
} // namespace


// Last page first with both sides of the paper: each front stays with its back, so the sheets come out last first (pages 1-4 as 3 4, then 1 2); an odd last page has a blank back.
void WriteTests::reverseKeepsEachFrontWithItsBackWhenPrintingOnBothSides()
{
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie"), QStringLiteral("Delta")})), QString());
    WriteOutputOptions o;
    o.printer = QStringLiteral("a printer");
    o.duplex = QPrinter::DuplexLongSide;
    o.reverse = true;
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("d.pdf")))), QStringLiteral("C D A B"));
    // one side: simply last first
    o.duplex = QPrinter::DuplexNone;
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("d.pdf")))), QStringLiteral("D C B A"));
    // an odd number: the last front is on a sheet of its own, with a blank back
    WriteWindow odd;
    odd.setDocument(open(wordPages({QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie")})), QString());
    o.duplex = QPrinter::DuplexLongSide;
    QCOMPARE(printedWords(printedPages(odd, o, dir.filePath(QStringLiteral("o.pdf")))), QStringLiteral("C  A B"));
}


// Last page first with several pages on a sheet: the pages are put in sheets first, and the sheets are put last first (4 pages 2 on a sheet: 3 4, then 1 2; 3 pages: 3, then 1 2).
void WriteTests::reverseGroupsTheSheetsFirstWhenSeveralPagesShareOne()
{
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie"), QStringLiteral("Delta")})), QString());
    WriteOutputOptions o;
    o.printer = QStringLiteral("a printer");
    o.perSheet = 2;
    o.reverse = true;
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("n.pdf")))), QStringLiteral("C+D A+B"));
    o.pages = QStringLiteral("1-3");
    o.range = WriteOutputOptions::Range::Pages;
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("n.pdf")))), QStringLiteral("C A+B"));
    // a PDF file is put in order the same way
    o.range = WriteOutputOptions::Range::All;
    o.printer.clear();
    o.toFile = true;
    w.setPrinterPreparer(nullptr);
    const QString target = dir.filePath(QStringLiteral("file.pdf"));
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    QVERIFY(w.printOutput(o));
    QFile f(target);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const jp::PdfDocument doc(f.readAll());
    QStringList pages;
    for (int i = 0; i < doc.pageCount(); ++i) pages << doc.text(i);
    QCOMPARE(printedWords(pages), QStringLiteral("C+D A+B"));
}


// Book fold (Page Setup > Multiple pages): the pages are printed in booklet order, two to a side, each side on a sheet turned to lie on its side.
void WriteTests::bookFoldPrintsPagesInBookletOrderTwoToASideInLandscape()
{
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie"), QStringLiteral("Delta")})), QString());
    WriteOutputOptions o;
    o.printer = QStringLiteral("a printer");
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("plain.pdf")))), QStringLiteral("A B C D"));
    w.document()->setBookFold(true, 0);
    // (a side's words are listed in the order of the document's own, so the order on the side is read from the text: the left page is drawn first)
    const QStringList sides = printedPages(w, o, dir.filePath(QStringLiteral("fold.pdf")));
    QCOMPARE(printedWords(sides), QStringLiteral("A+D B+C"));
    QVERIFY(sides[0].indexOf(QStringLiteral("Delta")) < sides[0].indexOf(QStringLiteral("Alpha")));
    QVERIFY(sides[1].indexOf(QStringLiteral("Bravo")) < sides[1].indexOf(QStringLiteral("Charlie")));
    // (a file is put in the same order, its sheets wider than tall)
    o.printer.clear();
    o.toFile = true;
    w.setPrinterPreparer(nullptr);
    const QString target = dir.filePath(QStringLiteral("file.pdf"));
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    QVERIFY(w.printOutput(o));
    QFile f(target);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const jp::PdfDocument pdf(f.readAll());
    QCOMPARE(pdf.pageCount(), 2);
    QVERIFY(pdf.pageSize(0).width() > pdf.pageSize(0).height());
    QStringList pages;
    for (int i = 0; i < pdf.pageCount(); ++i) pages << pdf.text(i);
    QCOMPARE(printedWords(pages), QStringLiteral("A+D B+C"));
    QVERIFY(pages[0].indexOf(QStringLiteral("Delta")) < pages[0].indexOf(QStringLiteral("Alpha")));
}


// The choice is the document's, kept in its file (w:bookFoldPrinting, and w:bookFoldPrintingSheets for a number of sheets to a booklet).
void WriteTests::bookFoldIsKeptInTheFile()
{
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha")})), QString());
    QVERIFY(!w.document()->bookFold());
    QVERIFY(!w.document()->isModified());
    w.document()->setBookFold(true, 8);
    QVERIFY(w.document()->isModified());
    QCOMPARE(w.document()->bookFoldSheets(), 8);
    QString err;
    const QByteArray bytes = w.document()->toDocx(&err);
    QVERIFY2(!bytes.isEmpty(), qPrintable(err));
    const QByteArray settings = documentXmlOfPart(bytes, QStringLiteral("/word/settings.xml"));
    QVERIFY2(settings.contains("<w:bookFoldPrinting/>") && settings.contains("<w:bookFoldPrintingSheets w:val=\"8\"/>"), settings.constData());
    auto again = open(bytes);
    QVERIFY(again->bookFold());
    QCOMPARE(again->bookFoldSheets(), 8);
    // All of the pages in one booklet takes the number away; off takes both.
    again->setBookFold(true, 0);
    QVERIFY(!documentXmlOfPart(again->toDocx(), QStringLiteral("/word/settings.xml")).contains("bookFoldPrintingSheets"));
    again->setBookFold(false, 0);
    QVERIFY(!documentXmlOfPart(again->toDocx(), QStringLiteral("/word/settings.xml")).contains("bookFoldPrinting"));
}


// Book fold lays the margins out as facing pages (inside and outside), and the gutter is on the inside: after imposition the left page of a side has it on its right edge and the
// right page on its left edge, which is the fold, on every side.
void WriteTests::bookFoldPutsTheGutterOnTheFoldEdgeOfBothPagesOfASide()
{
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie"), QStringLiteral("Delta"), QStringLiteral("Echo")})), QString());
    WriteDoc *doc = w.document();
    const SectionSetup before = pageSetupOf(doc->sectionProps(0), false);
    SectionSetup gutter = before;
    gutter.gutter = 108;   // 1.5 inches
    applyPageSetup(*doc, 0, PageSetupScope::WholeDocument, before, gutter);
    doc->setBookFold(true, 0);
    w.view()->paginateAll();
    const int count = doc->pager().pageCount();
    QVERIFY(count >= 5);
    const double inside = before.left + 108, outside = before.right;
    for (const QVector<int> &side : jp::bookletOrder(count)) {
        auto margins = [&](int page) {
            const flow::Paginator::Page p = doc->pager().page(page);
            return QPair<double, double>(p.content.left(), p.size.width() - p.content.right());
        };
        if (side[0] >= 0) {
            const auto m = margins(side[0]);
            QCOMPARE(m.second, inside);
            QCOMPARE(m.first, outside);
        }
        if (side[1] >= 0) {
            const auto m = margins(side[1]);
            QCOMPARE(m.first, inside);
            QCOMPARE(m.second, outside);
        }
    }
}


// Choosing Book fold turns on mirrored margins; turning it off puts the mode back as it was (on stays on when it was on before).
void WriteTests::bookFoldTurnsMirrorMarginsOnAndOffRestoresTheModeBefore()
{
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha")})), QString());
    WriteDoc *doc = w.document();
    QVERIFY(!doc->mirrorMargins());
    doc->setBookFold(true, 0);
    QVERIFY(doc->mirrorMargins());
    doc->setBookFold(false, 0);
    QVERIFY(!doc->mirrorMargins());
    doc->setMirrorMargins(true);
    doc->setBookFold(true, 8);
    doc->setBookFold(false, 0);
    QVERIFY(doc->mirrorMargins());
}


// Copies the program sends again, collated, on both sides of the paper: each copy begins on a new sheet, so an odd number of pages ends with a blank back.
void WriteTests::collatedCopiesOnBothSidesEachBeginOnANewSheet()
{
    {
        QPrinter probe;
        probe.setOutputFormat(QPrinter::PdfFormat);
        if (probe.supportsMultipleCopies()) QSKIP("this printer engine makes copies itself, so the pages are not sent again");
    }
    QTemporaryDir dir;
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha"), QStringLiteral("Bravo"), QStringLiteral("Charlie")})), QString());
    WriteOutputOptions o;
    o.printer = QStringLiteral("a printer");
    o.duplex = QPrinter::DuplexLongSide;
    o.copies = 2;
    o.collate = true;
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("c.pdf")))), QStringLiteral("A B C  A B C "));
    // one side: no blank
    o.duplex = QPrinter::DuplexNone;
    QCOMPARE(printedWords(printedPages(w, o, dir.filePath(QStringLiteral("c.pdf")))), QStringLiteral("A B C A B C"));
}


// A printer that is not there any more, or cannot be used, is said in plain words; "Sent" is not, and a PDF file that is there is not replaced by an empty one.
void WriteTests::aPrinterThatIsGoneOrCannotBeUsedIsSaidAndNothingIsSaved()
{
    QTemporaryDir dir;
    QStringList said;
    setPrintNoticeStandIn([&](const QString &, const QString &text) { said << text; });
    setPrinterNamesStandIn([] { return QStringList{QStringLiteral("Front Desk")}; });
    const auto done = qScopeGuard([] {
        setPrintNoticeStandIn(nullptr);
        setPrinterNamesStandIn(nullptr);
    });
    WriteWindow w;
    w.setDocument(open(wordPages({QStringLiteral("Alpha")})), QString());
    w.statusBar()->clearMessage();
    WriteOutputOptions o;
    o.printer = QStringLiteral("No Such Printer");
    QVERIFY(!w.printOutput(o));
    QCOMPARE(said.size(), 1);
    QVERIFY2(said[0].contains(QStringLiteral("No Such Printer")), qPrintable(said[0]));
    QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("Sent")));
    // a printer that is there but cannot be started (here, a file in a folder that is not there)
    said.clear();
    w.setPrinterPreparer([&](QPrinter &p) {
        p.setOutputFormat(QPrinter::PdfFormat);
        p.setOutputFileName(dir.filePath(QStringLiteral("no/such/folder/x.pdf")));
    });
    o.printer = QStringLiteral("Front Desk");
    QVERIFY(!w.printOutput(o));
    QCOMPARE(said.size(), 1);
    QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("Sent")));
    // Save as PDF over a file that is there: it stays as it was when the pages could not be made
    const QString target = dir.filePath(QStringLiteral("keep.pdf"));
    QFile keep(target);
    QVERIFY(keep.open(QIODevice::WriteOnly));
    keep.write("OLD");
    keep.close();
    said.clear();
    w.setSavePathChooser([&](const QString &, const QString &) { return target; });
    o.printer.clear();
    o.toFile = true;
    QVERIFY(!w.printOutput(o));   // (the preparer, which stands in for the printer, sends the file somewhere that is not there)
    QVERIFY(keep.open(QIODevice::ReadOnly));
    QCOMPARE(keep.readAll(), QByteArray("OLD"));
    QCOMPARE(said.size(), 1);
}


// The order of sheets for copies and both sides, and the most a job may send.
void WriteTests::theSheetSequenceAndTheSendLimit()
{
    const QVector<int> four{1, 2, 3, 4}, three{1, 2, 3};
    QCOMPARE(sheetSequence(four, 0, true, true, 1, true), (QVector<int>{3, 4, 1, 2}));
    QCOMPARE(sheetSequence(three, 0, true, true, 1, true), (QVector<int>{3, 0, 1, 2}));
    QCOMPARE(sheetSequence(three, 0, true, false, 1, true), (QVector<int>{3, 2, 1}));
    QCOMPARE(sheetSequence(three, 0, false, true, 2, true), (QVector<int>{1, 2, 3, 0, 1, 2, 3, 0}));
    QCOMPARE(sheetSequence(three, 0, false, true, 2, false), (QVector<int>{1, 2, 1, 2, 3, 0, 3, 0}));
    QCOMPARE(sheetSequence(three, 0, false, true, 1, true), (QVector<int>{1, 2, 3}));   // (one copy, in order: nothing is added)
    QVERIFY(!tooManyToSend(1000, 999));
    QVERIFY(tooManyToSend(2003, 999));
    QVERIFY(!tooManyToSend(kMaxSentSheets, 1));
    QVERIFY(tooManyToSend(kMaxSentSheets + 1, 1));
}


// ---------------------------------------------------------------- help
void WriteTests::helpTopicsAreComplete()
{
    const QString src = QStringLiteral(JW_SOURCE_DIR "/resources/help/en/write");
    QStringList onDisk, built;
    for (QDirIterator it(src, QDir::Files); it.hasNext();) onDisk << QFileInfo(it.next()).fileName();
    for (const QString &f : jp::dataManifest(QStringLiteral("help")))   // (what the build wrote in the manifest, which must also be in the data folder)
        if (f.startsWith(QLatin1String("en/write/"))) {
            QVERIFY2(QFileInfo(jp::dataFolder(QStringLiteral("help")) + QLatin1Char('/') + f).isFile(), qPrintable(f));
            built << QFileInfo(f).fileName();
        }
    onDisk.sort();
    built.sort();
    QCOMPARE(built, onDisk);   // the manifest lists every file
    const QStringList ids = jp::help::topicIds();
    QVERIFY2(ids.contains(QLatin1String("start")) && ids.contains(QLatin1String("index")), qPrintable(ids.join(QLatin1Char(' '))));
    static const QRegularExpression link(QStringLiteral("\\]\\(([^)]+)\\)"));
    static const QRegularExpression banned(QStringLiteral("\\b(Microsoft|Publisher|Office|Word(?! Count))\\b"));
    const jp::help::Topic contents = jp::help::topic(QStringLiteral("index"));
    QStringList problems;
    for (const QString &id : ids) {
        const jp::help::Topic t = jp::help::topic(id);
        if (t.title.isEmpty()) problems << id + QStringLiteral(": no title");
        if (t.keywords.isEmpty()) problems << id + QStringLiteral(": no keywords");
        if (const auto m = banned.match(t.markdown); m.hasMatch()) problems << id + QStringLiteral(": says ") + m.captured(1);
        for (auto m = link.globalMatch(t.markdown); m.hasNext();) {
            const QString target = m.next().captured(1);
            if (!target.startsWith(QLatin1String("https://")) && !ids.contains(target)) problems << id + QStringLiteral(": link to ") + target;
        }
        if (id != QLatin1String("index") && !contents.markdown.contains(QStringLiteral("](%1)").arg(id))) problems << id + QStringLiteral(": not in the contents");
        QTextDocument doc;
        WriteWindow w;
        doc.setMarkdown(jp::help::displayMarkdown(t, &w), QTextDocument::MarkdownDialectGitHub);
        if (doc.toPlainText().trimmed().size() < 100) problems << id + QStringLiteral(": nearly empty");
    }
    QFile cf(src + QStringLiteral("/context.json"));
    QVERIFY(cf.open(QIODevice::ReadOnly));
    const QJsonObject context = QJsonDocument::fromJson(cf.readAll()).object();
    for (auto it = context.begin(); it != context.end(); ++it)
        if (!ids.contains(it.value().toString())) problems << QStringLiteral("context %1: no topic %2").arg(it.key(), it.value().toString());
    WriteWindow w;
    for (int i = 0; i < w.ribbon()->tabCount(); ++i)
        if (jp::help::contextTopic(QStringLiteral("tab:") + w.ribbon()->tabName(i)).isEmpty()) problems << QStringLiteral("no topic for the tab ") + w.ribbon()->tabName(i);
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
    // The keyboard topic's table comes from the commands themselves.
    const QString keys = jp::help::displayMarkdown(jp::help::topic(QStringLiteral("keyboard")), &w);
    QVERIFY(!keys.contains(QLatin1String("<!--")));
    QVERIFY2(keys.contains(QStringLiteral("| Save | %1 |").arg(QKeySequence(QKeySequence::Save).toString(QKeySequence::NativeText))), qPrintable(keys.right(1500)));
    QVERIFY(keys.contains(QStringLiteral("| Bold |")));
}


void WriteTests::f1OpensHelpOnWhatIsBeingDone()
{
    WriteWindow w;
    w.resize(1300, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    w.view()->setFocus();
    QTest::keyClick(w.view(), Qt::Key_F1);
    QVERIFY(w.helpView() && w.helpView()->isVisible());
    QCOMPARE(w.helpView()->currentTopic(), QStringLiteral("index"));
    w.showFileScreen(QStringLiteral("print"));
    w.act("help.show")->trigger();   // over the File screen: a window of its own, on that page's topic
    const auto *over = w.findChild<jp::HelpWindow *>();
    QVERIFY(over && over->isVisible());
    QCOMPARE(over->view()->currentTopic(), QStringLiteral("print"));
    // In the Spelling pane, help is on spelling.
    w.findChild<jp::HelpWindow *>()->close();
    w.hideFileScreen();
    w.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    w.act("review.spelling")->trigger();
    w.findChild<SpellPane *>()->findChild<QListWidget *>(QStringLiteral("spellSuggestions"))->setFocus();
    w.act("help.show")->trigger();
    QCOMPARE(w.helpView()->currentTopic(), QStringLiteral("spelling"));
    // The start topic says what JeffWrite is and that it is a beta.
    const jp::help::Topic start = jp::help::topic(QStringLiteral("start"));
    QVERIFY(start.markdown.contains(QLatin1String("beta")));
    QVERIFY(start.markdown.contains(QLatin1String("What works")) && start.markdown.contains(QLatin1String("What does not work yet")));
}


// ---------------------------------------------------------------- the page view
void WriteTests::theViewShowsTheFirstPageAtOnceAndLaysOutTheRestInTheBackground()
{
    auto doc = open(makeDocx(paragraphs(3000), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    QVERIFY(view.pageCount() >= 1);
    view.show();
    QVERIFY(view.grab().width() == 1000);   // the first page is drawn
    // (Without waiting for the document: a few pages are laid out, not all of them.)
    QVERIFY2(doc->pager().pagesLaidOut() < 20 && !view.pagesComplete(), qPrintable(QString::number(doc->pager().pagesLaidOut())));
    QTRY_VERIFY_WITH_TIMEOUT(view.pagesComplete(), 60000);
    QVERIFY(view.pageCount() > 100);
    // The page count grew as pages were laid out, and the scroll range with it.
    QVERIFY(view.verticalScrollBar()->maximum() > 100 * 700);
}


// A page in the view that shows the number of pages is made again when that number changes: the first page, drawn while the rest is laid out, doesn't
// keep saying there are a few.
void WriteTests::aPageShowingTheTotalIsMadeAgainWhenTheTotalChanges()
{
    const QByteArray sect = "<w:sectPr><w:footerReference w:type=\"default\" r:id=\"rIdfooter1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
    const QByteArray footer = headerPart("ftr", {"<w:r><w:t xml:space=\"preserve\">of </w:t></w:r><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText> NUMPAGES </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"});
    auto doc = open(makeDocxWithParts(paragraphs(2000), sect, {{QStringLiteral("/word/footer1.xml"), footer}}));
    QVERIFY(doc);
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.grab();   // (the first page is made when only a few pages are known)
    QVERIFY(!view.pagesComplete());
    const int early = view.shownTotal(0);
    QVERIFY2(early > 0 && early < 100, qPrintable(QString::number(early)));
    QTRY_VERIFY_WITH_TIMEOUT(view.pagesComplete(), 60000);
    QVERIFY(view.pageCount() > 100);
    const int now = view.shownTotal(0);
    QVERIFY2(now < 0 || now == view.pageCount(), qPrintable(QStringLiteral("page 1 says %1 pages of %2").arg(now).arg(view.pageCount())));
}


void WriteTests::onlyThePagesInViewAreMade()
{
    auto doc = open(makeDocx(paragraphs(2000), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    QTRY_VERIFY_WITH_TIMEOUT(view.pagesComplete(), 60000);
    const qint64 before = doc->pager().pagesLaidOut();
    view.goToPage(60);
    view.grab();
    // Reaching page 60 and drawing it laid out no page again but the ones drawn (a page or two), not sixty.
    QVERIFY2(doc->pager().pagesLaidOut() - before < 12, qPrintable(QString::number(doc->pager().pagesLaidOut() - before)));
    QCOMPARE(view.topPage(), 60);
}


void WriteTests::zoomRunsFromTenToFiveHundredPercent()
{
    auto doc = open(makeDocx(paragraphs(400), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.paginateAll();
    view.setZoom(0.01);
    QCOMPARE(view.zoom(), 0.1);
    view.setZoom(50);
    QCOMPARE(view.zoom(), 5.0);
    view.setZoom(1.0);
    QCOMPARE(view.pageRect(0).width(), 816);   // 8.5 inches at 96 to the inch
    // Page width fits the page between the margins; one page fits it whole; three pages across.
    view.setZoomMode(PageView::ZoomMode::PageWidth);
    const QRect w = view.pageRect(0);
    QVERIFY(w.width() >= view.viewport()->width() - 2 * 24 - 2 && w.width() <= view.viewport()->width() - 2 * 24 + 2);
    view.setZoomMode(PageView::ZoomMode::OnePage);
    const QRect one = view.pageRect(view.topPage());
    QVERIFY(one.height() <= view.viewport()->height() - 2 * 24 + 2 && one.width() <= view.viewport()->width());
    view.setZoomMode(PageView::ZoomMode::ManyPages, 3, 1);
    QCOMPARE(view.pagesAcross(), 3);
    QCOMPARE(view.pageRect(0).top(), view.pageRect(2).top());
    QVERIFY(view.pageRect(1).left() > view.pageRect(0).right());
    QVERIFY(view.pageRect(3).top() > view.pageRect(0).bottom());
}


// The same typed zoom as in every app: 81 in the box the percent opens, with the limits of 10 and 500.
void WriteTests::aZoomTypedInTheStatusBarBoxIsTaken()
{
    WriteWindow w;
    w.resize(1000, 700);
    w.show();
    auto *shown = w.findChild<QLabel *>(QStringLiteral("zoomPercent"));
    QVERIFY(shown);
    QCOMPARE(shown->toolTip(), QStringLiteral("Click to type a zoom."));
    CHECK_TYPED_ZOOM(shown, w.view()->zoom(), 10, 500);
}

void WriteTests::thePagesAreDrawnWithTheirText()
{
    auto doc = open(makeDocx("<w:p><w:r><w:rPr><w:sz w:val=\"48\"/></w:rPr><w:t>HELLO</w:t></w:r></w:p>" + paragraphs(1), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    const QImage img = view.grab().toImage();
    // The gray ground, the white page, and dark text on it.
    const QRect page = view.pageRect(0);
    QVERIFY(page.width() > 700);
    int dark = 0, white = 0;
    for (int y = page.top(); y < std::min(page.bottom(), img.height()); ++y)
        for (int x = page.left(); x < page.right(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (c.lightness() < 100) ++dark;
            else if (c.lightness() > 250) ++white;
        }
    QVERIFY2(dark > 200, "text is drawn");
    QVERIFY(white > page.width() * page.height() / 2);
    QVERIFY(img.pixelColor(2, 300).lightness() < 240);   // (the ground is not white)
}


// View Gridlines draws the edges of the cells of a table that has no lines, on the screen: along the line between the two columns the page has marks with it on, and none without. (The
// strip that is looked at is the line's own, a little way from any text, so how the text's edges are drawn does not matter.)
void WriteTests::viewGridlinesDrawsTheEdgesOfCellsThatHaveNoLines()
{
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("aa")) + cellX(cellP("bb"))) + rowX(cellX(cellP("cc")) + cellX(cellP("dd"))), 2) + cellP("after"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    view.grab();
    const auto page = doc->pager().materialize(0);
    QVERIFY(page && !page->tables.isEmpty());
    QRectF firstCell;
    for (const auto &cell : page->tables[0]->cellBoxes()) {
        firstCell = cell.box;
        break;
    }
    QVERIFY(firstCell.isValid());
    const QRect pr = view.pageRect(0);
    const double scale = pr.width() / page->size.width();
    const int x = int(std::lround(pr.left() + firstCell.right() * scale));
    const int y0 = int(std::lround(pr.top() + firstCell.top() * scale)) + 2, y1 = int(std::lround(pr.top() + firstCell.bottom() * scale)) - 2;
    QVERIFY(y1 - y0 > 6);
    auto marks = [&] {
        const QImage img = view.grab().toImage();
        int n = 0;
        for (int y = y0; y <= y1; ++y)
            for (int dx = -1; dx <= 1; ++dx) {
                const QColor c = img.pixelColor(x + dx, y);
                if (c.lightness() < 250) ++n;
            }
        return n;
    };
    QCOMPARE(marks(), 0);
    QVERIFY(!view.showGridlines());
    view.setShowGridlines(true);
    QVERIFY(view.showGridlines());
    QTRY_VERIFY2(marks() >= (y1 - y0) / 4, qPrintable(QString::number(marks())));
    view.setShowGridlines(false);
    QTRY_COMPARE(marks(), 0);
}


// Pulling the border at the right of a column with the mouse sets that column's width (one step that undoes), and the pointer shows a split cursor over the border.
void WriteTests::draggingAColumnBorderSetsTheColumnsWidth()
{
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("aa")) + cellX(cellP("bb"))) + rowX(cellX(cellP("cc")) + cellX(cellP("dd"))), 2) + cellP("after"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    view.grab();
    const auto page = doc->pager().materialize(0);
    QVERIFY(page && !page->tables.isEmpty());
    QRectF firstCell;
    page->tables[0]->forCellBoxes([&](const QRectF &box, int, int, int) {
        if (!firstCell.isValid()) firstCell = box;
    });
    QVERIFY(firstCell.isValid());
    const QRect pr = view.pageRect(0);
    const double scale = pr.width() / page->size.width();
    const QPoint border(int(std::lround(pr.left() + firstCell.right() * scale)), int(std::lround(pr.top() + firstCell.center().y() * scale)));
    const QString before = tablesSignature(*doc);
    QVERIFY(before.contains(QStringLiteral("cols=120.0,120.0")));
    QTest::mouseMove(view.viewport(), border);
    QTRY_COMPARE(view.viewport()->cursor().shape(), Qt::SplitHCursor);
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, border);
    QTest::mouseMove(view.viewport(), border + QPoint(int(std::lround(30 * scale)), 0));
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, border + QPoint(int(std::lround(30 * scale)), 0));
    const QString now = tablesSignature(*doc);
    QVERIFY2(now.contains(QStringLiteral("cols=150.0,120.0")), qPrintable(now));
    checkTablesReopenTheSame(*doc);
    doc->story()->undo();
    QCOMPARE(tablesSignature(*doc), before);
}


// Draw Table: the pen draws a table of one cell where there is none, and a line across a cell divides it; the eraser joins cells it is dragged across; Esc puts the tool down.
void WriteTests::thePenDrawsATableAndDividesItsCellsAndTheEraserJoinsThem()
{
    auto doc = open(makeDocx(cellP("before text") + cellP("after text"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    view.grab();
    auto counts = [&](int *tables, int *rows, int *cells) {
        QSet<const flow::TableData *> t;
        QSet<const flow::RowData *> r;
        QSet<int> c;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            if (const flow::CellRecord *rec = doc->flow().tables.get(cellKeyOf(b))) {
                t.insert(rec->table.get());
                r.insert(rec->row.get());
                c.insert(rec->key);
            }
        *tables = int(t.size());
        *rows = int(r.size());
        *cells = int(c.size());
    };
    int tables = 0, rows = 0, cells = 0;
    auto drag = [&](const QPoint &from, const QPoint &to) {
        QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(view.viewport(), to);
        QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, to);
        view.paginateAll();
        view.grab();
    };
    // Without the pen a drag selects text and makes no table.
    drag(pagePoint(view, 0, 100, 90), pagePoint(view, 0, 250, 150));
    counts(&tables, &rows, &cells);
    QCOMPARE(tables, 0);
    view.setTableTool(PageView::TableTool::Draw);
    QCOMPARE(view.viewport()->cursor().shape(), Qt::CrossCursor);
    // A rectangle drawn in the text: a table of one cell.
    view.setCursor(QTextCursor(doc->story()));
    drag(pagePoint(view, 0, 100, 90), pagePoint(view, 0, 250, 150));
    counts(&tables, &rows, &cells);
    QCOMPARE(tables, 1);
    QCOMPARE(rows, 1);
    QCOMPARE(cells, 1);
    QVERIFY(tablesSignature(*doc).contains(QStringLiteral("cols=150.0")));
    // A line across the cell makes two rows, and one down makes two columns.
    auto firstCell = [&] {
        const auto page = doc->pager().materialize(0);
        QRectF box;
        if (page && !page->tables.isEmpty()) page->tables[0]->forCellBoxes([&](const QRectF &b, int, int, int) {
            if (!box.isValid()) box = b;
        });
        return box;
    };
    QRectF box = firstCell();
    QVERIFY(box.isValid());
    drag(pagePoint(view, 0, box.left() + 10, box.center().y()), pagePoint(view, 0, box.right() - 10, box.center().y()));
    counts(&tables, &rows, &cells);
    QCOMPARE(rows, 2);
    QCOMPARE(cells, 2);
    checkTablesReopenTheSame(*doc);
    box = firstCell();
    drag(pagePoint(view, 0, box.center().x(), box.top() + 3), pagePoint(view, 0, box.center().x(), box.bottom() - 3));
    counts(&tables, &rows, &cells);
    QCOMPARE(cells, 3);
    QVERIFY(doc->story()->isUndoAvailable());
    // The eraser joins the two cells of the first row.
    view.setTableTool(PageView::TableTool::Erase);
    box = firstCell();
    const double middle = box.center().y();
    drag(pagePoint(view, 0, box.left() + 10, middle), pagePoint(view, 0, box.right() + 20, middle));
    counts(&tables, &rows, &cells);
    QCOMPARE(cells, 2);
    // Esc puts the tool down, and the pointer is the text's again.
    QTest::keyClick(&view, Qt::Key_Escape);
    QCOMPARE(view.tableTool(), PageView::TableTool::None);
    QVERIFY(view.viewport()->cursor().shape() != Qt::CrossCursor);
}


// Pulling the border at the foot of a row makes the row at least that tall (one step that undoes).
void WriteTests::draggingARowBorderSetsTheRowsHeight()
{
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("aa")) + cellX(cellP("bb"))) + rowX(cellX(cellP("cc")) + cellX(cellP("dd"))), 2) + cellP("after"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    view.grab();
    const auto page = doc->pager().materialize(0);
    QVERIFY(page && !page->tables.isEmpty());
    QRectF firstCell;
    page->tables[0]->forCellBoxes([&](const QRectF &box, int, int, int) {
        if (!firstCell.isValid()) firstCell = box;
    });
    QVERIFY(firstCell.isValid());
    const QRect pr = view.pageRect(0);
    const double scale = pr.width() / page->size.width();
    const QPoint border(int(std::lround(pr.left() + firstCell.center().x() * scale)), int(std::lround(pr.top() + firstCell.bottom() * scale)));
    const QString before = tablesSignature(*doc);
    QVERIFY(before.contains(QStringLiteral("ROW height=0 exact=0")));
    QTest::mouseMove(view.viewport(), border);
    QTRY_COMPARE(view.viewport()->cursor().shape(), Qt::SplitVCursor);
    const QPoint to = border + QPoint(0, int(std::lround(30 * scale)));
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, border);
    QTest::mouseMove(view.viewport(), to);
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, to);
    const QString now = tablesSignature(*doc);
    const auto m = QRegularExpression(QStringLiteral("ROW height=([0-9.]+) exact=0")).match(now);
    QVERIFY2(m.hasMatch(), qPrintable(now));
    QVERIFY2(std::abs(m.captured(1).toDouble() - (firstCell.height() + 30)) < 2.0, qPrintable(m.captured(1)));
    checkTablesReopenTheSame(*doc);
    doc->story()->undo();
    QCOMPARE(tablesSignature(*doc), before);
}


// A press on a border that does not move is a click (the caret goes where it was pressed); the pull starts once the pointer has moved, and Escape lets it go.
void WriteTests::aPressOnABorderIsAClickUntilItMovesAndEscapeLetsGo()
{
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("aa")) + cellX(cellP("bb"))) + rowX(cellX(cellP("cc")) + cellX(cellP("dd"))), 2) + cellP("after"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    view.grab();
    const auto page = doc->pager().materialize(0);
    QVERIFY(page && !page->tables.isEmpty());
    QRectF firstCell;
    for (const auto &cell : page->tables[0]->cellBoxes()) {
        firstCell = cell.box;
        break;
    }
    const QRect pr = view.pageRect(0);
    const double scale = pr.width() / page->size.width();
    const QPoint border(int(std::lround(pr.left() + firstCell.right() * scale)), int(std::lround(pr.top() + firstCell.center().y() * scale)));
    const QString before = tablesSignature(*doc);
    // A click on the border: no change, and the caret is in a cell of the table.
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, border);
    QCOMPARE(tablesSignature(*doc), before);
    QVERIFY(cellKeyOf(view.cursor().block()) != 0);
    // A pull that is let go with Escape changes nothing.
    const QPoint to = border + QPoint(int(std::lround(40 * scale)), 0);
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, border);
    QTest::mouseMove(view.viewport(), border + QPoint(QApplication::startDragDistance() + 2, 0));
    QTest::mouseMove(view.viewport(), to);
    QTest::keyClick(&view, Qt::Key_Escape);
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, to);
    QCOMPARE(tablesSignature(*doc), before);
    // The same pull without Escape does change it.
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, border);
    QTest::mouseMove(view.viewport(), border + QPoint(QApplication::startDragDistance() + 2, 0));
    QTest::mouseMove(view.viewport(), to);
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, to);
    QVERIFY(tablesSignature(*doc) != before);
}


// The pointer moving over a table asks for the cells' boxes of each fragment once, not at every move.
void WriteTests::movingThePointerOverATableMakesItsCellBoxesOnce()
{
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("aa")) + cellX(cellP("bb"))) + rowX(cellX(cellP("cc")) + cellX(cellP("dd"))), 2) + cellP("after"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    view.grab();
    const QRect pr = view.pageRect(0);
    const qint64 before = flow::TableFragment::cellBoxListsMadeForTest();
    for (int i = 0; i < 200; ++i) QTest::mouseMove(view.viewport(), QPoint(pr.left() + 60 + i, pr.top() + 70 + i % 40));
    QVERIFY2(flow::TableFragment::cellBoxListsMadeForTest() - before <= 2, qPrintable(QString::number(flow::TableFragment::cellBoxListsMadeForTest() - before)));
}


// The handle at the table's lower right corner: pulling it sets the table's width, each column in the same proportion (one step that undoes).
void WriteTests::draggingTheTableHandleSetsTheTablesWidth()
{
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("aa")) + cellX(cellP("bb"))) + rowX(cellX(cellP("cc")) + cellX(cellP("dd"))), 2) + cellP("after"), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    QTextCursor c = cursorAt(*doc, QStringLiteral("aa"));
    view.cursor() = c;
    view.paginateAll();
    view.grab();
    const auto page = doc->pager().materialize(0);
    QVERIFY(page && !page->tables.isEmpty());
    const QRectF table = page->tables[0]->rect();
    const QRect pr = view.pageRect(0);
    const double scale = pr.width() / page->size.width();
    const QPoint corner(int(std::lround(pr.left() + (table.right() + 4) * scale)), int(std::lround(pr.top() + (table.bottom() + 4) * scale)));
    const QString before = tablesSignature(*doc);
    QVERIFY(before.contains(QStringLiteral("cols=120.0,120.0")));
    QTest::mouseMove(view.viewport(), corner);
    QTRY_COMPARE(view.viewport()->cursor().shape(), Qt::SizeFDiagCursor);
    const QPoint to = corner + QPoint(int(std::lround(60 * scale)), 0);
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, corner);
    QTest::mouseMove(view.viewport(), to);
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, to);
    QVERIFY2(tablesSignature(*doc).contains(QStringLiteral("cols=150.0,150.0")), qPrintable(tablesSignature(*doc)));
    checkTablesReopenTheSame(*doc);
    doc->story()->undo();
    QCOMPARE(tablesSignature(*doc), before);
}


void WriteTests::setTableWidthKeepsTheColumnsProportions()
{
    auto doc = open(tableDocx(2, 3));
    QTextCursor c = cursorAt(*doc, QStringLiteral("r0c0"));
    setColumnWidth(*doc, c, 200);
    setTableWidth(*doc, c, 400);
    const QString now = tablesSignature(*doc);
    QVERIFY2(now.contains(QStringLiteral("cols=200.0,100.0,100.0")), qPrintable(now));
    setTableWidth(*doc, c, 200);
    QVERIFY2(tablesSignature(*doc).contains(QStringLiteral("cols=100.0,50.0,50.0")), qPrintable(tablesSignature(*doc)));
    checkTablesReopenTheSame(*doc);
}


// A modified table style reaches the tables inside cells, and a thousand tables of the style are made again in bounded work.
void WriteTests::modifyingATableStyleRestylesNestedAndManyTables()
{
    office::wml::TableStyleSpec spec;
    spec.name = QStringLiteral("Nest Style");
    spec.lineColor = QStringLiteral("FF0000");
    const QByteArray inner = tableX(rowX(cellX(cellP("n0")) + cellX(cellP("n1"))), 2).replace("<w:tblPr>", "<w:tblPr><w:tblStyle w:val=\"NestStyle\"/>");
    auto doc = open(makeDocx(tableX(rowX(cellX(cellP("A") + inner + cellP("Z")) + cellX(cellP("B"))), 2) + cellP("after"), kStyles));
    QString problem;
    QCOMPARE(createTableStyle(*doc, spec, &problem), QStringLiteral("NestStyle"));
    spec.lineColor = QStringLiteral("00FF00");
    QVERIFY(modifyTableStyle(*doc, QStringLiteral("NestStyle"), spec, &problem));
    QVERIFY2(tablesSignature(*doc).contains(QStringLiteral("#00ff00")), qPrintable(tablesSignature(*doc)));
    checkTablesReopenTheSame(*doc);
    QByteArray body;
    for (int i = 0; i < 1000; ++i) body += tableX(rowX(cellX(cellP(("h" + QByteArray::number(i))))), 1).replace("<w:tblPr>", "<w:tblPr><w:tblStyle w:val=\"NestStyle\"/>") + cellP("gap");
    auto big = open(makeDocx(body, kStyles));
    spec.lineColor = QStringLiteral("112233");
    QVERIFY(createTableStyle(*big, spec, &problem) == QStringLiteral("NestStyle"));
    spec.lineColor = QStringLiteral("445566");
    const qint64 before = tableIndexRebuildsForTest();
    QElapsedTimer timer;
    timer.start();
    QVERIFY(modifyTableStyle(*big, QStringLiteral("NestStyle"), spec, &problem));
    qWarning("restyle 1000 tables: %lld index rebuilds, %lld ms", tableIndexRebuildsForTest() - before, timer.elapsed());
    QVERIFY2(tableIndexRebuildsForTest() - before <= 5, qPrintable(QString::number(tableIndexRebuildsForTest() - before)));
    QCOMPARE(tablesSignature(*big).count(QStringLiteral("#445566")), 1000 * 6);   // (six lines of the table)
    QVERIFY(big->undo());
}


// The built-in table styles are shown by our own plain names on the screen; the names in the file (and the ids) are as they were.
void WriteTests::builtInTableStylesAreShownByOurOwnNames()
{
    QSet<QString> seen;
    for (const QString &id : QStringList{QStringLiteral("TableNormal")} + office::wml::builtinTableStyleIds()) {
        const office::wml::Style s = office::wml::builtinStyle(id);
        QVERIFY(!s.id.isEmpty());
        const QString shown = office::wml::tableStyleScreenName(s);
        QVERIFY2(!shown.isEmpty() && shown != s.name, qPrintable(id + " " + shown));
        QVERIFY2(!shown.contains(QStringLiteral("Table")) && !shown.contains(QStringLiteral(" - ")), qPrintable(shown));
        QVERIFY2(!seen.contains(shown), qPrintable(shown));
        seen.insert(shown);
    }
    QCOMPARE(office::wml::tableStyleScreenName(office::wml::builtinStyle(QStringLiteral("GridTable4-Accent1"))), QStringLiteral("Banded Grid, Blue"));
    QCOMPARE(office::wml::tableStyleScreenName(office::wml::builtinStyle(QStringLiteral("ListTable3-Accent2"))), QStringLiteral("Banded List, Orange"));
    QCOMPARE(office::wml::tableStyleScreenName(office::wml::builtinStyle(QStringLiteral("GridTable1Light"))), QStringLiteral("Light Grid"));
    // The names a file holds are not changed.
    QCOMPARE(office::wml::builtinStyle(QStringLiteral("GridTable4-Accent1")).name, QStringLiteral("Grid Table 4 - Accent 1"));
    // A file's own style under a name of its own is shown by it.
    office::wml::Style own = office::wml::builtinStyle(QStringLiteral("GridTable4-Accent1"));
    own.name = QStringLiteral("Quarter Report");
    QCOMPARE(office::wml::tableStyleScreenName(own), QStringLiteral("Quarter Report"));
}


// A file's own definition of a table style that has a built-in name is the one used; a style the file defines is editable (its name too) even without w:customStyle, a built-in one
// the file lacks keeps its name.
void WriteTests::aFilesOwnTableStyleWinsOverTheBuiltInOfTheSameName()
{
    auto line = [](const char *side) { return QByteArray("<w:") + side + " w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"00FF00\"/>"; };
    const QByteArray mine = "<w:style w:type=\"table\" w:styleId=\"GridTable4-Accent1\"><w:name w:val=\"Mine\"/><w:basedOn w:val=\"TableNormal\"/><w:tblPr><w:tblBorders>" + line("top") + line("left") + line("bottom") +
                            line("right") + line("insideH") + line("insideV") + "</w:tblBorders></w:tblPr></w:style>"
                            "<w:style w:type=\"table\" w:styleId=\"Plainish\"><w:name w:val=\"Plainish\"/><w:tblPr/></w:style>";
    QByteArray table = tableX(rowX(cellX(cellP("a")) + cellX(cellP("b"))), 2);
    table.replace("<w:tblPr>", "<w:tblPr><w:tblStyle w:val=\"GridTable4-Accent1\"/>");
    auto doc = open(makeDocx(table + cellP("after"), kStyles + mine));
    QVERIFY2(tablesSignature(*doc).contains(QStringLiteral("#00ff00")), qPrintable(tablesSignature(*doc)));
    QVERIFY(!tablesSignature(*doc).contains(QStringLiteral("#8eaadb")));
    QTextCursor c = cursorAt(*doc, QStringLiteral("a"));
    setTableStyle(*doc, c, QStringLiteral("GridTable4-Accent1"));
    QVERIFY(tablesSignature(*doc).contains(QStringLiteral("#00ff00")));
    const QByteArray styles = styleXml(doc->toDocx());
    QVERIFY(styles.contains("00FF00") && !styles.contains("8EAADB"));
    checkTablesReopenTheSame(*doc);
    // Editable: the file's style may be renamed, though it has no w:customStyle.
    office::wml::TableStyleSpec spec = office::wml::tableStyleSpecOf(*doc->styleSheet().find(QStringLiteral("Plainish")));
    spec.name = QStringLiteral("Renamed");
    QString problem;
    QVERIFY(modifyTableStyle(*doc, QStringLiteral("Plainish"), spec, &problem));
    QCOMPARE(doc->styleSheet().find(QStringLiteral("Plainish"))->name, QStringLiteral("Renamed"));
    QVERIFY(tableStyleNameIsEditable(*doc, QStringLiteral("Plainish")));
    QVERIFY(tableStyleNameIsEditable(*doc, QStringLiteral("GridTable4-Accent1")));   // (the file defines it)
    QVERIFY(!tableStyleNameIsEditable(*doc, QStringLiteral("GridTable4-Accent2")));   // (built in, the file has none)
    // A built-in style the file lacks keeps its name even after it is changed.
    office::wml::TableStyleSpec built = office::wml::tableStyleSpecOf(office::wml::builtinStyle(QStringLiteral("GridTable4-Accent2")));
    built.headerFill = QStringLiteral("123456");
    built.name = QStringLiteral("Other");
    QVERIFY(modifyTableStyle(*doc, QStringLiteral("GridTable4-Accent2"), built, &problem));
    QVERIFY(!tableStyleNameIsEditable(*doc, QStringLiteral("GridTable4-Accent2")));
    QVERIFY(styleXml(doc->toDocx()).contains("Grid Table 4 - Accent 2"));
}


// New Table Style makes a style from the choices (one step that undoes), a table can take it, and the file keeps it; Modify Table Style changes it in place.
void WriteTests::aTableStyleIsMadeAndModifiedFromChoices()
{
    auto doc = open(tableDocx(2, 2));
    QTextCursor c = cursorAt(*doc, QStringLiteral("r0c0"));
    office::wml::TableStyleSpec spec;
    spec.name = QStringLiteral("Report Grid");
    spec.basedOn = QStringLiteral("TableNormal");
    spec.lineColor = QStringLiteral("336699");
    spec.headerFill = QStringLiteral("FF0000");
    spec.headerText = QStringLiteral("FFFFFF");
    spec.bandedRowFill = QStringLiteral("EEEEEE");
    QString problem;
    const QString id = createTableStyle(*doc, spec, &problem);
    QVERIFY2(!id.isEmpty(), qPrintable(problem));
    QCOMPARE(id, QStringLiteral("ReportGrid"));
    QVERIFY(createTableStyle(*doc, spec, &problem).isEmpty());   // (the name is taken)
    QVERIFY(!problem.isEmpty());
    setTableStyle(*doc, c, id);
    QByteArray styles = styleXml(doc->toDocx());
    QVERIFY(styles.contains("w:styleId=\"ReportGrid\""));
    QVERIFY(styles.contains("w:fill=\"FF0000\"") && styles.contains("w:fill=\"EEEEEE\"") && styles.contains("w:color=\"336699\""));
    QVERIFY(documentXml(doc->toDocx()).contains("<w:tblStyle w:val=\"ReportGrid\"/>"));
    checkTablesReopenTheSame(*doc);
    auto back = open(doc->toDocx());
    const auto read = office::wml::tableStyleSpecOf(*back->styleSheet().find(QStringLiteral("ReportGrid")));
    QCOMPARE(read.headerFill, spec.headerFill);
    QCOMPARE(read.bandedRowFill, spec.bandedRowFill);
    QCOMPARE(read.lineColor, spec.lineColor);
    QVERIFY(read.headerBold);
    // Modify: another fill, one step.
    spec.headerFill = QStringLiteral("00AA00");
    spec.lines = office::wml::TableStyleSpec::Box;
    QVERIFY(modifyTableStyle(*doc, id, spec, &problem));
    styles = styleXml(doc->toDocx());
    QVERIFY(styles.contains("w:fill=\"00AA00\"") && !styles.contains("w:fill=\"FF0000\""));
    QVERIFY(!styles.contains("insideH"));
    checkTablesReopenTheSame(*doc);
    const QString signatureBefore = tablesSignature(*doc);
    QVERIFY(doc->undo());
    QVERIFY(styleXml(doc->toDocx()).contains("w:fill=\"FF0000\""));
    QVERIFY(tablesSignature(*doc) != signatureBefore);
    checkTablesReopenTheSame(*doc);
    QVERIFY(doc->redo());
    QCOMPARE(tablesSignature(*doc), signatureBefore);
    QVERIFY(doc->undo());
    // A built-in style is changed in place (and its name stays).
    setTableStyle(*doc, c, QStringLiteral("GridTable4-Accent1"));
    office::wml::TableStyleSpec built = office::wml::tableStyleSpecOf(office::wml::builtinStyle(QStringLiteral("GridTable4-Accent1")));
    QCOMPARE(built.headerFill, QStringLiteral("4472C4"));
    QVERIFY(modifyTableStyle(*doc, QStringLiteral("GridTable4-Accent1"), built, &problem));   // (unchanged: nothing happens)
    built.headerFill = QStringLiteral("123456");
    built.name = QStringLiteral("Other name");
    QVERIFY(modifyTableStyle(*doc, QStringLiteral("GridTable4-Accent1"), built, &problem));
    styles = styleXml(doc->toDocx());
    QVERIFY(styles.contains("w:fill=\"123456\"") && styles.contains("Grid Table 4 - Accent 1") && !styles.contains("Other name"));
    checkTablesReopenTheSame(*doc);
}


// Ready-Made Tables put a table with its words in at the cursor as one step.
void WriteTests::readyTablesPutATableWithItsWordsIn()
{
    auto doc = open(makeDocx(cellP("before") + cellP("after"), kStyles));
    QTextCursor c = cursorAt(*doc, QStringLiteral("after"));
    const QString before = storyText(*doc);
    QVERIFY(insertReadyTable(*doc, c, ReadyTable::List));
    QString now = tablesSignature(*doc);
    QVERIFY2(now.contains(QStringLiteral("cols=")), qPrintable(now));
    QCOMPARE(now.count(QStringLiteral("ROW ")), 5);
    QVERIFY2(storyText(*doc).contains(QStringLiteral("Item|Description|Quantity|Price")), qPrintable(storyText(*doc)));
    QVERIFY(documentXml(doc->toDocx()).contains("ListTable3-Accent1"));
    checkTablesReopenTheSame(*doc);
    QVERIFY(doc->undo());
    QCOMPARE(storyText(*doc), before);
    QVERIFY(tablesSignature(*doc).count(QStringLiteral("ROW ")) == 0);
    QVERIFY(doc->redo());
    QCOMPARE(tablesSignature(*doc), now);
    // A calendar has the days of its month under the days' names, 7 columns.
    auto cal = open(makeDocx(cellP("after"), kStyles));
    QTextCursor cc = cursorAt(*cal, QStringLiteral("after"));
    QVERIFY(insertReadyTable(*cal, cc, ReadyTable::Calendar, QDate(2026, 11, 15)));   // (November 2026 begins on a Sunday and has 30 days)
    now = tablesSignature(*cal);
    QCOMPARE(now.count(QStringLiteral("ROW ")), 6);
    QVERIFY(storyText(*cal).contains(QStringLiteral("1|2|3|4|5|6|7|8")));
    QVERIFY(storyText(*cal).contains(QStringLiteral("29|30")));
    checkTablesReopenTheSame(*cal);
    // In a table nothing is put in.
    auto in = open(tableDocx(2, 2));
    QTextCursor ic = cursorAt(*in, QStringLiteral("r0c0"));
    QVERIFY(!insertReadyTable(*in, ic, ReadyTable::Matrix));
}


void WriteTests::theCaretIsDrawnOnThePageThatHoldsIt()
{
    auto doc = open(makeDocx(paragraphs(120), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.paginateAll();
    QTextCursor &c = view.cursor();
    c.movePosition(QTextCursor::End);
    view.setCursor(c);
    const int page = view.currentPage();
    QCOMPARE(page, view.pageCount() - 1);
    QRect r;
    QVERIFY(view.caretRect(&r));
    QVERIFY(view.pageRect(page).adjusted(-2, -2, 2, 2).contains(r.center()));
    QVERIFY(view.topPage() >= page - 1);   // (the view scrolled to it)
}


// The caret and a click use the page's text boxes only: a header, a footer, and the numbers of the lines are boxes too, and are not the text's columns.
void WriteTests::theCaretAndClicksIgnoreTheHeaderAndTheLineNumbers()
{
    for (int scenario = 0; scenario < 4; ++scenario) {
        const bool header = scenario & 1, numbers = scenario & 2;
        QByteArray body;
        for (int i = 0; i < 12; ++i) body += plainP(QByteArray("paragraph number ") + QByteArray::number(i) + " has some words in it to fill a line and then another line of words");
        const QByteArray sect = sectionXml(12240, 15840, 1440, header ? "<w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/>" : "", QByteArray(), numbers ? "<w:lnNumType w:countBy=\"1\" w:distance=\"360\"/>" : "");
        const QMap<QString, QByteArray> parts{{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>Header text</w:t></w:r>"})}};
        auto doc = open(makeDocxWithParts(body, sect, header ? parts : QMap<QString, QByteArray>()));
        QVERIFY(doc);
        PageView view;
        view.resize(1000, 900);
        view.show();
        view.setDocument(doc.get());
        view.paginateAll();
        int bad = 0, total = 0;
        for (const int position : {3, 60, 150, 400, 700, 1000}) {
            QTextCursor c(doc->story());
            c.setPosition(position);
            view.showCursor(c);
            QRect r;
            QVERIFY2(view.caretRect(&r), qPrintable(QStringLiteral("scenario %1: no caret at %2").arg(scenario).arg(position)));
            QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.center().x() + 1, r.center().y()));
            ++total;
            bad += std::abs(view.cursor().position() - position) > 1;
        }
        QVERIFY2(bad == 0, qPrintable(QStringLiteral("scenario %1 (header %2, line numbers %3): %4 of %5 clicks at a caret missed it").arg(scenario).arg(header).arg(numbers).arg(bad).arg(total)));
        // A click in the margin, level with the second line, puts the caret in that line (the line numbers are not where a click goes).
        QTextCursor c(doc->story());
        c.setPosition(100);
        view.showCursor(c);
        QRect r;
        QVERIFY(view.caretRect(&r));
        const QRect page = view.pageRect(0);
        QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(page.left() + 20, r.center().y()));
        QVERIFY2(view.cursor().position() > 40 && view.cursor().position() < 160, qPrintable(QStringLiteral("scenario %1: a click in the margin gave position %2").arg(scenario).arg(view.cursor().position())));
    }
}


void WriteTests::clickingPlacesTheCaretAndDraggingSelects()
{
    auto doc = open(makeDocx("<w:p><w:r><w:t>Alpha beta gamma delta</w:t></w:r></w:p><w:p><w:r><w:t>Second paragraph here</w:t></w:r></w:p>", kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    QRect page = view.pageRect(0);
    // A click at the left edge of the first line puts the caret at the start; one past its end, at the end.
    const QPoint first(page.left() + 72 * 96 / 72 + 2, page.top() + 72 * 96 / 72 + 8);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, first);
    QCOMPARE(view.cursor().position(), 0);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(page.right() - 20, first.y()));
    QCOMPARE(view.cursor().position(), int(QStringLiteral("Alpha beta gamma delta").size()));
    // A double click selects a word; a drag from the start to the second paragraph selects across.
    QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(first.x() + 4, first.y()));
    QCOMPARE(view.cursor().selectedText(), QStringLiteral("Alpha"));
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, first);
    QTest::mouseMove(view.viewport(), QPoint(first.x() + 40, first.y() + 60));
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(first.x() + 40, first.y() + 60));
    QVERIFY(view.cursor().hasSelection());
    QVERIFY(view.cursor().selectionEnd() > 22);
}


// The caret is drawn in a cell where the cell's own layout puts it, a click in a cell puts it there, Up and Down go through the cell's lines and on to the cell above
// or below, and Home and End are to the cell's line.
void WriteTests::theCaretAndTheMouseWorkInCells()
{
    auto doc = open(tableDocx(3, 2));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    QTextDocument *s = doc->story();
    auto block = [&](const QString &text) { for (QTextBlock b = s->begin(); b.isValid(); b = b.next()) if (b.text() == text) return b; return QTextBlock(); };
    auto caretAt = [&](const QString &text, int offset) {
        view.cursor().setPosition(block(text).position() + offset);
        view.setCursor(view.cursor());
        QRect r;
        return view.caretRect(&r) ? r : QRect();
    };
    const QRect a = caretAt(QStringLiteral("r0c0"), 0), b = caretAt(QStringLiteral("r0c1"), 0), c = caretAt(QStringLiteral("r1c0"), 0), d = caretAt(QStringLiteral("r1c1"), 2);
    QVERIFY(a.isValid() && b.isValid() && c.isValid() && d.isValid());
    QVERIFY2(b.x() > a.x() + 100, "the second column is to the right of the first");
    QVERIFY2(c.y() > a.y() + 8 && std::abs(c.x() - a.x()) < 2, "the second row is below the first");
    QVERIFY(d.x() > c.x() + 100 && d.y() == c.y());
    QVERIFY(view.pageRect(0).contains(d.center()));
    // A click in a cell: the cell's text, at the place.
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(b.x() + 1, b.y() + b.height() / 2));
    QCOMPARE(view.cursor().block().text(), QStringLiteral("r0c1"));
    QCOMPARE(view.cursor().positionInBlock(), 0);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(d.x() + 1, d.y() + 4));
    QCOMPARE(view.cursor().block().text(), QStringLiteral("r1c1"));
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(c.x() + 90, c.y() + 4));   // (past the end of "r1c0": its end)
    QCOMPARE(view.cursor().block().text(), QStringLiteral("r1c0"));
    QCOMPARE(view.cursor().positionInBlock(), 4);
    // Up and Down from a cell go to the cell above and below, along the same x.
    caretAt(QStringLiteral("r1c1"), 1);
    view.typeKey(Qt::Key_Up, Qt::NoModifier);
    QCOMPARE(view.cursor().block().text(), QStringLiteral("r0c1"));
    view.typeKey(Qt::Key_Down, Qt::NoModifier);
    QCOMPARE(view.cursor().block().text(), QStringLiteral("r1c1"));
    view.typeKey(Qt::Key_Down, Qt::NoModifier);
    QCOMPARE(view.cursor().block().text(), QStringLiteral("r2c1"));
    // Home and End are in the cell's line.
    view.typeKey(Qt::Key_End, Qt::NoModifier);
    QCOMPARE(view.cursor().positionInBlock(), 4);
    view.typeKey(Qt::Key_Home, Qt::NoModifier);
    QCOMPARE(view.cursor().positionInBlock(), 0);
    // Typing and Tab.
    view.insertText(QStringLiteral("Z"));
    QCOMPARE(view.cursor().block().text(), QStringLiteral("Zr2c1"));
    view.typeKey(Qt::Key_Backtab, Qt::NoModifier);
    QCOMPARE(view.cursor().selectedText(), QStringLiteral("r2c0"));
    // A selection across cells is drawn in them: the cells' text has the selection color somewhere.
    view.cursor().setPosition(block(QStringLiteral("r0c0")).position());
    view.cursor().setPosition(block(QStringLiteral("r1c1")).position() + 4, QTextCursor::KeepAnchor);
    view.setCursor(view.cursor());
    const QImage img = view.pageImage(0, 816);   // (the page as it is printed: the cells' text is in it)
    QVERIFY(!img.isNull());
    const QRect pr = view.pageRect(0);
    int dark = 0;
    for (int y = std::max(0, a.y() - pr.y() - 4); y < std::min(img.height(), d.bottom() - pr.y() + 30); ++y)
        for (int x = std::max(0, a.x() - pr.x() - 2); x < std::min(img.width(), d.right() - pr.x() + 150); ++x) dark += qGray(img.pixel(x, y)) < 128;
    QVERIFY2(dark > 300, qPrintable(QString::number(dark)));
    view.cursor().setPosition(0);
    QRect r;
    QVERIFY(view.caretRect(&r));
}


void WriteTests::theKeysMoveTheCaret()
{
    auto doc = open(makeDocx("<w:p><w:r><w:t>one two three</w:t></w:r></w:p><w:p><w:r><w:t>four five</w:t></w:r></w:p><w:p><w:r><w:t>six</w:t></w:r></w:p>", kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.typeKey(Qt::Key_End, Qt::ControlModifier);
    QCOMPARE(view.cursor().position(), doc->story()->characterCount() - 1);
    view.typeKey(Qt::Key_Home, Qt::ControlModifier);
    QCOMPARE(view.cursor().position(), 0);
    view.typeKey(Qt::Key_End, Qt::NoModifier);
    QCOMPARE(view.cursor().position(), 13);
    view.typeKey(Qt::Key_Down, Qt::NoModifier);
    QCOMPARE(view.cursor().blockNumber(), 1);
    view.typeKey(Qt::Key_Down, Qt::NoModifier);
    QCOMPARE(view.cursor().blockNumber(), 2);
    view.typeKey(Qt::Key_Up, Qt::NoModifier);
    QCOMPARE(view.cursor().blockNumber(), 1);
    // ("six" is shorter than the column the caret keeps, so Up went to the end of "four five": Ctrl+Left goes to the start of "five".)
    view.typeKey(Qt::Key_Left, Qt::ControlModifier);
    QCOMPARE(view.cursor().positionInBlock(), 5);
    view.typeKey(Qt::Key_Home, Qt::NoModifier);
    QCOMPARE(view.cursor().positionInBlock(), 0);
    view.typeKey(Qt::Key_Right, Qt::ShiftModifier);
    view.typeKey(Qt::Key_Right, Qt::ShiftModifier);
    QCOMPARE(view.cursor().selectedText(), QStringLiteral("fo"));
    // Up and Down keep the column they started from, across a short line.
    view.cursor().setPosition(doc->story()->findBlockByNumber(0).position() + 11);
    view.typeKey(Qt::Key_Down, Qt::NoModifier);   // "four five" has 9 letters: the end
    QCOMPARE(view.cursor().blockNumber(), 1);
    view.typeKey(Qt::Key_Down, Qt::NoModifier);   // "six" has 3
    QCOMPARE(view.cursor().blockNumber(), 2);
    view.typeKey(Qt::Key_Up, Qt::NoModifier);
    view.typeKey(Qt::Key_Up, Qt::NoModifier);
    QCOMPARE(view.cursor().positionInBlock(), 11);   // back where it began
}


void WriteTests::pageUpAndPageDownMoveByAWindow()
{
    auto doc = open(makeDocx(paragraphs(200), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.typeKey(Qt::Key_PageDown, Qt::NoModifier);
    const int a = view.cursor().position();
    QVERIFY(a > 500);
    view.typeKey(Qt::Key_PageDown, Qt::NoModifier);
    QVERIFY(view.cursor().position() > a);
    view.typeKey(Qt::Key_PageUp, Qt::NoModifier);
    QVERIFY(view.cursor().position() <= a + 40);
}


void WriteTests::upAndDownCrossFromPageToPage()
{
    auto doc = open(makeDocx(paragraphs(100), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.paginateAll();
    // To the last line of the first page, then one down: the second page.
    view.cursor().setPosition(doc->pager().page(1).start.pos - 1);
    QCOMPARE(view.currentPage(), 0);
    for (int i = 0; i < 3 && view.currentPage() == 0; ++i) view.typeKey(Qt::Key_Down, Qt::NoModifier);
    QCOMPARE(view.currentPage(), 1);
    for (int i = 0; i < 3 && view.currentPage() == 1; ++i) view.typeKey(Qt::Key_Up, Qt::NoModifier);
    QCOMPARE(view.currentPage(), 0);
}


void WriteTests::typingInTheWindowReachesTheDocument()
{
    WriteWindow w;
    w.show();
    w.view()->setFocus();
    QTest::keyClicks(w.view(), QStringLiteral("Hello"));
    QTest::keyClick(w.view(), Qt::Key_Return);
    QTest::keyClicks(w.view(), QStringLiteral("World"));
    QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Hello\nWorld"));
    QVERIFY(w.isModified());
    QVERIFY(w.windowTitle().contains(QLatin1Char('*')));
    QTest::keyClick(w.view(), Qt::Key_Backspace);
    QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Hello\nWorl"));
    QTest::keyClick(w.view(), Qt::Key_Home, Qt::ShiftModifier);
    QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Worl"));
    QTest::keyClick(w.view(), Qt::Key_Delete);
    QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Hello\n"));
    // Undo and Redo from the ribbon's own commands.
    QTRY_VERIFY(w.act("edit.undo")->isEnabled());   // (the commands follow the text a moment after it changes)
    w.act("edit.undo")->trigger();
    QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Hello\nWorl"));
    QTRY_VERIFY(w.act("edit.redo")->isEnabled());
    w.act("edit.redo")->trigger();
    QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Hello\n"));
}


// ---------------------------------------------------------------- spelling
void WriteTests::spellCheckFindsTheMisspelledWordsOfTheStory()
{
    const SettingGuard upper(QStringLiteral("proof/ignoreUpper"), true, true), numbers(QStringLiteral("proof/ignoreNumbers"), true, true);
    auto doc = textDoc({"The quick brwon fox jumpd over teh lazy dog.", "A second paragraph, correctly spelled.", "NASA and abc123 are let go, so are the 3rd and 21st, but Teh is not."});
    SpellCheck sc(doc->story());
    QCOMPARE(flaggedWords(sc, *doc), (QStringList{"brwon", "jumpd", "teh", "Teh"}));
    // Switched off, it finds nothing; on again, the same.
    sc.setEnabled(false);
    QVERIFY(flaggedWords(sc, *doc).isEmpty());
    sc.setEnabled(true);
    QCOMPARE(flaggedWords(sc, *doc).size(), 4);
}


void WriteTests::spellCheckKeepsItsAnswerForEachParagraph()
{
    QStringList texts;
    for (int i = 0; i < 100; ++i) texts << QStringLiteral("Paragraph number %1 has a misspeled word in it.").arg(i);
    auto doc = textDoc(texts);
    QTextDocument *story = doc->story();
    SpellCheck sc(story);
    const QTextBlock third = story->findBlockByNumber(3);
    QCOMPARE(sc.misspelledIn(third.position(), third.position() + third.length()).size(), 1);
    QCOMPARE(sc.paragraphsChecked(), qint64(1));
    sc.misspelledIn(third.position(), third.position() + third.length());
    QCOMPARE(sc.paragraphsChecked(), qint64(1));   // (kept)
    const int end = story->characterCount();
    QCOMPARE(sc.misspelledIn(0, end).size(), 100);
    QCOMPARE(sc.paragraphsChecked(), qint64(100));
    // An edit in one paragraph makes only that one checked again, and the others move without being checked.
    QTextCursor c(story);
    c.setPosition(third.position() + 9);   // (the end of "Paragraph")
    insertText(*doc, c, QStringLiteral("s"));
    QCOMPARE(sc.misspelledIn(0, story->characterCount()).size(), 100);
    QCOMPARE(sc.paragraphsChecked(), qint64(101));
    c.setPosition(0);
    insertParagraph(*doc, c);
    QCOMPARE(sc.misspelledIn(0, story->characterCount()).size(), 100);
    QVERIFY2(sc.paragraphsChecked() <= 103, "a paragraph cut in two is checked, not the rest");
    // Undo brings the old text back; the answers for it are made again, and right.
    story->undo();
    story->undo();
    QCOMPARE(sc.misspelledIn(0, story->characterCount()).size(), 100);
}


void WriteTests::spellCheckGivesWayWhenThePassIsOutOfTimeAndFinishesInIdleTime()
{
    QStringList texts;
    for (int i = 0; i < 100; ++i) texts << QStringLiteral("Paragraph %1 has a misspeled word.").arg(i);
    auto doc = textDoc(texts);
    SpellCheck sc(doc->story());
    QSignalSpy changed(&sc, &SpellCheck::changed);
    const int end = doc->story()->characterCount();
    QVector<QPair<int, int>> some;
    {
        SpellCheck::Pass pass(sc, 0);
        some = sc.misspelledIn(0, end);
    }
    QVERIFY(some.size() < 100);
    QVERIFY(sc.paragraphsChecked() < 100);
    QVERIFY(sc.pending());
    // The rest is done when nothing else is: the event loop's idle time, and the view is told.
    QTRY_VERIFY(!sc.pending());
    QVERIFY(changed.count() > 0);
    QCOMPARE(sc.paragraphsChecked(), qint64(100));
    QCOMPARE(sc.misspelledIn(0, end).size(), 100);
    QCOMPARE(sc.paragraphsChecked(), qint64(100));
}


void WriteTests::spellCheckFollowsTheLanguageOfTheText()
{
    // "colour" is right in British English and wrong in American.
    const QByteArray body = "<w:p><w:r><w:rPr><w:lang w:val=\"en-GB\"/></w:rPr><w:t xml:space=\"preserve\">colour </w:t></w:r><w:r><w:t>colour</w:t></w:r></w:p>"
                            "<w:p><w:pPr><w:pStyle w:val=\"British\"/></w:pPr><w:r><w:t xml:space=\"preserve\">colour </w:t></w:r><w:r><w:rPr><w:lang w:val=\"en-US\"/></w:rPr><w:t>colour</w:t></w:r></w:p>"
                            "<w:p><w:r><w:rPr><w:lang w:val=\"tlh-KX\"/></w:rPr><w:t>qapla brwon</w:t></w:r></w:p>"
                            "<w:p><w:r><w:rPr><w:noProof/></w:rPr><w:t>brwon</w:t></w:r></w:p>";
    const QByteArray styles = kStyles + "<w:style w:type=\"paragraph\" w:styleId=\"British\"><w:name w:val=\"British\"/><w:basedOn w:val=\"Normal\"/><w:rPr><w:lang w:val=\"en-GB\"/></w:rPr></w:style>";
    auto doc = open(makeDocx(body, styles));
    SpellCheck sc(doc->story());
    sc.setDefaultLanguage(doc->proofingLanguage());
    const QString text = doc->story()->toPlainText();
    QStringList found;
    for (const auto &r : sc.misspelledIn(0, doc->story()->characterCount())) found << QStringLiteral("%1:%2").arg(doc->story()->findBlock(r.first).blockNumber()).arg(text.mid(r.first, r.second - r.first));
    // A run's own language, else its style's, else the document's (American): the second "colour" of the first paragraph, and the one said American in the second.
    // A language with no dictionary, and text marked "do not check", is let alone.
    QCOMPARE(found, (QStringList{"0:colour", "1:colour"}));
    // The document's own default (docDefaults) is what text that says none is: here British.
    QByteArray british = kStyles;
    british.replace("<w:sz w:val=\"23\"/></w:rPr></w:rPrDefault>", "<w:sz w:val=\"23\"/><w:lang w:val=\"en-GB\"/></w:rPr></w:rPrDefault>");
    auto doc2 = textDoc({"colour and brwon"}, british);
    QCOMPARE(doc2->proofingLanguage(), QStringLiteral("en-GB"));
    SpellCheck sc2(doc2->story());
    sc2.setDefaultLanguage(doc2->proofingLanguage());
    QCOMPARE(flaggedWords(sc2, *doc2), (QStringList{"brwon"}));
    // The file still says what it said.
    const QByteArray saved = documentXml(doc->toDocx());
    QVERIFY(saved.contains("<w:lang w:val=\"en-GB\"/>"));
    QVERIFY(saved.contains("<w:lang w:val=\"tlh-KX\"/>"));
}


void WriteTests::theIgnoreListAndTheUserDictionaryChangeTheAnswers()
{
    auto doc = textDoc({"The zorbifyx and the quixzotl are strange, but vlorpish is stranger."});
    SpellCheck sc(doc->story());
    QCOMPARE(flaggedWords(sc, *doc), (QStringList{"zorbifyx", "quixzotl", "vlorpish"}));
    spellingIgnore(QStringLiteral("zorbifyx"));
    QCOMPARE(flaggedWords(sc, *doc), (QStringList{"quixzotl", "vlorpish"}));
    // (Added words go in a file of the test's own.)
    {
        jptest::TestModeGuard testMode;
        spellingAdd(QStringLiteral("quixzotl"));
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/custom.dic"));
    }
    QCOMPARE(flaggedWords(sc, *doc), (QStringList{"vlorpish"}));
}


void WriteTests::misspellingsAreFoundByPositionAndInOrder()
{
    auto doc = textDoc({"One brwon fox", "and teh dog"});
    SpellCheck sc(doc->story());
    const auto first = sc.nextMisspelling(0);
    QCOMPARE(first, qMakePair(4, 9));
    // At or after a position: from inside the word, the word after it.
    const auto second = sc.nextMisspelling(first.second);
    QCOMPARE(doc->story()->toPlainText().mid(second.first, second.second - second.first), QStringLiteral("teh"));
    QCOMPARE(sc.nextMisspelling(second.second), qMakePair(-1, -1));
    // The word a position is in, or at the end of; not the one after the space.
    QCOMPARE(sc.misspellingAt(4), first);
    QCOMPARE(sc.misspellingAt(7), first);
    QCOMPARE(sc.misspellingAt(9), first);
    QCOMPARE(sc.misspellingAt(10), qMakePair(-1, -1));
    QCOMPARE(sc.misspellingAt(0), qMakePair(-1, -1));
}


void WriteTests::misspelledWordsAreUnderlinedInRedOnTheScreenAndNotInTheProof()
{
    auto doc = textDoc({"Alpha brwon gamma and a second line of words"});
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    // Where the word is on the page: the caret at its start and at its end.
    QTextCursor &c = view.cursor();
    c.setPosition(6);
    view.setCursor(c);
    QRect start;
    QVERIFY(view.caretRect(&start));
    c.setPosition(11);
    view.setCursor(c);
    QRect end;
    QVERIFY(view.caretRect(&end));
    c.setPosition(0);
    view.setCursor(c);
    // (Checked as the page is drawn, or a moment after.)
    int count = 0;
    QRect wave;
    QTRY_VERIFY((wave = redBounds(view.grab().toImage(), view.pageRect(0), &count), count > 8));
    // Under the word and nowhere else, just below the line of its letters.
    QVERIFY2(wave.left() >= start.left() - 3 && wave.right() <= end.left() + 3, qPrintable(QStringLiteral("%1..%2 for the word at %3..%4").arg(wave.left()).arg(wave.right()).arg(start.left()).arg(end.left())));
    QVERIFY(wave.top() >= start.top() && wave.bottom() <= start.bottom() + 8);
    // As printed, and in the proof the picture of a page makes, there is none.
    redBounds(view.pageImage(0, 900), QRect(0, 0, 900, 1200), &count);
    QCOMPARE(count, 0);
    // Switched off, it goes.
    view.setSpellingEnabled(false);
    redBounds(view.grab().toImage(), view.pageRect(0), &count);
    QCOMPARE(count, 0);
    view.setSpellingEnabled(true);
    QTRY_VERIFY((redBounds(view.grab().toImage(), view.pageRect(0), &count), count > 8));
}


// Red lines show under the misspelled words of a table's cells, as under those of the paragraphs; the words of a header are not underlined yet.
void WriteTests::misspelledWordsInATableCellAreUnderlinedAndThoseInAHeaderAreNot()
{
    const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/>"
                            "<w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray cell = "<w:tbl><w:tblPr><w:tblW w:w=\"6000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"6000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"6000\" w:type=\"dxa\"/></w:tcPr>"
                            "<w:p><w:r><w:t>Alpha brwon gamma</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p><w:r><w:t>after</w:t></w:r></w:p>";
    const QByteArray header = headerPart("hdr", {"<w:r><w:t>Alpha brwon gamma</w:t></w:r>"});
    auto redIn = [&](const QByteArray &body, const QMap<QString, QByteArray> &parts) {
        auto doc = open(makeDocxWithParts(body, sect, parts));
        if (!doc) return -1;
        PageView view;
        view.resize(1000, 700);
        view.setDocument(doc.get());
        view.show();
        int count = 0;
        for (int i = 0; i < 20 && count == 0; ++i) {   // (checked as the page is drawn, or a moment after)
            redBounds(view.grab().toImage(), view.pageRect(0), &count);
            QTest::qWait(20);
        }
        return count;
    };
    const int inCell = redIn(cell, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>plain words</w:t></w:r>"})}});
    QVERIFY2(inCell > 8, qPrintable(QStringLiteral("%1 red pixels under the misspelled word of a table's cell").arg(inCell)));
    const int inHeader = redIn("<w:p><w:r><w:t>after</w:t></w:r></w:p>", {{QStringLiteral("/word/header1.xml"), header}});
    QCOMPARE(inHeader, 0);
}


void WriteTests::aWordStillBeingTypedIsNotUnderlinedUntilTheCaretMovesOn()
{
    auto doc = textDoc({""});
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    int count = 0;
    const SettingGuard noAutoCorrect(QStringLiteral("proof/autocorrect"), false, true);   // (AutoCorrect would mend the slip)
    for (const QChar ch : QStringLiteral("recieve")) view.insertText(QString(ch));
    redBounds(view.grab().toImage(), view.pageRect(0), &count);
    QCOMPARE(count, 0);
    QCoreApplication::processEvents();   // (what idle time would do)
    QCoreApplication::processEvents();
    redBounds(view.grab().toImage(), view.pageRect(0), &count);
    QCOMPARE(count, 0);
    view.insertText(QStringLiteral(" "));
    QTRY_VERIFY((redBounds(view.grab().toImage(), view.pageRect(0), &count), count > 3));
}


void WriteTests::onlyTheParagraphsOnThePagesInViewAreChecked()
{
    auto doc = open(makeDocx(paragraphs(150), kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.grab();
    SpellCheck *spelling = view.spelling();
    QVERIFY(spelling);
    view.paginateAll();
    QTRY_VERIFY(!spelling->pending());
    const qint64 first = spelling->paragraphsChecked();
    QVERIFY2(first > 0 && first < 40, qPrintable(QString::number(first)));
    // A page further on is checked when it is drawn; the rest of the document, never.
    view.goToPage(4);
    view.grab();
    QTRY_VERIFY(!spelling->pending());
    QVERIFY(spelling->paragraphsChecked() > first);
    QVERIFY(spelling->paragraphsChecked() < 100);
    // A typed character: that paragraph is checked again, and no other.
    view.goToPage(0);
    view.grab();
    const qint64 before = spelling->paragraphsChecked();
    QTextCursor &c = view.cursor();
    c.setPosition(3);
    view.setCursor(c);
    view.insertText(QStringLiteral("x"));
    view.grab();
    QTRY_VERIFY(!spelling->pending());
    QCOMPARE(spelling->paragraphsChecked(), before + 1);
}


void WriteTests::theSpellingMenuOffersSuggestionsIgnoreAllAndAddToDictionary()
{
    // (Ignore All lasts for the whole run: the words this test and its neighbors ignore are their own, so no other test finds them gone, whatever the order)
    auto doc = textDoc({"This is adresss test, and this is fine."});
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    QTextCursor &c = view.cursor();
    // Off a misspelled word: nothing is added.
    c.setPosition(2);
    view.setCursor(c);
    QMenu none;
    QVERIFY(!addSpellingSuggestions(none, &view));
    QVERIFY(none.isEmpty());
    // On one (inside it, and at its end): the dictionary's first suggestions, then Ignore All and Add to Dictionary.
    for (int at : {10, 14}) {
        c.setPosition(at);
        view.setCursor(c);
        QMenu menu;
        QVERIFY(addSpellingSuggestions(menu, &view));
        QStringList texts;
        for (QAction *a : menu.actions()) texts << a->text();
        const QStringList wanted = spellingSuggestions(QStringLiteral("adresss")).mid(0, 6);
        QVERIFY(!wanted.isEmpty());
        QCOMPARE(texts.mid(0, wanted.size()), wanted);
        QCOMPARE(texts[wanted.size()], QStringLiteral("Ignore All"));
        QCOMPARE(texts[wanted.size() + 1], QStringLiteral("Add to Dictionary"));
        QVERIFY(menu.actions().first()->font().bold());
    }
    // Choosing a suggestion changes the word, in one step that undoes.
    c.setPosition(10);
    view.setCursor(c);
    QMenu menu;
    QVERIFY(addSpellingSuggestions(menu, &view));
    const QString chosen = menu.actions().first()->text();
    menu.actions().first()->trigger();
    QCOMPARE(doc->story()->toPlainText(), QStringLiteral("This is %1 test, and this is fine.").arg(chosen));
    doc->story()->undo();
    QCOMPARE(doc->story()->toPlainText(), QStringLiteral("This is adresss test, and this is fine."));
    // Ignore All lets the word go for the session, and the pages are drawn again.
    QMenu again;
    QVERIFY(addSpellingSuggestions(again, &view));
    QSignalSpy changed(view.spelling(), &SpellCheck::changed);
    for (QAction *a : again.actions())
        if (a->text() == QStringLiteral("Ignore All")) a->trigger();
    QCOMPARE(view.spelling()->misspellingAt(10), qMakePair(-1, -1));
    QVERIFY(changed.count() > 0);
}

void WriteTests::suggestionsAreTheSameEveryTimeAndAHardWordStopsAtTheWorkLimit()
{
    // The search is limited by a count of checks, not by time: the same word gives the same list and the same count, and a word
    // that would search for very long stops at the limit (without a limit these make millions of checks and take seconds).
    const QString en = jp::dict::match(QStringLiteral("en-US"));
    if (!jp::dict::hasSpelling(en)) QSKIP("no English dictionary");
    const QStringList first = jp::dict::suggest(en, QStringLiteral("adress"));
    const long long firstSteps = jp::dict::lastSuggestSteps();
    QVERIFY(!first.isEmpty());
    QVERIFY(firstSteps > 0);
    QVERIFY2(firstSteps < jp::dict::suggestStepLimit(en), "an ordinary word finishes its whole search");
    for (int again = 0; again < 3; ++again) {
        QCOMPARE(jp::dict::suggest(en, QStringLiteral("adress")), first);
        QCOMPARE(jp::dict::lastSuggestSteps(), firstSteps);
    }
    const struct { const char *tag, *word; } hard[] = {
        {"en-US", "yqopinhcisbfwhzlfvuecfnsrleczg"},
        {"de-DE", "xybreilpetuowljfokscpoithfcpjm"},
        {"es-MX", "oe\u00f3nb\u00e9seclyzj\u00f1qac\u00fc\u00f1emqjbit\u00f3tr\u00f3"},
    };
    for (const auto &h : hard) {
        const QString code = jp::dict::match(QString::fromLatin1(h.tag));
        if (!jp::dict::hasSpelling(code)) continue;
        const QString word = QString::fromUtf8(h.word);
        const QStringList list = jp::dict::suggest(code, word);
        const long long steps = jp::dict::lastSuggestSteps();
        const long long limit = jp::dict::suggestStepLimit(code);
        QVERIFY2(limit > 0, h.tag);
        QVERIFY2(steps >= limit, qPrintable(QStringLiteral("%1: %2 checks, limit %3").arg(code).arg(steps).arg(limit)));
        QVERIFY2(steps < limit + limit / 10, qPrintable(QStringLiteral("%1: %2 checks, limit %3").arg(code).arg(steps).arg(limit)));
        QCOMPARE(jp::dict::suggest(code, word), list);
        QCOMPARE(jp::dict::lastSuggestSteps(), steps);
    }
}

void WriteTests::aWordOverTheSuggestionLengthGetsNoSuggestions()
{
    const QString en = jp::dict::match(QStringLiteral("en-US"));
    if (!jp::dict::hasSpelling(en)) QSKIP("no English dictionary");
    QVERIFY(jp::dict::suggest(en, QString(jp::dict::kMaxSuggestLength + 1, QLatin1Char('x'))).isEmpty());
    QCOMPARE(jp::dict::lastSuggestSteps(), 0);
    jp::dict::suggest(en, QString(jp::dict::kMaxSuggestLength, QLatin1Char('x')));
    QVERIFY(jp::dict::lastSuggestSteps() > 0);
}


void WriteTests::rightClickingAMisspelledWordInTheWindowShowsItsSuggestions()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    WriteWindow w;
    w.setDocument(textDoc({"A word that is wrongg here."}), QString());
    w.show();
    QTextCursor &c = w.view()->cursor();
    c.setPosition(17);
    w.view()->setCursor(c);
    QStringList texts;
    QTimer::singleShot(100, [&] {
        if (auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            for (QAction *a : m->actions()) texts << a->text();
            m->close();
        }
    });
    Q_EMIT w.view()->contextMenuWanted(w.view()->mapToGlobal(QPoint(300, 300)));
    QVERIFY2(texts.contains(QStringLiteral("Ignore All")) && texts.contains(QStringLiteral("Add to Dictionary")), qPrintable(texts.join(QLatin1Char('|'))));
    QVERIFY(texts.indexOf(QStringLiteral("Ignore All")) > 0);   // (the suggestions come first, then the usual commands)
    QVERIFY(texts.size() > texts.indexOf(QStringLiteral("Add to Dictionary")) + 3);
}


void WriteTests::reviewSpellingStepsThroughTheMisspellingsFromTheCaret()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    WriteWindow w;
    w.setDocument(textDoc({"First wrongg word, and wrongg again.", "And a secnd one, plus fourh and then bluh."}), QString());
    w.show();
    QCOMPARE(w.act("review.spelling")->shortcut(), QKeySequence(Qt::Key_F7));
    w.act("review.spelling")->trigger();
    auto *pane = w.findChild<SpellPane *>();
    QVERIFY(pane && pane->isVisible());
    auto button = [&](const char *name) { return pane->findChild<QPushButton *>(QString::fromLatin1(name)); };
    auto *suggestions = pane->findChild<QListWidget *>(QStringLiteral("spellSuggestions"));
    QVERIFY(button("spellChange") && button("spellChangeAll") && button("spellIgnore") && button("spellIgnoreAll") && button("spellAdd") && suggestions);
    // The first misspelled word from the caret is shown, selected in the text, with the dictionary's suggestions.
    QTRY_COMPARE(pane->word(), QStringLiteral("wrongg"));
    QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("wrongg"));
    QVERIFY(suggestions->count() > 0);
    QCOMPARE(suggestions->currentRow(), 0);
    QCOMPARE(pane->findChild<QLabel *>(QStringLiteral("spellWord"))->text(), QStringLiteral("wrongg"));
    // Change All puts the chosen word in place of every one like it, in one step that undoes.
    const QString chosen = suggestions->currentItem()->text();
    button("spellChangeAll")->click();
    QCOMPARE(w.document()->story()->toPlainText().section(QLatin1Char('\n'), 0, 0), QStringLiteral("First %1 word, and %1 again.").arg(chosen));
    QTRY_COMPARE(pane->word(), QStringLiteral("secnd"));
    w.document()->story()->undo();
    QCOMPARE(w.document()->story()->toPlainText().section(QLatin1Char('\n'), 0, 0), QStringLiteral("First wrongg word, and wrongg again."));   // (both come back)
    w.document()->story()->redo();
    // Ignore passes this one by; Change takes the chosen suggestion; the pane goes on.
    button("spellIgnore")->click();
    QTRY_COMPARE(pane->word(), QStringLiteral("fourh"));
    QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("fourh"));
    suggestions->setCurrentRow(0);
    const QString fix = suggestions->currentItem()->text();
    button("spellChange")->click();
    QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("plus %1 and then").arg(fix)));
    QTRY_COMPARE(pane->word(), QStringLiteral("bluh"));
    // Ignore All, and Add to Dictionary, take the word out for good; when none is left the check is complete.
    {
        jptest::TestModeGuard testMode;
        button("spellAdd")->click();
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/custom.dic"));
        Speller::get().reload();   // (the added word is let go of in this program too: the next test, or a second run, starts without it)
    }
    QTRY_VERIFY(pane->complete());   // (the search goes on in slices: the word is empty while it looks, too)
    QCOMPARE(pane->word(), QString());
    QVERIFY(pane->findChild<QLabel *>(QStringLiteral("spellStatus"))->text().contains(QStringLiteral("complete")));
    QVERIFY(!button("spellChange")->isEnabled() && !button("spellIgnore")->isEnabled());
    // (The check came back to where it began: the one left by Ignore is still marked on the page.)
    QCOMPARE(w.view()->spelling()->misspellingAt(w.document()->story()->toPlainText().indexOf(QStringLiteral("secnd"))).first, w.document()->story()->toPlainText().indexOf(QStringLiteral("secnd")));
}


void WriteTests::reviewSpellingBeginsAtTheCaretAndComesBackToWhereItBegan()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    WriteWindow w;
    w.setDocument(textDoc({"Zzalpha is first.", "Then zzbeta follows.", "And zzgamma last."}), QString());
    w.show();
    const QString text = w.document()->story()->toPlainText();
    QTextCursor &c = w.view()->cursor();
    c.setPosition(text.indexOf(QStringLiteral("zzbeta")));
    w.view()->setCursor(c);
    w.act("review.spelling")->trigger();
    auto *pane = w.findChild<SpellPane *>();
    QVERIFY(pane);
    auto ignore = [&] { pane->findChild<QPushButton *>(QStringLiteral("spellIgnore"))->click(); };
    QTRY_COMPARE(pane->word(), QStringLiteral("zzbeta"));
    ignore();
    QTRY_COMPARE(pane->word(), QStringLiteral("zzgamma"));
    ignore();
    QTRY_COMPARE(pane->word(), QStringLiteral("Zzalpha"));   // (from the top)
    ignore();
    QTRY_VERIFY(pane->complete());   // (the search goes on in slices: the word is empty while it looks, too)
    QCOMPARE(pane->word(), QString());
    QTRY_VERIFY(pane->complete());
    // Ignore All on the last one of a document with one left.
    w.setDocument(textDoc({"Only zzsolitary here."}), QString());
    w.act("review.spelling")->trigger();
    QTRY_COMPARE(w.findChild<SpellPane *>()->word(), QStringLiteral("zzsolitary"));
    w.findChild<SpellPane *>()->findChild<QPushButton *>(QStringLiteral("spellIgnoreAll"))->click();
    QTRY_VERIFY(w.findChild<SpellPane *>()->complete());
    QCOMPARE(w.view()->spelling()->misspellingAt(6), qMakePair(-1, -1));
}


// Text from a document that looks like markup naming a picture (around a word the spelling pane stops at, or the name of a file that can't be opened) is shown
// as the text it is: no label or message box takes it for markup.
void WriteTests::hostileDocumentTextIsShownAsText()
{
    using plainprobe::readsAPicture;
    QVERIFY(plainprobe::probeSeesTheTrap());
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    WriteWindow w;
    w.setDocument(textDoc({QStringLiteral("zzlonely ") + plainprobe::hostile().toHtmlEscaped()}), QString());
    w.show();
    QTextCursor &start = w.view()->cursor();
    start.setPosition(0);
    w.view()->setCursor(start);
    w.act("review.spelling")->trigger();
    auto *pane = w.findChild<SpellPane *>();
    QVERIFY(pane);
    QTRY_VERIFY(!pane->word().isEmpty());   // (which word it stops at first depends on the computer's word lists: any of them shows the text around it)
    auto *wordLabel = pane->findChild<QLabel *>(QStringLiteral("spellWord"));
    QVERIFY(wordLabel);
    QCOMPARE(wordLabel->textFormat(), Qt::PlainText);
    int around = 0;
    for (const QLabel *l : pane->findChildren<QLabel *>()) {
        QVERIFY2(!readsAPicture(l), qPrintable(l->text()));
        around += l->text().contains(QStringLiteral("hostname"));
    }
    QVERIFY(around >= 1);   // the words around it are shown
    // The box that says a file can't be opened.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile f(dir.filePath(QStringLiteral("bad.docx")));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("not a document");
    f.close();
    bool seen = false, plain = false;
    QTimer::singleShot(0, [&] {
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            seen = true;
            plain = box->textFormat() == Qt::PlainText && !readsAPicture(box);
            box->close();
        }
    });
    w.openFile(f.fileName());
    QVERIFY(seen);
    QVERIFY(plain);
}


void WriteTests::theSpellingPaneNeverHoldsTheWindowForAWholeDocument()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    WriteWindow w;
    w.setDocument(open(makeDocx(paragraphs(1500) + "<w:p><w:r><w:t>and one recieve at the very end</w:t></w:r></w:p>", kStyles)), QString());
    w.show();
    w.act("review.spelling")->trigger();   // (back at once, with what a slice of time could check)
    auto *pane = w.findChild<SpellPane *>();
    QVERIFY(pane);
    QVERIFY(pane->searching());
    QVERIFY(!pane->complete());
    QVERIFY(pane->findChild<QLabel *>(QStringLiteral("spellStatus"))->text().contains(QStringLiteral("Checking")));
    QVERIFY(!pane->findChild<QPushButton *>(QStringLiteral("spellIgnore"))->isEnabled());
    // The window goes on working, and the pane gets to the word.
    QTRY_COMPARE_WITH_TIMEOUT(pane->word(), QStringLiteral("recieve"), 30000);
    QVERIFY(!pane->searching());
    QVERIFY(pane->findChild<QPushButton *>(QStringLiteral("spellIgnore"))->isEnabled());
    QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("recieve"));
}


void WriteTests::changeAllGoesOnFromTheWordWhateverTheEarlierOnesChangedBy()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    const SettingGuard grammarOff(QStringLiteral("proof/checkGrammarAsYouType"), false, true);   // (the text repeats a word on purpose: this is about spelling)
    WriteWindow w;
    w.setDocument(textDoc({"wrongg wrongg wrongg", "zztwo wrongg zzthree"}), QString());
    w.show();
    QTextCursor &c = w.view()->cursor();
    c.setPosition(w.document()->story()->findBlockByNumber(1).position());
    w.view()->setCursor(c);
    w.act("review.spelling")->trigger();
    auto *pane = w.findChild<SpellPane *>();
    auto click = [&](const char *name) { pane->findChild<QPushButton *>(QString::fromLatin1(name))->click(); };
    QTRY_COMPARE(pane->word(), QStringLiteral("zztwo"));
    click("spellIgnore");
    QTRY_COMPARE(pane->word(), QStringLiteral("wrongg"));
    auto *suggestions = pane->findChild<QListWidget *>(QStringLiteral("spellSuggestions"));
    QVERIFY(suggestions->count() > 0);
    const QString chosen = suggestions->item(0)->text();
    QVERIFY2(chosen.size() != 6, "a suggestion of another length shifts what follows");
    click("spellChangeAll");
    QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("%1 %1 %1\nzztwo %1 zzthree").arg(chosen));
    // The next is the one just after the word, though the three before it changed length; then the check ends where it began, not at "zztwo" again.
    QTRY_COMPARE(pane->word(), QStringLiteral("zzthree"));
    click("spellIgnore");
    QTRY_VERIFY2(pane->complete(), qPrintable(pane->word()));
}


void WriteTests::checkingSpellingAsYouTypeCanBeTurnedOffInTheReviewTab()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);   // (what the test begins with, and what the person had comes back)
    WriteWindow w;
    w.setDocument(textDoc({"A recieve here."}), QString());
    w.show();
    QAction *action = w.act("review.checkAsType");
    QVERIFY(action->isCheckable() && action->isChecked());
    QVERIFY(w.view()->spellingEnabled());
    action->trigger();
    QVERIFY(!action->isChecked());
    QVERIFY(!w.view()->spellingEnabled());
    int count = 0;
    redBounds(w.view()->grab().toImage(), w.view()->pageRect(0), &count);
    QCOMPARE(count, 0);
    // A window opened after remembers the choice.
    WriteWindow other;
    QVERIFY(!other.view()->spellingEnabled());
    action->trigger();
    QVERIFY(w.view()->spellingEnabled());
    WriteWindow third;
    QVERIFY(third.view()->spellingEnabled());
}

void WriteTests::checkingSpellingAsYouTypeIsOneChoiceInOptions()
{
    const SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
    WriteWindow w, other;
    for (WriteWindow *x : {&w, &other}) {
        x->setDocument(textDoc({"A recieve here."}), QString());
        x->show();
    }
    int count = 0;
    redBounds(w.view()->grab().toImage(), w.view()->pageRect(0), &count);
    QVERIFY(count > 0);
    // Options: the box is found (by its words), looked at, set, and the dialog accepted; the timer keeps looking until the dialog is up.
    QString boxText;
    bool boxWas = false;
    QTimer watch;
    watch.setInterval(20);
    QObject::connect(&watch, &QTimer::timeout, &watch, [&] {
        auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d) return;
        watch.stop();
        for (QCheckBox *box : d->findChildren<QCheckBox *>())
        if (box->text().contains(QLatin1String("spelling as you type"), Qt::CaseInsensitive)) {
            boxText = box->text();
            boxWas = box->isChecked();
            box->setChecked(false);
        }
        d->accept();
    });
    watch.start();
    w.act("file.options")->trigger();
    QCOMPARE(boxText, QStringLiteral("Check spelling as you type"));
    QVERIFY(boxWas);
    QVERIFY(!w.view()->spellingEnabled());
    QVERIFY(!other.view()->spellingEnabled());   // (the other window, at once)
    QVERIFY(!other.act("review.checkAsType")->isChecked());
    count = -1;
    redBounds(w.view()->grab().toImage(), w.view()->pageRect(0), &count);
    QCOMPARE(count, 0);
    QVERIFY(!Settings::get().value(QStringLiteral("proof/checkAsYouType"), true).toBool());
    WriteWindow later;
    QVERIFY(!later.view()->spellingEnabled());   // (remembered)
}


void WriteTests::aStyleThatSetsALanguageGivesItToTheTextAndTakesItAway()
{
    const QByteArray styles = kStyles +
                              "<w:style w:type=\"paragraph\" w:styleId=\"British\"><w:name w:val=\"British\"/><w:basedOn w:val=\"Normal\"/><w:rPr><w:lang w:val=\"en-GB\"/></w:rPr></w:style>"
                              "<w:style w:type=\"character\" w:styleId=\"BritishChar\"><w:name w:val=\"BritishChar\"/><w:rPr><w:lang w:val=\"en-GB\"/></w:rPr></w:style>";
    const QByteArray body = "<w:p><w:r><w:t>colour</w:t></w:r></w:p><w:p><w:r><w:t>colour</w:t></w:r></w:p><w:p><w:r><w:rPr><w:lang w:val=\"en-GB\"/></w:rPr><w:t>colour</w:t></w:r></w:p>";
    auto doc = open(makeDocx(body, styles));
    QTextDocument *story = doc->story();
    SpellCheck sc(story);
    sc.setDefaultLanguage(doc->proofingLanguage());
    auto flagged = [&] {
        QList<int> blocks;
        for (const auto &r : sc.misspelledIn(0, story->characterCount())) blocks << story->findBlock(r.first).blockNumber();
        return blocks;
    };
    QCOMPARE(flagged(), (QList<int>{0, 1}));
    // A paragraph style that says British gives it to the paragraph's text; another style takes it away again. What a run says itself stays.
    QTextCursor c(story);
    c.setPosition(story->findBlockByNumber(0).position());
    applyParagraphStyle(*doc, c, QStringLiteral("British"));
    QCOMPARE(flagged(), (QList<int>{1}));
    applyParagraphStyle(*doc, c, QStringLiteral("Normal"));
    QCOMPARE(flagged(), (QList<int>{0, 1}));
    c.setPosition(story->findBlockByNumber(2).position());
    applyParagraphStyle(*doc, c, QStringLiteral("Heading1"));
    QCOMPARE(flagged(), (QList<int>{0, 1}));   // (its own British stays)
    applyParagraphStyle(*doc, c, QStringLiteral("Normal"));
    // A character style does the same for the letters it is given to.
    c.setPosition(story->findBlockByNumber(1).position());
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    applyCharacterStyle(*doc, c, QStringLiteral("BritishChar"));
    QCOMPARE(flagged(), (QList<int>{0}));
    // Clearing the formatting leaves a run's own language, as the file keeps it.
    c.setPosition(story->findBlockByNumber(2).position());
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    clearFormatting(*doc, c);
    QCOMPARE(flagged(), (QList<int>{0}));
    QVERIFY(documentXml(doc->toDocx()).contains("<w:lang w:val=\"en-GB\"/>"));
}


void WriteTests::searchingForMisspellingsGoesInSlicesOfBoundedWork()
{
    QStringList texts;
    for (int i = 0; i < 400; ++i) texts << (i == 300 ? QStringLiteral("One recieve here.") : QStringLiteral("Paragraph %1 is correct and clean.").arg(i));
    auto doc = textDoc(texts);
    QTextDocument *story = doc->story();
    SpellCheck sc(story);
    int from = 0, slices = 0, next = 0;
    QPair<int, int> found{-1, -1};
    qint64 before = sc.paragraphsChecked();
    SpellCheck::Step step;
    while ((step = sc.search(from, 0, &found, &next)) == SpellCheck::Step::More) {
        ++slices;
        // (A slice with no time to spend does the work of one paragraph, so that the search goes on.)
        QCOMPARE(sc.paragraphsChecked() - before, qint64(1));
        before = sc.paragraphsChecked();
        QVERIFY(next > from);
        from = next;
        QVERIFY(slices < 1000);
    }
    QCOMPARE(step, SpellCheck::Step::Found);
    QCOMPARE(slices, 300);
    QCOMPARE(story->toPlainText().mid(found.first, found.second - found.first), QStringLiteral("recieve"));
    // On from the word: the rest of the story has none, and the search says so.
    from = found.second;
    while ((step = sc.search(from, 0, &found, &next)) == SpellCheck::Step::More) from = next;
    QCOMPARE(step, SpellCheck::Step::None);
    // What was checked is kept: the whole story again takes one slice and no checking.
    before = sc.paragraphsChecked();
    QCOMPARE(sc.search(0, 0, &found, &next), SpellCheck::Step::Found);
    QCOMPARE(sc.search(found.second, 0, &found, &next), SpellCheck::Step::None);
    QCOMPARE(sc.paragraphsChecked(), before);
}


void WriteTests::aLongParagraphIsCheckedInPiecesOfBoundedWork()
{
    QString text;
    for (int i = 0; i < 30000; ++i) text += (i % 1000 == 999 ? QStringLiteral("recieve ") : QStringLiteral("word "));
    auto doc = textDoc({text});
    QTextDocument *story = doc->story();
    SpellCheck sc(story);
    const int end = story->characterCount();
    {
        SpellCheck::Pass pass(sc, 0);
        sc.misspelledIn(0, end);
    }
    // A pass with no time does one piece of it, not the whole; the rest is for idle time.
    QVERIFY2(sc.wordsChecked() > 0 && sc.wordsChecked() < 3000, qPrintable(QString::number(sc.wordsChecked())));
    QVERIFY(sc.pending());
    QTRY_VERIFY(!sc.pending());
    QCOMPARE(sc.wordsChecked(), qint64(30000));   // (each word once, though it took pieces)
    QCOMPARE(sc.misspelledIn(0, end).size(), 30);
    QCOMPARE(sc.paragraphsChecked(), qint64(1));
    // A typed character in it: the same, one piece within the pass.
    QTextCursor c(story);
    c.setPosition(5);
    insertText(*doc, c, QStringLiteral("s"));
    const qint64 before = sc.wordsChecked();
    {
        SpellCheck::Pass pass(sc, 0);
        sc.misspelledIn(0, story->characterCount());
    }
    QVERIFY2(sc.wordsChecked() - before > 0 && sc.wordsChecked() - before < 3000, qPrintable(QString::number(sc.wordsChecked() - before)));
    QTRY_VERIFY(!sc.pending());
    QCOMPARE(sc.misspelledIn(0, story->characterCount()).size(), 30);
    QCOMPARE(sc.paragraphsChecked(), qint64(2));
    // The search, too, goes through it in pieces: a misspelling near the start is found without checking the rest.
    QTextCursor d(story);
    d.setPosition(7);
    insertText(*doc, d, QStringLiteral("s"));   // ("swsord")
    const qint64 beforeSearch = sc.wordsChecked();
    QPair<int, int> found;
    int next = 0;
    QCOMPARE(sc.search(0, 0, &found, &next), SpellCheck::Step::Found);
    QVERIFY2(sc.wordsChecked() - beforeSearch < 3000, qPrintable(QString::number(sc.wordsChecked() - beforeSearch)));
    QCOMPARE(story->toPlainText().mid(found.first, found.second - found.first), QStringLiteral("swsord"));
}


void WriteTests::theSpellingCacheDoesNotKeepTheTextOfTheDocument()
{
    QStringList texts;
    for (int i = 0; i < 2000; ++i) texts << QStringLiteral("Paragraph number %1 is made of ordinary words that are all spelled right, and it goes on for a while so that it is long enough to count.").arg(i);
    auto doc = textDoc(texts);
    SpellCheck sc(doc->story());
    sc.misspelledIn(0, doc->story()->characterCount());
    QCOMPARE(sc.paragraphsChecked(), qint64(2000));
    const qint64 textBytes = qint64(doc->story()->characterCount()) * 2;
    QVERIFY2(sc.keptBytes() * 2 < textBytes, qPrintable(QStringLiteral("%1 bytes kept for %2 bytes of text").arg(sc.keptBytes()).arg(textBytes)));
}


void WriteTests::theUserDictionaryIsReadAndWrittenSafely()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("custom.dic"));
    auto put = [&](const QByteArray &bytes) {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(bytes);
    };
    auto get = [&] {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    // A file that doesn't end with a newline: the next word begins a line of its own.
    put("alpha\nbeta");
    QString error;
    Speller speller(path);
    QVERIFY(speller.add(QStringLiteral("gamma"), &error));
    QCOMPARE(get(), QByteArray("alpha\nbeta\ngamma\n"));
    QCOMPARE(userDictionaryWords(path), (QStringList{"alpha", "beta", "gamma"}));
    // A word that is empty or has a line in it is not written, so that no two words are made of one.
    QVERIFY(!speller.add(QStringLiteral("  "), &error));
    QVERIFY(!speller.add(QStringLiteral("two\nwords"), &error));
    QCOMPARE(get(), QByteArray("alpha\nbeta\ngamma\n"));
    // A byte order mark, Windows line ends, blanks, and spaces around a word.
    put("\xEF\xBB\xBF" "one\r\n\r\n  two \r\nthree");
    QCOMPARE(userDictionaryWords(path), (QStringList{"one", "two", "three"}));
    // The read is bounded: a file of a great many words is read as far as the limit.
    QByteArray big;
    for (int i = 0; i < 400000; ++i) big += "word" + QByteArray::number(i) + "\n";
    put(big);
    const int words = int(userDictionaryWords(path).size());
    QVERIFY2(words > 10000 && words < 400000, qPrintable(QString::number(words)));
    // A file that can't be written is said, with the reason.
    Speller nowhere(dir.filePath(QStringLiteral("none/custom.dic")));
    error.clear();
    QVERIFY(!nowhere.add(QStringLiteral("x"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(userDictionaryWords(dir.filePath(QStringLiteral("none/custom.dic"))).isEmpty());
}


void WriteTests::addingAWordThatCantBeSavedDoesNotCountAndIsSaidOnce()
{
    QTemporaryDir dir;
    struct Restore {
        ~Restore() { Speller::setUserDictionaryPath(QString()); }
    } restore;
    // (The path is a folder, so nothing can be written there.)
    Speller::setUserDictionaryPath(dir.path());
    QString first, second;
    QVERIFY(!spellingAdd(QStringLiteral("qzxfailone"), &first));
    QVERIFY(!first.isEmpty());
    QVERIFY(!spellingAdd(QStringLiteral("qzxfailtwo"), &second));
    QVERIFY(second.isEmpty());   // (said once)
    QVERIFY(!Speller::get().check(QStringLiteral("en-US"), QStringLiteral("qzxfailone")));   // (a word that was not saved is not accepted: what is kept is what the file holds)
    // When a save works the next failure is news again.
    Speller::setUserDictionaryPath(dir.filePath(QStringLiteral("custom.dic")));
    QVERIFY(spellingAdd(QStringLiteral("qzxsaved")));
    QVERIFY(userDictionaryWords(dir.filePath(QStringLiteral("custom.dic"))).contains(QStringLiteral("qzxsaved")));
    Speller::setUserDictionaryPath(dir.path());
    QString third;
    QVERIFY(!spellingAdd(QStringLiteral("qzxfailthree"), &third));
    QVERIFY(!third.isEmpty());
}


// The suite's own names are right in every language the checker has, with a possessive, whatever the options let go; a typo beside a name is still flagged.
void WriteTests::theNamesOfTheSuiteAreNeverFlaggedInAnyLanguage()
{
    const QStringList names = {QStringLiteral("JeffWrite"), QStringLiteral("JeffPub"),    QStringLiteral("JeffDeck"), QStringLiteral("JeffOffice"),
                               QStringLiteral("JeffCrunch"), QStringLiteral("JeffDrive"), QStringLiteral("JeffMail"), QStringLiteral("JeffBase"), QStringLiteral("LLC")};
    QVERIFY(dict::languages().size() >= 12);
    for (const dict::Language &l : dict::languages()) {
        for (const bool upper : {false, true}) {
            Speller::Rules rules;
            rules.ignoreUpper = upper;
            rules.ignoreNumbers = false;
            for (const QString &name : names)
                for (const QString &form : {name, name + QStringLiteral("'s"), name + QChar(0x2019) + QLatin1Char('s'), name.toUpper() + QStringLiteral("'S"), name.toUpper() + QChar(0x2019) + QLatin1Char('S'),
                                            name + QStringLiteral("'S")})   // (the possessive of a name in capitals is in capitals)
                    QVERIFY2(Speller::get().check(l.code, form, rules), qPrintable(l.code + QLatin1Char(' ') + form + (upper ? " (capitals let go)" : "")));
        }
        // In a paragraph, as the checker as you type reads it.
        QTextDocument doc;
        doc.setPlainText(names.join(QLatin1Char(' ')) + QStringLiteral(" JeffWrite's, JeffPub\u2019s."));
        QVERIFY2(misspellingsIn(doc.begin(), l.code).isEmpty(), qPrintable(l.code));
    }
    // Only the names are let through: a word that is not one, and a name misspelled, are still wrong.
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("JeffWritee Jeffoffice qzxqzx"));
    QCOMPARE(int(misspellingsIn(doc.begin(), QStringLiteral("en-US")).size()), 3);
}

