// Tests of JeffCrunch's window with a workbook of the older binary format (.xls): it opens and shows, the formulas are worked out, what is not read is said, and saving asks for a
// new name ending in .xlsx and never offers the file the workbook came from. Every workbook is built here, in a temporary folder.
#include "../sheet/xlshelpers.h"
#include "app/crunchinfo.h"
#include "app/anchordialogs.h"
#include "app/crunchwindow.h"
#include "io/cfb.h"
#include "office/officecrypt.h"
#include "sheet/sheetcrypt.h"
#include "savedok.h"
#include "app/oldformat.h"
#include "app/settings.h"
#include "app/sheettabs.h"
#include "core/appinfo.h"
#include "sheetedit/editsession.h"
#include "core/fonts.h"
#include "grid/gridview.h"

#include "office/odfcrypt.h"
#include "office/macroparts.h"
#include "office/package.h"
#include "ole/embedobj.h"
#include "sheet/oldkept.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace jp;

namespace {

struct Window {
    CrunchWindow w;
    QStringList told;
    Window()
    {
        w.setNotifier([this](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        w.resize(1100, 640);
        w.show();
    }
    bool open(const QString &path)
    {
        QSignalSpy first(&w, &CrunchWindow::firstScreenShown), done(&w, &CrunchWindow::calculationFinished), loaded(&w, &CrunchWindow::loadFinished);
        if (!w.openFile(path)) return false;
        return first.wait(20000) && (loaded.count() > 0 || loaded.wait(20000)) && (done.count() > 0 || done.wait(20000));
    }
};

// A workbook with the number 7 in A1, protected with the password (a small number of rounds of hashing, as the tests need).
QByteArray protectedBook(const QString &password)
{
    jp::office::EncryptOptions options;
    options.spinCount = 20;
    const QByteArray sheet = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>"));
    return jp::office::encryptPackage(sheettest::buildXlsx({sheet}), password, options);
}

jp::office::sheet::PasswordNeed passwordNeedOf(const QString &path, const QString &password)
{
    jp::office::sheet::Workbook wb;
    jp::office::sheet::Limits limits;
    limits.password = password;
    QString why;
    (void)wb.openFile(path, &why, limits);
    return wb.passwordNeed();
}

// A1 of the first sheet of the file, opened with the password, as the tests show a value ("" if it could not be opened).
QString valueOf(const QString &path, const QString &password)
{
    jp::office::sheet::Workbook wb;
    jp::office::sheet::Limits limits;
    limits.password = password;
    QString why;
    if (!wb.openFile(path, &why, limits)) return QStringLiteral("(") + why + QLatin1Char(')');
    jp::office::sheet::Sheet s;
    if (!wb.readSheet(0, &s)) return QStringLiteral("(not read)");
    return sheettest::show(s, wb.sharedStrings(), QStringLiteral("A1"));
}

// Saves in place and waits until it is written.
bool saveAndWait(CrunchWindow &w)
{
    QSignalSpy saved(&w, &CrunchWindow::saved);
    if (!w.save()) return false;
    return saved.count() > 0 || saved.wait(20000);
}

struct Folder {
    QTemporaryDir dir;
    QString write(const QString &name, const QByteArray &bytes)
    {
        const QString path = dir.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return QString();
        f.write(bytes);
        return path;
    }
};

// The keys of a standard command on this computer (Cmd+S on a Mac, Ctrl+S elsewhere), pressed in the window.
void pressStandard(QWidget *w, QKeySequence::StandardKey command)
{
    const QKeySequence keys(command);
    const QKeyCombination k = keys[0];
    QTest::keyClick(w, k.key(), k.keyboardModifiers());
}

// A window with a workbook of the old form (or another) open from a folder of its own, a file dialog that answers what the test says and remembers what it was asked, and what was
// said to the person.
struct OldWindow {
    Folder folder;
    Window win;
    QString path;
    QByteArray original;
    QString answer;
    QStringList asked, filters, lossQuestions;
    OldWindow()
    {
        win.w.setSavePicker([this](const QString &start, const QString &filter) {
            asked << start;
            filters << filter;
            return answer;
        });
        // (what a copy would leave out is asked about before it is made: the question is remembered and answered Continue, as a person who goes on would)
        win.w.setLossAsker([this](const QString &, const QString &text) {
            lossQuestions << text;
            return CrunchWindow::LossAnswer::Continue;
        });
        // (a question about a file another program changed is never asked of these: if it were, the test would wait for a person)
        win.w.setChangedAsker([this](const QString &name) {
            told << QStringLiteral("changed: ") + name;
            return CrunchWindow::ChangedAnswer::Cancel;
        });
    }
    QStringList &told = win.told;
    bool open(const QByteArray &bytes, const QString &name = QStringLiteral("old.xls"))
    {
        original = bytes;
        path = folder.write(name, bytes);
        return win.open(path) && activate();
    }
    // The window is the active one, as shortcuts are looked for in the active window only.
    bool activate()
    {
        win.w.activateWindow();
        return QTest::qWaitForWindowActive(&win.w);
    }
    grid::GridView *view() { return win.w.view(); }
    void select(quint32 row, quint32 col) { view()->selectCell(row, col); }
    // Types into the selected cell as a person does: the first character at the grid, the rest into the cell's line, then Enter.
    void enter(const QString &text)
    {
        QTest::keyClick(view(), text.at(0).toLatin1());
        if (text.size() > 1) QTest::keyClicks(win.w.cellEditor(), text.mid(1));
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
    }
    bool settle() { return QTest::qWaitFor([&] { return !win.w.isCalculating(); }, 20000); }
    bool originalIsUntouched() const
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) && f.readAll() == original;
    }
    // A copy of a file written, under another name (a file that is open in a window is not opened in a second: the copy is).
    QString copyOfSaved(const QString &name, const QString &copy)
    {
        QFile f(folder.dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly)) return QString();
        return folder.write(copy, f.readAll());
    }
};

// A workbook of the old form: A1 = 2, A2 = 3, A3 = SUM(A1:A2) (its stored result wrong on purpose), and the text "hello" in B1.
QByteArray oldBook()
{
    xlstest::Book b;
    b.after(xlstest::sst({QStringLiteral("hello")}));
    b.sheet(QStringLiteral("S"), xlstest::number(0, 0, 2) + xlstest::labelSst(0, 1, 0) + xlstest::number(1, 0, 3) + xlstest::formulaNumber(2, 0, xlstest::tArea(0, 0, 1, 0) + xlstest::tFuncVar(4, 1, 0x40), 99));
    return b.file();
}


