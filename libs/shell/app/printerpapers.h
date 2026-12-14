#pragma once
// The paper sizes the selected printer offers, for the Size menus and the Page Setup size lists of the four apps (printerpapers.cpp). Below an app's own standard sizes, after a separator,
// the sizes the printer has that the standard list does not: each with its name and its size in the person's units. Choosing one sets the page to that size, which every file format
// keeps as a custom size, so the document opens the same where there is no printer.
// The printer's information comes through a PrinterPaperSource, so that a test (and a computer with no printer) never depends on this machine's printers.

#include <QList>
#include <QSizeF>
#include <QString>
#include <functional>

class QAction;
class QComboBox;
class QMenu;

namespace jp {

// A paper size as a printer reports it: its name (from outside: shown as plain text, cut short) and its size in points.
struct PrinterPaper {
    QString name;
    QSizeF points;   // upright (the narrow side across); sizes are kept to a quarter of a point, which every file format holds exactly
};

// Where the sizes come from. The system's printers are the one the program uses; a test gives its own.
class PrinterPaperSource {
public:
    virtual ~PrinterPaperSource() = default;
    // The sizes the printer offers, as it reports them (any number, any names, any dimensions; the list below cleans them). `printer` empty: no printer is selected.
    virtual QList<PrinterPaper> papers(const QString &printer) const = 0;
    // The printer to ask when none was chosen on a Print page (the computer's default one); empty for none.
    virtual QString defaultPrinter() const = 0;
};

// The printer a Print page last chose in this run (empty: the computer's default one). The Print pages tell it here; the menus follow.
void setSelectedPrinter(const QString &name);
QString selectedPrinter();

// A test's source stands in for the system's while this object lives (the program never makes one); the one before comes back at the end. Not for threads.
class ScopedPrinterPaperSource {
public:
    explicit ScopedPrinterPaperSource(PrinterPaperSource *source);
    ~ScopedPrinterPaperSource();
    ScopedPrinterPaperSource(const ScopedPrinterPaperSource &) = delete;
    ScopedPrinterPaperSource &operator=(const ScopedPrinterPaperSource &) = delete;
private:
    PrinterPaperSource *m_before;
    QString m_selectedBefore;
};

// The most sizes a menu or list shows, the sides a size may have (points: one inch to fifty-six inches, which a page of JeffDeck, JeffCrunch, and JeffPub holds; JeffWrite asks for its own, twenty-two inches), how far two sizes may differ and still be the
// same paper (points), the longest name shown (characters), and the most entries read from a printer (a printer that reports more is not believed past these).
constexpr int kMaxPrinterPapers = 30;
constexpr double kLeastPaperSide = 72, kMostPaperSide = 4032;
constexpr double kSamePaperPoints = 1.5;
constexpr int kMaxPaperNameChars = 40;
constexpr int kMaxPrinterPapersRead = 2000;

// The sizes of the selected printer that none of `standard` has (each in either direction, within a small tolerance, whatever the names), cleaned: absurd sizes and repeats left
// out, names made plain and cut, at most kMaxPrinterPapers. Empty with no printer or one that reports nothing.
// `mostSide` is the longest side the app's pages and files hold (a page past it would not be kept in every file kind).
QList<PrinterPaper> extraPrinterPapers(const QList<QSizeF> &standard, double mostSide = kMostPaperSide);

// The words for one entry: its name and its size in the person's units ("Photo 4 × 6 (4" × 6")"); the size alone for a name that is empty.
QString printerPaperLabel(const PrinterPaper &paper);

// Puts the printer's extra sizes in `menu` before `before` (at the end when it is null): after a separator, one checkable action each, then a separator when `before` follows. Each
// time the menu is about to show, the ones put before are taken out and the printer asked again, so the list follows the selected printer. `isCurrent` says which is checked.
// Nothing is added (no separator either) when there are none. `choose` is told the size the person chose, upright.
void followPrinterPapers(QMenu *menu, QAction *before, const std::function<QList<QSizeF>()> &standard, const std::function<void(const PrinterPaper &)> &choose,
                         const std::function<bool(const PrinterPaper &)> &isCurrent = {}, double mostSide = kMostPaperSide);
// The same, put once now (a test, or a menu built each time it opens); returns the number of sizes added.
int addPrinterPaperActions(QMenu *menu, QAction *before, const QList<QSizeF> &standard, const std::function<void(const PrinterPaper &)> &choose,
                           const std::function<bool(const PrinterPaper &)> &isCurrent = {}, double mostSide = kMostPaperSide);

// A size list (a combo box): after a separator, the extra sizes as items whose data under kPrinterPaperRole is the size in points. Returns the number added; a box that is filled again
// is cleared first by its owner. printerPaperOfItem gives the size of an item (false for an item that is not one of these).
constexpr int kPrinterPaperRole = 0x0100 + 77;   // Qt::UserRole + 77
int addPrinterPaperItems(QComboBox *box, const QList<QSizeF> &standard, double mostSide = kMostPaperSide);
bool printerPaperOfItem(const QComboBox *box, int index, QSizeF *points);

// Whether two sizes are the same paper (either way turned, within the tolerance).
bool samePaper(const QSizeF &a, const QSizeF &b);

} // namespace jp
