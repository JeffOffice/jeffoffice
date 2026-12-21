// Tests of JeffDeck's Info page: the properties a .pptx keeps, Mark as Final, a password, Version History, and Inspect Document. Every file is made here, in a temporary folder.
#include "core/syslocale.h"
#include <QElapsedTimer>
#include "../isolatesettings.h"
#include "../recoverygate.h"
#include "../privacyhooks.h"
#include "../macrocopies.h"
#include "../packedpackagecheck.h"
#include "office/privacy.h"
#include "../settingguard.h"
#include "app/recovery.h"
#include "app/filetasks.h"
#include "app/infopage.h"
#include "app/theme.h"
#include "core/fonts.h"
#include "app/passworddialogs.h"
#include "office/odfcrypt.h"
#include "deckhelpers.h"
#include "office/officecrypt.h"
#include "office/packageprops.h"

#include "core/comments.h"
#include "core/deckcompare.h"
#include "core/lossnotes.h"
#include "core/transition.h"
#include "core/animation.h"
#include "io/odpexport.h"
#include "io/presentationfile.h"
#include <QJsonArray>
#include <QJsonObject>
#include "io/zip.h"
#include "app/settings.h"

#include <QBuffer>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QDirIterator>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <QCheckBox>
#include <QTemporaryDir>
#include <QLayout>
#include <memory>

namespace {

// A window that says what it would have shown in a box.
struct Quiet {
    explicit Quiet(DeckWindow &w) { w.setNotifier([this](const QString &, const QString &text) { said << text; }); }
    QStringList said;
};

office::EncryptOptions quickKey()
{
    office::EncryptOptions o;
    o.spinCount = 50;
    return o;
}

// A presentation of two slides: the first has speaker notes, the second a comment and a box that lies off the slide.
std::unique_ptr<Document> sample()
{
    auto d = deck::newPresentation();
    deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
    d->props.title = QStringLiteral("Sample");
    d->storyDoc(d->pages[0]->notesStoryId)->setPlainText(QStringLiteral("Say hello first"));
    return d;
}

QString putFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) return {};
    return path;
}

QByteArray protectedFile(const QString &password)
{
    auto d = sample();
    return office::encryptPackage(deck::exportPresentation(*d), password, quickKey());
}

const QByteArray kCompound("\xD0\xCF\x11\xE0", 4);

// The file is a protected package: it does not open when the question is cancelled, and it opens with this password.
void verifyProtected(const QString &path, const QString &password)
{
    QVERIFY(fileBytes(path).startsWith(kCompound));
    setOpenPasswordStandIn([](const QString &, bool, QString *) { return false; });
    {
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(!w.openFile(path));
    }
    setOpenPasswordStandIn([password](const QString &, bool, QString *given) {
        *given = password;
        return true;
    });
    DeckWindow w;
    Quiet quiet(w);
    QVERIFY(w.openFile(path));
    QVERIFY(w.isPasswordProtected());
    w.editor()->markSaved();
}

void protect(DeckWindow &w, const QString &password)
{
    setNewPasswordStandIn([password](bool, QString *given) {
        *given = password;
        return NewPasswordChoice::Set;
    });
    w.encryptWithPassword();
}

const InspectItem *find(const QVector<InspectItem> &items, const char *title)
{
    for (const InspectItem &i : items)
        if (i.title == QLatin1String(title)) return &i;
    return nullptr;
}

} // namespace

class DeckInfoTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }
    void init() { Settings::get().setValue(QStringLiteral("user/name"), QStringLiteral("Tester")); }
    void cleanup()
    {
        setNewPasswordStandIn(nullptr);
        setOpenPasswordStandIn(nullptr);
    }

    void aProtectedPresentationOpensWithItsPassword()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = putFile(dir, QStringLiteral("p.pptx"), protectedFile(QStringLiteral("hunter2")));
        QStringList tries = {QStringLiteral("nope"), QStringLiteral("hunter2")};
        QList<bool> wrongFlags;
        setOpenPasswordStandIn([&](const QString &, bool wrong, QString *password) {
            wrongFlags << wrong;
            if (tries.isEmpty()) return false;
            *password = tries.takeFirst();
            return true;
        });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(w.openFile(path));
        QCOMPARE(int(w.editor()->doc()->pages.size()), 2);
        QCOMPARE(wrongFlags, (QList<bool>{false, true}));
        QVERIFY(w.isPasswordProtected());
        QVERIFY(quiet.said.isEmpty());
    }

    // An old binary presentation with a password asks for it as often as it takes, opens, and saves as a new-form file that keeps the password.
    void aProtectedBinaryPresentationOpensWithItsPassword()
    {
        QTemporaryDir dir;
        const QString path = putFile(dir, QStringLiteral("old.ppt"), encryptPpt(buildPpt(), QStringLiteral("hunter2")));
        QStringList tries = {QStringLiteral("nope"), QStringLiteral("hunter2")};
        QList<bool> wrongFlags;
        setOpenPasswordStandIn([&](const QString &, bool wrong, QString *password) {
            wrongFlags << wrong;
            if (tries.isEmpty()) return false;
            *password = tries.takeFirst();
            return true;
        });
        const QString saved = dir.filePath(QStringLiteral("new.pptx"));
        {
            DeckWindow w;
            Quiet quiet(w);
            QVERIFY(w.openFile(path));
            QCOMPARE(wrongFlags, (QList<bool>{false, true}));
            QVERIFY(quiet.said.isEmpty());
            QVERIFY(w.isPasswordProtected());
            QCOMPARE(int(w.editor()->doc()->pages.size()), 2);
            QVERIFY(w.saveTo(saved));
            w.editor()->markSaved();
        }
        verifyProtected(saved, QStringLiteral("hunter2"));
    }

    void aProtectedBinaryPresentationWithAnotherCipherSaysSo()
    {
        QTemporaryDir dir;
        const QString path = putFile(dir, QStringLiteral("aes.ppt"), encryptPpt(buildPpt(), QStringLiteral("hunter2"), 128, 0x24, 0x660E));
        setOpenPasswordStandIn([](const QString &, bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return true;
        });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(!w.openFile(path));
        QCOMPARE(quiet.said.size(), 1);
        QVERIFY2(quiet.said.first().contains(QLatin1String("protected in a way")), qPrintable(quiet.said.first()));
        QVERIFY(!w.isPasswordProtected());
    }

    // The first form of the 40-bit kind is said to be one this program doesn't read before any password is asked for.
    void aProtectedBinaryPresentationOfAnUnreadKindAsksNoPassword()
    {
        QTemporaryDir dir;
        const QString path = putFile(dir, QStringLiteral("first.ppt"), encryptPpt(buildPpt(), QStringLiteral("hunter2"), 128, 0x04, 0x6801, 0, 1, 1));
        int asked = 0;
        setOpenPasswordStandIn([&](const QString &, bool, QString *password) {
            ++asked;
            *password = QStringLiteral("hunter2");
            return true;
        });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(!w.openFile(path));
        QCOMPARE(asked, 0);
        QCOMPARE(quiet.said.size(), 1);
        QVERIFY2(quiet.said.first().contains(QLatin1String("protected in a way")), qPrintable(quiet.said.first()));
    }

    // Save (Ctrl+S) on a protected old presentation asks where to save, offering the new form; what is written keeps the password. Nothing is written to the old file.
    void saveOfAProtectedBinaryPresentationWritesTheNewFormWithThePassword()
    {
        QTemporaryDir dir;
        const QByteArray original = encryptPpt(buildPpt(), QStringLiteral("hunter2"));
        const QString path = putFile(dir, QStringLiteral("old.ppt"), original);
        setOpenPasswordStandIn([](const QString &, bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return true;
        });
        const QString target = dir.filePath(QStringLiteral("saved.pptx"));
        int chosen = 0;
        {
            DeckWindow w;
            Quiet quiet(w);
            QVERIFY(w.openFile(path));
            w.setSavePathChooser([&](const QString &suggested, const QString &) {
                ++chosen;
                return suggested.endsWith(QLatin1String(".pptx")) ? target : QString();
            });
            QVERIFY(w.save());
            w.editor()->markSaved();
        }
        QCOMPARE(chosen, 1);
        QCOMPARE(fileBytes(path), original);
        verifyProtected(target, QStringLiteral("hunter2"));
    }

    void cancellingTheQuestionOpensNothingAndSaysNothing()
    {
        QTemporaryDir dir;
        const QString path = putFile(dir, QStringLiteral("p.pptx"), protectedFile(QStringLiteral("hunter2")));
        setOpenPasswordStandIn([](const QString &, bool, QString *) { return false; });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(!w.openFile(path));
        QVERIFY(quiet.said.isEmpty());
        QVERIFY(!w.isPasswordProtected());
    }

    void aDamagedProtectedFileSaysSoPlainly()
    {
        QTemporaryDir dir;
        QByteArray bytes = protectedFile(QStringLiteral("hunter2"));
        QByteArray info, package;
        QVERIFY(office::splitProtectedPackage(bytes, &info, &package));
        const qsizetype at = bytes.indexOf(package.mid(1000, 16));
        QVERIFY(at > 0);
        bytes[at + 3] = char(bytes[at + 3] ^ 1);
        const QString path = putFile(dir, QStringLiteral("d.pptx"), bytes);
        setOpenPasswordStandIn([](const QString &, bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return true;
        });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(!w.openFile(path));
        QCOMPARE(quiet.said.size(), 1);
        QVERIFY2(quiet.said.first().contains(QLatin1String("The file is damaged.")), qPrintable(quiet.said.first()));
    }

    // A password set while a copy is being made: the copy is not kept (it would hold the text in the clear).
    void aPasswordSetWhileACopyIsBeingMadeLeavesNoCopy()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            auto gate = std::make_shared<RecoveryGate>();
            const auto letGo = qScopeGuard([gate] { gate->open(); });
            DeckWindow w;
            Quiet quiet(w);
            w.newSlide();
            w.setRecoveryHook(RecoveryGate::hook(gate));
            w.autoRecover();
            QVERIFY(w.recoveryBusy());
            setNewPasswordStandIn([](bool, QString *password) {
                *password = QStringLiteral("hunter2");
                return NewPasswordChoice::Set;
            });
            w.encryptWithPassword();
            QVERIFY(w.isPasswordProtected());
            gate->open();
            recovery::AsyncWriter::waitForAll();
            QCoreApplication::processEvents();
            QVERIFY(w.recoveryCopy().isEmpty());
            QDirIterator left(root.path(), {QStringLiteral("*.pptx"), QStringLiteral("*.json")}, QDir::Files, QDirIterator::Subdirectories);
            QVERIFY(!left.hasNext());
            w.editor()->markSaved();
        }
        recovery::setRoot(QString());
    }

    void aPasswordProtectsTheFileOnSaveAndOpensItAgain()
    {
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        setNewPasswordStandIn([](bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return NewPasswordChoice::Set;
        });
        a.encryptWithPassword();
        QVERIFY(a.isPasswordProtected());
        QVERIFY(a.editor()->isModified());
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("s.pptx"))));
        const QByteArray bytes = fileBytes(dir.filePath(QStringLiteral("s.pptx")));
        QVERIFY(bytes.startsWith(kCompound));
        verifyProtected(dir.filePath(QStringLiteral("s.pptx")), QStringLiteral("hunter2"));
        if (QTest::currentTestFailed()) return;
        setOpenPasswordStandIn([](const QString &, bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return true;
        });
        DeckWindow b;
        Quiet quietB(b);
        QVERIFY(b.openFile(dir.filePath(QStringLiteral("s.pptx"))));
        QVERIFY(b.isPasswordProtected());
        QCOMPARE(deck::notesText(*b.editor()->doc(), *b.editor()->doc()->pages[0]), QStringLiteral("Say hello first"));
        // a plain save keeps the protection
        QVERIFY(b.save());
        QVERIFY(fileBytes(dir.filePath(QStringLiteral("s.pptx"))).startsWith(QByteArray("\xD0\xCF\x11\xE0", 4)));
        // no copy of the work is kept in the clear for a protected presentation
        b.editor()->change(QStringLiteral("x"), [&] { b.editor()->doc()->props.title = QStringLiteral("Changed"); });
        b.autoRecover();
        QVERIFY(b.recoveryCopy().isEmpty());
        // a copy as an .odp holds the password too: its parts are enciphered, and it opens with the password and not without
        const QString odp = dir.filePath(QStringLiteral("s.odp"));
        QVERIFY(b.saveTo(odp, true));
        const QByteArray odpBytes = fileBytes(odp);
        QVERIFY(odpBytes.startsWith("PK"));
        QVERIFY(odpBytes.mid(30, 8) == "mimetype");
        QVERIFY(office::odfEncrypted(odpBytes));
        QVERIFY(!odpBytes.contains("Say hello first"));
        {
            QStringList tries = {QStringLiteral("wrong"), QStringLiteral("hunter2")};
            QList<bool> wrongFlags;
            setOpenPasswordStandIn([&](const QString &, bool wrong, QString *password) {
                wrongFlags << wrong;
                if (tries.isEmpty()) return false;
                *password = tries.takeFirst();
                return true;
            });
            DeckWindow o;
            Quiet quietO(o);
            QVERIFY(o.openFile(odp));
            QCOMPARE(wrongFlags, (QList<bool>{false, true}));
            QVERIFY(o.isPasswordProtected());
            QCOMPARE(deck::notesText(*o.editor()->doc(), *o.editor()->doc()->pages[0]), QStringLiteral("Say hello first"));
            setOpenPasswordStandIn([](const QString &, bool, QString *) { return false; });
            DeckWindow n;
            Quiet quietN(n);
            QVERIFY(!n.openFile(odp));
        }
        setOpenPasswordStandIn([](const QString &, bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return true;
        });
        // the password taken off
        setNewPasswordStandIn([](bool has, QString *) { return has ? NewPasswordChoice::Removed : NewPasswordChoice::Cancelled; });
        b.encryptWithPassword();
        QVERIFY(!b.isPasswordProtected());
        QVERIFY(b.save());
        QVERIFY(fileBytes(dir.filePath(QStringLiteral("s.pptx"))).startsWith("PK"));
    }

    // Save as Template (to My Templates) and every Save As keep the password on: a template is a file somebody can read.
    void aTemplateOfAProtectedPresentationIsProtectedToo()
    {
        jptest::TestModeGuard testMode;
        QDir(myTemplatesFolder()).removeRecursively();
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        setNewPasswordStandIn([](bool, QString *password) {
            *password = QStringLiteral("hunter2");
            return NewPasswordChoice::Set;
        });
        w.encryptWithPassword();
        setTemplateNameStandIn([](const QString &) { return QStringLiteral("Secret"); });
        const bool saved = w.saveAsTemplate();
        setTemplateNameStandIn({});
        QVERIFY(saved);
        const QStringList found = myTemplateFiles({QStringLiteral("*.potx")});
        QCOMPARE(found.size(), 1);
        const QByteArray bytes = fileBytes(found.first());
        QVERIFY(bytes.startsWith(kCompound));
        verifyProtected(found.first(), QStringLiteral("hunter2"));
        if (QTest::currentTestFailed()) return;
        QVERIFY(removeMyTemplate(found.first()));
        // the other kinds of Save As and Save a Copy
        for (const char *name : {"a.potx", "b.ppsx", "c.pptx"}) {
            QVERIFY(w.saveTo(dir.filePath(QString::fromLatin1(name)), true));
            QVERIFY2(fileBytes(dir.filePath(QString::fromLatin1(name))).startsWith(QByteArray("\xD0\xCF\x11\xE0", 4)), name);
        }
        // an .otp holds the password too (OpenDocument form)
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("d.otp")), true));
        const QByteArray otp = fileBytes(dir.filePath(QStringLiteral("d.otp")));
        QVERIFY(otp.startsWith("PK"));
        QVERIFY(office::odfEncrypted(otp));
        w.editor()->markSaved();
    }

    // The programs' parts run side by side on one machine: the data folder a test works in (My Templates) is this process's own, so no other part can take a file from it.
    void theTestDataFolderBelongsToThisProcess()
    {
        jptest::TestModeGuard testMode;
        QVERIFY2(myTemplatesFolder().contains(QLatin1Char('-') + QString::number(QCoreApplication::applicationPid()) + QLatin1Char('/')), qPrintable(myTemplatesFolder()));
    }

    // Going back to a version keeps the password: the window and the next save are protected as before, and the version itself was kept protected.
    void goingBackToAVersionKeepsThePassword()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        protect(w, QStringLiteral("hunter2"));
        const QString path = dir.filePath(QStringLiteral("v.pptx"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.saveVersion(QStringLiteral("First")));
        QVERIFY(fileBytes(write::VersionStore(path, QStringLiteral(".pptx")).folder() + QLatin1Char('/') + w.versions().first().file).startsWith(kCompound));
        w.editor()->change(QStringLiteral("x"), [&] { w.editor()->doc()->props.title = QStringLiteral("Second title"); });
        QVERIFY(w.restoreVersion(w.versions().first().file));
        QCOMPARE(w.editor()->doc()->props.title, QStringLiteral("Sample"));
        QVERIFY(w.isPasswordProtected());
        QVERIFY(w.save());
        verifyProtected(path, QStringLiteral("hunter2"));
    }


    // ---- a kept macro project is in every copy the window writes (Version History, the recovery copy, Email, and Pack and Go)

    // A presentation with a macro project, as a window holds it (made here: the project goes into the document's own data, as opening a .pptm puts it).
    static std::unique_ptr<Document> sampleWithMacros()
    {
        auto d = sample();
        jp::office::MacroProject project;
        project.parts.push_back(jp::office::MacroPart{QStringLiteral("/ppt/vbaProject.bin"), QStringLiteral("application/vnd.ms-office.vbaProject"), jptest::macroProjectBytes(), -1, false});
        d->appData[QStringLiteral("macros")] = jp::office::macroProjectToJson(project);
        return d;
    }
    static QString macroProblem(const QByteArray &zip) { return jptest::macroProjectProblem(zip, QStringLiteral("/ppt/vbaProject.bin")); }

    void aVersionOfAPresentationWithMacrosKeepsThem()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sampleWithMacros());
        const QString path = dir.filePath(QStringLiteral("v.pptm"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.saveVersion(QStringLiteral("First")));
        const QByteArray kept = fileBytes(write::VersionStore(path, QStringLiteral(".pptx")).folder() + QLatin1Char('/') + w.versions().first().file);
        QVERIFY2(macroProblem(kept).isEmpty(), qPrintable(macroProblem(kept)));
        // going back to it keeps the project in the window too
        w.editor()->change(QStringLiteral("x"), [&] { w.editor()->doc()->props.title = QStringLiteral("Second title"); });
        QVERIFY(w.restoreVersion(w.versions().first().file));
        QVERIFY(!deck::presentationMacros(*w.editor()->doc()).isEmpty());
        QVERIFY2(macroProblem(deck::exportPresentation(*w.editor()->doc(), nullptr, nullptr, deck::PresentationKind::Presentation, false, true)).isEmpty(), "the window keeps the project");
    }

    // Version History's "open a copy" of a version that holds a project opens it under the name of the macro kind (.pptm), not the .pptx the store names its files.
    void aVersionCopyWithMacrosIsOpenedUnderTheMacroEnding()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sampleWithMacros());
        const QString path = dir.filePath(QStringLiteral("v.pptm"));
        QVERIFY(w.saveTo(path));
        const QStringList before = jptest::versionCopiesEndingIn(QStringLiteral(".pptm"));
        QVERIFY(w.saveVersion(QStringLiteral("First")));
        QVERIFY(w.openVersionCopy(w.versions().first().file));
        QStringList now = jptest::versionCopiesEndingIn(QStringLiteral(".pptm"));
        for (const QString &old : before) now.removeAll(old);
        QCOMPARE(now.size(), 1);
        QCOMPARE(fileBytes(now.first()), fileBytes(write::VersionStore(path, QStringLiteral(".pptx")).folder() + QLatin1Char('/') + w.versions().first().file));
        QVERIFY2(macroProblem(fileBytes(now.first())).isEmpty(), "the copy is the kept version, project and all");
        QFile::remove(now.first());
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *other = qobject_cast<DeckWindow *>(top); other && other != &w && other->isVisible()) {
                other->editor()->markSaved();   // (a copy is unsaved work: closing it would ask)
                other->close();
            }
    }

    void theEmailBoxSaysAPresentationKeepsItsMacros()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sampleWithMacros());
        QCOMPARE(w.emailMacrosNote(), QString(QStringLiteral("The presentation keeps its macros. It is attached as \"%1.pptm\".")).arg(w.editor()->displayName()));
        QString shown;
        QVERIFY(jptest::emailBoxMacrosNote([&] { QVERIFY(!w.exportEmailAsk()); }, &shown));
        QCOMPARE(shown, w.emailMacrosNote());
    }

    void theRecoveryCopyOfAPresentationWithMacrosKeepsThem()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            DeckWindow w;
            Quiet quiet(w);
            w.editor()->setDocument(sampleWithMacros());
            w.editor()->markUnsaved();
            w.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty(), 60000);
            const QByteArray copy = fileBytes(w.recoveryCopy());
            QVERIFY2(macroProblem(copy).isEmpty(), qPrintable(macroProblem(copy)));
            w.editor()->markSaved();
        }
        recovery::setRoot(QString());
    }

    void aPresentationWithMacrosIsSentAsTheMacroKind()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sampleWithMacros());
        const QString eml = dir.filePath(QStringLiteral("m.eml"));
        w.setSavePathChooser([&](const QString &, const QString &) { return eml; });
        QVERIFY(w.exportEmail(DeckWindow::EmailWhat::Presentation));
        const QByteArray bytes = fileBytes(eml);
        const QByteArray attached = jptest::attachmentOf(bytes, ".pptm");
        QVERIFY2(!attached.isEmpty(), "the attachment is named .pptm");
        QVERIFY(bytes.contains("macroEnabled.12"));
        QVERIFY2(macroProblem(attached).isEmpty(), qPrintable(macroProblem(attached)));
    }

    void aPresentationWithMacrosIsPackedWithThem()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sampleWithMacros());
        QDir().mkpath(dir.filePath(QStringLiteral("dest")));
        const jp::PackReport report = w.packAndGoTo(dir.filePath(QStringLiteral("dest")), jp::PackMode::Folder);
        QVERIFY2(report.ok, qPrintable(report.error));
        const QByteArray packed = fileBytes(report.path + QLatin1Char('/') + w.editor()->displayName() + QStringLiteral(".pptm"));
        QVERIFY2(!packed.isEmpty(), "the packed file is named .pptm");
        QVERIFY2(macroProblem(packed).isEmpty(), qPrintable(macroProblem(packed)));
    }

    // Version History's Compare button compares a kept version with the open presentation: the changes are listed for Accept and Reject (also for a protected presentation).
    void aKeptVersionCanBeComparedFromVersionHistory()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        const QString path = dir.filePath(QStringLiteral("c.pptx"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.saveVersion(QStringLiteral("First")));
        QString why;
        QVERIFY2(w.compareWithVersion(w.versions().first().file, &why), qPrintable(why));
        QVERIFY(w.comparison());
        const int same = int(w.comparison()->changes.size());   // (what a presentation made again from its file already differs by)
        w.editor()->change(QStringLiteral("x"), [&] { QTextCursor(w.editor()->doc()->storyDoc(w.editor()->doc()->pages[0]->notesStoryId)).insertText(QStringLiteral(" and goodbye")); });
        QVERIFY2(w.compareWithVersion(w.versions().first().file, &why), qPrintable(why));
        QVERIFY(w.comparison()->changes.size() > same);
        QVERIFY(!w.compareWithVersion(QStringLiteral("nothing.pptx"), &why));
        QVERIFY(!why.isEmpty());
        // the Compare button of the box does the same
        const int before = w.comparison()->changes.size();
        w.newSlide();   // (one more difference)
        int ticks = 0;
        bool clicked = false;
        QTimer press;
        press.setInterval(20);
        QObject::connect(&press, &QTimer::timeout, &w, [&] {
            ++ticks;
            for (QWidget *top : QApplication::topLevelWidgets()) {
                if (top->objectName() != QLatin1String("versionDialog") || !top->isVisible()) continue;
                for (QPushButton *b : top->findChildren<QPushButton *>())
                    if (ticks > 500 || b->text() == QLatin1String("Compare")) {
                        clicked = b->text() == QLatin1String("Compare");
                        if (clicked) b->click();
                        else static_cast<QDialog *>(top)->reject();
                        press.stop();
                        return;
                    }
            }
        });
        press.start();
        w.versionHistory();
        press.stop();
        QVERIFY(clicked);
        QVERIFY2(w.comparison()->changes.size() > before, qPrintable(QString::number(w.comparison()->changes.size())));
        // a protected presentation's kept versions are opened with its password
        protect(w, QStringLiteral("hunter2"));
        QVERIFY(w.saveTo(path));
        const QByteArray kept = fileBytes(write::VersionStore(path, QStringLiteral(".pptx")).folder() + QLatin1Char('/') + w.versions().first().file);
        QVERIFY(kept.startsWith(kCompound));   // (the kept version is encrypted at rest, not a plain package)
        QVERIFY(!kept.startsWith("PK"));
        QVERIFY2(w.compareWithVersion(w.versions().first().file, &why), qPrintable(why));
        w.editor()->markSaved();
    }

    // A password put on, changed, or taken off is put on every kept version when the file is saved with it, so none is left in the clear and Go Back still works.
    void versionsFollowThePassword()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        const QString path = dir.filePath(QStringLiteral("f.pptx"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.saveVersion(QStringLiteral("Plain")));
        const write::VersionStore store(path, QStringLiteral(".pptx"));
        auto versionFile = [&] { return store.folder() + QLatin1Char('/') + w.versions().first().file; };
        QVERIFY(fileBytes(versionFile()).startsWith("PK"));
        protect(w, QStringLiteral("one"));
        QVERIFY(fileBytes(versionFile()).startsWith("PK"));   // (the file is not saved with it yet)
        QVERIFY(w.saveTo(path));
        QVERIFY(fileBytes(versionFile()).startsWith(kCompound));
        protect(w, QStringLiteral("two"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.restoreVersion(w.versions().first().file));   // (opened with the new password)
        QCOMPARE(w.editor()->doc()->props.title, QStringLiteral("Sample"));
        QVERIFY(w.isPasswordProtected());
        setNewPasswordStandIn([](bool has, QString *) { return has ? NewPasswordChoice::Removed : NewPasswordChoice::Cancelled; });
        w.encryptWithPassword();
        QVERIFY(w.saveTo(path));
        for (const write::DocVersion &v : w.versions()) QVERIFY2(fileBytes(store.folder() + QLatin1Char('/') + v.file).startsWith("PK"), qPrintable(v.name));
        w.editor()->markSaved();
    }

    // A password taken off or changed and then not saved leaves the versions as the file on disk has them: protected, and opening with the file's password.
    void aPasswordChangeThatIsNotSavedLeavesTheVersionsAlone()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        const QString path = dir.filePath(QStringLiteral("g.pptx"));
        protect(w, QStringLiteral("one"));
        QVERIFY(w.saveTo(path));
        QVERIFY(w.saveVersion(QStringLiteral("V")));
        const write::VersionStore store(path, QStringLiteral(".pptx"));
        auto versionFile = [&] { return store.folder() + QLatin1Char('/') + w.versions().first().file; };
        auto opensWith = [&](const QString &password) {
            QByteArray package;
            return write::versionPackage(fileBytes(versionFile()), password, &package);
        };
        QVERIFY(fileBytes(versionFile()).startsWith(kCompound));
        // taken off, not saved: a version kept now, and the old one, are still protected with "one"
        setNewPasswordStandIn([](bool has, QString *) { return has ? NewPasswordChoice::Removed : NewPasswordChoice::Cancelled; });
        w.encryptWithPassword();
        QVERIFY(w.saveVersion(QStringLiteral("W")));
        for (const write::DocVersion &v : w.versions()) QVERIFY2(fileBytes(store.folder() + QLatin1Char('/') + v.file).startsWith(kCompound), qPrintable(v.name));
        // changed, not saved: they open with the file's password, not the new one
        protect(w, QStringLiteral("two"));
        QVERIFY(opensWith(QStringLiteral("one")));
        QVERIFY(!opensWith(QStringLiteral("two")));
        // saved: now they follow
        QVERIFY(w.saveTo(path));
        QVERIFY(opensWith(QStringLiteral("two")));
        QVERIFY(!opensWith(QStringLiteral("one")));
        w.editor()->markSaved();
    }

    // A file protected with the password every program knows opens without a question.
    void aFileWithTheCommonPasswordOpensWithoutAsking()
    {
        QTemporaryDir dir;
        auto d = sample();
        office::EncryptOptions o = quickKey();
        const QString path = putFile(dir, QStringLiteral("c.pptx"), office::encryptPackage(deck::exportPresentation(*d), office::defaultPassword(), o));
        QVERIFY(fileBytes(path).startsWith(kCompound));
        bool asked = false;
        setOpenPasswordStandIn([&](const QString &, bool, QString *) {
            asked = true;
            return false;
        });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(w.openFile(path));
        QVERIFY(!asked);
        QCOMPARE(int(w.editor()->doc()->pages.size()), 2);
        QVERIFY(quiet.said.isEmpty());
    }

    // A copy of a protected file or version is protected too: it keeps the password.
    void aCopyOfAProtectedPresentationKeepsThePassword()
    {
        QTemporaryDir dir;
        const QString path = putFile(dir, QStringLiteral("p.pptx"), protectedFile(QStringLiteral("hunter2")));
        setOpenPasswordStandIn([](const QString &, bool, QString *given) {
            *given = QStringLiteral("hunter2");
            return true;
        });
        DeckWindow w;
        Quiet quiet(w);
        QVERIFY(w.openFile(path, OpenHow::Copy));
        QVERIFY(w.isPasswordProtected());
        QVERIFY(w.editor()->filePath().isEmpty());
        const QString other = dir.filePath(QStringLiteral("copy.pptx"));
        QVERIFY(w.saveTo(other));
        verifyProtected(other, QStringLiteral("hunter2"));
    }

    // "Always create backup copy": the backup of a protected presentation is protected, and so is one made when the password has just been put on.
    void theBackupCopyIsProtectedToo()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        const QString path = dir.filePath(QStringLiteral("b.pptx"));
        QVERIFY(w.saveTo(path));   // (a plain file)
        protect(w, QStringLiteral("hunter2"));
        jptest::SettingGuard keep(QStringLiteral("save/backup"), true, false);
        QVERIFY(w.saveTo(path));
        const QString backup = dir.filePath(QStringLiteral("Backup of b.pptx"));
        QVERIFY(QFileInfo::exists(backup));
        verifyProtected(backup, QStringLiteral("hunter2"));
    }

    // Mark as Final on a presentation that is then saved where the mark can't be kept leaves the window open for editing.
    void markAsFinalDoesNotHoldAWindowWhoseFileCantKeepTheMark()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("m.odp")); });
        w.setMarkedFinal(true);
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("m.odp"))));
        QVERIFY(!w.markedAsFinal());
        QVERIFY(!w.isReadOnly());
    }

    void propertiesSurviveASaveAndReopen()
    {
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        office::PackageProps p = a.properties();
        p.title = QStringLiteral("Annual plan");
        p.creator = QStringLiteral("Ann");
        p.subject = QStringLiteral("Budget");
        p.keywords = QStringLiteral("money, plan");
        p.category = QStringLiteral("Finance");
        p.comments = QStringLiteral("A note to the reader");
        p.company = QStringLiteral("Acme");
        p.manager = QStringLiteral("Bo");
        office::CustomProperty c;
        c.name = QStringLiteral("Project");
        c.type = QStringLiteral("lpwstr");
        c.value = QStringLiteral("Zed");
        p.custom.push_back(c);
        a.applyProperties(p);
        QVERIFY(a.editor()->isModified());
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("p.pptx"))));
        DeckWindow b;
        Quiet quietB(b);
        QVERIFY(b.openFile(dir.filePath(QStringLiteral("p.pptx"))));
        const office::PackageProps q = b.properties();
        QCOMPARE(q.title, p.title);
        QCOMPARE(q.creator, p.creator);
        QCOMPARE(q.subject, p.subject);
        QCOMPARE(q.keywords, p.keywords);
        QCOMPARE(q.category, p.category);
        QCOMPARE(q.comments, p.comments);
        QCOMPARE(q.company, p.company);
        QCOMPARE(q.manager, p.manager);
        QCOMPARE(q.custom.size(), 1);
        QCOMPARE(q.custom.first().name, QStringLiteral("Project"));
        QCOMPARE(q.custom.first().value, QStringLiteral("Zed"));
        QVERIFY(q.created.isValid());
        QVERIFY(q.modified.isValid());
        // a property the file had that this program does not model is kept through another save
        QVERIFY(b.save());
        DeckWindow c2;
        Quiet quietC(c2);
        QVERIFY(c2.openFile(dir.filePath(QStringLiteral("p.pptx"))));
        QCOMPARE(c2.properties().custom.size(), 1);
        QCOMPARE(c2.properties().manager, QStringLiteral("Bo"));
    }

    // The option takes every name out of the file, and nothing the file says: comment authors and initials as well as the properties; the slides, notes, and comment texts are as they were.
    void thePrivacyOptionTakesTheNamesOutOfTheFileAndKeepsTheContent()
    {
        Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), true);
        const auto reset = qScopeGuard([] { Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), false); });
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        auto d = sample();
        comments::addComment(*d->pages[1], comments::CommentAuthor{QStringLiteral("Cy Mox"), QStringLiteral("CM")}, QStringLiteral("Check this"), QPointF(10, 10));
        a.editor()->setDocument(std::move(d));
        office::PackageProps p = a.properties();
        p.creator = QStringLiteral("Ann Lee");
        p.lastModifiedBy = QStringLiteral("Ann Lee");
        p.company = QStringLiteral("Acme");
        p.manager = QStringLiteral("Bo Ray");
        a.applyProperties(p);
        const int slides = int(a.editor()->doc()->pages.size());
        for (const char *name : {"p.pptx", "p.odp"}) {
            QVERIFY(a.saveTo(dir.filePath(QString::fromLatin1(name)), true));
            // Not one name in any part of the file.
            QMap<QString, QByteArray> parts;
            QVERIFY(readZip(fileBytes(dir.filePath(QString::fromLatin1(name))), parts));
            for (auto it = parts.cbegin(); it != parts.cend(); ++it)
                for (const char *who : {"Ann Lee", "Acme", "Bo Ray", "Cy Mox"})
                    QVERIFY2(!it.value().contains(who), qPrintable(QString::fromLatin1(name) + QLatin1Char(' ') + it.key() + QStringLiteral(": ") + QString::fromLatin1(who)));
        }
        DeckWindow b;
        Quiet quietB(b);
        QVERIFY(b.openFile(dir.filePath(QStringLiteral("p.pptx"))));
        const office::PackageProps q = b.properties();
        QVERIFY(q.creator.isEmpty() && q.lastModifiedBy.isEmpty() && q.company.isEmpty() && q.manager.isEmpty());
        QCOMPARE(q.title, QStringLiteral("Sample"));
        QCOMPARE(int(b.editor()->doc()->pages.size()), slides);
        const QVector<comments::Comment> comments = comments::commentsOf(*b.editor()->doc()->pages[1]);
        QCOMPARE(comments.size(), 1);
        QCOMPARE(comments[0].text, QStringLiteral("Check this"));
        QVERIFY(comments[0].author != QStringLiteral("Cy Mox"));
        QVERIFY(comments[0].initials != QStringLiteral("CM"));
        QCOMPARE(deck::notesText(*b.editor()->doc(), *b.editor()->doc()->pages[0]), QStringLiteral("Say hello first"));
    }

    // The open presentation is not what is scrubbed: a copy, a save, and a save that is cancelled leave its names, its history, and its mark as saved as they were.
    void thePrivacyOptionLeavesTheOpenPresentationAsItWas()
    {
        Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), true);
        const auto reset = qScopeGuard([] { Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), false); });
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        auto d = sample();
        comments::addComment(*d->pages[1], comments::CommentAuthor{QStringLiteral("Cy Mox"), QStringLiteral("CM")}, QStringLiteral("Check this"), QPointF(10, 10));
        a.editor()->setDocument(std::move(d));
        office::PackageProps p = a.properties();
        p.creator = QStringLiteral("Ann Lee");
        p.company = QStringLiteral("Acme");
        a.applyProperties(p);
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("first.pptx"))));
        QVERIFY(!a.editor()->isModified());
        const int steps = a.editor()->undoStack()->count();
        auto unchanged = [&] {
            QCOMPARE(a.properties().creator, QStringLiteral("Ann Lee"));
            QCOMPARE(a.properties().company, QStringLiteral("Acme"));
            QCOMPARE(comments::commentsOf(*a.editor()->doc()->pages[1]).value(0).author, QStringLiteral("Cy Mox"));
            QCOMPARE(a.editor()->undoStack()->count(), steps);
            QVERIFY(!a.editor()->isModified());
        };
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("copy.pptx")), true));
        unchanged();
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("second.pptx"))));
        unchanged();
        {
            jptest::DismissBoxes boxes;
            QVERIFY(!a.saveTo(dir.filePath(QStringLiteral("missing/third.pptx"))));   // (a save that fails)
        }
        unchanged();
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(fileBytes(dir.filePath(QStringLiteral("copy.pptx"))), parts));
        QVERIFY(!parts.value(QStringLiteral("docProps/core.xml")).contains("Ann Lee"));
    }

    void whenTheNamesCantBeTakenOutThePersonIsToldAndTheFileIsStillWritten()
    {
        Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), true);
        const auto reset = qScopeGuard([] {
            Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), false);
            office::setPackageScrubHookForTest({});
        });
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        office::PackageProps p = a.properties();
        p.creator = QStringLiteral("Ann Lee");
        a.applyProperties(p);
        office::setPackageScrubHookForTest(jptest::damagePart("docProps/core.xml"));
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("told.pptx"))));
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("told.pptx"))));
        QVERIFY2(quiet.said.join(QLatin1Char('|')).contains(QLatin1String("personal information could not be taken out")), qPrintable(quiet.said.join(QLatin1Char('|'))));
        QVERIFY(quiet.said.join(QLatin1Char('|')).contains(QLatin1String("docProps/core.xml")));
    }

    void withThePrivacyOptionOffASaveIsUnchanged()
    {
        Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), false);
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        office::PackageProps p = a.properties();
        p.creator = QStringLiteral("Ann Lee");
        p.company = QStringLiteral("Acme");
        a.applyProperties(p);
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("off.pptx"))));
        auto stable = [](const QByteArray &zip) {
            QMap<QString, QByteArray> parts, out;
            readZip(zip, parts);
            for (auto it = parts.cbegin(); it != parts.cend(); ++it)
                out.insert(it.key(), QString::fromUtf8(it.value()).replace(QRegularExpression(QStringLiteral("\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d:\\d\\d")), QStringLiteral("T")).toUtf8());
            return out;
        };
        QCOMPARE(stable(fileBytes(dir.filePath(QStringLiteral("off.pptx")))), stable(deck::exportPresentation(*a.editor()->doc())));
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(fileBytes(dir.filePath(QStringLiteral("off.pptx"))), parts));
        QVERIFY(parts.value(QStringLiteral("docProps/core.xml")).contains("Ann Lee"));
    }

    void aPresentationSentByEmailHasNoNamesWhenTheOptionIsOn()
    {
        Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), true);
        const auto reset = qScopeGuard([] { Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), false); });
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        office::PackageProps p = a.properties();
        p.creator = QStringLiteral("Ann Lee");
        a.applyProperties(p);
        const QString eml = dir.filePath(QStringLiteral("m.eml"));
        a.setSavePathChooser([&](const QString &, const QString &) { return eml; });
        QVERIFY(a.exportEmail(DeckWindow::EmailWhat::Presentation));
        QMap<QString, QByteArray> parts;
        QVERIFY2(readZip(jptest::attachmentOf(fileBytes(eml), ".pptx"), parts), "the attachment is a package");
        QVERIFY(!parts.value(QStringLiteral("docProps/core.xml")).contains("Ann Lee"));
    }

    void theInfoPageHasTheBoxForThePrivacyOption()
    {
        DeckWindow w;
        const QVariant priorSetting = Settings::get().value(QStringLiteral("privacy/removeOnSave"), false);
        const auto restore = qScopeGuard([priorSetting] { Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), priorSetting); });
        Settings::get().setValue(QStringLiteral("privacy/removeOnSave"), false);
        std::unique_ptr<QWidget> page(w.buildInfoPage(nullptr));
        auto *box = page->findChild<QCheckBox *>(QStringLiteral("infoRemovePersonal"));
        QVERIFY(box);
        QCOMPARE(box->text(), QStringLiteral("Remove personal information from this file when saving"));
        QVERIFY(!box->isChecked());
        box->setChecked(true);
        QVERIFY(Settings::get().value(QStringLiteral("privacy/removeOnSave")).toBool());
    }

    void markedAsFinalOpensForReadingOnly()
    {
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("f.pptx"))));
        a.setMarkedFinal(true);
        QVERIFY(a.isReadOnly());
        QVERIFY(a.markedAsFinal());
        QVERIFY(!a.editor()->isModified());
        DeckWindow b;
        Quiet quietB(b);
        QVERIFY(b.openFile(dir.filePath(QStringLiteral("f.pptx"))));
        QVERIFY(b.isReadOnly());
        QVERIFY(b.statusBar()->currentMessage().contains(QLatin1String("Marked as final")));
        b.setMarkedFinal(false);
        QVERIFY(!b.isReadOnly());
        QVERIFY(!b.markedAsFinal());
        // opened as a copy, it is a presentation to edit
        DeckWindow c;
        Quiet quietC(c);
        QVERIFY(c.openFile(dir.filePath(QStringLiteral("f.pptx")), OpenHow::Copy));
        QVERIFY(!c.isReadOnly());
    }

    void alwaysOpenReadOnlyIsKeptInTheFileAndOpensItForReadingOnly()
    {
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        QVERIFY(!a.alwaysOpensReadOnly());
        a.setAlwaysOpenReadOnly(true);
        QVERIFY(a.alwaysOpensReadOnly());
        QVERIFY(!a.isReadOnly());   // (it applies the next time the file is opened)
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("r.pptx"))));
        // opened, it is for reading only, with a note; the Info page's card turns it off and lets the window edit
        DeckWindow b;
        Quiet quietB(b);
        QVERIFY(b.openFile(dir.filePath(QStringLiteral("r.pptx"))));
        QVERIFY(b.isReadOnly());
        QVERIFY(b.alwaysOpensReadOnly());
        QVERIFY(b.statusBar()->currentMessage().contains(QLatin1String("reading only")));
        b.showFileScreen(QStringLiteral("info"));
        auto *card = b.findChild<FileScreen *>()->findChild<QAbstractButton *>(QStringLiteral("infoAlwaysReadOnly"));
        QVERIFY(card);
        QVERIFY(card->isEnabled());
        card->click();
        QVERIFY(!b.alwaysOpensReadOnly());
        QVERIFY(!b.isReadOnly());
        QVERIFY(b.save());
        DeckWindow c;
        Quiet quietC(c);
        QVERIFY(c.openFile(dir.filePath(QStringLiteral("r.pptx"))));
        QVERIFY(!c.isReadOnly());
        // opened as a copy it is a presentation to edit, and an .odp can't hold the choice (the card says so)
        a.setAlwaysOpenReadOnly(true);
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("r2.pptx"))));
        DeckWindow d;
        Quiet quietD(d);
        QVERIFY(d.openFile(dir.filePath(QStringLiteral("r2.pptx")), OpenHow::Copy));
        QVERIFY(!d.isReadOnly());
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("r3.odp")), true));
        DeckWindow e;
        Quiet quietE(e);
        QVERIFY(e.openFile(dir.filePath(QStringLiteral("r3.odp"))));
        QVERIFY(!e.alwaysReadOnlyBlocked().isEmpty());
    }

    void turningAlwaysOpenReadOnlyOffKeepsAWindowThatIsReadOnlyForAnotherReason()
    {
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        a.setAlwaysOpenReadOnly(true);
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("k.pptx"))));
        // opened with Open Read-Only: turning the choice off leaves it read-only
        DeckWindow b;
        Quiet quietB(b);
        QVERIFY(b.openFile(dir.filePath(QStringLiteral("k.pptx")), OpenHow::ReadOnly));
        QVERIFY(b.isReadOnly());
        b.setAlwaysOpenReadOnly(false);
        QVERIFY(!b.alwaysOpensReadOnly());
        QVERIFY(b.isReadOnly());
        // marked final as well: the same
        DeckWindow c;
        Quiet quietC(c);
        c.editor()->setDocument(sample());
        c.setAlwaysOpenReadOnly(true);
        QVERIFY(c.saveTo(dir.filePath(QStringLiteral("k2.pptx"))));
        c.setMarkedFinal(true);
        QVERIFY(c.isReadOnly());
        c.setAlwaysOpenReadOnly(false);
        QVERIFY(c.isReadOnly());
        QVERIFY(c.markedAsFinal());
    }

    void alwaysOpenReadOnlyIsListedAndClearedWhenSavedAsAnOdp()
    {
        QTemporaryDir dir;
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        a.setAlwaysOpenReadOnly(true);
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("l.pptx"))));
        QVERIFY(a.odpLosses(QStringLiteral("x.odp")).join(QLatin1Char('|')).contains(QLatin1String("always open")));
        QVERIFY(a.saveTo(dir.filePath(QStringLiteral("l.odp"))));
        QVERIFY(!a.alwaysOpensReadOnly());
        QVERIFY(!a.odpLosses(QStringLiteral("x.odp")).join(QLatin1Char('|')).contains(QLatin1String("always open")));
    }

    // Check Compatibility is the shared box: .odp and .otp both name the choices a file holds, only when they are on.
    void checkCompatibilityNamesTheReadOnlyChoiceForEachKind()
    {
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        for (int kind = 0; kind < 2; ++kind) {
            a.checkCompatibility(kind);
            QVERIFY(!quiet.said.isEmpty() && !quiet.said.last().contains(QLatin1String("always open")));
        }
        a.setAlwaysOpenReadOnly(true);
        QStringList kinds;
        for (int kind = 0; kind < 2; ++kind) {
            a.checkCompatibility(kind);
            QVERIFY2(quiet.said.last().contains(QLatin1String("always open the presentation for reading only")), qPrintable(quiet.said.last()));
            kinds << quiet.said.last().section(QLatin1Char('\n'), 0, 0);
        }
        QCOMPARE(a.compatHost().formats.size(), 3);
        QVERIFY2(kinds[0].contains(QLatin1String(".odp")) && kinds[1].contains(QLatin1String(".otp")), qPrintable(kinds.join(QLatin1Char('|'))));
    }

    // Pictures in a notes page are kept but not shown: the open message says so, once, and Check Compatibility lists them for every kind;
    // a file with none says nothing of it.
    void picturesInNotesAreToldOnOpenAndNamedByCheckCompatibility()
    {
        const QString said = QStringLiteral("Some notes pages hold pictures or other shapes. They are not shown, but they are kept when you save as .pptx.");
        const QString listed = QStringLiteral("the pictures and other shapes on some notes pages");
        auto checked = [](std::unique_ptr<Document> doc, int kind) {
            DeckWindow a;
            Quiet quiet(a);
            a.editor()->setDocument(std::move(doc));
            QStringList out;
            a.compatHost().formats[kind].lost([&](const jp::CompatAnswer &answer) { out = answer.found; });
            return out.join(QLatin1Char('|'));
        };
        // A presentation file whose notes page holds a picture.
        Parts parts = samplePptx();
        QString notes = QString::fromUtf8(parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml);
        QVERIFY(notes.contains(QStringLiteral("</p:spTree>")));
        notes.replace(QStringLiteral("</p:spTree>"), pictureShape(9, 914400, 914400).replace(QStringLiteral("rId2"), QStringLiteral("rId3")) + QStringLiteral("</p:spTree>"));
        parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml = notes.toUtf8();
        parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "/ppt/media/image1.png"};
        QString err;
        auto with = deck::importPresentation(pack(parts), &err);
        QVERIFY2(with, qPrintable(err));
        QVERIFY2(err.count(said) == 1, qPrintable(err));
        QVERIFY(with->pages[0]->props.contains(deck::notesKeptKey()));
        QVERIFY2(deck::notesText(*with, *with->pages[0]).contains(QStringLiteral("Say hello first")), "the words of the notes are still read");
        // One without.
        QString plainErr;
        auto without = deck::importPresentation(pack(samplePptx()), &plainErr);
        QVERIFY2(without, qPrintable(plainErr));
        QVERIFY2(!plainErr.contains(said), qPrintable(plainErr));
        QVERIFY(!without->pages[0]->props.contains(deck::notesKeptKey()));
        // Check Compatibility: each kind lists them, and none lists them for the file without.
        for (int kind = 0; kind < 3; ++kind) {
            auto again = deck::importPresentation(pack(parts), &err);
            QVERIFY(again);
            QVERIFY2(checked(std::move(again), kind).contains(listed), qPrintable(QString::number(kind)));
            auto clean = deck::importPresentation(pack(samplePptx()), &err);
            QVERIFY(clean);
            QVERIFY2(!checked(std::move(clean), kind).contains(listed), qPrintable(QString::number(kind)));
        }
        // An .odp whose notes page holds a picture.
        QByteArray odp = deck::exportOdp(*without, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        QStringList plainTold;
        QVERIFY(deck::importOdp(odp, &err, &plainTold));
        QVERIFY2(!plainTold.join(QLatin1Char('\n')).contains(QStringLiteral("Some notes pages hold pictures or other shapes, which are not read")), qPrintable(plainTold.join(QLatin1Char('\n'))));
        office::Package pkg;
        QVERIFY(pkg.readOpenDocument(odp));
        QString content = QString::fromUtf8(pkg.part(QStringLiteral("/content.xml")));
        QVERIFY(content.contains(QStringLiteral("</presentation:notes>")));
        content.replace(QStringLiteral("</presentation:notes>"),
                        QStringLiteral("<draw:frame draw:name=\"p\" svg:width=\"1cm\" svg:height=\"1cm\"><draw:image xlink:href=\"Pictures/none.png\"/></draw:frame></presentation:notes>"));
        jp::ZipWriter zip;
        zip.add(QStringLiteral("mimetype"), pkg.part(QStringLiteral("/mimetype")), false);
        for (const QString &name : pkg.partNames())
            if (name != QLatin1String("/mimetype")) zip.add(name.mid(1), name == QLatin1String("/content.xml") ? content.toUtf8() : pkg.part(name), true);
        QStringList told;
        auto odpWith = deck::importOdp(zip.finish(), &err, &told);
        QVERIFY2(odpWith, qPrintable(err));
        QVERIFY2(told.join(QLatin1Char('\n')).count(QStringLiteral("Some notes pages hold pictures or other shapes, which are not read")) == 1, qPrintable(told.join(QLatin1Char('\n'))));
        QVERIFY(odpWith->appData.value(deck::notesPicturesKey()).toBool());
    }

    // A picture in a group in the notes page counts too, in a .pptx and in an .odp.
    void picturesInAGroupInTheNotesAreToldToo()
    {
        const QString said = QStringLiteral("Some notes pages hold pictures or other shapes. They are not shown, but they are kept when you save as .pptx.");
        Parts parts = samplePptx();
        QString notes = QString::fromUtf8(parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml);
        QVERIFY(notes.contains(QStringLiteral("</p:spTree>")));
        notes.replace(QStringLiteral("</p:spTree>"),
                      QStringLiteral("<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"30\" name=\"Group 30\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>") + pictureShape(9, 914400, 914400).replace(QStringLiteral("rId2"), QStringLiteral("rId3"))
                          + QStringLiteral("</p:grpSp></p:spTree>"));
        parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml = notes.toUtf8();
        parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "/ppt/media/image1.png"};
        QString err;
        auto with = deck::importPresentation(pack(parts), &err);
        QVERIFY2(with, qPrintable(err));
        QVERIFY2(err.count(said) == 1, qPrintable(err));
        QVERIFY(with->pages[0]->props.contains(deck::notesKeptKey()));
        // The same in an .odp: the picture is in a group of the notes page.
        auto plain = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY(plain);
        QByteArray odp = deck::exportOdp(*plain, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.readOpenDocument(odp));
        QString content = QString::fromUtf8(pkg.part(QStringLiteral("/content.xml")));
        QVERIFY(content.contains(QStringLiteral("</presentation:notes>")));
        content.replace(QStringLiteral("</presentation:notes>"),
                        QStringLiteral("<draw:g><draw:frame draw:name=\"p\" svg:width=\"1cm\" svg:height=\"1cm\"><draw:image xlink:href=\"Pictures/none.png\"/></draw:frame></draw:g></presentation:notes>"));
        jp::ZipWriter zip;
        zip.add(QStringLiteral("mimetype"), pkg.part(QStringLiteral("/mimetype")), false);
        for (const QString &name : pkg.partNames())
            if (name != QLatin1String("/mimetype")) zip.add(name.mid(1), name == QLatin1String("/content.xml") ? content.toUtf8() : pkg.part(name), true);
        QStringList told;
        auto odpWith = deck::importOdp(zip.finish(), &err, &told);
        QVERIFY2(odpWith, qPrintable(err));
        QVERIFY2(told.join(QLatin1Char('\n')).count(QStringLiteral("Some notes pages hold pictures or other shapes, which are not read")) == 1, qPrintable(told.join(QLatin1Char('\n'))));
        QVERIFY(odpWith->appData.value(deck::notesPicturesKey()).toBool());
    }

    // A shape or a table on the notes page of an .odp file (not only a picture) is named on open as not read, and the places of the page itself are not.
    void shapesInAnOdpNotesPageAreToldOnOpen()
    {
        const QString said = QStringLiteral("Some notes pages hold pictures or other shapes, which are not read");
        QString err;
        auto plain = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY(plain);
        const QByteArray odp = deck::exportOdp(*plain, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.readOpenDocument(odp));
        for (const char *shape : {"<draw:rect draw:name=\"r\" svg:width=\"1cm\" svg:height=\"1cm\"/>", "<draw:frame draw:name=\"t\" svg:width=\"1cm\" svg:height=\"1cm\"><table:table table:name=\"x\"/></draw:frame>", ""}) {
            QString content = QString::fromUtf8(pkg.part(QStringLiteral("/content.xml")));
            content.replace(QStringLiteral("</presentation:notes>"), QString::fromLatin1(shape) + QStringLiteral("</presentation:notes>"));
            jp::ZipWriter zip;
            zip.add(QStringLiteral("mimetype"), pkg.part(QStringLiteral("/mimetype")), false);
            for (const QString &name : pkg.partNames())
                if (name != QLatin1String("/mimetype")) zip.add(name.mid(1), name == QLatin1String("/content.xml") ? content.toUtf8() : pkg.part(name), true);
            QStringList told;
            auto back = deck::importOdp(zip.finish(), &err, &told);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(told.join(QLatin1Char('\n')).count(said), shape[0] ? 1 : 0);
        }
    }

    // Delete Speaker Notes also takes off the pictures and shapes that notes pages carry, and counts a page that has only those.
    void deletingSpeakerNotesAlsoDeletesCarriedNotesShapes()
    {
        Parts parts = samplePptx();
        QString notes = QString::fromUtf8(parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml);
        notes.replace(QStringLiteral("</p:spTree>"), pictureShape(9, 914400, 914400).replace(QStringLiteral("rId2"), QStringLiteral("rId3")) + QStringLiteral("</p:spTree>"));
        parts.data[QStringLiteral("/ppt/notesSlides/notesSlide1.xml")].xml = notes.toUtf8();
        parts.rels << Rel{"/ppt/notesSlides/notesSlide1.xml", "image", "/ppt/media/image1.png"};
        QString err;
        auto d = deck::importPresentation(pack(parts), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(d->pages[0]->props.contains(deck::notesKeptKey()));
        d->storyDoc(d->pages[0]->notesStoryId)->clear();   // (a page with shapes and no words)
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(std::move(d));
        const QVector<InspectItem> items = w.inspectItems();
        QVERIFY(find(items, "Speaker notes"));
        QVERIFY2(find(items, "Speaker notes")->detail.contains(QStringLiteral("pictures and shapes on the notes pages")), qPrintable(find(items, "Speaker notes")->detail));
        QCOMPARE(find(items, "Speaker notes")->count(), 1);
        QCOMPARE(find(items, "Speaker notes")->remove(), 1);
        QVERIFY(!w.editor()->doc()->pages[0]->props.contains(deck::notesKeptKey()));
        QCOMPARE(find(items, "Speaker notes")->count(), 0);
    }

    // The real box, every kind picked in it.
    void everyKindCanBePickedInTheRealBox()
    {
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        const jp::CompatHost host = a.compatHost();
        jp::CompatibilityDialog box(host, 0, nullptr);
        QCOMPARE(box.formatCount(), 3);
        for (int kind = 0; kind < box.formatCount(); ++kind) {
            box.choose(kind);
            QVERIFY(!box.working());
            QVERIFY2(box.reportText().contains(host.formats[kind].format) && !box.reportText().startsWith(QLatin1String("Couldn't check")), qPrintable(box.reportText()));
        }
    }

    // The list the .odp writer builds is bounded where it is built: a hundred and fifty slides with a frame that can't be read are one line each up to the bound, then one line that counts the rest.
    void theOdpListIsBoundedWhereItIsBuiltAndTheBoxSaysHowManyMore()
    {
        auto d = sample();
        for (int i = 0; i < 150; ++i) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        for (auto &page : d->pages) {
            QJsonArray unread;
            unread.append(QJsonObject{{"xml", QStringLiteral("<p:graphicFrame xmlns:p=\"%1\"><p:nvGraphicFramePr><p:cNvPr id=\"8\" name=\"Diagram\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr></p:graphicFrame>").arg(QStringLiteral("http://schemas.openxmlformats.org/presentationml/2006/main"))}});
            page->props[QStringLiteral("unread")] = unread;
        }
        const int slides = int(d->pages.size());
        QStringList skipped;
        QString err;
        QVERIFY(!deck::exportOdp(*d, false, &err, &skipped).isEmpty());
        QCOMPARE(skipped.size(), jp::kMaxLossNotes + 1);
        QCOMPARE(skipped.last(), QStringLiteral("And %1 more.").arg(slides - jp::kMaxLossNotes));
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(std::move(d));
        jp::CompatibilityDialog box(a.compatHost(), 0, nullptr);
        QVERIFY2(box.reportText().contains(QStringLiteral("And %1 more.").arg(slides - jp::kMaxLossNotes)), qPrintable(box.reportText().right(200)));
    }

    // What the .odp and .otp lists say and what a save keeps (the table is written to JO_TRUTH_DIR/deck-truth.txt when that is set): a presentation with each thing the lists name and others
    // they don't, saved through the window's own save, opened again, and made into a .pptx to look in. A thing that is gone and not listed is a failure.
    void whatEachKindListsIsWhatItsSaveLoses()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = sample();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        QImage img(40, 40, QImage::Format_RGB32);
        img.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        auto pic = std::make_shared<PictureItem>();
        pic->imageId = d->addImage(png, "png");
        pic->rect = QRectF(100, 100, 120, 120);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        d->pages[1]->items.push_back(pic);
        auto table = std::make_shared<TableItem>();
        table->rows = table->cols = 2;
        table->colW = {100, 100};
        table->rowH = {30, 30};
        table->cells.resize(4);
        table->rect = QRectF(40, 300, 200, 60);
        d->pages[1]->items.push_back(table);
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(300, 300, 80, 30);
        shape->sourceId = 11;
        d->pages[1]->items.push_back(shape);
        comments::addComment(*d->pages[1], comments::CommentAuthor{QStringLiteral("Cy"), QStringLiteral("C")}, QStringLiteral("Comment words"), QPointF(10, 10));
        d->pages[2]->hidden = true;
        deck::Transition tr;
        tr.type = QStringLiteral("fade");
        deck::setTransition(*d->pages[1], tr);
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 11));
        deck::setAnimations(*d, *d->pages[1], seq);
        deck::FooterOptions fo;
        fo.footer = true;
        fo.footerText = QStringLiteral("Footer words");
        deck::applyFooters(*d, fo);
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(std::move(d));
        setLossyStandIn([](const LossyAsk &, bool *) { return LossyChoice::SaveAnyway; });
        auto reset = qScopeGuard([] { setLossyStandIn(nullptr); });
        using Parts = QMap<QString, QByteArray>;
        struct Thing {
            QString name;
            std::function<bool(const Parts &)> in;
            QRegularExpression listedBy;
        };
        auto any = [](const Parts &p, const QString &prefix, const QByteArray &needle) {
            for (auto it = p.cbegin(); it != p.cend(); ++it)
                if (it.key().startsWith(prefix) && (needle.isEmpty() || it.value().contains(needle))) return true;
            return false;
        };
        auto re = [](const char *t) { return QRegularExpression(QString::fromLatin1(t), QRegularExpression::CaseInsensitiveOption); };
        const QVector<Thing> things = {
            {QStringLiteral("speaker notes"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/notesSlides/"), "Say hello first"); }, re("notes")},
            {QStringLiteral("comment"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/comments/"), QByteArray()) || any(p, QStringLiteral("/ppt/comments"), "Comment words"); }, re("comment")},
            {QStringLiteral("picture"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/media/"), QByteArray()); }, re("picture")},
            {QStringLiteral("table"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/slides/slide"), "<a:tbl>"); }, re("table")},
            {QStringLiteral("hidden slide"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/slides/slide"), "show=\"0\""); }, re("hidden")},
            {QStringLiteral("transition"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/slides/slide"), "transition"); }, re("transition")},
            {QStringLiteral("animation"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/slides/slide"), "<p:timing"); }, re("animation")},
            {QStringLiteral("footer text"), [&](const Parts &p) { return any(p, QStringLiteral("/ppt/slides/slide"), "Footer words"); }, re("footer")},
        };
        auto partsOfZip = [](const QByteArray &zip) {
            Parts out;
            office::Package package;
            QString why;
            if (package.readLazy(zip, &why))
                for (const QString &name : package.partNames()) out.insert(name, package.part(name));
            return out;
        };
        const Parts inFixture = partsOfZip(deck::exportPresentation(*a.editor()->doc()));
        QStringList log, missing, hidden, over;
        for (const Thing &t : things)
            if (!t.in(inFixture)) missing << t.name;
        log << QStringLiteral("not in the presentation as the window holds it: ") + missing.join(QStringLiteral(", "));
        const QVector<CompatFormat> formats = a.compatHost().formats;
        for (int k = 0; k < formats.size(); ++k) {
            const QString ending = formats[k].format;
            if (ending == QLatin1String(".md")) continue;   // (an outline is not a presentation that opens again: its test is DeckOutlineImportTests)
            QStringList lines;
            formats[k].lost([&](const CompatAnswer &answer) { lines = answer.found; });
            const QString listed = lines.join(QLatin1Char('\n'));
            const QString path = dir.filePath(QStringLiteral("saved") + ending);
            QVERIFY(a.saveTo(path, true));
            DeckWindow b;
            Quiet quietB(b);
            QVERIFY(b.openFile(path));
            const Parts parts = partsOfZip(deck::exportPresentation(*b.editor()->doc()));
            log << QStringLiteral("== %1: the list says:\n   %2").arg(ending, lines.join(QStringLiteral("\n   ")));
            for (const Thing &t : things) {
                if (missing.contains(t.name)) continue;
                const bool kept = t.in(parts), isListed = t.listedBy.match(listed).hasMatch();
                log << QStringLiteral("%1 | %2 | listed=%3 | kept=%4").arg(ending, t.name, isListed ? QStringLiteral("yes") : QStringLiteral("no"), kept ? QStringLiteral("yes") : QStringLiteral("no"));
                if (!kept && !isListed) hidden << ending + QLatin1Char(' ') + t.name;
                if (kept && isListed) over << ending + QLatin1Char(' ') + t.name;
            }
        }
        const QString out = qEnvironmentVariable("JO_TRUTH_DIR");
        if (!out.isEmpty()) {
            QFile f(out + QStringLiteral("/deck-truth.txt"));
            if (f.open(QIODevice::WriteOnly)) f.write(log.join(QLatin1Char('\n')).toUtf8());
        }
        QVERIFY2(hidden.isEmpty(), qPrintable(QStringLiteral("lost and not listed: ") + hidden.join(QStringLiteral("; "))));
        QVERIFY2(over.isEmpty(), qPrintable(QStringLiteral("listed but kept: ") + over.join(QStringLiteral("; "))));
    }

    // A presentation with a password saved as a template (.otp) or an .odp keeps it: the file asks for it when it is opened again, so neither Check Compatibility nor the question before the save lists it
    // as lost. One without a password is not asked for one.
    void aPasswordIsKeptInAnOtpAndAnOdpAndIsNotListedAsLost()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow a;
        Quiet quiet(a);
        a.editor()->setDocument(sample());
        setLossyStandIn([](const LossyAsk &, bool *) { return LossyChoice::SaveAnyway; });
        auto reset = qScopeGuard([] { setLossyStandIn(nullptr); });
        auto askedOnReopening = [&](const QString &path, bool *protectedNow) {
            int asked = 0;
            setOpenPasswordStandIn([&asked](const QString &, bool, QString *given) {
                ++asked;
                *given = QStringLiteral("one");
                return true;
            });
            DeckWindow b;
            Quiet quietB(b);
            const bool opened = b.openFile(path);
            *protectedNow = opened && b.isPasswordProtected();
            b.editor()->markSaved();
            return opened ? asked : -1;
        };
        bool locked = false;
        const QString plain = dir.filePath(QStringLiteral("plain.otp"));
        QVERIFY(a.saveTo(plain, true));
        QCOMPARE(askedOnReopening(plain, &locked), 0);
        QVERIFY(!locked);
        protect(a, QStringLiteral("one"));
        for (int kind = 0; kind < 2; ++kind) {
            const QString ending = kind == 0 ? QStringLiteral(".odp") : QStringLiteral(".otp");
            const QString path = dir.filePath(QStringLiteral("locked") + ending);
            const jp::CompatHost host = a.compatHost();
            jp::CompatibilityDialog box(host, kind, nullptr);
            QVERIFY2(!box.reportText().contains(QLatin1String("password"), Qt::CaseInsensitive), qPrintable(box.reportText()));
            QVERIFY2(!a.odpLosses(path).join(QLatin1Char('|')).contains(QLatin1String("password"), Qt::CaseInsensitive), qPrintable(ending));
            QVERIFY(a.saveTo(path, true));
            QCOMPARE(askedOnReopening(path, &locked), 1);
            QVERIFY2(locked, qPrintable(ending));
        }
    }

    void inspectFindsNotesCommentsHiddenSlidesAndWhatIsOffTheSlide()
    {
        DeckWindow w;
        Quiet quiet(w);
        auto d = sample();
        comments::addComment(*d->pages[1], comments::CommentAuthor{QStringLiteral("Cy"), QStringLiteral("C")}, QStringLiteral("Check this"), QPointF(10, 10));
        d->pages[1]->hidden = true;
        auto off = std::make_shared<ShapeItem>();
        off->rect = QRectF(d->pageSize().width() + 50, 20, 80, 30);
        d->pages[1]->items.push_back(off);
        auto on = std::make_shared<ShapeItem>();
        on->rect = QRectF(20, 20, 80, 30);
        d->pages[1]->items.push_back(on);
        d->props.author = QStringLiteral("Ann");
        d->props.company = QStringLiteral("Acme");
        w.editor()->setDocument(std::move(d));
        const QVector<InspectItem> items = w.inspectItems();
        QVERIFY(find(items, "Comments"));
        QVERIFY(find(items, "Speaker notes"));
        QVERIFY(find(items, "Hidden slides"));
        QVERIFY(find(items, "Document properties and personal information"));
        QVERIFY(find(items, "Content off the slides"));
        QCOMPARE(find(items, "Comments")->count(), 1);
        QCOMPARE(find(items, "Speaker notes")->count(), 1);
        QCOMPARE(find(items, "Hidden slides")->count(), 1);
        QCOMPARE(find(items, "Document properties and personal information")->count(), 2);
        QCOMPARE(find(items, "Content off the slides")->count(), 1);
        const int slideItems = int(w.editor()->doc()->pages[1]->items.size());
        QCOMPARE(find(items, "Content off the slides")->remove(), 1);
        QCOMPARE(int(w.editor()->doc()->pages[1]->items.size()), slideItems - 1);
        QCOMPARE(find(items, "Comments")->remove(), 1);
        QCOMPARE(find(items, "Speaker notes")->remove(), 1);
        QCOMPARE(deck::notesText(*w.editor()->doc(), *w.editor()->doc()->pages[0]), QString());
        QCOMPARE(find(items, "Hidden slides")->remove(), 1);
        QVERIFY(!w.editor()->doc()->pages[1]->hidden);
        QCOMPARE(find(items, "Document properties and personal information")->remove(), 2);
        for (const InspectItem &i : items) QCOMPARE(i.count(), 0);
        // the removals are steps that undo
        QVERIFY(w.editor()->isModified());
        // the names stay out of the properties as they are saved
        QVERIFY(w.properties().creator.isEmpty());
        InspectDialog dialog(QStringLiteral("Inspect"), items, nullptr);
        QVERIFY(dialog.summaries().first().contains(QLatin1String("None found")));
    }

    void inspectFindsAndRemovesTheFooterAndDateTextOfSlides()
    {
        DeckWindow w;
        Quiet quiet(w);
        auto d = sample();
        QCOMPARE(d->pages.size(), size_t(2));
        deck::FooterOptions o;
        o.footer = true;
        o.footerText = QStringLiteral("Confidential: Acme");
        o.slideNumber = true;
        deck::applyFooters(*d, o);
        w.editor()->setDocument(std::move(d));
        const QVector<InspectItem> items = w.inspectItems();
        const InspectItem *hf = find(items, "Headers and footers");
        QVERIFY(hf);
        QVERIFY(hf->removable);
        QCOMPARE(hf->count(), 2);   // (one footer text on each slide; the slide number is a field, not text)
        QCOMPARE(hf->remove(), 2);
        QCOMPARE(hf->count(), 0);
        // the places stay (so the footer can be typed again), the text is gone, new slides are not given it, and it is one step that undoes
        const Document &doc = *w.editor()->doc();
        QCOMPARE(deck::footerOptions(doc).footerText, QString());
        int places = 0;
        for (const auto &page : doc.pages)
            for (const ItemPtr &it : page->items) places += deck::placeholderType(*it) == QLatin1String("ftr");
        QCOMPARE(places, 2);
        w.editor()->undo();
        const QVector<InspectItem> again = w.inspectItems();
        QCOMPARE(find(again, "Headers and footers")->count(), 2);
    }

    // A file's custom XML is counted when it is opened; this program does not keep it, so a presentation it saves has none (and removing the count says so).
    void inspectCountsTheCustomXmlAFileHadAndTheSavedFileHasNone()
    {
        Parts p = samplePptx();
        p.data[QStringLiteral("/customXml/item1.xml")] = Part{QStringLiteral("application/xml"), "<a/>"};
        p.data[QStringLiteral("/customXml/item2.xml")] = Part{QStringLiteral("application/xml"), "<b/>"};
        p.rels << Rel{QStringLiteral("/ppt/presentation.xml"), QStringLiteral("customXml"), QStringLiteral("/customXml/item1.xml")};
        p.rels << Rel{QStringLiteral("/ppt/presentation.xml"), QStringLiteral("customXml"), QStringLiteral("/customXml/item2.xml")};
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(std::move(d));
        const QVector<InspectItem> items = w.inspectItems();
        const InspectItem *xml = find(items, "Custom XML data");
        QVERIFY(xml);
        QCOMPARE(xml->count(), 2);
        QCOMPARE(find(items, "Headers and footers")->count(), 0);
        // what is saved has no custom XML part, as the count says
        const QByteArray saved = deck::exportPresentation(*w.editor()->doc(), &err);
        QVERIFY2(!saved.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        for (const QString &name : pkg.partNames()) QVERIFY2(!name.startsWith(QLatin1String("/customXml/"), Qt::CaseInsensitive), qPrintable(name));
        QCOMPARE(xml->remove(), 2);
        QCOMPARE(xml->count(), 0);
        QVERIFY(w.editor()->isModified());
        // a presentation made here has none to find
        DeckWindow v;
        Quiet quietV(v);
        v.editor()->setDocument(sample());
        const QVector<InspectItem> none = v.inspectItems();
        QCOMPARE(find(none, "Custom XML data")->count(), 0);
    }

    // The macro project a presentation keeps without using is listed, with its size; a presentation without one has no such row; nothing is removed.
    void inspectListsPartsKeptWithoutBeingUsed()
    {
        {
            DeckWindow v;
            Quiet quietV(v);
            v.editor()->setDocument(sample());
            QVERIFY(!find(v.inspectItems(), "Parts kept that are not used"));
        }
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sampleWithMacros());
        const QVector<InspectItem> items = w.inspectItems();
        const InspectItem *row = find(items, "Parts kept that are not used");
        QVERIFY(row);
        QCOMPARE(row->count(), 1);
        QVERIFY(!row->removable);
        const QString text = row->listing();
        QVERIFY2(text.contains(QStringLiteral("Macro project: /ppt/vbaProject.bin, %1").arg(jp::systemLocale().formattedDataSize(jptest::macroProjectBytes().size()))), qPrintable(text));
        QVERIFY(!deck::presentationMacros(*w.editor()->doc()).isEmpty());   // (listed, not taken out)
    }

    // The parts kept for a notes page are counted and taken out by the Speaker notes row, so the list of parts kept without being used does not say them again; after that row's Remove All the list is as it was.
    void inspectDoesNotListNotesPartsTwice()
    {
        auto d = sampleWithMacros();
        d->pages[0]->props[deck::notesKeptKey()] = QJsonObject{{"parts", QJsonObject{{"/ppt/media/notes1.dat", QJsonObject{{"type", "application/x-unknown"}, {"data", QString::fromLatin1(QByteArray(30, 'n').toBase64())}}}}}};
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(std::move(d));
        const QVector<InspectItem> items = w.inspectItems();
        const InspectItem *kept = find(items, "Parts kept that are not used"), *notes = find(items, "Speaker notes");
        QVERIFY(kept && notes);
        QCOMPARE(notes->count(), 1);
        QCOMPARE(kept->count(), 1);   // (the macro project only)
        const QString before = kept->listing();
        QVERIFY2(!before.contains(QLatin1String("notes1.dat")) && !before.contains(QLatin1String("notes page")), qPrintable(before));
        QCOMPARE(notes->remove(), 1);
        QCOMPARE(kept->count(), 1);
        QCOMPARE(kept->listing(), before);
    }

    // Every row's description is shown in full (wrapped, not cut off), at the box's own width and when it is made narrower.
    void inspectDescriptionsWrapInFull()
    {
        QVector<InspectItem> items;
        for (int i = 0; i < 3; ++i)
            items.push_back({QStringLiteral("Kind %1").arg(i), QStringLiteral("A long description of what this is and why you may want to take it out before you share the file with anyone, which needs several lines. ").repeated(2 + i),
                             [] { return 1; }, [] { return 1; }, true, QString()});
        InspectDialog dialog(QStringLiteral("Inspect"), items, nullptr);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        for (const int width : {560, 360}) {
            dialog.resize(width, 100);
            QTRY_VERIFY(dialog.width() == width);
            QTRY_VERIFY2(dialog.height() >= dialog.layout()->totalHeightForWidth(width), "the box is shorter than its rows need");
            int checked = 0;
            for (QLabel *label : dialog.findChildren<QLabel *>()) {
                if (!label->wordWrap() || !label->text().startsWith(QLatin1String("A long description"))) continue;
                QTRY_VERIFY2(label->height() >= label->heightForWidth(label->width()), qPrintable(QStringLiteral("cut off at width %1").arg(width)));
                QVERIFY(label->heightForWidth(label->width()) > label->fontMetrics().height() * 2);   // (it does take several lines)
                ++checked;
            }
            QCOMPARE(checked, 3);
        }
    }

    // Pictures for a person to look at (JD_SHOT_DIR names the folder; nothing is made without it).
    void shotInspectDialog()
    {
        const QString dir = qEnvironmentVariable("JD_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JD_SHOT_DIR is not set");
        jp::initCore();
        jp::applyUiTheme(1);
        DeckWindow w;
        Quiet quiet(w);
        auto d = sample();
        deck::FooterOptions o;
        o.footer = true;
        o.footerText = QStringLiteral("Confidential: Acme");
        deck::applyFooters(*d, o);
        d->appData[QStringLiteral("customXmlItems")] = 2;
        w.editor()->setDocument(std::move(d));
        InspectDialog dialog(QStringLiteral("Inspect Presentation"), w.inspectItems(), nullptr);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QDir().mkpath(dir);
        QVERIFY(dialog.grab().save(dir + QStringLiteral("/deck-inspect.png")));
    }

    // A picture of Check Compatibility (JO_SHOT_DIR names the folder; nothing is made without it).
    void shotCheckCompatibility()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::initCore();
        jp::applyUiTheme(1);
        DeckWindow w;
        Quiet quiet(w);
        auto d = sample();
        deck::FooterOptions o;
        o.footer = true;
        o.footerText = QStringLiteral("Confidential: Acme");
        deck::applyFooters(*d, o);
        w.editor()->setDocument(std::move(d));
        w.setAlwaysOpenReadOnly(true);
        CompatibilityDialog dialog(w.compatHost(), 0, nullptr);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QDir().mkpath(dir);
        QVERIFY(dialog.grab().save(dir + QStringLiteral("/deck-compat.png")));
        // the other states: a check that could not be made, and a list that was cut ("And N more.")
        auto states = [&](const QString &name, const std::function<void(const jp::CompatDone &)> &lost) {
            jp::CompatHost host = w.compatHost();
            host.formats[0].lost = lost;
            jp::CompatibilityDialog box(host, 0, nullptr);
            box.resize(520, 300);
            box.show();
            QVERIFY(QTest::qWaitForWindowExposed(&box));
            if (auto *scroll = box.findChild<QScrollArea *>()) scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());   // (the end of a long list, where it says how many more)
            QVERIFY(box.grab().save(dir + name));
        };
        states(QStringLiteral("/deck-compat-could-not.png"), [](const jp::CompatDone &done) { done(jp::CompatAnswer::failed(QStringLiteral("The workbook is still being read. Check it when the status bar says Ready."))); });
        states(QStringLiteral("/deck-compat-more.png"), [](const jp::CompatDone &done) {
            QStringList many;
            for (int i = 1; i <= 230; ++i) many << QStringLiteral("Part %1 of the file").arg(i);
            done(jp::CompatAnswer(many));
        });

    }

    void versionsAreKeptAndGoneBackTo()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        // nothing to keep before the presentation has a file
        QVERIFY(!w.saveVersion(QStringLiteral("early")));
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("v.pptx"))));
        QVERIFY(w.saveVersion(QStringLiteral("First")));
        QCOMPARE(w.versions().size(), 1);
        QCOMPARE(w.versions().first().name, QStringLiteral("First"));
        w.editor()->change(QStringLiteral("x"), [&] { w.editor()->doc()->props.title = QStringLiteral("Second title"); });
        QVERIFY(w.restoreVersion(w.versions().first().file));
        QCOMPARE(w.editor()->doc()->props.title, QStringLiteral("Sample"));
        QVERIFY(w.editor()->isModified());
        // going back kept what was there as a version first
        QCOMPARE(w.versions().size(), 2);
        QVERIFY(w.versions().first().name.startsWith(QLatin1String("Before restoring")));
    }

    // Check Accessibility lists a picture with no alt text and a slide with no title, and goes to the picture (its slide, selected) when it is clicked.
    void checkAccessibilityListsAPictureWithNoAltTextAndASlideWithNoTitle()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.show();
        Editor *ed = w.editor();
        ed->setDocument(sample());
        QImage img(40, 40, QImage::Format_RGB32);
        img.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        auto pic = std::make_shared<PictureItem>();
        pic->imageId = ed->doc()->addImage(png, "png");
        pic->rect = QRectF(100, 100, 120, 120);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        ed->setCurrentPage(1);
        ed->addItem(pic, false);
        ed->setCurrentPage(0);
        ed->clearSelection();
        w.act(QStringLiteral("review.accessibility"))->trigger();
        PageAccessibilityPane *pane = w.accessibilityPane();
        QVERIFY(pane);
        QStringList lines;
        for (int i = 0; i < pane->list()->count(); ++i) lines << pane->list()->item(i)->text();
        int picRow = -1, titleRows = 0;
        for (int i = 0; i < lines.size(); ++i) {
            if (lines[i].contains(QLatin1String("alt text"))) picRow = i;
            if (lines[i].contains(QLatin1String("no title"))) ++titleRows;
        }
        QVERIFY2(picRow >= 0, qPrintable(lines.join(QLatin1Char('|'))));
        QVERIFY(titleRows >= 1);
        Q_EMIT pane->list()->itemActivated(pane->list()->item(picRow));
        QCOMPARE(ed->currentPage(), 1);
        QCOMPARE(ed->selection(), QStringList{pic->id});
        // alt text given: no picture problem is left
        ed->change(QStringLiteral("alt"), [&] { ed->doc()->item(pic->id)->altText = QStringLiteral("A red square"); });
        pane->recheck();
        for (int i = 0; i < pane->list()->count(); ++i) QVERIFY(!pane->list()->item(i)->text().contains(QLatin1String("alt text")));
    }

    // A table whose first row is not marked as a header row is a warning (a screen reader finds the column names in the header row); one with a header row is not listed.
    void aTableWithNoHeaderRowIsReported()
    {
        auto doc = deck::newPresentation();
        doc->pages.clear();
        doc->pages.push_back(std::make_shared<Page>());
        auto table = [&](double top) {
            auto t = std::make_shared<TableItem>();
            t->rows = t->cols = 2;
            t->colW = {100, 100};
            t->rowH = {30, 30};
            t->cells.resize(4);
            t->rect = QRectF(40, top, 200, 60);
            return t;
        };
        auto bare = table(40);
        auto marked = table(200);
        bare->header = false;
        doc->pages[0]->items.push_back(bare);
        doc->pages[0]->items.push_back(marked);
        QVector<PageAccessIssue> found;
        for (const auto &i : checkPageAccessibility(*doc, true))
            if (i.kind == PageAccessIssue::NoTableHeader) found << i;
        QCOMPARE(int(found.size()), 1);
        QCOMPARE(found[0].itemId, bare->id);
        QCOMPARE(found[0].page, 0);
        QCOMPARE(int(found[0].level), int(PageAccessIssue::Warning));
        QVERIFY2(found[0].message.contains(QLatin1String("header row")), qPrintable(found[0].message));
    }

    // The pane lists it with a fix, "Use the first row as a header", which turns the header row on in one step that undoes; the list is empty after it.
    void theFixTurnsTheHeaderRowOnAndUndoes()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        ed->setDocument(sample());
        ed->setCurrentPage(0);
        auto table = ed->newTable(QRectF(72, 72, 200, 60), 2, 2);
        auto *t = static_cast<TableItem *>(table.get());
        t->header = false;
        ed->addItem(table, false);
        ed->clearSelection();
        w.act(QStringLiteral("review.accessibility"))->trigger();
        PageAccessibilityPane *pane = w.accessibilityPane();
        QVERIFY(pane);
        int row = -1;
        for (int i = 0; i < pane->list()->count(); ++i)
            if (pane->list()->item(i)->text().contains(QLatin1String("header row"))) row = i;
        QVERIFY(row >= 0);
        auto *fix = pane->findChild<QPushButton *>(QStringLiteral("accessFix"));
        QVERIFY(fix);
        QVERIFY(!fix->isEnabled());
        pane->list()->setCurrentRow(row);
        QVERIFY(fix->isEnabled());
        QCOMPARE(fix->text(), QStringLiteral("Use the first row as a header"));
        const int before = ed->undoStack()->index();
        fix->click();
        QVERIFY(static_cast<TableItem *>(ed->doc()->item(table->id))->header);
        QCOMPARE(ed->undoStack()->index(), before + 1);
        for (int i = 0; i < pane->list()->count(); ++i) QVERIFY(!pane->list()->item(i)->text().contains(QLatin1String("header row")));
        ed->undoStack()->undo();
        QVERIFY(!static_cast<TableItem *>(ed->doc()->item(table->id))->header);
        QCOMPARE(ed->undoStack()->index(), before);
        pane->recheck();
        bool listed = false;
        for (int i = 0; i < pane->list()->count(); ++i) listed = listed || pane->list()->item(i)->text().contains(QLatin1String("header row"));
        QVERIFY(listed);
    }

    // The fix gives the header row its look and leaves every other cell (shading, lines, text) as it was; Undo puts it all back.
    void theFixKeepsHandFormattingOnTheOtherCells()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        ed->setDocument(sample());
        ed->setCurrentPage(0);
        auto table = ed->newTable(QRectF(72, 72, 200, 90), 3, 2);
        auto *t = static_cast<TableItem *>(table.get());
        t->header = false;
        ed->applyTableFormat(t, t->format);
        // a body cell shaded and lined by hand
        t->cell(1, 0).fill = Fill::solid(ColorRef::rgb(QColor(Qt::red)));
        t->cell(1, 0).border.left = Stroke::line(ColorRef::rgb(QColor(Qt::blue)), 3);
        const Fill offFill = t->cell(0, 0).fill, redFill = t->cell(1, 0).fill, bodyFill = t->cell(2, 1).fill;
        const Stroke blue = t->cell(1, 0).border.left;
        const QString id = t->id;
        ed->addItem(table, false);
        ed->clearSelection();
        w.act(QStringLiteral("review.accessibility"))->trigger();
        PageAccessibilityPane *pane = w.accessibilityPane();
        QVERIFY(pane);
        int row = -1;
        for (int i = 0; i < pane->list()->count(); ++i)
            if (pane->list()->item(i)->text().contains(QLatin1String("header row"))) row = i;
        QVERIFY(row >= 0);
        pane->list()->setCurrentRow(row);
        const int before = ed->undoStack()->index();
        pane->findChild<QPushButton *>(QStringLiteral("accessFix"))->click();
        QCOMPARE(ed->undoStack()->index(), before + 1);
        auto *now = static_cast<TableItem *>(ed->doc()->item(id));
        QVERIFY(now->header);
        // the header row has its look, and every other cell is as it was
        QVERIFY(!(now->cell(0, 0).fill == offFill));
        QVERIFY(now->cell(1, 0).fill == redFill);
        QVERIFY(now->cell(1, 0).border.left == blue);
        QVERIFY(now->cell(2, 1).fill == bodyFill);
        ed->undoStack()->undo();
        now = static_cast<TableItem *>(ed->doc()->item(id));
        QVERIFY(!now->header);
        QVERIFY(now->cell(0, 0).fill == offFill);
        QVERIFY(now->cell(1, 0).fill == redFill);
        QVERIFY(now->cell(1, 0).border.left == blue);
        QVERIFY(now->cell(2, 1).fill == bodyFill);
    }

    // The fix gives the header row its look and leaves every other cell (shading, lines, text) as it was; Undo puts it all back.
    void theFixKeepsHandFormattingInAPresentationTableStyle()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        ed->setDocument(sample());
        ed->setCurrentPage(0);
        w.insertTable(3, 3);
        auto *t = theTable(ed);
        QVERIFY(t);
        QVERIFY2(t->format.startsWith(QLatin1Char('{')), qPrintable(t->format));
        const QString id = t->id;
        const Fill onFill = t->cell(0, 0).fill;
        // the header row off (one step), then a body cell shaded by hand
        TableStyleParts parts = TableStyleParts::of(*t);
        parts.header = false;
        setTableStyle(ed, t, t->format, parts, w.tableStylesNow(), false);
        QVERIFY(!t->header);
        const Fill offFill = t->cell(0, 0).fill;
        QVERIFY(!(offFill == onFill));
        ed->change(QStringLiteral("shade"), [&] { t->cell(2, 1).fill = Fill::solid(ColorRef::rgb(QColor(Qt::red))); t->cell(2, 1).border.left = Stroke::line(ColorRef::rgb(QColor(Qt::blue)), 3); });
        const Fill redFill = t->cell(2, 1).fill;
        const Stroke blue = t->cell(2, 1).border.left;
        ed->clearSelection();
        w.act(QStringLiteral("review.accessibility"))->trigger();
        PageAccessibilityPane *pane = w.accessibilityPane();
        QVERIFY(pane);
        int row = -1;
        for (int i = 0; i < pane->list()->count(); ++i)
            if (pane->list()->item(i)->text().contains(QLatin1String("header row"))) row = i;
        QVERIFY(row >= 0);
        pane->list()->setCurrentRow(row);
        const int before = ed->undoStack()->index();
        pane->findChild<QPushButton *>(QStringLiteral("accessFix"))->click();
        QCOMPARE(ed->undoStack()->index(), before + 1);
        auto *now = static_cast<TableItem *>(ed->doc()->item(id));
        QVERIFY(now->header);
        // the header row has its look, and every other cell is as it was
        QVERIFY(!(now->cell(0, 0).fill == offFill));
        QVERIFY(now->cell(2, 1).fill == redFill);
        QVERIFY(now->cell(2, 1).border.left == blue);
        QVERIFY(now->cell(0, 0).fill == onFill);
        ed->undoStack()->undo();
        now = static_cast<TableItem *>(ed->doc()->item(id));
        QVERIFY(!now->header);
        QVERIFY(now->cell(0, 0).fill == offFill);
        QVERIFY(now->cell(2, 1).fill == redFill);
        QVERIFY(now->cell(2, 1).border.left == blue);
    }

    // Many problems are cut at the cap, and at the number asked for.
    void theTableCheckKeepsToTheCap()
    {
        auto doc = deck::newPresentation();
        doc->pages.clear();
        doc->pages.push_back(std::make_shared<Page>());
        for (int n = 0; n < kMaxPageAccessIssues + 20; ++n) {
            auto t = std::make_shared<TableItem>();
            t->rows = t->cols = 1;
            t->colW = {50};
            t->rowH = {20};
            t->cells.resize(1);
            t->rect = QRectF(10, 10 + n * 2, 50, 20);
            t->header = false;
            t->altText = QStringLiteral("x");
            doc->pages[0]->items.push_back(t);
        }
        QCOMPARE(int(checkPageAccessibility(*doc, true).size()), kMaxPageAccessIssues);
        QCOMPARE(int(checkPageAccessibility(*doc, true, {}, 7).size()), 7);
    }

    // JeffDeck has no captions for a video, so each video on a slide is a tip, with no fix; a sound, and a video marked as decoration, are not.
    void aVideoIsATipBecauseItNeedsCaptions()
    {
        auto doc = deck::newPresentation();
        doc->pages.clear();
        doc->pages.push_back(std::make_shared<Page>());
        auto media = [&](const char *kind, double left) {
            auto p = std::make_shared<PictureItem>();
            p->rect = QRectF(left, 40, 100, 60);
            p->imgRect = QRectF(QPointF(0, 0), p->rect.size());
            p->altText = QStringLiteral("A clip");
            p->mediaKind = QString::fromLatin1(kind);
            p->mediaId = QStringLiteral("m1");
            doc->pages[0]->items.push_back(p);
            return p;
        };
        auto video = media("video", 40);
        media("audio", 200);
        media("video", 360)->decorative = true;
        QVector<PageAccessIssue> found;
        for (const auto &i : checkPageAccessibility(*doc, true))
            if (i.kind == PageAccessIssue::NoCaptions) found << i;
        QCOMPARE(int(found.size()), 1);
        QCOMPARE(found[0].itemId, video->id);
        QCOMPARE(int(found[0].level), int(PageAccessIssue::Tip));
        QVERIFY2(found[0].message.contains(QLatin1String("Videos need captions for people who can't hear them")), qPrintable(found[0].message));
        // the pane lists it, goes to it, and offers no fix
        DeckWindow w;
        Quiet quiet(w);
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        ed->setDocument(std::move(doc));
        ed->setCurrentPage(0);
        w.act(QStringLiteral("review.accessibility"))->trigger();
        PageAccessibilityPane *pane = w.accessibilityPane();
        QVERIFY(pane);
        int row = -1;
        for (int i = 0; i < pane->list()->count(); ++i)
            if (pane->list()->item(i)->text().contains(QLatin1String("need captions"))) row = i;
        QVERIFY(row >= 0);
        QVERIFY(pane->list()->item(row)->text().startsWith(QLatin1String("Tip: ")));
        Q_EMIT pane->list()->itemActivated(pane->list()->item(row));
        QCOMPARE(ed->selection(), QStringList{video->id});
        pane->list()->setCurrentRow(row);
        QVERIFY(!pane->findChild<QPushButton *>(QStringLiteral("accessFix"))->isEnabled());
    }

    // Text is checked against its background: the contrast of the two colors must be 4.5 to 1 (3 to 1 for text of 18 points, or 14 and bold); the fill of its box, else the page's, is the
    // background, and a picture under it is for the person to look at.
    void textContrastIsCheckedAgainstItsBackground()
    {
        QVERIFY(std::abs(contrastRatio(QColor(QStringLiteral("#777777")), Qt::white) - 4.478) < 0.01);
        QVERIFY(contrastRatio(QColor(QStringLiteral("#777777")), Qt::white) < 4.5);
        QVERIFY(std::abs(contrastRatio(QColor(QStringLiteral("#767676")), Qt::white) - 4.542) < 0.01);
        QVERIFY(contrastRatio(QColor(QStringLiteral("#767676")), Qt::white) >= 4.5);
        QVERIFY(std::abs(contrastRatio(Qt::black, Qt::white) - 21) < 0.001);
        QCOMPARE(neededContrast(17.9, false), 4.5);
        QCOMPARE(neededContrast(18, false), 3.0);
        QCOMPARE(neededContrast(14, true), 3.0);
        QCOMPARE(neededContrast(13.9, true), 4.5);
        QCOMPARE(neededContrast(14, false), 4.5);
        auto doc = deck::newPresentation();
        doc->pages.clear();
        // one case to a page: the text's color, its size, bold, and the fill of its box (none: the page's white)
        struct Case { const char *color; double points; bool bold; const char *fill; bool flagged; };
        const QVector<Case> cases{{"#777777", 12, false, nullptr, true}, {"#767676", 12, false, nullptr, false}, {"#777777", 18, false, nullptr, false},
                                  {"#999999", 18, false, nullptr, true}, {"#888888", 14, true, nullptr, false}, {"#888888", 13, true, nullptr, true},
                                  {"#444444", 12, false, "#333333", true}, {"#FFFFFF", 12, false, "#333333", false}};
        for (const Case &c : cases) {
            doc->pages.push_back(std::make_shared<Page>());
            auto t = std::make_shared<TextItem>();
            t->rect = QRectF(50, 100, 300, 60);
            t->storyId = doc->createStory(QStringLiteral("Some words to read"));
            QTextCursor cur(doc->storyDoc(t->storyId));
            cur.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setProperty(tp::ColorRefP, QString::fromLatin1(c.color));
            f.setFontPointSize(c.points);
            f.setFontWeight(c.bold ? QFont::Bold : QFont::Normal);
            cur.mergeCharFormat(f);
            if (c.fill) t->fill = Fill::solid(ColorRef::rgb(QColor(QString::fromLatin1(c.fill))));
            doc->pages.back()->items.push_back(t);
        }
        // a picture under text that has no fill of its own
        doc->pages.push_back(std::make_shared<Page>());
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(40, 90, 400, 200);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        pic->altText = QStringLiteral("A photo");
        doc->pages.back()->items.push_back(pic);
        auto over = std::make_shared<TextItem>();
        over->rect = QRectF(60, 110, 300, 60);
        over->storyId = doc->createStory(QStringLiteral("Words over a picture"));
        doc->pages.back()->items.push_back(over);
        const QVector<PageAccessIssue> found = checkPageAccessibility(*doc);
        for (int i = 0; i < cases.size(); ++i) {
            int n = 0;
            for (const auto &issue : found)
                if (issue.page == i && issue.kind == PageAccessIssue::LowContrast) {
                    ++n;
                    QCOMPARE(int(issue.level), int(PageAccessIssue::Warning));
                    QVERIFY(issue.message.contains(QLatin1String("contrast")));
                }
            QVERIFY2(n == (cases[i].flagged ? 1 : 0), qPrintable(QStringLiteral("case %1 (%2): %3 found").arg(i).arg(QString::fromLatin1(cases[i].color)).arg(n)));
        }
        int tips = 0;
        for (const auto &issue : found)
            if (issue.page == cases.size() && issue.kind == PageAccessIssue::LowContrast) {
                ++tips;
                QCOMPARE(int(issue.level), int(PageAccessIssue::Tip));
                QVERIFY(issue.message.contains(QLatin1String("Check contrast by eye")));
            }
        QCOMPARE(tips, 1);
    }

    // Objects read in another order than top to bottom, left to right are listed as tips, and the Reading Order list of the checker moves them.
    void objectsReadOutOfPlaceAreListedAndReorderedInTheReadingOrderView()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.show();
        Editor *ed = w.editor();
        ed->setDocument(showDeck(1));
        auto page = ed->doc()->pages[0];
        page->items.clear();
        auto box = [&](const QString &words, const QRectF &r) {
            auto t = std::make_shared<TextItem>();
            t->rect = r;
            t->storyId = ed->doc()->createStory(words);
            page->items.push_back(t);
            return t;
        };
        auto right = box(QStringLiteral("Right"), QRectF(300, 100, 200, 40));   // read first, though it is the second by place
        auto left = box(QStringLiteral("Left"), QRectF(50, 100, 200, 40));
        auto below = box(QStringLiteral("Below"), QRectF(50, 300, 200, 40));
        ed->setCurrentPage(0);
        auto orderTips = [&]() {
            QStringList ids;
            for (const auto &i : checkPageAccessibility(*ed->doc()))
                if (i.kind == PageAccessIssue::ReadingOrder && i.level == PageAccessIssue::Tip) ids << i.itemId;
            return ids;
        };
        const QStringList tips = orderTips();
        QCOMPARE(tips.size(), 1);
        QVERIFY(tips == QStringList{right->id} || tips == QStringList{left->id});
        // in order by place: none
        {
            auto saved = page->items;
            page->items = {left, right, below};
            QVERIFY(orderTips().isEmpty());
            page->items = saved;
        }
        // the view of the checker lists them in reading order, and moving one changes the order
        w.act(QStringLiteral("review.accessibility"))->trigger();
        PageAccessibilityPane *pane = w.accessibilityPane();
        QVERIFY(pane);
        auto *button = pane->findChild<QPushButton *>(QStringLiteral("accessReadingOrder"));
        QVERIFY(button);
        QCOMPARE(button->text(), QStringLiteral("Reading Order"));
        button->click();
        SelectionPane *view = pane->readingOrderPane();
        QVERIFY(view);
        QCOMPARE(view->windowTitle(), QStringLiteral("Reading Order"));
        auto *note = view->findChild<QLabel *>(QStringLiteral("selectionNote"));
        QVERIFY2(note, "no note in the Reading Order list");
        QCOMPARE(note->text(), QStringLiteral("Changing the reading order also changes which object is in front."));
        auto *list = view->findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 3);
        list->setCurrentRow(0);   // Right
        QCOMPARE(ed->selection(), QStringList{right->id});
        auto *later = view->findChild<QPushButton *>(QStringLiteral("selectionBackward"));
        QVERIFY(later);
        QCOMPARE(later->text(), QStringLiteral("Read Later"));
        later->click();
        QCOMPARE(ed->doc()->pages[0]->items[0]->id, left->id);
        QCOMPARE(ed->doc()->pages[0]->items[1]->id, right->id);
        QVERIFY(orderTips().isEmpty());
        // Undo puts the order back
        ed->undo();
        QCOMPARE(ed->doc()->pages[0]->items[0]->id, right->id);
    }

    // Text is judged where it is: over the fill of a master page's shape, over a shape under only part of it, with its own see-through color and its drawn size, and in a group; the
    // contrast is shown cut, not rounded; and stacks of objects cost no more than their number.
    void textContrastLooksAtMastersPlacesAlphaSizeAndGroups()
    {
        auto doc = deck::newPresentation();
        doc->pages.clear();
        auto master = std::make_shared<MasterPage>();
        master->id = QStringLiteral("tm");
        auto band = std::make_shared<ShapeItem>();
        band->rect = QRectF(0, 0, 612, 200);
        band->fill = Fill::solid(ColorRef::rgb(QColor(QStringLiteral("#222222"))));
        master->items.push_back(band);
        doc->masters.push_back(master);
        auto story = [&](const QString &color, double points) {
            const QString id = doc->createStory(QStringLiteral("Some words to read"));
            QTextCursor cur(doc->storyDoc(id));
            cur.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setProperty(tp::ColorRefP, color);
            f.setFontPointSize(points);
            cur.mergeCharFormat(f);
            return id;
        };
        auto page = [&](const QString &masterId = QString()) {
            auto pg = std::make_shared<Page>();
            pg->masterId = masterId;
            doc->pages.push_back(pg);
            return pg;
        };
        auto box = [&](const QString &color, double points, const QRectF &r = QRectF(50, 50, 300, 60)) {
            auto t = std::make_shared<TextItem>();
            t->rect = r;
            t->storyId = story(color, points);
            return t;
        };
        page(QStringLiteral("tm"))->items.push_back(box(QStringLiteral("#FFFFFF"), 12));   // 0: white on the master's dark band: fine
        page(QStringLiteral("tm"))->items.push_back(box(QStringLiteral("#000000"), 12));   // 1: black on it: not
        {
            auto pg = page(QStringLiteral("tm"));   // 2: the page hides the master's objects: black on white
            pg->showMasterItems = false;
            pg->items.push_back(box(QStringLiteral("#000000"), 12));
        }
        {
            auto pg = page();   // 3: a dark shape under the left part of a wide box
            auto dark = std::make_shared<ShapeItem>();
            dark->rect = QRectF(50, 50, 100, 60);
            dark->fill = Fill::solid(ColorRef::rgb(QColor(QStringLiteral("#111111"))));
            pg->items.push_back(dark);
            pg->items.push_back(box(QStringLiteral("#000000"), 12, QRectF(50, 50, 400, 60)));
        }
        page()->items.push_back(box(QStringLiteral("#66000000"), 12));   // 4: black at 40% opacity on white
        {
            auto t = box(QStringLiteral("#888888"), 18);   // 5: large, but drawn at half size
            t->autofit = TextItem::ShrinkOnOverflow;
            t->fitScale = 0.5;
            page()->items.push_back(t);
        }
        page()->items.push_back(box(QStringLiteral("#888888"), 18));   // 6: the same, drawn at its size
        {
            auto g = std::make_shared<GroupItem>();   // 7: in a group
            g->children.push_back(box(QStringLiteral("#999999"), 12));
            g->rect = g->children.front()->rect;
            page()->items.push_back(g);
        }
        page()->items.push_back(box(QStringLiteral("#77767C"), 12));   // 8: 4.4998 to 1
        {
            auto pg = page();   // 9: thirty layers with no fill under the words
            for (int i = 0; i < 30; ++i) {
                auto layer = std::make_shared<ShapeItem>();
                layer->rect = QRectF(40 + i, 40 + i, 400, 100);
                layer->altText = QStringLiteral("layer");
                pg->items.push_back(layer);
            }
            pg->items.push_back(box(QStringLiteral("#999999"), 12, QRectF(80, 80, 300, 60)));
        }
        QElapsedTimer clock;
        clock.start();
        const QVector<PageAccessIssue> found = checkPageAccessibility(*doc);
        QVERIFY2(clock.elapsed() < 3000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QStringLiteral("%1 ms").arg(clock.elapsed())));
        auto count = [&](int pageNumber) {
            int n = 0;
            for (const auto &i : found)
                if (i.page == pageNumber && i.kind == PageAccessIssue::LowContrast && i.level == PageAccessIssue::Warning) ++n;
            return n;
        };
        const QVector<int> flagged{0, 1, 0, 1, 1, 1, 0, 1, 1, 1};
        for (int i = 0; i < flagged.size(); ++i) QVERIFY2(count(i) == flagged[i], qPrintable(QStringLiteral("page %1: %2 found, %3 wanted").arg(i).arg(count(i)).arg(flagged[i])));
        for (const auto &i : found)
            if (i.page == 8 && i.kind == PageAccessIssue::LowContrast) {
                QVERIFY2(i.message.contains(QLatin1String("4.49 to 1")), qPrintable(i.message));
                QVERIFY(!i.message.contains(QLatin1String("4.50")));
            }
    }

    // Reading order: a picture over most of the page is a backdrop and is left out; objects whose spans overlap by half are a row, however their tops differ; and a real swap is
    // a tip on the object that is read too early.
    void readingOrderTipsAreNotNoisyAndPinTheRightObject()
    {
        auto doc = deck::newPresentation();
        doc->pages.clear();
        auto text = [&](const QRectF &r) {
            auto t = std::make_shared<TextItem>();
            t->rect = r;
            t->storyId = doc->createStory(QStringLiteral("Words"));
            return t;
        };
        auto tipsOn = [&](int pageNumber) {
            QStringList ids;
            for (const auto &i : checkPageAccessibility(*doc))
                if (i.page == pageNumber && i.kind == PageAccessIssue::ReadingOrder && i.level == PageAccessIssue::Tip) ids << i.itemId;
            return ids;
        };
        // 0: words over a backdrop picture that is listed after them
        auto backdrop = std::make_shared<PictureItem>();
        backdrop->rect = QRectF(0, 0, 612, 792);
        backdrop->imgRect = QRectF(0, 0, 612, 792);
        backdrop->altText = QStringLiteral("A background");
        doc->pages.push_back(std::make_shared<Page>());
        doc->pages[0]->items = {text(QRectF(50, 300, 200, 40)), backdrop};
        QVERIFY(tipsOn(0).isEmpty());
        // 1: two columns, the left one read first and 20 points lower
        doc->pages.push_back(std::make_shared<Page>());
        doc->pages[1]->items = {text(QRectF(50, 120, 200, 100)), text(QRectF(300, 100, 200, 100))};
        QVERIFY(tipsOn(1).isEmpty());
        // 2: right read first, then left, then the one below: the right one is the one out of place
        doc->pages.push_back(std::make_shared<Page>());
        auto right = text(QRectF(300, 100, 200, 40)), left = text(QRectF(50, 100, 200, 40)), below = text(QRectF(50, 300, 200, 40));
        doc->pages[2]->items = {right, left, below};
        QCOMPARE(tipsOn(2), QStringList{right->id});
    }

    void theInfoPageHasItsCardsAndEditsProperties()
    {
        DeckWindow w;
        Quiet quiet(w);
        w.show();
        w.showFileScreen(QStringLiteral("info"));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen);
        QCOMPARE(screen->currentPage(), QStringLiteral("info"));
        QWidget *page = screen->findChild<QWidget *>(QStringLiteral("infoPage"));
        QVERIFY(page);
        for (const char *name : {"infoMarkFinal", "infoAlwaysReadOnly", "infoEncrypt", "infoInspect", "infoVersions", "infoCustom", "infoShowFolder", "infoCopyPath"})
            QVERIFY2(page->findChild<QWidget *>(QString::fromLatin1(name)), name);
        QVERIFY(page->findChild<QWidget *>(QStringLiteral("infoAccessibility")));
        QVERIFY(!page->findChild<QPushButton *>(QStringLiteral("infoCopyPath"))->isEnabled());   // (nothing saved yet)
        {   // (Open File Location and Copy Path are both grey for a file that has no place yet.)
            auto *where = page->findChild<QPushButton *>(QStringLiteral("infoShowFolder"));
            QVERIFY(where);
            QCOMPARE(where->text(), QStringLiteral("Open File Location"));
            QVERIFY(!where->isEnabled());
            QVERIFY(!page->findChild<QPushButton *>(QStringLiteral("infoCopyPath"))->isEnabled());
        }
        auto *title = page->findChild<QLineEdit *>(QStringLiteral("infoTitle"));
        QVERIFY(title);
        title->setText(QStringLiteral("From the page"));
        Q_EMIT title->editingFinished();
        QCOMPARE(w.editor()->doc()->props.title, QStringLiteral("From the page"));
        QVERIFY(w.editor()->isModified());
        w.hideFileScreen();
    }
    // Pack and Go saves the presentation with the movie and sound it links to, their links moved inside the package, so that it opens from the new folder with nothing missing.
    void packAndGoTakesLinkedMediaAndMovesTheLinks()
    {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("elsewhere"))));
        const QString movie = dir.filePath(QStringLiteral("elsewhere/clip.mp4")), sound = dir.filePath(QStringLiteral("elsewhere/tune.wav"));
        for (const QString &f : {movie, sound}) {
            QFile file(f);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("not really media");
        }
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        Document *d = w.editor()->doc();
        QImage poster(160, 90, QImage::Format_RGB32);
        poster.fill(QColor(30, 90, 160));
        for (const auto &[kind, file] : {std::pair<QString, QString>{QStringLiteral("video"), movie}, {QStringLiteral("audio"), sound}}) {
            auto base = deck::newMediaPicture(*d, *d->pages[0], QByteArray("x"), QFileInfo(file).fileName(), poster, 1000);
            QVERIFY(base);
            auto linked = std::make_shared<PictureItem>();
            linked->rect = QRectF(60, 60, 200, 120);
            linked->imgRect = QRectF(0, 0, 200, 120);
            linked->imageId = base->imageId;
            linked->mediaKind = kind;
            linked->mediaLink = file;
            d->pages[0]->items.push_back(linked);
        }
        QDir().mkpath(dir.filePath(QStringLiteral("dest")));
        const jp::PackReport report = w.packAndGoTo(dir.filePath(QStringLiteral("dest")), jp::PackMode::Folder);
        QVERIFY2(report.ok, qPrintable(report.error));
        QCOMPARE(report.packed(), 2);
        QCOMPARE(fileBytes(report.path + QStringLiteral("/linked/clip.mp4")), QByteArray("not really media"));
        QVERIFY(QFileInfo(report.path + QStringLiteral("/linked/tune.wav")).isFile());
        const QString copy = report.path + QLatin1Char('/') + w.editor()->displayName() + QStringLiteral(".pptx");
        const QVector<jp::PackLink> links = jp::OpcPackSource::linksOf(fileBytes(copy));
        QCOMPARE(links.size(), 2);
        for (const jp::PackLink &l : links) {
            QVERIFY2(l.target.startsWith(QLatin1String("linked/")), qPrintable(l.target));
            QVERIFY2(QFileInfo(report.path + QLatin1Char('/') + l.target).isFile(), qPrintable(l.target));
        }
        // every relationship of the packed file is inside it or external, and it opens with nothing said (no repair)
        int external = 0;
        QCOMPARE(packedcheck::problemsOf(fileBytes(copy), &external), QString());
        QVERIFY(external >= 2);
        // opened from the folder: the media are the ones beside it
        DeckWindow v;
        Quiet quietV(v);
        QVERIFY(v.openFile(copy));
        QVERIFY2(quietV.said.isEmpty(), qPrintable(quietV.said.join(QLatin1Char('|'))));
        int linkedMedia = 0;
        for (const auto &item : v.editor()->doc()->pages[0]->items)
            if (auto *pic = dynamic_cast<PictureItem *>(item.get()); pic && !pic->mediaLink.isEmpty()) {
                ++linkedMedia;
                QVERIFY2(pic->mediaLink.startsWith(QLatin1String("linked/")), qPrintable(pic->mediaLink));
            }
        QCOMPARE(linkedMedia, 2);
    }
    // A presentation protected with an empty stored password (the one every program knows is then the lock) is packed protected still, not left open.
    void aPackedCopyOfAFileWithAnEmptyStoredPasswordStaysProtected()
    {
        QTemporaryDir dir;
        DeckWindow w;
        Quiet quiet(w);
        w.editor()->setDocument(sample());
        setNewPasswordStandIn([](bool, QString *password) {
            password->clear();
            return NewPasswordChoice::Set;
        });
        w.encryptWithPassword();
        setNewPasswordStandIn(nullptr);
        QVERIFY(w.isPasswordProtected());
        const jp::PackReport zip = w.packAndGoTo(dir.filePath(QStringLiteral("pack.zip")), jp::PackMode::Zip);
        QVERIFY2(zip.ok, qPrintable(zip.error));
        QMap<QString, QByteArray> entries;
        QVERIFY(jp::readZip(fileBytes(dir.filePath(QStringLiteral("pack.zip"))), entries));
        const QString name = w.editor()->displayName() + QStringLiteral(".pptx");
        QVERIFY(entries.contains(name));
        QVERIFY(entries.value(name).startsWith(kCompound));
    }
    // A picture of the Export page with the two Pack and Go cards (only with JO_SHOT_DIR set: it makes the program's style the new one for the rest of the process).
    void packAndGoPageScreenshot()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        w.showFileScreen(QStringLiteral("export"));
        QTRY_VERIFY(w.findChild<QAbstractButton *>(QStringLiteral("packAndGoZip")) && w.findChild<QAbstractButton *>(QStringLiteral("packAndGoZip"))->isVisible());
        QVERIFY(w.grab().save(dir + QStringLiteral("/deck-pack-and-go.png")));
    }
};

JP_TEST_CLASS(DeckInfoTests)
#include "tst_deck_info.moc"