// Bytes that are not alike from one stream to the next and are not compressible by a lazy rule: a stream's bytes are told apart from another's in a comparison.
QByteArray bytesOf(int seed, int size)
{
    QByteArray out(size, '\0');
    quint32 x = quint32(seed) * 2654435761u + 12345u;
    for (int i = 0; i < size; ++i) {
        x = x * 1664525u + 1013904223u;
        out[i] = char(x >> 24);
    }
    return out;
}

int addEntry(jp::cfb::File *f, int parent, const QString &name, bool storage, const QByteArray &data = QByteArray())
{
    jp::cfb::Entry e;
    e.name = name;
    e.type = storage ? jp::cfb::Entry::Storage : jp::cfb::Entry::Stream;
    if (storage) e.clsid = bytesOf(int(qHash(name)), 16);
    else e.data = data;
    f->entries << e;
    const int index = int(f->entries.size()) - 1;
    f->entries[parent].children << index;
    return index;
}

// The compound file of an old workbook that holds a macro project (a storage with modules, one stream of them long enough to lie in whole sectors and one short enough for the small-stream area)
// and `objects` embedded objects (a storage each, with a nested storage), and one other storage that is not kept.
QByteArray oldBookWithKept(int objects = 2, bool project = true)
{
    jp::cfb::File f;
    if (!jp::cfb::read(oldBook(), &f)) return QByteArray();
    if (project) {
        const int p = addEntry(&f, 0, QStringLiteral("_VBA_PROJECT_CUR"), true);
        addEntry(&f, p, QStringLiteral("PROJECT"), false, bytesOf(1, 300));
        addEntry(&f, p, QStringLiteral("PROJECTwm"), false, bytesOf(2, 40));
        const int v = addEntry(&f, p, QStringLiteral("VBA"), true);
        addEntry(&f, v, QStringLiteral("dir"), false, bytesOf(3, 9000));
        addEntry(&f, v, QStringLiteral("_VBA_PROJECT"), false, bytesOf(4, 7));
        addEntry(&f, v, QStringLiteral("Module1"), false, bytesOf(5, 20000));
    }
    for (int i = 0; i < objects; ++i) {
        const int o = addEntry(&f, 0, QStringLiteral("MBD%1").arg(quint32(0x1000 + i), 8, 16, QLatin1Char('0')), true);
        addEntry(&f, o, QStringLiteral("\x01Ole10Native"), false, bytesOf(10 + i, 5000 + 700 * i));
        addEntry(&f, o, QStringLiteral("\x01" "CompObj"), false, bytesOf(20 + i, 100));
        const int n = addEntry(&f, o, QStringLiteral("Inner"), true);
        addEntry(&f, n, QStringLiteral("Data"), false, bytesOf(30 + i, 64));
    }
    const int other = addEntry(&f, 0, QStringLiteral("Other"), true);
    addEntry(&f, other, QStringLiteral("Stuff"), false, bytesOf(99, 50));
    return jp::cfb::write(f);
}

// Every stream under the kept storages of a compound file, by its path, as bytes (the storages that are not kept are not in it).
QMap<QString, QByteArray> keptStreamsOf(const QByteArray &file)
{
    QMap<QString, QByteArray> out;
    jp::cfb::File f;
    if (!jp::cfb::read(file, &f)) return out;
    for (const QString &path : f.streamPaths())
        if (jp::office::sheet::isKeptStorageName(path.section(QLatin1Char('/'), 0, 0))) out.insert(path, f.stream(path));
    return out;
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// The same streams as a compound file of a macro project holds them (its root is the project's storage).
QMap<QString, QByteArray> projectStreamsOf(const QMap<QString, QByteArray> &kept)
{
    QMap<QString, QByteArray> out;
    const QString prefix = QStringLiteral("_VBA_PROJECT_CUR/");
    for (auto it = kept.begin(); it != kept.end(); ++it)
        if (it.key().startsWith(prefix)) out.insert(it.key().mid(prefix.size()), it.value());
    return out;
}

} // namespace

class CrunchXlsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
    }

    // A workbook of the older form opens as a new one does: its sheets as tabs, its cells shown, its formulas worked out from the constants (the stored result here is wrong on
    // purpose), and nothing said when there is nothing it does not read.
    void anOldWorkbookOpensAndItsFormulasAreWorkedOut()
    {
        Folder folder;
        Window win;
        xlstest::Book b;
        b.sheet(QStringLiteral("Data"), xlstest::number(0, 0, 2) + xlstest::number(1, 0, 3) + xlstest::formulaNumber(2, 0, xlstest::tArea(0, 0, 1, 0) + xlstest::tFuncVar(4, 1, 0x40), 99));
        b.sheet(QStringLiteral("Hidden"), xlstest::number(0, 0, 1), 1);
        QVERIFY(win.open(folder.write(QStringLiteral("old.xls"), b.file())));
        QVERIFY(win.w.hasWorkbook());
        QCOMPARE(win.w.shownSheets().size(), 1);   // (the hidden sheet is kept out)
        grid::GridView *v = win.w.view();
        v->selectCell(2, 0);
        QCOMPARE(v->activeCellText(), QStringLiteral("=SUM(A1:A2)"));
        QCOMPARE(v->sheet().valueOf(2, 0, *v->sheet().cellAt(2, 0)).debug(), QStringLiteral("n:5"));
        QVERIFY2(win.told.isEmpty(), qPrintable(win.told.join(QLatin1Char('\n'))));
    }

    // What the file has that is not read is said once, in plain words, as the workbook opens.
    void whatIsNotReadIsSaid()
    {
        Folder folder;
        Window win;
        xlstest::Book b;
        b.sheet(QStringLiteral("Data"), xlstest::number(0, 0, 2) + xlstest::rec(0x005D, QByteArray(20, '\0')) + xlstest::noteObjects(1, {QStringLiteral("a note")}, 6) + xlstest::noteRec(0, 0, false, 1, QStringLiteral("Ann"))
                                           + xlstest::rec(0x001C, QByteArray(20, '\0')));
        QVERIFY(win.open(folder.write(QStringLiteral("pictures.xls"), b.file())));
        QCOMPARE(win.told.size(), 1);
        QVERIFY2(win.told.first().contains(QLatin1String("pictures and other drawing objects")), qPrintable(win.told.first()));
        QVERIFY2(!win.told.first().contains(QLatin1String("comments")), qPrintable(win.told.first()));   // (notes are read)
        QVERIFY(win.w.hasWorkbook());
        // (the note is read: one, with its words; the record that names no shape is none)
        const auto notes = win.w.session()->anchors().notes(0);
        QCOMPARE(notes.size(), size_t(1));
        QCOMPARE(notes.begin()->second.text, QStringLiteral("a note"));
    }

    // A workbook that asks for a password: the window asks for it, and a person who cancels leaves nothing open and is told nothing.
    void anEncryptedWorkbookAsksForItsPassword()
    {
        Folder folder;
        Window win;
        xlstest::Book b;
        b.globals(xlstest::rec(0x002F, xlstest::W().u16(1).u16(1).u16(1).raw(QByteArray(48, 'x'))));   // (a salt and a check that no password fits)
        b.sheet(QStringLiteral("S"), xlstest::number(0, 0, 1));
        const QString path = folder.write(QStringLiteral("locked.xls"), b.file());
        QStringList asked;
        win.w.anchorHooks().filePasswordAsker = [&asked](FilePasswordRequest *r) {
            asked << QStringLiteral("%1:%2").arg(r->file).arg(r->wrong ? "again" : "first");
            if (asked.size() == 2) return false;   // (cancelled the second time)
            r->password = QStringLiteral("no");
            return true;
        };
        QSignalSpy loaded(&win.w, &CrunchWindow::loadFinished);
        QVERIFY(win.w.openFile(path));
        QVERIFY(loaded.wait(20000));
        QCOMPARE(loaded.first().first().toBool(), false);
        QCOMPARE(asked, (QStringList{QStringLiteral("locked.xls:first"), QStringLiteral("locked.xls:again")}));
        QVERIFY(!win.w.hasWorkbook());
        QCOMPARE(win.told.size(), 0);
    }

    // The right password opens the workbook, after a wrong one is refused.
    void aProtectedWorkbookOpensWithItsPassword()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("open up")));
        Window win;
        QStringList asked;
        win.w.anchorHooks().filePasswordAsker = [&asked](FilePasswordRequest *r) {
            asked << (r->wrong ? QStringLiteral("again") : QStringLiteral("first"));
            r->password = asked.size() == 1 ? QStringLiteral("not it") : QStringLiteral("open up");
            return true;
        };
        QVERIFY(win.open(path));
        QCOMPARE(asked, (QStringList{QStringLiteral("first"), QStringLiteral("again")}));
        QVERIFY(win.w.hasWorkbook());
        QCOMPARE(win.w.view()->sheet().valueOf(0, 0, *win.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:7"));
        QCOMPARE(win.told.size(), 0);
    }

    // A workbook opened with a password is saved with it again, and a changed value is in the file; Protect with Password changes the password, and removing it saves the workbook plain.
    void aProtectedWorkbookIsSavedProtected()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("open up")));
        Window win;
        win.w.anchorHooks().filePasswordAsker = [](FilePasswordRequest *r) {
            r->password = QStringLiteral("open up");
            return true;
        };
        QVERIFY(win.open(path));
        win.w.view()->selectCell(0, 0);
        QTest::keyClick(win.w.view(), '9');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QString()), jp::office::sheet::PasswordNeed::Needed);
        QCOMPARE(passwordNeedOf(path, QStringLiteral("other")), jp::office::sheet::PasswordNeed::Wrong);
        QCOMPARE(valueOf(path, QStringLiteral("open up")), QStringLiteral("n:9"));
        // a new password: the file is saved with it, though nothing else changed
        win.w.anchorHooks().setFilePasswordAsker = [](SetFilePasswordRequest *r) {
            r->password = QStringLiteral("second");
            return true;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(win.w.isWindowModified());
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QStringLiteral("open up")), jp::office::sheet::PasswordNeed::Wrong);
        QCOMPARE(valueOf(path, QStringLiteral("second")), QStringLiteral("n:9"));
        // and with the password removed, it is plain
        win.w.anchorHooks().setFilePasswordAsker = [](SetFilePasswordRequest *r) {
            r->remove = true;
            return true;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QString()), jp::office::sheet::PasswordNeed::None);
        QCOMPARE(valueOf(path, QString()), QStringLiteral("n:9"));
        QCOMPARE(win.told.size(), 0);
    }

    // A copy of a protected workbook as .xls, .ods, or .ots is protected with the same password, and says nothing (no question of an unprotected copy is asked).
    void aProtectedWorkbookSavedAsAnXlsOrOpenDocumentCopyIsProtected()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("pw")));
        Window win;
        win.w.anchorHooks().filePasswordAsker = [](FilePasswordRequest *r) {
            r->password = QStringLiteral("pw");
            return true;
        };
        QVERIFY(win.open(path));
        QStringList said;
        win.w.setLossAsker([&](const QString &, const QString &text) {
            said << text;
            return CrunchWindow::LossAnswer::Cancel;
        });
        for (const char *name : {"copy.xls", "copy.ods", "copy.ots"}) {
            const QString copy = folder.dir.filePath(QString::fromLatin1(name));
            QVERIFY(win.w.saveAs(copy, true));
            QTRY_VERIFY_WITH_TIMEOUT(!win.w.isSaving(), 60000);
            QVERIFY2(said.isEmpty(), name);
            QVERIFY(QFile::exists(copy));
            QFile in(copy);
            QVERIFY(in.open(QIODevice::ReadOnly));
            const QByteArray bytes = in.readAll();
            if (QByteArray(name).endsWith(".xls")) {
                QVERIFY(bytes.startsWith(QByteArray::fromHex("d0cf11e0a1b11ae1")));
                QCOMPARE(valueOf(copy, QStringLiteral("pw")), QStringLiteral("n:7"));
            } else {
                QVERIFY(bytes.startsWith("PK"));
                QVERIFY(jp::office::odfEncrypted(bytes));
            }
            QCOMPARE(passwordNeedOf(copy, QString()), jp::office::sheet::PasswordNeed::Needed);
            QCOMPARE(passwordNeedOf(copy, QStringLiteral("other")), jp::office::sheet::PasswordNeed::Wrong);
            QCOMPARE(passwordNeedOf(copy, QStringLiteral("pw")), jp::office::sheet::PasswordNeed::None);
        }
    }

    // A file protected only with the password every program knows opens with no question, says nothing of a password of the person's (no Remove, no warning on a copy), and is saved the way it came.
    void aFileWithOnlyTheDefaultPasswordIsSavedTheWayItCame()
    {
        Folder folder;
        jp::office::EncryptOptions options;
        options.spinCount = 20;
        const QByteArray sheet = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>"));
        const QString path = folder.write(QStringLiteral("shared.xlsx"), jp::office::encryptPackage(sheettest::buildXlsx({sheet}), jp::office::defaultPassword(), options));
        Window win;
        bool asked = false, warned = false, hadPassword = true;
        win.w.anchorHooks().filePasswordAsker = [&asked](FilePasswordRequest *) {
            asked = true;
            return false;
        };
        win.w.setLossAsker([&warned](const QString &, const QString &) {
            warned = true;
            return CrunchWindow::LossAnswer::Continue;
        });
        QVERIFY(win.open(path));
        QVERIFY(!asked);
        win.w.anchorHooks().setFilePasswordAsker = [&hadPassword](SetFilePasswordRequest *r) {
            hadPassword = r->hasPassword;
            return false;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(!hadPassword);
        QVERIFY(win.w.saveAs(folder.dir.filePath(QStringLiteral("copy.ods"))));
        QTRY_VERIFY_WITH_TIMEOUT(!win.w.isSaving(), 60000);
        QVERIFY(!warned);
        win.w.view()->selectCell(0, 0);
        QTest::keyClick(win.w.view(), '5');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(saveAndWait(win.w));
        QFile in(path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QCOMPARE(in.read(4), QByteArray("\xD0\xCF\x11\xE0"));   // (still enciphered)
        QCOMPARE(valueOf(path, QString()), QStringLiteral("n:5"));
        QVERIFY(!asked && !warned);
    }

    // A protected file that another program changed since it was opened is told to be changed, though its bytes are not the package's.
    void aProtectedFileChangedByAnotherProgramIsNoticed()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("pw")));
        Window win;
        win.w.anchorHooks().filePasswordAsker = [](FilePasswordRequest *r) {
            r->password = QStringLiteral("pw");
            return true;
        };
        QVERIFY(win.open(path));
        QStringList asked;
        win.w.setChangedAsker([&asked](const QString &name) {
            asked << name;
            return CrunchWindow::ChangedAnswer::Cancel;
        });
        // an edit saves with no question while the file is as it was read
        win.w.view()->selectCell(0, 0);
        QTest::keyClick(win.w.view(), '8');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(saveAndWait(win.w));
        QVERIFY(asked.isEmpty());
        QCOMPARE(valueOf(path, QStringLiteral("pw")), QStringLiteral("n:8"));
        // another program writes the file; the next save asks, and the answer Cancel leaves what the other program wrote
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(protectedBook(QStringLiteral("pw")));
        }
        QTest::keyClick(win.w.view(), '9');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(!saveAndWait(win.w));
        QCOMPARE(asked, QStringList{QStringLiteral("secret.xlsx")});
        QCOMPARE(valueOf(path, QStringLiteral("pw")), QStringLiteral("n:7"));
    }

    // A workbook that had no password is protected by Protect with Password and saved so; the file holds the structures the original program looks for.
    void aPlainWorkbookCanBeProtected()
    {
        Folder folder;
        const QByteArray sheet = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>4</v></c></row>"));
        const QString path = folder.write(QStringLiteral("plain.xlsx"), sheettest::buildXlsx({sheet}));
        Window win;
        QVERIFY(win.open(path));
        win.w.anchorHooks().setFilePasswordAsker = [](SetFilePasswordRequest *r) {
            r->password = QStringLiteral("fresh");
            return true;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QString()), jp::office::sheet::PasswordNeed::Needed);
        QCOMPARE(valueOf(path, QStringLiteral("fresh")), QStringLiteral("n:4"));
        jp::cfb::File f;
        QString why;
        QFile in(path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QVERIFY(jp::cfb::read(in.readAll(), &f, &why));
        for (const char *name : {"EncryptionInfo", "EncryptedPackage", "\x06""DataSpaces/Version", "\x06""DataSpaces/DataSpaceMap", "\x06""DataSpaces/DataSpaceInfo/StrongEncryptionDataSpace",
                                 "\x06""DataSpaces/TransformInfo/StrongEncryptionTransform/\x06Primary"})
            QVERIFY2(f.find(QString::fromLatin1(name)) >= 0, name);
    }

    // Save (by the keys of the computer) on a workbook that came from an .xls file: the person is told in plain words that it is saved as .xlsx and asked for a name (offered with that
    // ending, never the file it came from); the .xlsx is written with the edit, the .xls is as it was, and the next Save goes to the .xlsx with no question.
    void saveAsksForAnXlsxNameAndNeverWritesTheOriginal()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        o.select(0, 0);
        o.enter(QStringLiteral("10"));
        QVERIFY(o.settle());
        QVERIFY(o.win.w.isModified());
        o.answer = o.folder.dir.filePath(QStringLiteral("copy"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(o.asked, QStringList{o.folder.dir.filePath(QStringLiteral("old.xlsx"))});
        // (the workbook kind comes first, and the copies in the older form and in OpenDocument are offered after it)
        QVERIFY2(o.filters.first().section(QLatin1String(";;"), 0, 0).contains(QLatin1String("*.xlsx")) && !o.filters.first().section(QLatin1String(";;"), 0, 0).contains(QLatin1String("*.xls)")), qPrintable(o.filters.first()));
        QVERIFY2(o.filters.first().contains(QLatin1String("*.xls)")) && o.filters.first().contains(QLatin1String("*.ods)")), qPrintable(o.filters.first()));
        QCOMPARE(saved.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        QCOMPARE(saved.first().at(1).toBool(), true);
        QCOMPARE(o.told.size(), 1);
        QVERIFY2(o.told.first().contains(QLatin1String("old.xls")) && o.told.first().contains(QLatin1String(".xlsx")) && o.told.first().contains(QLatin1String("not be changed")), qPrintable(o.told.first()));
        QVERIFY(o.originalIsUntouched());
        QCOMPARE(o.win.w.filePath(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        QVERIFY(!o.win.w.isModified());
        // the file written holds the edit, the cells that were not touched, and the formula with its result
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again1.xlsx"))));
            grid::GridView *v = second.w.view();
            QCOMPARE(second.w.shownSheets().size(), 1);
            QCOMPARE(v->sheet().valueOf(0, 0, *v->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:10"));
            QCOMPARE(v->sheet().valueOf(1, 0, *v->sheet().cellAt(1, 0)).debug(), QStringLiteral("n:3"));
            v->selectCell(2, 0);
            QCOMPARE(v->activeCellText(), QStringLiteral("=SUM(A1:A2)"));
            QCOMPARE(v->sheet().valueOf(2, 0, *v->sheet().cellAt(2, 0)).debug(), QStringLiteral("n:13"));
            QCOMPARE(v->sheet().textOf(0, 1, *v->sheet().cellAt(0, 1)), QStringLiteral("hello"));
        }
        // the next edit is saved over the .xlsx, with no question and no explanation
        QVERIFY(o.activate());   // (the window that read the file closed, and no window is the active one)
        o.select(1, 0);
        o.enter(QStringLiteral("20"));
        QVERIFY(o.settle());
        pressStandard(&o.win.w, QKeySequence::Save);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 20000);
        QCOMPARE(saved.last().at(0).toString(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        QCOMPARE(saved.last().at(1).toBool(), true);
        QCOMPARE(o.asked.size(), 1);
        QCOMPARE(o.told.size(), 1);
        QVERIFY(o.originalIsUntouched());
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again2.xlsx"))));
            grid::GridView *v = third.w.view();
            QCOMPARE(v->sheet().valueOf(0, 0, *v->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:10"));
            QCOMPARE(v->sheet().valueOf(1, 0, *v->sheet().cellAt(1, 0)).debug(), QStringLiteral("n:20"));
            QCOMPARE(v->sheet().valueOf(2, 0, *v->sheet().cellAt(2, 0)).debug(), QStringLiteral("n:30"));
        }
    }

    // Save with nothing changed still asks (the workbook has no .xlsx file yet), and a person who cancels the question writes nothing and is asked again next time.
    void saveWithNothingChangedAsksAndACancelWritesNothing()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        QVERIFY(!o.win.w.isModified());
        o.answer = QString();   // (cancelled)
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(!o.win.w.save());
        QCOMPARE(o.asked.size(), 1);
        QCOMPARE(saved.count(), 0);
        QCOMPARE(o.told.size(), 1);
        QVERIFY(o.originalIsUntouched());
        QVERIFY(!QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("old.xlsx"))));
        QCOMPARE(o.win.w.filePath(), o.path);
        // and the next Save asks, and tells, again
        o.answer = o.folder.dir.filePath(QStringLiteral("now.xlsx"));
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(o.asked.size(), 2);
        QCOMPARE(o.told.size(), 2);
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("now.xlsx"))));
        QVERIFY(o.originalIsUntouched());
    }

    // Save As on such a workbook is the same question; an .xls name typed is given the ending .xlsx, and the file is not the original.
    void saveAsGivesTheNameTheEndingOfTheNewForm()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        o.select(0, 0);
        o.enter(QStringLiteral("11"));
        QVERIFY(o.settle());
        // (a name that ends in .xls is a copy in the older form, with the edit in it; the workbook is not saved by it and the file it was read from is not written)
        o.answer = o.folder.dir.filePath(QStringLiteral("renamed.xls"));
        QSignalSpy copied(&o.win.w, &CrunchWindow::copyExported);
        o.win.w.act("file.saveAs")->trigger();
        QVERIFY2(copied.count() > 0 || copied.wait(20000), "the copy was not made");
        QCOMPARE(copied.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("renamed.xls")));
        QCOMPARE(copied.first().at(1).toBool(), true);
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("renamed.xls"))));
        QVERIFY(!QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("renamed.xlsx"))));
        QVERIFY(o.originalIsUntouched());
        QVERIFY(o.win.w.isModified());
        QCOMPARE(o.asked.size(), 1);
        QCOMPARE(o.told.size(), 1);
        // (and a name with the ending of the new form is saved as that)
        o.answer = o.folder.dir.filePath(QStringLiteral("renamed.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        o.win.w.act("file.saveAs")->trigger();
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(saved.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("renamed.xlsx")));
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("renamed.xlsx"))));
        // (and the macro-enabled ending, which this workbook's file cannot have, becomes the plain one)
        OldWindow p;
        QVERIFY(p.open(oldBook()));
        p.answer = p.folder.dir.filePath(QStringLiteral("macro.xlsm"));
        QSignalSpy savedP(&p.win.w, &CrunchWindow::saved);
        p.win.w.act("file.saveAs")->trigger();
        QVERIFY2(savedOk(savedP, 20000), "the save failed");
        QCOMPARE(savedP.first().at(0).toString(), p.folder.dir.filePath(QStringLiteral("macro.xlsx")));
        QVERIFY(p.originalIsUntouched());
    }

    // Closing a window with changes asks the usual question about the .xls's changes; Save asks for the .xlsx name (a person who cancels that keeps the window open), then closes.
    void theCloseQuestionSavesAnOldWorkbookAsXlsx()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        o.win.w.setAttribute(Qt::WA_DeleteOnClose, false);
        QStringList questions;
        o.win.w.setAsker([&](const QString &, const QString &text) {
            questions << text;
            return CrunchWindow::Answer::Save;
        });
        o.select(0, 0);
        o.enter(QStringLiteral("12"));
        QVERIFY(o.settle());
        // the name is not given: the window stays open, unsaved
        o.answer = QString();
        o.win.w.close();
        QCOMPARE(questions.size(), 1);
        QVERIFY2(questions.first().contains(QLatin1String("old.xls")), qPrintable(questions.first()));
        QCOMPARE(o.asked.size(), 1);
        QVERIFY(o.win.w.isVisible());
        QVERIFY(o.win.w.isModified());
        QVERIFY(o.originalIsUntouched());
        // the name given: saved as .xlsx, then closed
        o.answer = o.folder.dir.filePath(QStringLiteral("closing.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        o.win.w.close();
        QVERIFY2(savedOk(saved), "the save failed");
        QTRY_VERIFY(!o.win.w.isVisible());
        QCOMPARE(questions.size(), 2);
        QVERIFY(o.originalIsUntouched());
        Window second;
        QVERIFY(second.open(o.copyOfSaved(QStringLiteral("closing.xlsx"), QStringLiteral("again3.xlsx"))));
        QCOMPARE(second.w.view()->sheet().valueOf(0, 0, *second.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:12"));
    }

    // A file of the old form that has an .xlsx name is the file it came from all the same: it is never written, whatever name the person gives it.
    void aFileOfTheOldFormWithAnXlsxNameIsNotWrittenOver()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook(), QStringLiteral("disguised.xlsx")));
        o.select(0, 0);
        o.enter(QStringLiteral("13"));
        QVERIFY(o.settle());
        o.answer = o.path;
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(!o.win.w.save());
        QCOMPARE(saved.count(), 0);
        QVERIFY(o.originalIsUntouched());
        QCOMPARE(o.told.size(), 2);   // (the explanation, then that the name is the file's own)
        QVERIFY2(o.told.last().contains(QLatin1String("opened from")), qPrintable(o.told.last()));
        // (and asked for outright, with that name, it is refused all the same)
        QVERIFY(!o.win.w.saveAs(o.path));
        QCOMPARE(saved.count(), 0);
        QVERIFY(o.originalIsUntouched());
        QCOMPARE(o.told.size(), 3);
        QVERIFY2(o.told.last().contains(QLatin1String("opened from")), qPrintable(o.told.last()));
        o.answer = o.folder.dir.filePath(QStringLiteral("elsewhere.xlsx"));
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY(o.originalIsUntouched());
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("elsewhere.xlsx"))));
    }

    // A workbook of the XML form is saved where it is with no question, and none of the above is said.
    void aWorkbookOfTheXmlFormIsSavedWhereItIsWithoutAQuestion()
    {
        OldWindow o;
        QVERIFY(o.open(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>"))}), QStringLiteral("new.xlsx")));
        o.select(0, 0);
        o.enter(QStringLiteral("6"));
        QVERIFY(o.settle());
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(saved.first().at(0).toString(), o.path);
        QVERIFY(o.asked.isEmpty());
        QVERIFY(o.told.isEmpty());
        // a window with no workbook has nothing to save
        Window empty;
        QCOMPARE(empty.w.pathToSave(), QString());
    }

    // The sheets of a workbook of the older form can be added, renamed, moved, and given a color: the first save writes them into the .xlsx it makes (a package made from the model), and
    // the next save patches that file; the original is never written.
    void sheetChangesOfAnOldWorkbookAreSaved()
    {
        OldWindow o;
        xlstest::Book b;
        b.sheet(QStringLiteral("One"), xlstest::number(0, 0, 2));
        b.sheet(QStringLiteral("Two"), xlstest::number(0, 0, 7));
        QVERIFY(o.open(b.file()));
        auto names = [](Window &w) {
            QStringList out;
            for (int i = 0; i < w.w.sheetTabs()->count(); ++i) out << w.w.sheetTabs()->tabData(i).toString();
            return out;
        };
        QCOMPARE(names(o.win), QStringList({QStringLiteral("One"), QStringLiteral("Two")}));
        o.win.w.act("sheet.insertEnd")->trigger();
        QVERIFY(o.win.w.renameSheetTo(0, QStringLiteral("Plan")));
        QVERIFY(o.win.w.session()->moveSheet(0, -1).ok);
        QVERIFY(o.win.w.session()->setTabColor(1, office::sheet::ColorSpec::fromRgb(0x00B050)).ok);
        QCOMPARE(names(o.win), QStringList({QStringLiteral("Two"), QStringLiteral("Sheet3"), QStringLiteral("Plan")}));
        QVERIFY(o.settle());
        o.answer = o.folder.dir.filePath(QStringLiteral("copy"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(saved.first().at(1).toBool(), true);
        QVERIFY(o.originalIsUntouched());
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("sheets1.xlsx"))));
            QCOMPARE(names(second), QStringList({QStringLiteral("Two"), QStringLiteral("Sheet3"), QStringLiteral("Plan")}));
            const auto &info = second.w.loaded()->book->info();
            QCOMPARE(info.sheets.size(), 3);
            // (the sheets are in the file in the order the tabs show)
            QCOMPARE(info.sheets[0].name, QStringLiteral("Two"));
            QCOMPARE(info.sheets[2].name, QStringLiteral("Plan"));
            second.w.setActiveSheet(2);
            QCOMPARE(second.w.view()->sheet().valueOf(0, 0, *second.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:2"));
            second.w.setActiveSheet(0);
            QCOMPARE(second.w.view()->sheet().valueOf(0, 0, *second.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:7"));
            QVERIFY(second.w.calculation()->sheet(0).tabColor.isSet());
        }
        // the next save patches the .xlsx: a sheet renamed again, and one added
        QVERIFY(o.activate());
        QVERIFY(o.win.w.renameSheetTo(2, QStringLiteral("Totals")));
        QVERIFY(o.win.w.session()->insertSheet(-1, QStringLiteral("Notes")).ok);
        pressStandard(&o.win.w, QKeySequence::Save);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 20000);
        QCOMPARE(saved.last().at(1).toBool(), true);
        QCOMPARE(o.asked.size(), 1);
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("sheets2.xlsx"))));
            QCOMPARE(names(third), QStringList({QStringLiteral("Two"), QStringLiteral("Totals"), QStringLiteral("Plan"), QStringLiteral("Notes")}));
        }
        QVERIFY(o.originalIsUntouched());
    }

    // The names: what ends as the older form does, the name offered (never the original, nor a file that is there), and the ending put on what the person typed.
    void theNamesAreChosenSoThatTheOriginalIsNeverTheAnswer()
    {
        QVERIFY(crunch::isOlderFormatName(QStringLiteral("/a/b/Budget.XLS")));
        QVERIFY(crunch::isOlderFormatName(QStringLiteral("budget.xls")));
        QVERIFY(!crunch::isOlderFormatName(QStringLiteral("budget.xlsx")));
        QVERIFY(!crunch::isOlderFormatName(QStringLiteral("budget.xlsm")));
        QVERIFY(!crunch::isOlderFormatName(QStringLiteral("xls")));
        QTemporaryDir dir;
        const QString old = dir.filePath(QStringLiteral("Plan.xls"));
        QCOMPARE(crunch::suggestedSaveName(old), dir.filePath(QStringLiteral("Plan.xlsx")));
        for (const QString &name : {QStringLiteral("Plan.xlsx"), QStringLiteral("Plan (2).xlsx")}) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QCOMPARE(crunch::suggestedSaveName(old), dir.filePath(QStringLiteral("Plan (3).xlsx")));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a")), QStringLiteral("/x/a.xlsx"));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.xls")), QStringLiteral("/x/a.xlsx"));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.XLSX")), QStringLiteral("/x/a.XLSX"));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.xlsm")), QStringLiteral("/x/a.xlsx"));   // (what is saved from an old workbook has no macros)
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.v2")), QStringLiteral("/x/a.v2.xlsx"));
        QCOMPARE(crunch::withWorkbookEnding(QString()), QString());
    }

    // What the person is told says it plainly: the old format, that .xlsx is what is saved, and that the file is not changed; and it names no other program.
    void theExplanationIsInPlainWords()
    {
        const QString text = crunch::saveAsExplanation(QStringLiteral("Plan.xls"));
        QVERIFY(text.contains(QLatin1String("Plan.xls")));
        QVERIFY(text.contains(QLatin1String(".xlsx")));
        QVERIFY(text.contains(QLatin1String("not be changed")));
        QVERIFY(!text.contains(QLatin1String("macros")));
        const QString withMacros = crunch::saveAsExplanation(QStringLiteral("Plan.xls"), {QStringLiteral("macros"), QStringLiteral("charts")});
        QVERIFY2(withMacros.contains(QLatin1String("charts")) && withMacros.contains(QLatin1String("will not be in")), qPrintable(withMacros));
        // (the macros are kept, as bytes, by a copy saved as .xls or .xlsm, and the words say so and not that they are lost)
        QVERIFY2(withMacros.contains(QLatin1String("macros are kept")) && withMacros.contains(QLatin1String(".xlsm")) && !withMacros.contains(QLatin1String("macros, charts")), qPrintable(withMacros));
        const QString objects = crunch::notReadNotice({QStringLiteral("macros"), QStringLiteral("embedded objects")}, {}, true);
        QVERIFY2(objects.contains(QLatin1String("embedded objects")) && objects.contains(QLatin1String("kept as they are")), qPrintable(objects));
        // (a file that is not an old binary one says what it said)
        QVERIFY(crunch::notReadNotice({QStringLiteral("macros")}, {}, false).contains(QLatin1String("will not have them")));
        for (const QString &word : {QStringLiteral("Excel"), QStringLiteral("Microsoft"), QStringLiteral("Office")}) QVERIFY(!text.contains(word));  // (no other program is named)
        QVERIFY(crunch::notReadNotice({}).isEmpty());
        const QString notice = crunch::notReadNotice({QStringLiteral("charts"), QStringLiteral("comments")});
        QVERIFY(notice.contains(QLatin1String("charts, comments")));
        QVERIFY(!notice.contains(QLatin1String("Excel")));
    }

    // ---- the macro project and embedded objects of an old workbook are kept (v1 round 1)

    // Saved as an .xls copy through the window, every stream of the project's storage and of each object's storage comes back as it was; a storage that is not kept is not there.
    void anXlsCopyKeepsTheMacroProjectAndTheObjectsByteForByte()
    {
        const QByteArray old = oldBookWithKept(3);
        const QMap<QString, QByteArray> before = keptStreamsOf(old);
        QCOMPARE(before.size(), 5 + 3 * 3);
        OldWindow o;
        QVERIFY(o.open(old));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        const QMap<QString, QByteArray> after = keptStreamsOf(readAll(copy));
        QCOMPARE(after.keys(), before.keys());
        for (auto it = before.begin(); it != before.end(); ++it) QVERIFY2(after.value(it.key()) == it.value(), qPrintable(it.key()));
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        QVERIFY(written.find(QStringLiteral("Other")) < 0);
        QVERIFY(written.find(QStringLiteral("Workbook")) > 0);
        // (the copy is a workbook as before: it opens, and it keeps them again when it is saved on)
        jp::office::sheet::Workbook again;
        QString why;
        QVERIFY2(again.openFile(copy, &why), qPrintable(why));
        QVERIFY(again.oldKept() && again.oldKept()->hasProject() && again.oldKept()->objectCount() == 3);
        QVERIFY(o.originalIsUntouched());
    }

    // The same through the .xlsx-from-old Save: the project is not in an .xlsx, and the person was told so in words before, with what a copy keeps.
    void anXlsxSaveDropsTheMacrosAndObjectsAndSaysSo()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(2)));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        const QString said = o.told.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QLatin1String("macros")) && said.contains(QLatin1String("embedded objects")) && said.contains(QLatin1String("A copy saved as .xlsx or .ods will not have them")), qPrintable(said));
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.answer), &why), qPrintable(why));
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/vbaProject")).isEmpty());
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/oldStorages")).isEmpty());
        for (const QString &part : package.partNames()) QVERIFY2(!part.toLower().contains(QLatin1String("vba")) && !part.toLower().contains(QLatin1String("oldstorages")), qPrintable(part));
        QVERIFY(!jp::office::isMacroMainType(package.contentType(package.mainPart())));
    }

    // Saved as .xlsm through the window's own Save: the project is the project part of a macro-enabled workbook, whose streams are the project's storage's, and the kind is the macro-enabled one.
    void anXlsmSaveKeepsTheMacroProject()
    {
        const QByteArray old = oldBookWithKept(2);
        const QMap<QString, QByteArray> project = projectStreamsOf(keptStreamsOf(old));
        QCOMPARE(project.size(), 5);
        OldWindow o;
        QVERIFY(o.open(old));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsm"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(o.filters.first().contains(QLatin1String("*.xlsm")), qPrintable(o.filters.first()));
        QCOMPARE(saved.first().at(0).toString(), o.answer);
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.answer), &why), qPrintable(why));
        QVERIFY(jp::office::isMacroMainType(package.contentType(package.mainPart())));
        const QVector<jp::office::Relationship> projects = package.relationshipsOfType(package.mainPart(), QStringLiteral("/vbaProject"));
        QCOMPARE(projects.size(), 1);
        QCOMPARE(package.contentType(projects.first().target), QStringLiteral("application/vnd.ms-office.vbaProject"));
        jp::cfb::File inside;
        QVERIFY(jp::cfb::read(package.part(projects.first().target), &inside));
        QMap<QString, QByteArray> held;
        for (const QString &path : inside.streamPaths()) held.insert(path, inside.stream(path));
        QCOMPARE(held.keys(), project.keys());
        for (auto it = project.begin(); it != project.end(); ++it) QVERIFY2(held.value(it.key()) == it.value(), qPrintable(it.key()));
        // (and no part of ours is in a file other programs read)
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/oldStorages")).isEmpty());
        // (the workbook is the same one: its cells)
        QCOMPARE(valueOf(o.answer, QString()), QStringLiteral("n:2"));
        QVERIFY(o.originalIsUntouched());
    }

    // A workbook with no macro project is not offered .xlsm, and a name with that ending is refused with the words every other workbook gets.
    void aWorkbookWithoutAProjectIsNotOfferedXlsm()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(1, false)));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsm"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(!o.filters.first().section(QLatin1String(";;"), 0, 1).contains(QLatin1String("*.xlsm")), qPrintable(o.filters.first()));
        QCOMPARE(saved.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), &why), qPrintable(why));
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/vbaProject")).isEmpty());
    }

    // An .ods copy has no place for either, and the copy's own list of what it left out names them.
    void anOdsCopyNamesTheMacrosAndObjectsItLeavesOut()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(1)));
        o.told.clear();   // (what the open said of them is not what the copy says)
        QSignalSpy made(&o.win.w, &CrunchWindow::copyExported);
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.ods")), true));
        QVERIFY(made.wait(60000) || made.count() > 0);
        QVERIFY(made.last().at(1).toBool());
        const QString all = o.told.join(QLatin1Char('\n')) + o.lossQuestions.join(QLatin1Char('\n'));
        QVERIFY2(all.contains(QLatin1String("macros")) && all.contains(QLatin1String("embedded objects")), qPrintable(all));
    }

    // Each limit leaves the thing out whole and says so; nothing of it is half kept. (The objects' limits are the ones every embedded object has: the library's own, made small here.)
    void keptContentIsHeldToTheLimitsOfKeptContent()
    {
        struct Reset {
            ~Reset() { jp::office::ole::resetLimits(); }
        } reset;
        // the number of objects: the first ones that fit are kept whole, and the rest are not
        jp::office::ole::Limits small = jp::office::ole::limits();
        small.objects = 2;
        jp::office::ole::setLimits(small);
        {
            jp::cfb::File f;
            QVERIFY(jp::cfb::read(oldBookWithKept(5), &f));
            QStringList said;
            const auto kept = jp::office::sheet::keepOldStorages(f, &said);
            QVERIFY(kept);
            QCOMPARE(kept->objectCount(), 2);
            QCOMPARE(said.size(), 3);
            QVERIFY(kept->hasProject());
            // (each kept object has all its streams)
            const QMap<QString, QByteArray> have = keptStreamsOf(jp::office::sheet::oldKeptToBytes(*kept));
            QCOMPARE(have.size(), 5 + 2 * 3);
        }
        // one object's size: an object past it is left out whole
        small = jp::office::ole::limits();
        small.objectBytes = 6000;
        jp::office::ole::setLimits(small);
        {
            jp::cfb::File f;
            QVERIFY(jp::cfb::read(oldBookWithKept(4), &f));
            QStringList said;
            const auto kept = jp::office::sheet::keepOldStorages(f, &said);
            QVERIFY(kept);
            QCOMPARE(kept->objectCount(), 2);   // (an object holds 5,164 bytes of data, then 5,864, then 6,564, then 7,264)
            QCOMPARE(said.size(), 2);
        }
        // the entries of one storage
        small = jp::office::ole::limits();
        small.packageEntries = 3;
        jp::office::ole::setLimits(small);
        {
            jp::cfb::File f;
            QVERIFY(jp::cfb::read(oldBookWithKept(2), &f));
            QStringList said;
            const auto kept = jp::office::sheet::keepOldStorages(f, &said);
            QVERIFY(!kept);
            QCOMPARE(said.size(), 2);   // (the objects have five entries each; the project has seven, and is told by the workbook's note of its macros)
        }
    }

    // A project over its bound is left out whole, the workbook's note of its macros says it is not kept, and the .xls copy has none of it (not a part of it).
    void aProjectPastItsBoundIsNotKeptAndTheCopyHasNoneOfIt()
    {
        jp::cfb::File f;
        QVERIFY(jp::cfb::read(oldBookWithKept(1, false), &f));
        const int p = addEntry(&f, 0, QStringLiteral("_VBA_PROJECT_CUR"), true);
        addEntry(&f, addEntry(&f, p, QStringLiteral("VBA"), true), QStringLiteral("dir"), false, bytesOf(3, 100));   // (the stream the open looks for to know a project is there)
        addEntry(&f, p, QStringLiteral("big"), false, QByteArray(int(jp::office::kMaxMacroPartBytes) + 1, 'a'));
        const QByteArray big = jp::cfb::write(f);
        jp::office::sheet::Workbook book;
        QString why;
        QVERIFY2(book.openBinary(big, &why), qPrintable(why));
        QVERIFY(book.oldKept());
        QVERIFY(!book.oldKept()->hasProject());
        QCOMPARE(book.oldKept()->objectCount(), 1);
        const QStringList notRead = book.skippedFeatures();
        QVERIFY2(notRead.join(QLatin1Char('|')).contains(QLatin1String("macros (not kept")), qPrintable(notRead.join(QLatin1Char('|'))));
        QVERIFY(!notRead.contains(QStringLiteral("macros")));
    }

    // A file with many storages named as objects keeps a counted number, not all, and the copy is no larger than what was kept (work and memory do not multiply).
    void manyObjectsAreKeptUpToTheNumberAndNoMore()
    {
        jp::cfb::File f;
        QVERIFY(jp::cfb::read(oldBook(), &f));
        const int most = jp::office::ole::limits().objects;
        for (int i = 0; i < most + 50; ++i) {
            const int o = addEntry(&f, 0, QStringLiteral("MBD%1").arg(quint32(i), 8, 16, QLatin1Char('0')), true);
            addEntry(&f, o, QStringLiteral("d"), false, QByteArray(10, 'z'));
        }
        const QByteArray hostile = jp::cfb::write(f);
        OldWindow o;
        QVERIFY(o.open(hostile));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 120000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        int objects = 0;
        for (int c : written.entries[0].children)
            if (written.entries[c].name.startsWith(QLatin1String("MBD"))) ++objects;
        QCOMPARE(objects, most);
    }
};

JP_TEST_CLASS(CrunchXlsTests)
#include "tst_crunch_xls.moc"
