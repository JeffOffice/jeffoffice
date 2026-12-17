// JeffDeck: a template file opens as a new presentation that has no file of its own, never as the template: Save asks for a name, and the template on disk is never written.
// Every template is made here by the program's own writer.
#include "../crashhelper.h"
#include "deckhelpers.h"
#include "app/filetasks.h"
#include "app/recovery.h"
#include "app/settings.h"
#include "../isolatesettings.h"
#include "../restorerecent.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QScopeGuard>
#include <QTemporaryDir>

class DeckTemplateOpenTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // Save As on a presentation never saved offers the words of its first slide's title as the name (the default name when there are none, or they can't be a name); a saved file keeps its own.
    void saveAsOffersTheFirstTitleAsTheName_data()
    {
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("expected");
        QTest::newRow("title") << QStringLiteral("Budget Plan 2027") << QStringLiteral("Budget Plan 2027");
        QTest::newRow("cleaned") << QStringLiteral("Q3: Plan / Draft?") << QStringLiteral("Q3 Plan Draft");
        QTest::newRow("empty") << QString() << QStringLiteral("Presentation1");
        QTest::newRow("unusable") << QStringLiteral("???") << QStringLiteral("Presentation1");
        QTest::newRow("reserved") << QStringLiteral("CON") << QStringLiteral("Presentation1");
    }
    void saveAsOffersTheFirstTitleAsTheName()
    {
        QFETCH(QString, title);
        QFETCH(QString, expected);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        fillSlides(w, {title});
        QString suggested;
        w.setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return QString();   // (the person cancels)
        });
        QVERIFY(!w.saveAs());
        QCOMPARE(QFileInfo(suggested).completeBaseName(), expected);
        w.editor()->markSaved();
    }

    // The second new presentation of a run is offered its title as the first is.
    void aSecondNewPresentationIsOfferedItsTitleToo()
    {
        DeckWindow first;
        DeckWindow second;
        fillSlides(first, {QStringLiteral("First Deck")});
        fillSlides(second, {QStringLiteral("Second Deck")});
        QString suggested;
        second.setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return QString();
        });
        QVERIFY(!second.saveAs());
        QCOMPARE(QFileInfo(suggested).completeBaseName(), QStringLiteral("Second Deck"));
        first.editor()->markSaved();
        second.editor()->markSaved();
    }

    void aSavedPresentationKeepsItsOwnNameInSaveAs()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("kept.pptx"));
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, path, &err), qPrintable(err));
        DeckWindow w;
        QVERIFY(w.openFile(path));
        fillSlides(w, {QStringLiteral("Another Name")});
        QString suggested;
        w.setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return QString();
        });
        QVERIFY(!w.saveAs());
        QCOMPARE(QFileInfo(suggested).completeBaseName(), QStringLiteral("kept"));
        w.editor()->markSaved();
    }

    void aTemplateOpensAsANewPresentationAndTheTemplateIsNeverWritten_data()
    {
        QTest::addColumn<QString>("ending");
        for (const char *e : {"potx", "otp", "potm"}) QTest::newRow(e) << QString::fromLatin1(e);
    }
    void aTemplateOpensAsANewPresentationAndTheTemplateIsNeverWritten()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(QString, ending);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("look.") + ending);
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, templatePath, &err), qPrintable(err));
        {
            QFile stamped(templatePath);
            QVERIFY(stamped.open(QIODevice::ReadWrite) && stamped.setFileTime(QDateTime(QDate(2001, 2, 3), QTime(4, 5, 6), QTimeZone::UTC), QFileDevice::FileModificationTime));
        }
        const QStringList recentBefore = Settings::get().recentFiles();
        const QByteArray before = fileBytes(templatePath);
        const QDateTime stamp = QFileInfo(templatePath).lastModified();
        {
            DeckWindow w;
            QVERIFY(w.openFile(templatePath));
            // a new presentation: no file, not read-only, a name of a new one, unsaved
            QVERIFY2(w.editor()->filePath().isEmpty(), qPrintable(w.editor()->filePath()));
            QVERIFY(!w.isReadOnly());
            QVERIFY(w.editor()->isModified());
            QVERIFY2(!w.windowTitle().contains(QLatin1String("look.") + ending), qPrintable(w.windowTitle()));
            // the template is not in Recent
            QVERIFY(Settings::get().recentFiles() == recentBefore);
            w.newSlide();
            // Save asks for a name and starts on a presentation, not a template
            QString suggested, filter;
            w.setSavePathChooser([&](const QString &s, const QString &f) {
                suggested = s;
                filter = f;
                return dir.filePath(QStringLiteral("deck.pptx"));
            });
            QVERIFY(w.save());
            QVERIFY(!suggested.isEmpty());
            QVERIFY2(QFileInfo(suggested).suffix() == QLatin1String("pptx") || QFileInfo(suggested).suffix() == QLatin1String("odp") || QFileInfo(suggested).suffix() == QLatin1String("pptm"), qPrintable(suggested));
            QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("deck.pptx"))));
            QCOMPARE(w.editor()->filePath(), dir.filePath(QStringLiteral("deck.pptx")));
            w.editor()->markSaved();
        }
        QVERIFY(fileBytes(templatePath) == before);
        QCOMPARE(QFileInfo(templatePath).lastModified(), stamp);
        QVERIFY(!Settings::get().recentFiles().contains(templatePath));
    }

    // The helper run of the test below (it does nothing otherwise): opens the template, changes it, keeps the copy it makes of the unsaved presentation, and ends with no clean exit.
    void crashHelper()
    {
        if (!jptest::isCrashHelper()) QSKIP("started by the test that needs it");
        recovery::setRoot(jptest::crashEnv(jptest::kCrashRoot));
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        DeckWindow w;
        QVERIFY(w.openFile(jptest::crashEnv(jptest::kCrashFile)));
        QVERIFY(w.editor()->filePath().isEmpty());   // (a new presentation made from the template: no file of its own)
        w.newSlide();
        w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty(), 60000);
        jptest::endWithoutCleanExit();
    }
    // After a crash the copy kept of a presentation made from a template comes back as a new presentation, and Save never writes the template.
    void aPresentationMadeFromATemplateIsRecoveredAfterACrashAndSaveNeverWritesTheTemplate_data()
    {
        QTest::addColumn<QString>("ending");
        for (const char *e : {"potx", "otp"}) QTest::newRow(e) << QString::fromLatin1(e);
    }
    void aPresentationMadeFromATemplateIsRecoveredAfterACrashAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(QString, ending);
        QTemporaryDir dir, root;
        QVERIFY(dir.isValid() && root.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("look.") + ending);
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, templatePath, &err), qPrintable(err));
        const QByteArray before = fileBytes(templatePath);
        QString why;
        QVERIFY2(jptest::runCrashHelper({QStringLiteral("--class"), QStringLiteral("DeckTemplateOpenTests"), QStringLiteral("crashHelper")}, root.path(), templatePath, &why), qPrintable(why));
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        const auto restore = qScopeGuard([] {
            recovery::setRoot(QString());
            recovery::setCopySuffix(QStringLiteral(".jpub"));
        });
        const QVector<recovery::Recovered> orphans = recovery::orphans();
        QCOMPARE(orphans.size(), 1);
        DeckWindow host;
        DeckWindow *recovered = host.openRecovered(orphans.first());
        QVERIFY(recovered);
        QVERIFY2(recovered->editor()->filePath().isEmpty(), qPrintable(recovered->editor()->filePath()));
        QString suggested;
        const QString target = dir.filePath(QStringLiteral("saved.pptx"));
        recovered->setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return target;
        });
        QVERIFY(recovered->save());
        QVERIFY(!suggested.isEmpty());
        QVERIFY2(!isTemplateFileName(suggested) && QFileInfo(suggested).fileName() != QFileInfo(templatePath).fileName(), qPrintable(suggested));
        QCOMPARE(recovered->editor()->filePath(), target);
        recovered->editor()->markSaved();
        QVERIFY(fileBytes(templatePath) == before);
        recovery::discard(orphans.first());
    }

    // Opened for reading only, a template is itself what is shown (nothing is made from it); the way to change one is to save a new presentation over it as a template.
    void aTemplateOpenedForReadingOnlyIsTheTemplateItself()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("look.potx"));
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, templatePath, &err), qPrintable(err));
        DeckWindow w;
        QVERIFY(w.openFile(templatePath, OpenHow::ReadOnly));
        QCOMPARE(w.editor()->filePath(), templatePath);
        QVERIFY(w.isReadOnly());
    }

    // A link is a template when the name given or the file it comes to is: Save can never write the template through it.
    void aLinkToATemplateOpensAsANewPresentationAndSaveNeverWritesTheTemplate_data()
    {
        QTest::addColumn<bool>("templateIsTheTarget");
        QTest::newRow("a plain name linked to a template") << true;
        QTest::newRow("a template name linked to a plain presentation") << false;
    }
    void aLinkToATemplateOpensAsANewPresentationAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(bool, templateIsTheTarget);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString targetPath = dir.filePath(templateIsTheTarget ? QStringLiteral("look.potx") : QStringLiteral("plain.pptx"));
        const QString linkPath = dir.filePath(templateIsTheTarget ? QStringLiteral("view.pptx") : QStringLiteral("view.potx"));
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, targetPath, &err), qPrintable(err));
        if (!QFile::link(targetPath, linkPath) || !QFileInfo(linkPath).isSymLink()) QSKIP("this system makes no symbolic link here");   // (on Windows QFile::link makes a shortcut, which is not one)
        const QByteArray before = fileBytes(targetPath);
        {
            DeckWindow w;
            QVERIFY(w.openFile(linkPath));
            QVERIFY2(w.editor()->filePath().isEmpty(), qPrintable(w.editor()->filePath()));
            QVERIFY(!Settings::get().recentFiles().contains(linkPath));
            w.newSlide();
            QString suggested;
            const QString target = dir.filePath(QStringLiteral("mine.pptx"));
            w.setSavePathChooser([&](const QString &s, const QString &) {
                suggested = s;
                return target;
            });
            QVERIFY(w.save());
            QVERIFY(!suggested.isEmpty());
            QCOMPARE(w.editor()->filePath(), target);
            w.editor()->markSaved();
        }
        QVERIFY(fileBytes(targetPath) == before);
    }

    // The place a file is kept does not make it a template here: a presentation in My Templates opens as itself.
    void aPresentationInMyTemplatesOpensAsItself()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString folder = myTemplatesFolder();
        QDir(folder).removeRecursively();
        QVERIFY(QDir().mkpath(folder));
        const auto cleanFolder = qScopeGuard([&] { QDir(folder).removeRecursively(); });
        const QString path = folder + QStringLiteral("/kept.pptx");
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, path, &err), qPrintable(err));
        DeckWindow w;
        QVERIFY(w.openFile(path));
        QCOMPARE(w.editor()->filePath(), path);
        QVERIFY(Settings::get().recentFiles().contains(path));
    }

    // Saving to a template name does not put the template in Recent, as opening it does not.
    void savingToATemplateNameDoesNotKeepItInRecent_data()
    {
        QTest::addColumn<bool>("asCopy");
        QTest::newRow("save as") << false;
        QTest::newRow("save a copy") << true;
    }
    void savingToATemplateNameDoesNotKeepItInRecent()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(bool, asCopy);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("made.potx"));
        DeckWindow w;
        QVERIFY(w.saveTo(path, asCopy));
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!Settings::get().recentFiles().contains(path));
        w.editor()->markSaved();
    }

    void aNewPresentationFromATemplateCanBeSavedAsATemplateOverTheOldOne()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("look.potx"));
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, templatePath, &err), qPrintable(err));
        const QByteArray before = fileBytes(templatePath);
        DeckWindow w;
        QVERIFY(w.openFile(templatePath));
        w.newSlide();
        QVERIFY(w.saveTo(templatePath));
        QVERIFY(fileBytes(templatePath) != before);
        w.editor()->markSaved();
    }
};

JP_TEST_CLASS(DeckTemplateOpenTests)
#include "tst_deck_templateopen.moc"
