// The user's dictionary (libs/shell/app/spelling, libs/page/app/userdictionarydialog): excluded words, word list files read and written safely, and the dialog that edits both lists.
#include "app/optionsdialog.h"
#include "app/settings.h"
#include "app/shutdown.h"
#include "app/spelling.h"
#include "app/userdictionarydialog.h"
#include "../isolatesettings.h"
#include "../testrunner.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QListWidget>
#include <QProcess>
#include <QSemaphore>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QtTest>

#include <atomic>
#include <cstdio>
#include <memory>

using namespace jp;

namespace {

bool setLists(Speller &s, const QStringList &custom, const QStringList &excluded, QString *error);

// Keeps the speller's files in a folder of the test's own, and leaves both lists empty at the end.
struct OwnDictionary {
    QTemporaryDir dir;
    QString path;
    OwnDictionary()
    {
        path = dir.filePath(QStringLiteral("words.txt"));
        Speller::setUserDictionaryPath(path);
        setLists(Speller::get(), {}, {}, nullptr);
    }
    ~OwnDictionary()
    {
        setLists(Speller::get(), {}, {}, nullptr);
        Speller::setUserDictionaryPath(QString());
    }
    QByteArray read(const QString &file) const { return slurp(file); }
    static QByteArray slurp(const QString &file)
    {
        QFile f(file);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
};

const QString kEn = QStringLiteral("en-US");

// Makes the two lists exactly these, as changes to what the files hold now (a word in both lists is excluded).
bool setLists(Speller &s, const QStringList &custom, const QStringList &excluded, QString *error)
{
    Speller::WordChanges c;
    QSet<QString> keys;
    for (const QString &w : excluded) keys.insert(Speller::wordKey(w));
    const QStringList haveCustom = s.customWords(true), haveExcluded = s.excludedWords();
    for (const QString &w : haveCustom)
        if (!custom.contains(w)) c.removeCustom << w;
    for (const QString &w : haveExcluded)
        if (!keys.contains(w)) c.removeExcluded << w;
    for (const QString &w : custom)
        if (!keys.contains(Speller::wordKey(w)) && !haveCustom.contains(w)) c.addCustom << w;
    for (const QString &w : keys)
        if (!haveExcluded.contains(w)) c.addExcluded << w;
    return s.change(c, error);
}

} // namespace

// Waits for the watch's thread to reach the hook, which it does once the event loop has run (the thread is started then).
static bool held(const std::shared_ptr<QSemaphore> &entered)
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 30000) {
        if (entered->tryAcquire(1, 10)) return true;
        QCoreApplication::processEvents();
    }
    return false;
}

class ShellProofingTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void anExcludedWordIsFlaggedEvenThoughTheDictionaryAcceptsItAndInAnyCase()
    {
        OwnDictionary own;
        Speller &s = Speller::get();
        QVERIFY(s.check(kEn, QStringLiteral("house")));
        QVERIFY(setLists(s, {}, {QStringLiteral("House")}, nullptr));
        QVERIFY(!s.check(kEn, QStringLiteral("house")));
        QVERIFY(!s.check(kEn, QStringLiteral("House")));
        QVERIFY(!s.check(kEn, QStringLiteral("HOUSE")));   // (the option that lets capitals go does not rescue it)
        QVERIFY(s.check(kEn, QStringLiteral("houses")));
        QCOMPARE(s.excludedWords(), QStringList{QStringLiteral("house")});
    }

    void anExcludedWordIsNeverSuggested()
    {
        OwnDictionary own;
        Speller &s = Speller::get();
        const QStringList before = s.suggest(kEn, QStringLiteral("speling"));
        QVERIFY(!before.isEmpty());
        QVERIFY(setLists(s, {}, {before.first()}, nullptr));
        const QStringList after = s.suggest(kEn, QStringLiteral("speling"));
        QVERIFY(!after.contains(before.first(), Qt::CaseInsensitive));
        QCOMPARE(after.size(), before.size() - 1);
        QVERIFY(!spellingSuggestions(QStringLiteral("speling")).contains(before.first(), Qt::CaseInsensitive));
    }

    void aWordIsInOneListAndAddingTakesItOutOfTheExcludedOnes()
    {
        OwnDictionary own;
        Speller &s = Speller::get();
        QVERIFY(setLists(s, {QStringLiteral("zzqxa"), QStringLiteral("zzqxb")}, {QStringLiteral("zzqxb"), QStringLiteral("zzqxc")}, nullptr));
        QCOMPARE(s.customWords(), QStringList{QStringLiteral("zzqxa")});   // (the excluded list wins over the words added)
        QVERIFY(!s.check(kEn, QStringLiteral("zzqxb")));
        QVERIFY(s.add(QStringLiteral("zzqxc")));
        QVERIFY(s.check(kEn, QStringLiteral("zzqxc")));
        QCOMPARE(s.excludedWords(), QStringList{QStringLiteral("zzqxb")});
        QCOMPARE(own.read(own.path + QStringLiteral(".excluded")), QByteArray("zzqxb\n"));   // (and the file says it)
    }

    void theListsAreWrittenWholeAndReadBackAndAreNotInTheDocuments()
    {
        OwnDictionary own;
        Speller &s = Speller::get();
        QVERIFY(setLists(s, {QStringLiteral("beta"), QStringLiteral("alpha"), QStringLiteral("alpha")}, {QStringLiteral("gamma")}, nullptr));
        QCOMPARE(own.read(own.path), QByteArray("beta\nalpha\n"));
        QCOMPARE(own.read(own.path + QStringLiteral(".excluded")), QByteArray("gamma\n"));
        QCOMPARE(s.customWords(true), (QStringList{QStringLiteral("alpha"), QStringLiteral("beta")}));
        QCOMPARE(s.excludedWords(), QStringList{QStringLiteral("gamma")});
        QVERIFY(QDir(own.dir.path()).entryList(QDir::Files).size() == 2);   // (no temporary file is left)
    }

    void aWordListWrittenToAFolderThatIsNotThereSaysSo()
    {
        OwnDictionary own;
        QString failure;
        QVERIFY(!writeWordListFile(own.dir.filePath(QStringLiteral("none/list.txt")), {QStringLiteral("a")}, &failure));
        QVERIFY(!failure.isEmpty());
    }

    // The files are the person's, shared by four apps that may all be open: every change is made to what the files hold at that moment.
    void twoSpellersOnOneFolderLoseNothingFromInterleavedAddsExcludesAndRemoves()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        Speller a(path), b(path);   // (two apps, each started before the other's change)
        QVERIFY(a.add(QStringLiteral("zzone")));
        QVERIFY(b.add(QStringLiteral("zztwo")));
        QVERIFY(a.change({{QStringLiteral("zzthree")}, {}, {QStringLiteral("zzexa")}, {}}));
        QVERIFY(b.change({{}, {QStringLiteral("zzone")}, {QStringLiteral("zzexb")}, {}}));
        QVERIFY(a.change({{}, {}, {}, {QStringLiteral("zzexa")}}));
        QVERIFY(b.add(QStringLiteral("zzexb")));   // (adding takes it off the excluded list, as the other app left it)
        QCOMPARE(readWordListFile(path).words, (QStringList{QStringLiteral("zztwo"), QStringLiteral("zzthree"), QStringLiteral("zzexb")}));
        QCOMPARE(readWordListFile(path + QStringLiteral(".excluded")).words, QStringList());
        QCOMPARE(a.customWords(true), (QStringList{QStringLiteral("zzexb"), QStringLiteral("zzthree"), QStringLiteral("zztwo")}));
        // (Each file was written whole once per change, with no other file left beside them.)
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 2);
    }

    void aDialogApplyAfterTheFilesChangedOnDiskKeepsTheOtherChange()
    {
        OwnDictionary own;
        QVERIFY(setLists(Speller::get(), {QStringLiteral("zzold")}, {QStringLiteral("zzexold")}, nullptr));
        UserDictionaryPage page;   // (opened with these)
        Speller other(own.path);   // (another app, which changes the files while the dialog is open)
        QVERIFY(other.change({{QStringLiteral("zzother")}, {}, {QStringLiteral("zzexother")}, {}}));
        QVERIFY(page.addWord(false, QStringLiteral("zzmine")));
        QVERIFY(page.addWord(true, QStringLiteral("zzexmine")));
        QVERIFY(page.addWord(true, QStringLiteral("zzold")));   // (moved to the excluded list)
        QVERIFY(page.apply());
        QCOMPARE(readWordListFile(own.path).words, (QStringList{QStringLiteral("zzother"), QStringLiteral("zzmine")}));
        QCOMPARE(Speller::get().excludedWords(), (QStringList{QStringLiteral("zzexmine"), QStringLiteral("zzexold"), QStringLiteral("zzexother"), QStringLiteral("zzold")}));
        QCOMPARE(Speller::get().customWords(), (QStringList{QStringLiteral("zzmine"), QStringLiteral("zzother")}));
    }

    // Another app's change arrives by the system's watch. On a Mac whose file-change service is busy it has arrived after nearly three minutes (Dec 24 2026), which no test can wait for: where it has
    // not come in a minute, what is this program's own part is checked (the change is in the file, and the folder is watched), and a person coming to the app has it read. False when it came only so.
    // So a run on such a Mac does not test that the system's notice is heard: the line it writes says so. On Linux and Windows the notice must come.
    static bool arrives(Speller &b, const QString &path, const QString &word, bool excluded)
    {
        const auto seen = [&] { return excluded ? b.isExcluded(word) : b.check(kEn, word); };
        if (QTest::qWaitFor(seen, 60000)) return true;
#ifdef Q_OS_MACOS
        const QStringList kept = readWordListFile(excluded ? path + QStringLiteral(".excluded") : path).words;
        if (!kept.contains(word) || !b.watch()->pathsWatched().contains(QFileInfo(path).absolutePath())) {
            QTest::qFail(qPrintable(QStringLiteral("%1 was not seen: in the file: %2; watched: %3").arg(word, kept.join(u' '), b.watch()->pathsWatched().join(u' '))), __FILE__, __LINE__);
            return false;
        }
        qInfo("the system had not told of a change after a minute: its notice is not tested in this run");
        Q_EMIT qApp->applicationStateChanged(Qt::ApplicationActive);
        if (!seen()) QTest::qFail("coming to the app did not read the words", __FILE__, __LINE__);
#else
        Q_UNUSED(path)
        QTest::qFail(qPrintable(word + QStringLiteral(" was not seen")), __FILE__, __LINE__);
#endif
        return false;
    }

    void aSpellerReadsAnotherAppsChangeWithoutARestartAndTellsThePages()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        Speller a(path), b(path);
        QSignalSpy told(b.watch(), &SpellingWatch::changed);
        const int revision = b.revision();
        QVERIFY(b.check(kEn, QStringLiteral("house")));
        QVERIFY(a.change({{}, {}, {QStringLiteral("house")}, {}}));
        arrives(b, path, QStringLiteral("house"), true);
        QVERIFY(!b.check(kEn, QStringLiteral("house")));
        QVERIFY(b.revision() > revision);
        QVERIFY(told.count() >= 1);
        QVERIFY(a.change({{QStringLiteral("zzlater")}, {}, {}, {}}));
        arrives(b, path, QStringLiteral("zzlater"), false);
    }

    // Each change is made as soon as the one before has arrived, which is when the lists are watched again. The watch of the folder is not started anew for it: on the Mac a change made while a
    // watch starts is told to nobody.
    void changesInARowAreAllSeenAndTheFolderStaysWatched()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        Speller a(path), b(path);
        b.watch();
        QTRY_COMPARE_WITH_TIMEOUT(b.watch()->folderStarts(), 1, 60000);
        for (const QString &word : {QStringLiteral("zzone"), QStringLiteral("zztwo"), QStringLiteral("zzthree"), QStringLiteral("zzfour")}) {
            QVERIFY(a.add(word));
            if (!arrives(b, path, word, false)) break;   // (a system that is minutes late is not waited for again)
        }
        QCOMPARE(b.watch()->folderStarts(), 1);
        // The lists of another folder: that one is watched too.
        QTemporaryDir other;
        b.watch()->watchFiles({other.filePath(QStringLiteral("words.txt"))});
        QTRY_COMPARE_WITH_TIMEOUT(b.watch()->folderStarts(), 2, 60000);
    }

    // A person who adds a word in one app and comes to another finds it there, whatever the system has told of the file: here its watch does not answer at all.
    void comingToTheAppReadsTheWordsAnotherAppAdded()
    {
        jp::keepSettingsApart();   // (the hook is for a run that keeps its settings apart)
        struct Reset {
            ~Reset() { SpellingWatch::setThreadHookForTest({}); }
        } reset;
        auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
        SpellingWatch::setThreadHookForTest([entered, release] {
            entered->release();
            release->tryAcquire(1, 60000);
        });
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        Speller a(path), b(path);
        QSignalSpy told(b.watch(), &SpellingWatch::changed);
        QVERIFY(held(entered));
        QVERIFY(a.add(QStringLiteral("zzelsewhere")));
        QVERIFY(!b.check(kEn, QStringLiteral("zzelsewhere")));
        Q_EMIT qApp->applicationStateChanged(Qt::ApplicationInactive);
        QVERIFY(!b.check(kEn, QStringLiteral("zzelsewhere")));
        Q_EMIT qApp->applicationStateChanged(Qt::ApplicationActive);
        QVERIFY(b.check(kEn, QStringLiteral("zzelsewhere")));
        QCOMPARE(told.count(), 1);
        Q_EMIT qApp->applicationStateChanged(Qt::ApplicationActive);
        QCOMPARE(told.count(), 1);   // (nothing new to read: the pages are not checked again)
        // Files that are as they were are not even opened: a person goes from window to window all day, and a list may be on a slow drive.
        const int reads = b.reads();
        for (int i = 0; i < 5; ++i) {
            Q_EMIT qApp->applicationStateChanged(Qt::ApplicationInactive);
            Q_EMIT qApp->applicationStateChanged(Qt::ApplicationActive);
        }
        QCOMPARE(b.reads(), reads);
        QVERIFY(a.change({{}, {}, {QStringLiteral("house")}, {}}));
        Q_EMIT qApp->applicationStateChanged(Qt::ApplicationActive);
        QCOMPARE(b.reads(), reads + 1);
        QVERIFY(b.isExcluded(QStringLiteral("house")));
        release->release(100);
    }

    // A drive that goes away for a moment, or a file another program holds, does not take the words with it: they would all be flagged, and right again a moment later.
    void aListThatCantBeHadJustNowKeepsItsWords()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("drive")), away = dir.filePath(QStringLiteral("away"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/words.txt");
        Speller s(path);
        QVERIFY(s.change({{QStringLiteral("zzkept")}, {}, {QStringLiteral("house")}, {}}));
        const int revision = s.revision();
        QVERIFY(QDir().rename(folder, away));
        QVERIFY(!s.reload());
        QVERIFY(s.check(kEn, QStringLiteral("zzkept")) && s.isExcluded(QStringLiteral("house")));
        QVERIFY(QDir().rename(away, folder));
        QVERIFY(!s.reloadIfTouched());
        QCOMPARE(s.revision(), revision);
        // (there, and not to be opened: where the system has such a file)
        QVERIFY(QFile::setPermissions(path, QFileDevice::WriteOwner));
        const bool closed = !QFile(path).open(QIODevice::ReadOnly);
        const bool changed = s.reload();
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        if (closed) QVERIFY(!changed);
        QVERIFY(s.check(kEn, QStringLiteral("zzkept")));
        // A list that is deleted in a folder that is there is an empty one.
        QVERIFY(QFile::remove(path));
        QVERIFY(s.reload());
        QVERIFY(!s.check(kEn, QStringLiteral("zzkept")));
        QVERIFY(s.isExcluded(QStringLiteral("house")));
    }

    // A reader never finds a list gone or empty while it is saved: the new file takes the old one's place in one step.
    void aReaderNeverFindsNoListWhileItIsSaved()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        QVERIFY(writeWordListFile(path, {QStringLiteral("zzkept")}));
        std::atomic<bool> done{false};
        std::atomic<int> saved{0};
        std::unique_ptr<QThread> writer(QThread::create([&] {
            for (int i = 0; i < 300; ++i) saved += writeWordListFile(path, {QStringLiteral("zzkept"), QStringLiteral("zz%1").arg(QChar(u'a' + i % 26))});
            done = true;
        }));
        writer->start();
        int reads = 0, gone = 0;
        while (!done || reads == 0) {
            QString reason;
            const WordList list = readWordListFile(path, &reason);
            ++reads;
            gone += reason.isEmpty() && !list.words.contains(QStringLiteral("zzkept"));
        }
        writer->wait();
        QVERIFY(saved > 0);
        QVERIFY2(gone == 0, qPrintable(QStringLiteral("%1 of %2 reads found no list").arg(gone).arg(reads)));
    }

    // The folder of a list may be known by a link: it is the same folder, whichever way the system names it, and its watch is started once.
    void aFolderKnownByALinkIsWatchedOnce()
    {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("real"))));
        const QString link = dir.filePath(QStringLiteral("link"));
        if (!QFile::link(dir.filePath(QStringLiteral("real")), link) || !QFileInfo(link + QStringLiteral("/.")).isDir()) QSKIP("no link to a folder here");
        const QString path = link + QStringLiteral("/words.txt");
        Speller a(path), b(path);
        b.watch();
        QTRY_COMPARE_WITH_TIMEOUT(b.watch()->folderStarts(), 1, 60000);
        QVERIFY(a.add(QStringLiteral("zzlinked")));
        arrives(b, path, QStringLiteral("zzlinked"), false);
        b.watch()->watchFiles({dir.filePath(QStringLiteral("real/words.txt"))});
        b.watch()->watchFiles({path});
        QVERIFY(a.add(QStringLiteral("zzagain")));
        arrives(b, path, QStringLiteral("zzagain"), false);
        QCOMPARE(b.watch()->folderStarts(), 1);
    }

    // The speller's file watcher has a helper thread. A library's statics are destroyed at the end of ExitProcess on Windows, when every other thread has been ended, and Qt's destructor of the
    // watcher then waited for a thread that held a lock for ever (Nov 23 2026: test programs, and so a person's app, stuck at exit). The program's speller is never destroyed: a child run of this
    // test (the marker in the environment) asks to be told when the watcher is, and the parent looks for the mark after the child has ended.
    void theProgramsSpellerIsNotDestroyedWhenTheProgramEnds()
    {
        const QByteArray marker = qgetenv("JP_SPELLER_EXIT_MARKER");
        if (!marker.isEmpty()) {
            static QByteArray file;   // (a plain copy that the destroyed watcher's connection needs while the statics are being destroyed)
            file = marker;
            QObject::connect(Speller::get().watch(), &QObject::destroyed, [] {
                if (FILE *f = std::fopen(file.constData(), "wb")) {
                    std::fputs("destroyed", f);
                    std::fclose(f);
                }
            });
            return;
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString mark = dir.filePath(QStringLiteral("destroyed"));
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("JP_SPELLER_EXIT_MARKER"), mark);
        QProcess child;
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--class"), QStringLiteral("ShellProofingTests"), QStringLiteral("theProgramsSpellerIsNotDestroyedWhenTheProgramEnds")});
        QVERIFY(child.waitForStarted(30000));
        QVERIFY(child.waitForFinished(120000));   // (a child that is not done in two minutes is stuck: the failure this test is for)
        QCOMPARE(child.exitStatus(), QProcess::NormalExit);
        QCOMPARE(child.exitCode(), 0);
        QVERIFY(!QFileInfo::exists(mark));
    }

    // The file that tells tools/ci_tests.sh a run is over (JP_DONE_FILE) is written by the program it was given to, and not by the programs that one starts: a test's child run of the program
    // wrote it in the middle of the run (Nov 23 2026, the Mac). The outer run starts a child with the variable (the probe), which starts a child of its own (the leaf) and looks for the file.
    void aChildRunOfTheProgramDoesNotWriteTheFileThatSaysTheRunIsOver()
    {
        const QByteArray role = qgetenv("JP_DONE_PROBE");
        if (role == "2") return;   // (the leaf)
        auto runChild = [](const QString &mark, const char *roleOfChild, bool withDoneFile) {
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("JP_DONE_PROBE"), QString::fromLatin1(roleOfChild));
            env.insert(QStringLiteral("JP_DONE_PROBE_FILE"), mark);
            if (withDoneFile) env.insert(QStringLiteral("JP_DONE_FILE"), mark);
            QProcess child;
            child.setProcessEnvironment(env);
            child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--class"), QStringLiteral("ShellProofingTests"), QStringLiteral("aChildRunOfTheProgramDoesNotWriteTheFileThatSaysTheRunIsOver")});
            return child.waitForStarted(30000) && child.waitForFinished(120000) && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0;
        };
        if (role == "1") {   // (the probe: its own end writes the file, its child's must not)
            const QString mark = qEnvironmentVariable("JP_DONE_PROBE_FILE");
            QVERIFY(runChild(mark, "2", false));
            QVERIFY(!QFileInfo::exists(mark));
            return;
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString mark = dir.filePath(QStringLiteral("done"));
        QVERIFY(runChild(mark, "1", true));
        QVERIFY(QFileInfo::exists(mark));   // (the probe's own end wrote it)
    }

    void aChangeThatCantBeWrittenLeavesTheFilesAndTheListsAsTheyWere()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        Speller s(path);
        QVERIFY(s.add(QStringLiteral("zzkeep")));
        const QByteArray before = OwnDictionary::slurp(path);
        QVERIFY(QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));   // (a folder nothing can be written to)
        struct Restore {
            QString dir;
            ~Restore() { QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner); }
        } restore{dir.path()};
        if (QFileInfo(dir.path()).isWritable()) QSKIP("This account can write to a folder that has no write permission.");
        QString error;
        QVERIFY(!s.add(QStringLiteral("zznew"), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!s.check(kEn, QStringLiteral("zznew")));   // (a word that was not saved is not accepted)
        QVERIFY(!s.change({{}, {QStringLiteral("zzkeep")}, {QStringLiteral("zzex")}, {}}, &error));
        QVERIFY(s.check(kEn, QStringLiteral("zzkeep")));   // (nor is one that could not be taken out gone)
        QCOMPARE(OwnDictionary::slurp(path), before);
        QCOMPARE(s.customWords(), QStringList{QStringLiteral("zzkeep")});
        QVERIFY(s.excludedWords().isEmpty());
        QVERIFY(!s.check(kEn, QStringLiteral("zznew")));
        QVERIFY(s.check(kEn, QStringLiteral("zzkeep")));
    }

    void aDictionaryPathThatIsAFolderMakesNoLockAttemptAndIsNotWatched()
    {
        QTemporaryDir dir;
        Speller s(dir.path());
        QString error;
        QVERIFY(!s.add(QStringLiteral("zzfolder"), &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(s.lockTries(), 0);
        QVERIFY(!QFileInfo::exists(dir.path() + QStringLiteral(".lock")));
        SpellingWatch *watch = s.watch();
        watch->watchFiles({dir.path()});
        QVERIFY(watch->pathsWatched().isEmpty());   // (neither the folder nor the busy folder around it)
    }

    // Issue 567: the system's file watch once never answered on the main thread, and the program never opened. The watch is called on a thread of its own, and the end of the program waits for it
    // a short time only. The hook makes the system's call wait, as it did there (a wait that ends by itself after a few seconds, so that this test can never hang).
    void aWatchThatNeverAnswersHoldsUpNeitherStartNorExit()
    {
        jp::keepSettingsApart();   // (the hook is for a run that keeps its settings apart)
        struct Reset {
            ~Reset() { SpellingWatch::setThreadHookForTest({}); }
        } reset;
        auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
        auto where = std::make_shared<std::atomic<QThread *>>(nullptr);
        SpellingWatch::setThreadHookForTest([entered, release, where] {
            where->store(QThread::currentThread());
            entered->release();
            release->tryAcquire(1, 5000);
        }, false);   // (held outside the system's call: a thread let go of)
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        QElapsedTimer clock;
        clock.start();
        {
            Speller s(path);
            SpellingWatch *watch = s.watch();   // (the start: returns while the call is still waiting)
            QVERIFY(watch);
            QVERIFY(clock.elapsed() < 3000);
            QVERIFY(held(entered));
            QVERIFY(where->load() != QThread::currentThread());
            QVERIFY(release->available() == 0);   // (still waiting)
            clock.restart();
            QCOMPARE(watch->stop(50), 1);   // (the end: the thread did not end in its time, and is let go of)
            QVERIFY(clock.elapsed() < 3000);
            release->release();
        }
        QVERIFY(clock.elapsed() < 3000);
    }

    // The real way out: the step the speller registers (not stop() called by the test) is run by shutdownServices(), and the watch that never answers is let go of within the cap.
    void theEndOfTheProgramLetsGoOfAWatchThatNeverAnswers()
    {
        jp::keepSettingsApart();   // (the hook is for a run that keeps its settings apart)
        struct Reset {
            ~Reset() { SpellingWatch::setThreadHookForTest({}); }
        } reset;
        auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
        SpellingWatch::setThreadHookForTest([entered, release] {
            entered->release();
            release->tryAcquire(1, 8000);
        }, false);   // (held outside the system's call: a thread let go of)
        QTemporaryDir dir;
        Speller s(dir.filePath(QStringLiteral("words.txt")));
        QVERIFY(s.watch());
        QVERIFY(held(entered));
        QElapsedTimer clock;
        clock.start();
        QVERIFY(jp::shutdownServices() >= 1);   // (this speller's step let go of its thread)
        QVERIFY(clock.elapsed() < 6500);
        QVERIFY(jp::shutdownLetGo());   // (remembered: runProgram() leaves without destroying a static; nothing else in this program asks)
        release->release();
    }

    // A save made while the watch is being set (the first time, or again after a change) is seen by no watch: the words are read when the watch is set.
    void aSaveWhileTheWatchIsBeingSetIsReadWhenItIsSet()
    {
        jp::keepSettingsApart();   // (the hook is for a run that keeps its settings apart)
        struct Reset {
            ~Reset() { SpellingWatch::setThreadHookForTest({}); }
        } reset;
        auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
        SpellingWatch::setThreadHookForTest([entered, release] {
            entered->release();
            release->tryAcquire(1, 8000);
        });
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        Speller a(path), b(path);
        b.watch();
        QVERIFY(held(entered));   // (the first setting is held)
        QVERIFY(a.change({{}, {}, {QStringLiteral("house")}, {}}));
        QVERIFY(!b.isExcluded(QStringLiteral("house")));
        release->release();
        QTRY_VERIFY_WITH_TIMEOUT(b.isExcluded(QStringLiteral("house")), 30000);
        // (and again for a setting made later: held, the save made, let go)
        b.watch()->watchFiles({path});
        QVERIFY(held(entered));
        QVERIFY(a.change({{QStringLiteral("zzlater")}, {}, {}, {}}));
        release->release();
        QTRY_VERIFY_WITH_TIMEOUT(b.check(kEn, QStringLiteral("zzlater")), 30000);
    }

    // A thread that is let go of while it is inside the system's call, running none of our code, is counted apart (the exit report says "watch=1"), and is no thread let go of.
    void aWatchInsideTheSystemsCallIsCountedApartFromAThread()
    {
        jp::keepSettingsApart();   // (the hook is for a run that keeps its settings apart)
        struct Reset {
            ~Reset() { SpellingWatch::setThreadHookForTest({}); }
        } reset;
        auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
        SpellingWatch::setThreadHookForTest([entered, release] {
            entered->release();
            release->tryAcquire(1, 5000);
        });   // (inside the system's call)
        QTemporaryDir dir;
        Speller s(dir.filePath(QStringLiteral("words.txt")));
        SpellingWatch *watch = s.watch();
        QVERIFY(held(entered));
        const int before = jp::shutdownWatchLetGo();
        QCOMPARE(watch->stop(50), 0);
        QCOMPARE(jp::shutdownWatchLetGo(), before + 1);
        release->release();
    }

    void aWatchThatIsNotHeldUpEndsAtOnce()
    {
        QTemporaryDir dir;
        Speller s(dir.filePath(QStringLiteral("words.txt")));
        SpellingWatch *watch = s.watch();
        QCOMPARE(watch->stop(30000), 0);
        QCOMPARE(watch->stop(30000), 0);   // (said twice: nothing left to end)
    }

    void aLockFileLeftByAProgramThatEndedIsSteppedOver()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        {
            QFile f(path + QStringLiteral(".lock"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("4000000\nstalelock\n" + QSysInfo::machineHostName().toUtf8() + "\n");   // (a process number nothing has)
        }
        Speller s(path);
        s.setLockWait(0);   // (a stale lock is not waited for at all)
        QString error;
        QVERIFY2(s.add(QStringLiteral("zzstale"), &error), qPrintable(error));
        QCOMPARE(s.lockTries(), 1);
        QCOMPARE(s.customWords(), QStringList{QStringLiteral("zzstale")});
    }

    void aLockHeldByAnotherProgramFailsTheAddWithItsMessageAfterTheNamedLimit()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("words.txt"));
        QLockFile held(path + QStringLiteral(".lock"));
        QVERIFY(held.tryLock());
        Speller s(path);
        QVERIFY(s.lockWait() > 0 && s.lockWait() <= 1000);   // (the window is never held for long)
        s.setLockWait(0);   // (so that the test itself does not wait)
        QString error;
        QVERIFY(!s.add(QStringLiteral("zzheld"), &error));
        QCOMPARE(error, QCoreApplication::translate("Proofing", "Another program is saving words just now. Try again in a moment."));
        QCOMPARE(s.lockTries(), 1);   // (one bounded attempt, not a loop of them)
        QVERIFY(s.customWords().isEmpty());
        held.unlock();
        QVERIFY(s.add(QStringLiteral("zzheld")));
        QCOMPARE(s.customWords(), QStringList{QStringLiteral("zzheld")});
    }

    void aReadOnlyFileIsRefusedTheSameWayByAddAndByTheDialogAndIsNotReplaced()
    {
        OwnDictionary own;
        {
            QFile f(own.path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("zzfixed\n");
        }
        Speller::get().reload();
        QVERIFY(QFile::setPermissions(own.path, QFileDevice::ReadOwner));
        struct Restore {
            QString file;
            ~Restore() { QFile::setPermissions(file, QFileDevice::ReadOwner | QFileDevice::WriteOwner); }
        } restore{own.path};
        if (QFileInfo(own.path).isWritable()) QSKIP("This account can write to a file that is read-only.");
        QString viaAdd, viaDialog;
        QVERIFY(!Speller::get().add(QStringLiteral("zznew"), &viaAdd));
        UserDictionaryPage page;
        QVERIFY(page.addWord(false, QStringLiteral("zzdialog")));
        QVERIFY(!page.apply(&viaDialog));
        QVERIFY(!viaAdd.isEmpty());
        QCOMPARE(viaDialog, viaAdd);
        QCOMPARE(viaAdd, QCoreApplication::translate("Proofing", "The file is read-only."));   // (said by the speller, not left to whatever the system says)
        QCOMPARE(OwnDictionary::slurp(own.path), QByteArray("zzfixed\n"));   // (not replaced by a rename)
        QVERIFY(!Speller::get().check(kEn, QStringLiteral("zznew")));
        QVERIFY(!Speller::get().check(kEn, QStringLiteral("zzdialog")));
    }

    void linesAnOlderReleaseKeptAreKeptInTheFileWhateverIsChanged()
    {
        OwnDictionary own;
        const QByteArray old = "zzfirst\nNew York\nzzsecond\nbad\xFF" "utf\n";
        {
            QFile f(own.path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(old);
        }
        Speller &s = Speller::get();
        s.reload();
        QCOMPARE(s.customWords(), (QStringList{QStringLiteral("zzfirst"), QStringLiteral("zzsecond")}));
        QVERIFY(s.add(QStringLiteral("zzthird")));
        QCOMPARE(OwnDictionary::slurp(own.path), QByteArray("zzfirst\nzzsecond\nzzthird\nNew York\nbad\xFF" "utf\n"));
        UserDictionaryPage page;   // (it does not show them, and does not drop them)
        QCOMPARE(page.addedWords(), (QStringList{QStringLiteral("zzfirst"), QStringLiteral("zzsecond"), QStringLiteral("zzthird")}));
        QVERIFY(page.addWord(true, QStringLiteral("zzsecond")));
        QVERIFY(page.apply());
        QCOMPARE(OwnDictionary::slurp(own.path), QByteArray("zzfirst\nzzthird\nNew York\nbad\xFF" "utf\n"));
        QVERIFY(s.change({{}, {QStringLiteral("zzfirst")}, {}, {}}));
        QVERIFY(OwnDictionary::slurp(own.path).contains("New York\nbad\xFF" "utf\n"));
    }

    void anExcludedWordIsComparedAsTheCheckerComparesWordsAndIgnoreAllBeatsIt()
    {
        OwnDictionary own;
        Speller &s = Speller::get();
        QVERIFY(setLists(s, {}, {QStringLiteral("Don\u2019t")}, nullptr));
        QCOMPARE(s.excludedWords(), QStringList{QStringLiteral("don't")});
        QVERIFY(!s.check(kEn, QStringLiteral("don't")));
        QVERIFY(!s.check(kEn, QStringLiteral("Don\u2019t")));
        QVERIFY(!s.check(kEn, QStringLiteral("DON'T")));
        QVERIFY(s.isExcluded(QStringLiteral("don\u2019t")));
        // Excluding it again in the other form is the same word; adding it in either form takes it off the list.
        QVERIFY(s.change({{}, {}, {QStringLiteral("don\u2019t")}, {}}));
        QCOMPARE(s.excludedWords(), QStringList{QStringLiteral("don't")});
        s.ignore(QStringLiteral("Don\u2019t"));   // (Ignore All, for the session: the ignore list is looked at before the exclusion)
        QVERIFY(s.check(kEn, QStringLiteral("don't")));
        QVERIFY(s.check(kEn, QStringLiteral("DON\u2019T")));
        QVERIFY(s.add(QStringLiteral("don\u2019t")));
        QVERIFY(s.excludedWords().isEmpty());
    }

    void theMessagesAboutALongWordNameTheLimitThatIsKept()
    {
        OwnDictionary own;
        UserDictionaryPage page;
        auto *status = page.findChild<QLabel *>(QStringLiteral("userDictionaryStatus"));
        QVERIFY(status);
        page.findChild<QLineEdit *>(QStringLiteral("addedWordEdit"))->setText(QStringLiteral("two words"));
        page.findChild<QPushButton *>(QStringLiteral("addedWordAdd"))->click();
        QVERIFY2(status->text().contains(QString::number(kMaxWordLength)) && !status->text().contains(QLatin1String("%n")), qPrintable(status->text()));
        const QString file = own.dir.filePath(QStringLiteral("in.txt"));
        {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("fine\nnot fine\n");
        }
        const QString said = page.importFile(false, file);
        QVERIFY2(said.contains(QString::number(kMaxWordLength)) && !said.contains(QLatin1String("%n")) && !said.contains(QLatin1String("%1")), qPrintable(said));
        QString error;
        QVERIFY(!Speller::get().change({{QString(kMaxWordLength + 1, QLatin1Char('a'))}, {}, {}, {}}, &error));
        QVERIFY2(error.contains(QString::number(kMaxWordLength)) && !error.contains(QLatin1String("%n")), qPrintable(error));
    }

    void aWordListMayEndItsLinesWithACarriageReturnAlone()
    {
        const WordList list = parseWordList("one\rtwo\r\nthree\n\rfour\r");
        QCOMPARE(list.words, (QStringList{QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three"), QStringLiteral("four")}));
        QCOMPARE(list.skipped, 0);
    }

    void anImportRefusesWhatIsNotARegularFile()
    {
        OwnDictionary own;
        UserDictionaryPage page;
        const QString refused = QCoreApplication::translate("UserDictionary", "The file can't be read: %1").arg(QCoreApplication::translate("UserDictionary", "It is not a regular file."));
        QCOMPARE(page.importFile(false, own.dir.path()), refused);   // (a folder)
        const QString zero = QStringLiteral("/dev/zero");   // (a device that never ends: read, it would give a megabyte of nothing)
        if (QFileInfo::exists(zero)) QCOMPARE(page.importFile(false, zero), refused);
        QVERIFY(page.addedWords().isEmpty());
    }

    void aWordListIsReadByLineWithWhatIsNotAWordLeftOut()
    {
        QByteArray bytes("\xEF\xBB\xBF" "one\r\n\r\n  two \nthree\none\nwith space\nctl\x01" "x\n");
        bytes += "bad\xFF" "utf\n";
        bytes += QByteArray(kMaxWordLength, 'a') + "\n";
        bytes += QByteArray(kMaxWordLength + 1, 'b') + "\n";
        bytes += "tab\there\nlast";
        const WordList list = parseWordList(bytes);
        QCOMPARE(list.words, (QStringList{QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three"), QString(kMaxWordLength, QLatin1Char('a')), QStringLiteral("last")}));
        QCOMPARE(list.skipped, 5);   // (a space, a control character, a stray byte, one too long, a tab)
        QVERIFY(!list.truncated);
    }

    void aHugeWordListIsReadOnlyAsFarAsTheLimit()
    {
        // Half a million short words, more than fit.
        QByteArray big;
        for (int i = 0; i < 500000; ++i) big += "w" + QByteArray::number(i) + "\n";
        const WordList list = parseWordList(big);
        QVERIFY(list.truncated);
        qint64 bytes = 0;
        for (const QString &w : list.words) bytes += w.toUtf8().size() + 1;
        QVERIFY(bytes <= kMaxWordListBytes);
        QVERIFY(bytes + 8 > kMaxWordListBytes - 8);   // (as many as fit: the next word did not)
        QCOMPARE(list.words.first(), QStringLiteral("w0"));
        QCOMPARE(list.words.last(), QStringLiteral("w%1").arg(list.words.size() - 1));
        // A million blank lines have no words, and a file of long lines is left out line by line.
        const WordList blank = parseWordList(QByteArray(1000000, '\n'));
        QVERIFY(blank.words.isEmpty());
        QCOMPARE(blank.skipped, 0);
        QByteArray longLines;
        for (int i = 0; i < 5000; ++i) longLines += QByteArray(kMaxWordLength + 1, 'x') + "\n";
        const WordList lines = parseWordList(longLines);
        QVERIFY(lines.words.isEmpty());
        QCOMPARE(lines.skipped, 5000);
        // A file over the limit is read only as far as it.
        QTemporaryDir dir;
        QFile f(dir.filePath(QStringLiteral("huge.txt")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        for (int i = 0; i < 3; ++i) f.write(big);
        f.close();
        QVERIFY(f.size() > 3 * kMaxWordListBytes);
        const WordList huge = readWordListFile(f.fileName());
        QVERIFY(huge.truncated);
        QCOMPARE(huge.words, list.words);
    }

    void aWordTypedOrReadMustBeFit()
    {
        QVERIFY(userWordIsFit(QStringLiteral("don't")));
        QVERIFY(!userWordIsFit(QString()));
        QVERIFY(!userWordIsFit(QStringLiteral("two words")));
        QVERIFY(!userWordIsFit(QStringLiteral("line\nbreak")));
        QVERIFY(!userWordIsFit(QString(kMaxWordLength + 1, QLatin1Char('a'))));
    }

    void theDialogsPageAddsRemovesFindsAndMovesWordsBetweenTheTwoLists()
    {
        OwnDictionary own;
        QVERIFY(setLists(Speller::get(), {QStringLiteral("alpha"), QStringLiteral("beta")}, {QStringLiteral("gamma")}, nullptr));
        UserDictionaryPage page;
        auto *added = page.findChild<QListWidget *>(QStringLiteral("addedWords"));
        auto *excluded = page.findChild<QListWidget *>(QStringLiteral("excludedWords"));
        QVERIFY(added && excluded);
        QCOMPARE(added->count(), 2);
        QCOMPARE(excluded->count(), 1);
        // Add by typing.
        page.findChild<QLineEdit *>(QStringLiteral("addedWordEdit"))->setText(QStringLiteral("delta"));
        page.findChild<QPushButton *>(QStringLiteral("addedWordAdd"))->click();
        QCOMPARE(added->count(), 3);
        QVERIFY(page.findChild<QLineEdit *>(QStringLiteral("addedWordEdit"))->text().isEmpty());
        // A word that can't be one is not added.
        page.findChild<QLineEdit *>(QStringLiteral("addedWordEdit"))->setText(QStringLiteral("two words"));
        page.findChild<QPushButton *>(QStringLiteral("addedWordAdd"))->click();
        QCOMPARE(added->count(), 3);
        // Find.
        page.findChild<QLineEdit *>(QStringLiteral("addedWordsFind"))->setText(QStringLiteral("ALP"));
        QCOMPARE(added->count(), 1);
        QCOMPARE(added->item(0)->text(), QStringLiteral("alpha"));
        page.findChild<QLineEdit *>(QStringLiteral("addedWordsFind"))->clear();
        // Remove the selected.
        added->item(0)->setSelected(true);
        QVERIFY(page.findChild<QPushButton *>(QStringLiteral("addedWordRemove"))->isEnabled());
        page.findChild<QPushButton *>(QStringLiteral("addedWordRemove"))->click();
        QCOMPARE(page.addedWords(), (QStringList{QStringLiteral("beta"), QStringLiteral("delta")}));
        // Excluding a word takes it out of the added words, and adding it takes it out of the excluded ones.
        QVERIFY(page.addWord(true, QStringLiteral("Beta")));
        QCOMPARE(page.addedWords(), QStringList{QStringLiteral("delta")});
        QCOMPARE(page.excludedWords(), (QStringList{QStringLiteral("beta"), QStringLiteral("gamma")}));
        QVERIFY(page.addWord(false, QStringLiteral("gamma")));
        QCOMPARE(page.excludedWords(), QStringList{QStringLiteral("beta")});
        // Nothing is kept until apply.
        QCOMPARE(Speller::get().customWords(), (QStringList{QStringLiteral("alpha"), QStringLiteral("beta")}));
        QVERIFY(page.apply());
        QCOMPARE(Speller::get().customWords(), (QStringList{QStringLiteral("delta"), QStringLiteral("gamma")}));
        QCOMPARE(Speller::get().excludedWords(), QStringList{QStringLiteral("beta")});
    }

    void theDialogsPageImportsAndExportsAPlainWordList()
    {
        OwnDictionary own;
        const QString file = own.dir.filePath(QStringLiteral("in.txt"));
        {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("\xEF\xBB\xBF" "caf\xC3\xA9\r\nnaïve\nbad word\nzzqxa\n");
        }
        UserDictionaryPage page;
        const QString said = page.importFile(false, file);
        QVERIFY(!said.isEmpty());
        QCOMPARE(page.addedWords(), (QStringList{QStringLiteral("café"), QStringLiteral("naïve"), QStringLiteral("zzqxa")}));
        const QString out = own.dir.filePath(QStringLiteral("out.txt"));
        QVERIFY(page.exportFile(false, out));
        QCOMPARE(own.read(out), QStringLiteral("café\nnaïve\nzzqxa\n").toUtf8());
        // Imported into the excluded list, they leave the added one.
        page.importFile(true, out);
        QVERIFY(page.addedWords().isEmpty());
        QCOMPARE(page.excludedWords().size(), 3);
        // A file that isn't there says so and changes nothing.
        page.importFile(false, own.dir.filePath(QStringLiteral("none.txt")));
        QVERIFY(page.addedWords().isEmpty());
    }

    void theCustomDictionaryIsReachedFromTheProofingOptionsAndKeptWhenAccepted()
    {
        OwnDictionary own;
        bool found = false, kept = false;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, &poll, [&] {
            for (QWidget *w : QApplication::topLevelWidgets()) {
                auto *dlg = qobject_cast<QDialog *>(w);
                if (!dlg || !dlg->isVisible()) continue;
                if (dlg->objectName() == QLatin1String("userDictionaryDialog")) {
                    auto *page = dlg->findChild<UserDictionaryPage *>();
                    kept = page && page->addWord(false, QStringLiteral("zzqxopt"));
                    dlg->accept();
                } else if (dlg->objectName() == QLatin1String("optionsDialog")) {
                    auto *button = dlg->findChild<QPushButton *>(QStringLiteral("customDictionaryButton"));
                    if (!found && button) {
                        found = true;
                        QTimer::singleShot(0, button, &QPushButton::click);
                    } else if (found && kept) {
                        dlg->reject();
                    }
                }
            }
        });
        poll.start();
        optionsDialog(nullptr, nullptr, {}, false);
        QVERIFY(found && kept);
        QCOMPARE(Speller::get().customWords(), QStringList{QStringLiteral("zzqxopt")});
    }
};

JP_TEST_CLASS(ShellProofingTests)
#include "tst_shell_proofing.moc"
