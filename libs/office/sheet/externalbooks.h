#pragma once
// The workbooks a workbook's formulas read through links (`[1]Prices!A1`, `SUM('[2]Q1'!B2:B9)`, `[1]!Rate`): what each link holds in the file (where it points, and the values of the cells the
// formulas read, its cache), and the source file itself, read only, in the background, when the link is live. A source is read once and kept as long as the file does not change (its size and
// time are looked at now and then); it is only read, never written, and nothing in it runs. What a source gives is the values its file stored: a formula in the source that reads a third
// workbook keeps its stored value, so a loop of links ends where it begins. A source that is not there, is too big, or takes too long gives the values the link's cache holds, and a cell the
// cache does not hold is not answered (the formula keeps what the file stored).
//
// All of it may be asked from the thread that works formulas out while a window asks for the state of the links.

#include "calc/value.h"
#include "sheet/xlsxsave.h"

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace jp::office::sheet {

class Workbook;

// The most a source file may be, and the most time reading it may take.
constexpr qint64 kMaxExternalFileBytes = qint64(512) << 20;
constexpr qint64 kMaxExternalReadMillis = 30000;
// The most cells one reference to a source gives (a whole column of a sheet is as many rows as the sheet holds).
constexpr qint64 kMaxExternalRefCells = 2000000;

// The file on this computer an address names (a path, absolute or from `baseDir`, or a file: address); empty for a web address or none. `network` says it is on another computer (such a file is
// never opened without the person asking). Nothing is looked at.
QString externalFilePath(const QString &target, const QString &baseDir, bool *network = nullptr);
// Whether an address is on the web (http, https, and any other address with a scheme, or a share that Windows serves over the web): such a link is never fetched, whatever else is set.
bool externalTargetIsOnTheWeb(const QString &target);

// What a workbook name typed in a formula is, told from the text alone (nothing is looked at, no file asked about): the one place that decides whether a name may be looked up at all.
struct TypedBookName {
    enum class Kind {
        Nothing,         // no name
        Web,             // a web address: never fetched
        OtherComputer,   // a share or a file: address with a host: never looked up or read from a formula
        NotRead,         // a device name (CON, NUL, COM1...), a stream, or a long-path prefix (\\?\C:\...): a name this program does not read
        Local            // a file on this computer: `path` is where it would be (the folder of the workbook added to a relative name)
    };
    Kind kind = Kind::Nothing;
    QString path;
};
TypedBookName classifyTypedBookName(const QString &typedName, const QString &baseDir);

class ExternalBooks {
public:
    ExternalBooks();
    ~ExternalBooks();
    ExternalBooks(const ExternalBooks &) = delete;
    ExternalBooks &operator=(const ExternalBooks &) = delete;

    // The links of an XML-form workbook, in the order of the numbers its formulas use (null when it has none). `baseDir` is the folder the workbook's file is in (what a relative address is
    // from); `fileTime` the time of the file (a source newer than this, never read, is "newer").
    static std::shared_ptr<ExternalBooks> read(const Workbook &book, const QString &baseDir, const QDateTime &fileTime = QDateTime());
    // A link made by hand (a test, or a link to a workbook that is open): the number it has.
    int addLink(const QString &target, const QStringList &sheetNames = QStringList());
    // Names more sheets of the link's source (those not named yet are added): a formula that reads one must find it among the part's sheet names.
    void addSheetNames(int index, const QStringList &names);

    int count() const;
    // The address the link points to, as the file (or Change Source) has it; and the file on this computer it names (empty for a web address, or none).
    QString target(int index) const;
    // The sheets the link's stored part names, in order (empty for none).
    QStringList sheetNames(int index) const;
    QString localPath(int index) const;
    // The file's path whether it is on this computer or not (nothing is looked at); isNetwork says it is on another computer (a path or address that names a host). Such a source is never read, or
    // asked about, until setAllowNetwork says the person asked for it (Update Values, Change Source).
    QString filePath(int index) const;
    bool isNetwork(int index) const;
    bool allowNetwork(int index) const;
    void setAllowNetwork(int index, bool on);
    // Reads a file ahead (a thread that is not the window's does it, behind a progress window with Cancel) for a link that is to point at it: probe() then finds it read.
    bool prefetch(const QString &path, QString *why = nullptr);
    // Stops the reads that are going (the person pressed Cancel); resetCancel before the next.
    void cancelReads();
    void resetCancel();
    // How many times a file was asked about or opened (a test checks that nothing is touched before the person says yes).
    int fileTouches() const;
    // Of those, how many were only a look at a file a person typed the name of (lookUpFile), how many opens were of a name on the web or on another computer (never expected), and how many files
    // were opened and read: tests count these before the words of an answer, so that a check taken out fails on the act.
    int fileLookUps() const;
    int remoteOpens() const;
    // The place a file that was typed by name is shown as, once it is found to be a file on this computer; empty for none. Counted in fileTouches and fileLookUps. This is the only look the window takes
    // at a typed name before the person says yes.
    QString lookUpFile(const QString &path) const;
    // Links are never followed (a sheet that another program hosts): no file is asked about, opened, or read ahead, whatever a link's `live` says, and a formula that reads one has the values the link stores.
    // Off by default.
    void setNeverRead(bool on);
    bool neverRead() const;
    // How many times a formula was given the answer another had (a column of formulas over one range share one array), and the thread that read a file last (QThread::currentThreadId): tests.
    int answersShared() const;
    quintptr lastReadThread() const;
    // For tests: the most cells of all the links' stored values, their bytes, the most cells of all the sources read, and the most milliseconds a read takes. Call with the defaults (5000000, 128 MB,
    // 5000000, 30000) to put them back.
    static void setCapsForTest(qint64 cacheCells, qint64 cacheBytes, qint64 sourceCells, qint64 readMillis);
    void setBaseDir(const QString &dir);
    // Change Source: the link points at another address from now (the source is read again, and the cache stays as it is).
    void setTarget(int index, const QString &target);

    enum class State { Ok, Missing, Newer, Unreadable, Network };   // Network: on another computer, not asked about
    // Ok: the file is there and has not changed since its values were read (or the workbook was last saved); Missing: no such file (not a local one, or none); Newer: the file changed after;
    // Unreadable: it is there and could not be read (too big, damaged, too slow).
    State state(int index) const;

    // Live: the formulas read the source file (else the link's cache). A link becomes live when its values are updated.
    bool live(int index) const;
    void setLive(int index, bool on);
    // How often the source file's size and time are looked at while it is asked for (milliseconds; 500 unless a test says 0).
    void setCheckInterval(int millis);
    // Forgets what was read of the source (it is read again when next asked).
    void invalidate(int index);
    // Reads the source now (when live or not) to see that it can be: true, or false with the reason.
    // `refresh` reads the source again whatever was read (a person asked for the values); false uses what is read if its file has not changed.
    bool probe(int index, QString *why = nullptr, bool refresh = true);
    // The same for a source a person was shown and said yes to: `place` is what dataReadablePath gave for it. The link then reads that one place and nothing else, from one open of it, while its
    // address still names it; if the address names another place now, or the file is not the one shown, nothing is read and `why` says so (a moved or re-pointed link is asked about again).
    bool probeApproved(int index, const QString &place, QString *why = nullptr, bool refresh = true);

    // What a reference as a formula writes it is (`[1]Sheet1!A1:B9`, `'[1]My Sheet'!$A:$A`, `[1]!Name`): a value for a cell, an array for a range (a whole column or row is the used part
    // of the sheet; a reference through several sheets stacks them), false when it can't be told (the link has no such source, no cache for it, no such sheet).
    // `fromFile` is set to true when the answer came from the source file, false when from the cache.
    bool resolve(const QString &text, jp::calc::Value *out, bool *fromFile = nullptr) const;

    // The number of the link a text of a reference names (0 for none).
    static int linkNumber(const QString &text);

    // The cells to put in the link's part: those the formulas read from the live source since it was read, with what the source has now (an empty list for a link that was not read).
    std::vector<SaveChanges::ExternalCachedCell> readCells(int index) const;
    // The places the formulas read from the live source since it was read, as sheet name and range (an empty list for a link that was not read).
    std::vector<std::pair<QString, CellRange>> readRanges(int index) const;
    // The names of the sheets of the live source that formulas read (for the part of a link that is new).
    QStringList sheetsRead(int index) const;
    // The number of times a source file was read (a test counts them: a source is read once, and again when the file changes).
    int fileReads() const;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace jp::office::sheet
