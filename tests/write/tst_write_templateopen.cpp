// JeffWrite: a template file opens as a new document that has no file of its own, never as the template: Save asks for a name, and the template on disk is never written.
// Every template is made here by the program's own writer.
#include "../crashhelper.h"
#include "../isolatesettings.h"
#include "app/filetasks.h"
#include "app/recovery.h"
#include "app/settings.h"
#include "../restorerecent.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"

#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>

using namespace jp;

namespace {

QByteArray fileBytes(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

struct Quiet {
    explicit Quiet(WriteWindow &w) { w.setNotifier([this](const QString &, const QString &text) { said << text; }); }
    QStringList said;
};

} // namespace

class WriteTemplateOpenTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    // Save As on a document never saved offers its first line with words as the name (the default name when there is none, or it can't be a name); a saved file keeps its own.
    void saveAsOffersTheFirstWordsAsTheName_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");
        QTest::newRow("heading") << QStringLiteral("Quarterly Report\nBody text") << QStringLiteral("Quarterly Report");
        QTest::newRow("blank lines first") << QStringLiteral("\n  \nSecond line") << QStringLiteral("Second line");
        QTest::newRow("cleaned") << QStringLiteral("Q3: Plan / Draft?") << QStringLiteral("Q3 Plan Draft");
        QTest::newRow("empty") << QString() << QString();
        QTest::newRow("unusable") << QStringLiteral("***\nReal words") << QString();
        QTest::newRow("reserved") << QStringLiteral("PRN") << QString();
    }
    void saveAsOffersTheFirstWordsAsTheName()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        WriteWindow w;
        const QString untitled = w.displayName();
        QVERIFY(untitled.startsWith(QLatin1String("Document")));
        w.document()->story()->setPlainText(text);
        QString suggested;
        w.setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return QString();   // (the person cancels)
        });
        QVERIFY(!w.saveAs());
        QCOMPARE(QFileInfo(suggested).completeBaseName(), expected.isEmpty() ? untitled : expected);
        QCOMPARE(w.displayName(), untitled);   // (the title is not what Save As offered)
        w.document()->setModified(false);
    }

    void aSavedDocumentKeepsItsOwnNameInSaveAs()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("kept.docx"));
        {
            WriteWindow first;
            first.document()->story()->setPlainText(QStringLiteral("First words"));
            first.setSavePathChooser([&](const QString &, const QString &) { return path; });
            QVERIFY(first.saveAs());
            QVERIFY(QFileInfo::exists(path));
            first.document()->setModified(false);
        }
        WriteWindow w;
        QVERIFY(w.openFile(path));
        w.document()->story()->setPlainText(QStringLiteral("Other words"));
        QString suggested;
        w.setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return QString();
        });
        QVERIFY(!w.saveAs());
        QCOMPARE(QFileInfo(suggested).completeBaseName(), QStringLiteral("kept"));
        w.document()->setModified(false);
    }

    void aTemplateOpensAsANewDocumentAndTheTemplateIsNeverWritten_data()
    {
        QTest::addColumn<QString>("ending");
        for (const char *e : {"dotx", "dotm", "ott"}) QTest::newRow(e) << QString::fromLatin1(e);
    }
    void aTemplateOpensAsANewDocumentAndTheTemplateIsNeverWritten()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(QString, ending);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("letter.") + ending);
        {
            WriteWindow maker;
            Quiet quiet(maker);
            QVERIFY(maker.saveTo(templatePath, true));
        }
        QVERIFY(QFileInfo(templatePath).size() > 0);
        {
            QFile stamped(templatePath);
            QVERIFY(stamped.open(QIODevice::ReadWrite) && stamped.setFileTime(QDateTime(QDate(2001, 2, 3), QTime(4, 5, 6), QTimeZone::UTC), QFileDevice::FileModificationTime));
        }
        const QStringList recentBefore = Settings::get().recentFiles();
        const QByteArray before = fileBytes(templatePath);
        const QDateTime stamp = QFileInfo(templatePath).lastModified();
        {
            WriteWindow w;
            Quiet quiet(w);
            QVERIFY(w.openFile(templatePath));
            QVERIFY2(w.filePath().isEmpty(), qPrintable(w.filePath()));
            QVERIFY(!w.isReadOnly());
            QVERIFY(w.isModified());
            QVERIFY2(!w.windowTitle().contains(QLatin1String("letter.") + ending), qPrintable(w.windowTitle()));
            QVERIFY(Settings::get().recentFiles() == recentBefore);
            // Save asks for a name and starts on a document, not a template
            QString suggested, filter;
            const QString target = dir.filePath(QStringLiteral("mine.docx"));
            w.setSavePathChooser([&](const QString &s, const QString &f) {
                suggested = s;
                filter = f;
                return target;
            });
            QVERIFY(w.save());
            QVERIFY(!suggested.isEmpty());
            QVERIFY2(QFileInfo(suggested).suffix() == QLatin1String("docx") || QFileInfo(suggested).suffix() == QLatin1String("odt"), qPrintable(suggested));
            QVERIFY(QFileInfo::exists(target));
            QCOMPARE(w.filePath(), target);
        }
        QVERIFY(fileBytes(templatePath) == before);
        QCOMPARE(QFileInfo(templatePath).lastModified(), stamp);
        QVERIFY(!Settings::get().recentFiles().contains(templatePath));
    }

    // The helper run of the test below (it does nothing otherwise): opens the template, keeps the copy it makes of the unsaved document, and ends with no clean exit.
    void crashHelper()
    {
        if (!jptest::isCrashHelper()) QSKIP("started by the test that needs it");
        recovery::setRoot(jptest::crashEnv(jptest::kCrashRoot));
        recovery::setCopySuffix(QStringLiteral(".docx"));
        WriteWindow w;
        Quiet quiet(w);
        QVERIFY(w.openFile(jptest::crashEnv(jptest::kCrashFile)));
        QVERIFY(w.filePath().isEmpty());   // (a new document made from the template: no file of its own)
        w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty() && QFileInfo::exists(w.recoveryCopy()), 60000);
        jptest::endWithoutCleanExit();
    }
    // After a crash the copy kept of a document made from a template comes back as a new document, and Save never writes the template.
    void aDocumentMadeFromATemplateIsRecoveredAfterACrashAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir, root;
        QVERIFY(dir.isValid() && root.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("letter.dotx"));
        {
            WriteWindow maker;
            Quiet quiet(maker);
            QVERIFY(maker.saveTo(templatePath, true));
        }
        const QByteArray before = fileBytes(templatePath);
        QString why;
        QVERIFY2(jptest::runCrashHelper({QStringLiteral("crashHelper")}, root.path(), templatePath, &why), qPrintable(why));
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".docx"));
        const auto restore = qScopeGuard([] {
            recovery::setRoot(QString());
            recovery::setCopySuffix(QStringLiteral(".jpub"));
        });
        const QVector<recovery::Recovered> orphans = recovery::orphans();
        QCOMPARE(orphans.size(), 1);
        WriteWindow host;
        Quiet quietHost(host);
        WriteWindow *recovered = host.openRecovered(orphans.first());
        QVERIFY(recovered);
        const QPointer<WriteWindow> guard(recovered);
        Quiet quietRecovered(*recovered);
        QVERIFY2(recovered->filePath().isEmpty(), qPrintable(recovered->filePath()));
        QString suggested;
        const QString target = dir.filePath(QStringLiteral("saved.docx"));
        recovered->setSavePathChooser([&](const QString &s, const QString &) {
            suggested = s;
            return target;
        });
        QVERIFY(recovered->save());
        QVERIFY(!suggested.isEmpty());
        QVERIFY2(!isTemplateFileName(suggested) && QFileInfo(suggested).fileName() != QFileInfo(templatePath).fileName(), qPrintable(suggested));
        QCOMPARE(recovered->filePath(), target);
        QVERIFY(fileBytes(templatePath) == before);
        recovery::discard(orphans.first());
    }

    void aTemplateOpenedForReadingOnlyIsTheTemplateItself()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("letter.dotx"));
        {
            WriteWindow maker;
            Quiet quiet(maker);
            QVERIFY(maker.saveTo(templatePath, true));
        }
        WriteWindow w;
        Quiet quiet(w);
        QVERIFY(w.openFile(templatePath, OpenHow::ReadOnly));
        QCOMPARE(w.filePath(), templatePath);   // (the template itself is what is shown: not a new document made from it)
        QVERIFY(w.isReadOnly());
    }

    // A link is a template when the name given or the file it comes to is: Save can never write the template through it.
    void aLinkToATemplateOpensAsANewDocumentAndSaveNeverWritesTheTemplate_data()
    {
        QTest::addColumn<bool>("templateIsTheTarget");
        QTest::newRow("a plain name linked to a template") << true;
        QTest::newRow("a template name linked to a plain document") << false;
    }
    void aLinkToATemplateOpensAsANewDocumentAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(bool, templateIsTheTarget);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString targetPath = dir.filePath(templateIsTheTarget ? QStringLiteral("letter.dotx") : QStringLiteral("plain.docx"));
        const QString linkPath = dir.filePath(templateIsTheTarget ? QStringLiteral("view.docx") : QStringLiteral("view.dotx"));
        {
            WriteWindow maker;
            Quiet quiet(maker);
            QVERIFY(maker.saveTo(targetPath, true));
        }
        if (!QFile::link(targetPath, linkPath) || !QFileInfo(linkPath).isSymLink()) QSKIP("this system makes no symbolic link here");   // (on Windows QFile::link makes a shortcut, which is not one)
        const QByteArray before = fileBytes(targetPath);
        {
            WriteWindow w;
            Quiet quiet(w);
            QVERIFY(w.openFile(linkPath));
            QVERIFY2(w.filePath().isEmpty(), qPrintable(w.filePath()));
            QVERIFY(!Settings::get().recentFiles().contains(linkPath));
            QString suggested;
            const QString target = dir.filePath(QStringLiteral("mine.docx"));
            w.setSavePathChooser([&](const QString &s, const QString &) {
                suggested = s;
                return target;
            });
            QVERIFY(w.save());
            QVERIFY(!suggested.isEmpty());
            QCOMPARE(w.filePath(), target);
        }
        QVERIFY(fileBytes(targetPath) == before);
    }

    // The place a file is kept does not make it a template here: a document in My Templates opens as itself.
    void aDocumentInMyTemplatesOpensAsItself()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString folder = myTemplatesFolder();
        QDir(folder).removeRecursively();
        QVERIFY(QDir().mkpath(folder));
        const auto cleanFolder = qScopeGuard([&] { QDir(folder).removeRecursively(); });
        const QString path = folder + QStringLiteral("/kept.docx");
        {
            WriteWindow maker;
            Quiet quiet(maker);
            QVERIFY(maker.saveTo(path, true));
        }
        WriteWindow w;
        Quiet quiet(w);
        QVERIFY(w.openFile(path));
        QCOMPARE(w.filePath(), path);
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
        const QString path = dir.filePath(QStringLiteral("made.dotx"));
        WriteWindow w;
        Quiet quiet(w);
        QVERIFY(w.saveTo(path, asCopy));
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!Settings::get().recentFiles().contains(path));
    }
};

QTEST_MAIN(WriteTemplateOpenTests)
#include "tst_write_templateopen.moc"
