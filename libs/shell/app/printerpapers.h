#pragma once
// The paper sizes the selected printer offers, for the Size menus and the Page Setup size lists of the four apps (printerpapers.cpp). Below an app's own standard sizes, after a separator,
// the sizes the printer has that the standard list does not: each with its name and its size in the person's units. Choosing one sets the page to that size, which every file format
// keeps as a custom size, so the document opens the same where there is no printer.
// The printer's information comes through a PrinterPaperSource, so that a test (and a computer with no printer) never depends on this machine's printers.
// Asking a printer can take seconds (a network printer that is off), so the menus and lists never ask it themselves: it is asked on a thread of its own (jp::WorkThread's detached form),
// the last answer is kept, a menu or list shows what is known now, and when an answer comes it is made again. All of this is used from the main thread only.

#include <QList>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <functional>

class QAction;
class QObject;
class QComboBox;
class QMenu;
class QPrinter;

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
    // (Both functions are called on a thread of their own, and may take as long as they like.)
    // The sizes the printer offers, as it reports them (any number, any names, any dimensions; the list below cleans them). `printer` empty: no printer is selected.
    virtual QList<PrinterPaper> papers(const QString &printer) const = 0;
    // The printer to ask when none was chosen on a Print page (the computer's default one); empty for none.
    virtual QString defaultPrinter() const = 0;
    // The names of the printers the computer has now (empty: not told). A printer that was chosen once and is not among them has gone: the default one is used instead.
    virtual QStringList printers() const { return {}; }
};

// Every question the program puts to the operating system's printers (the list of printers, a printer's sizes, sides, or trays, making a QPrinter) goes through this gate, so that no
// two threads are ever inside the system's printer calls at once (a printer driver does not stand that). Hold one for the length of the question only, never while waiting for anything
// else, and never inside another one (it does not nest). The main thread waits at most for the question another thread is in the middle of.
class PrinterQuery {
public:
    PrinterQuery();
    ~PrinterQuery();
    PrinterQuery(const PrinterQuery &) = delete;
    PrinterQuery &operator=(const PrinterQuery &) = delete;
};

// What the print code does to a QPrinter that the system answers (naming the printer, its copies): the same gate, held for the one call. The setters that are only a Qt call on a
// printer (duplex, color, size, tray) take a PrinterQuery where they are called. The dialogs the system shows (QPrintDialog) ask the system themselves, outside the gate: they are made
// and named under it, and waitForPrinterLookup runs before they open so that they do not begin with a lookup of ours still on its way.
void useNamedPrinter(QPrinter &printer, const QString &name);   // setPrinterName, when it is not that already
void useNativeOutput(QPrinter &printer);                       // the start of a print job: waits for a lookup of ours to end (two seconds at most), then setOutputFormat(NativeFormat)
bool printerMakesCopies(const QPrinter &printer);              // supportsMultipleCopies
// Waits (at most `ms`, a plain wait: no events run) until the thread of a lookup has ended. False when one still runs. The answer it found is taken in later, as always.
bool waitForPrinterLookup(int ms = 2000);

// The name of the computer's default printer (empty for none), asked through the gate.
QString systemDefaultPrinterName();

// A test's look inside the gate: `f` is called by each question once it holds the gate and before it asks the system (so that a test can count who is inside). Gone when the object ends.
class ScopedPrinterQueryProbe {
public:
    explicit ScopedPrinterQueryProbe(const std::function<void()> &f);
    ~ScopedPrinterQueryProbe();
    ScopedPrinterQueryProbe(const ScopedPrinterQueryProbe &) = delete;
    ScopedPrinterQueryProbe &operator=(const ScopedPrinterQueryProbe &) = delete;
};

// The printer a Print page last chose in this run (empty: the computer's default one). The Print pages tell it here; the menus follow. Telling it asks the printer again (unless `askAgain` is false: a Print page that has just been made tells its first choice without asking, as it is the menus and lists that ask when they show).
// selectedPrinter is the one chosen, or the default one as it was when last asked (empty until the first answer comes); a chosen printer that the computer no longer has gives the default one.
void setSelectedPrinter(const QString &name, bool askAgain = true);
QString selectedPrinter();

// Asks the printer again, on a thread of its own, at once and without waiting; asking while an answer is on its way asks once more when it has come. When an answer has come,
// everything that follows the printer (below) is made again. printerPapersSettled is whether no answer is on its way (for tests).
void askPrinterPapers();
bool printerPapersSettled();
// Calls `f` (on the main thread) each time an answer has come or the selected printer was changed, until `context` is gone.
void onPrinterPapersChanged(QObject *context, const std::function<void()> &f);

// A test's source stands in for the system's while this object lives (the program never makes one); the one before comes back at the end, with nothing kept of the answers. It waits for an
// answer that is still being asked of the source, so a test that holds its source back lets it go before this object ends.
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

// The words for one entry: its name and its size in the person's units ("Photo 4 × 6 (4" × 6")"); the size alone for a name that is empty. The paper comes upright (the narrow side
// first); `wideFirst` gives the longer side first, for a place that uses the paper turned on its side (a slide), so that the numbers read the way the size is applied.
QString printerPaperLabel(const PrinterPaper &paper, bool wideFirst = false);

// Puts the printer's extra sizes (as last answered) in `menu` before `before` (at the end when it is null): after a separator, one checkable action each, then a separator when `before`
// follows. Each time the menu is about to show, and each time an answer comes, the ones put before are taken out and put again, so the list follows the selected printer; showing
// the menu also asks the printer again. `isCurrent` says which is checked.
// Nothing is added (no separator either) when there are none. `choose` is told the size the person chose, upright.
void followPrinterPapers(QMenu *menu, QAction *before, const std::function<QList<QSizeF>()> &standard, const std::function<void(const PrinterPaper &)> &choose,
                         const std::function<bool(const PrinterPaper &)> &isCurrent = {}, double mostSide = kMostPaperSide, bool wideFirst = false);
// The same, put once now from the last answer (a menu built each time it opens); returns the number of sizes added. Its owner asks the printer (askPrinterPapers) when the menu shows,
// and makes the menu again when an answer comes (onPrinterPapersChanged).
int addPrinterPaperActions(QMenu *menu, QAction *before, const QList<QSizeF> &standard, const std::function<void(const PrinterPaper &)> &choose,
                           const std::function<bool(const PrinterPaper &)> &isCurrent = {}, double mostSide = kMostPaperSide);

// A size list (a combo box): at the end (or at `at`), after a separator, the extra sizes as items whose data under kPrinterPaperRole is the size in points, and a separator after them when
// `separatorAfter` (nothing at all when there are none). The items are put again when an answer comes, with the box's choice kept (a printer's size that is chosen stays chosen; a
// choice before them or after them stays the same one) and no signal of the box sent. `data` is given to each item as its ordinary data. printerPaperOfItem gives the size of an item
// (false for an item that is not one of these). `wideFirst` as for printerPaperLabel. Asks the printer again.
constexpr int kPrinterPaperRole = 0x0100 + 77;   // Qt::UserRole + 77
void followPrinterPaperItems(QComboBox *box, const std::function<QList<QSizeF>()> &standard, double mostSide = kMostPaperSide, bool separatorAfter = false, const QVariant &data = QVariant(), int at = -1, bool wideFirst = false);
bool printerPaperOfItem(const QComboBox *box, int index, QSizeF *points);

// Whether two sizes are the same paper (either way turned, within the tolerance).
bool samePaper(const QSizeF &a, const QSizeF &b);

} // namespace jp
