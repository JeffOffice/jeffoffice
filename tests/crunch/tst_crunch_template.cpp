// A template file opens as a new workbook with no file of its own, never as the template: Save asks for a name, and the template on disk is never written. Every template is
// made here (by the program's own writers, or by changing the type of a workbook made here), in a temporary folder.
#include "../crashhelper.h"
#include "app/crunchwindow.h"
#include "app/filetasks.h"
#include "app/otherformats.h"
#include "app/recovery.h"
#include "app/settings.h"
#include "../isolatesettings.h"
#include "../restorerecent.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "io/zip.h"
#include "savedok.h"
#include "testrunner.h"

#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QtTest>

using namespace jp;
using namespace crunchtest;

class CrunchTemplateTests : public QObject {
    Q_OBJECT

    static QByteArray fileBytes(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    // The workbook of editBook() with the type of its main part changed (a template, or a macro-enabled one).
    static QByteArray withMainType(const QString &type)
    {
        QMap<QString, QByteArray> parts;
        readZip(editBook(), parts);
        parts[QStringLiteral("[Content_Types].xml")].replace("spreadsheetml.sheet.main+xml", type.toUtf8());
        ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        return z.finish();
    }

    // A template file of the kind, in the folder, with an old modification time (so that a write shows).
    static QString makeTemplate(EditWindow &e, const QString &kind)
    {
        const QString path = e.folder.dir.filePath(QStringLiteral("model.") + kind);
        if (kind == QLatin1String("xltx")) e.folder.write(QStringLiteral("model.xltx"), withMainType(QStringLiteral("spreadsheetml.template.main+xml")));
        else if (kind == QLatin1String("xltm")) e.folder.write(QStringLiteral("model.xltm"), withMainType(QStringLiteral("ms-excel.template.macroEnabled.main+xml")));
        else {
            // (the older binary kind and the open document kind are written by the program: a copy of a workbook, under the name of the kind)
            Window source;
            const QString from = e.folder.write(QStringLiteral("source.xlsx"), editBook());
            if (!source.open(from)) return QString();
            const QString copy = e.folder.dir.filePath(kind == QLatin1String("xlt") ? QStringLiteral("made.xls") : QStringLiteral("model.ots"));
            if (!source.w.saveAs(copy, true) || !QTest::qWaitFor([&] { return !source.w.isSaving(); }, 60000) || !QFileInfo::exists(copy)) return QString();
            if (kind == QLatin1String("xlt") && !QFile::rename(copy, path)) return QString();
            source.w.setWindowModified(false);
        }
        QFile f(path);
        if (!f.open(QIODevice::ReadWrite) || !f.setFileTime(QDateTime(QDate(2001, 2, 3), QTime(4, 5, 6), QTimeZone::UTC), QFileDevice::FileModificationTime)) return QString();
        return path;
    }

private Q_SLOTS:
    void theOpenWindowListsEveryTemplateKindTheReadersTake()
    {
        jptest::RecentGuard recentGuard;
        // (whole entries: "*.xlt" is a part of "*.xltx" and "*.xltm", so a look for the text alone would find it in the others)
        const QStringList entries = crunch::openFilter().split(QRegularExpression(QStringLiteral("[\\s();]+")), Qt::SkipEmptyParts);
        for (const char *kind : {"*.xlt", "*.xltx", "*.xltm", "*.ots"}) QVERIFY2(entries.contains(QLatin1String(kind)), kind);
    }

    void aTemplateOpensAsANewWorkbookAndTheTemplateIsNeverWritten_data()
    {
        QTest::addColumn<QString>("kind");
        for (const char *k : {"xltx", "xltm", "xlt", "ots"}) QTest::newRow(k) << QString::fromLatin1(k);
    }
    void aTemplateOpensAsANewWorkbookAndTheTemplateIsNeverWritten()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(QString, kind);
        EditWindow e;
        const QString path = makeTemplate(e, kind);
        QVERIFY(!path.isEmpty());
        const QStringList recentBefore = Settings::get().recentFiles();
        const QByteArray before = fileBytes(path);
        const QDateTime stamp = QFileInfo(path).lastModified();
        QVERIFY(e.win.open(path));
        // a new workbook: no file, a name of a new one, open for changes, and its cells
        QVERIFY2(e.win.w.filePath().isEmpty(), qPrintable(e.win.w.filePath()));
        QVERIFY2(!e.win.w.windowTitle().contains(QLatin1String("model.") + kind), qPrintable(e.win.w.windowTitle()));
        QVERIFY(!e.win.w.isReadOnly());
        e.path = path;
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
        // the template does not come back as a file to open again
        QVERIFY(Settings::get().recentFiles() == recentBefore);
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("42"));
        QVERIFY(e.settle());
        // Save asks for a name, and starts on a workbook, not a template
        QString offered;
        const QString target = e.folder.dir.filePath(QStringLiteral("elsewhere.xlsx"));
        e.win.w.setSavePicker([&](const QString &start, const QString &) {
            offered = start;
            return target;
        });
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        e.win.w.save();
        QVERIFY2(!offered.isEmpty(), "Save did not ask for a name");
        const QString offeredEnding = QFileInfo(offered).suffix().toLower();
        QVERIFY2(offeredEnding == QLatin1String("xlsx") || offeredEnding == QLatin1String("xlsm"), qPrintable(offered));
        QVERIFY(!offered.contains(QLatin1String("model.") + kind));
        QVERIFY(savedOk(saved));
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
        e.win.w.setSavePicker({});
        QVERIFY(QFileInfo::exists(target));
        // the template: the same bytes, the same time
        QVERIFY(fileBytes(path) == before);
        QCOMPARE(QFileInfo(path).lastModified(), stamp);
        QVERIFY(!Settings::get().recentFiles().contains(path));
    }

    // A person who wants the template itself changes it by saving the new workbook as a template over it (the choice is the person's, in the file window).
    void aNewWorkbookFromATemplateCanBeSavedAsATemplateOverTheOldOne()
    {
        jptest::RecentGuard recentGuard;
        EditWindow e;
        const QString path = makeTemplate(e, QStringLiteral("xltx"));
        QVERIFY(!path.isEmpty());
        QVERIFY(e.win.open(path));
        e.path = path;
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("77"));
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(path));
        QVERIFY(savedOk(saved));
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
        Window again;
        QVERIFY(again.open(path));
        QCOMPARE(again.w.filePath(), QString());
    }

    // A link is a template when the name given or the file it comes to is: Save can never write the template through it.
    void aLinkToATemplateOpensAsANewWorkbookAndSaveNeverWritesTheTemplate_data()
    {
        QTest::addColumn<bool>("templateIsTheTarget");
        QTest::newRow("a plain name linked to a template") << true;
        QTest::newRow("a template name linked to a plain workbook") << false;
    }
    void aLinkToATemplateOpensAsANewWorkbookAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(bool, templateIsTheTarget);
        EditWindow e;
        const QString targetPath = templateIsTheTarget ? makeTemplate(e, QStringLiteral("xltx")) : e.folder.write(QStringLiteral("plain.xlsx"), editBook());
        QVERIFY(!targetPath.isEmpty());
        const QString linkPath = e.folder.dir.filePath(templateIsTheTarget ? QStringLiteral("view.xlsx") : QStringLiteral("view.xltx"));
        if (!QFile::link(targetPath, linkPath) || !QFileInfo(linkPath).isSymLink()) QSKIP("this system makes no symbolic link here");   // (on Windows QFile::link makes a shortcut, which is not one)
        const QByteArray before = fileBytes(targetPath);
        QVERIFY(e.win.open(linkPath));
        QVERIFY2(e.win.w.filePath().isEmpty(), qPrintable(e.win.w.filePath()));
        QVERIFY(!Settings::get().recentFiles().contains(linkPath));
        e.path = linkPath;
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("42"));
        QVERIFY(e.settle());
        QString offered;
        const QString target = e.folder.dir.filePath(QStringLiteral("mine.xlsx"));
        e.win.w.setSavePicker([&](const QString &start, const QString &) {
            offered = start;
            return target;
        });
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        e.win.w.save();
        QVERIFY2(!offered.isEmpty(), "Save did not ask for a name");
        QVERIFY(savedOk(saved));
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
        e.win.w.setSavePicker({});
        QVERIFY(QFileInfo::exists(target));
        QVERIFY(fileBytes(targetPath) == before);
    }

    // The place a file is kept does not make it a template here: a workbook in My Templates opens as itself.
    void aWorkbookInMyTemplatesOpensAsItself()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString folder = myTemplatesFolder();
        QDir(folder).removeRecursively();
        QVERIFY(QDir().mkpath(folder));
        const auto cleanFolder = qScopeGuard([&] { QDir(folder).removeRecursively(); });
        const QString path = folder + QStringLiteral("/kept.xlsx");
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(editBook()) > 0);
        }
        Window w;
        QVERIFY(w.open(path));
        QCOMPARE(w.w.filePath(), path);
        QVERIFY(Settings::get().recentFiles().contains(path));
    }

    // Saving to a template name does not put the template in Recent, as opening it does not.
    void savingToATemplateNameDoesNotKeepItInRecent_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("asCopy");
        QTest::newRow("save as a template") << QStringLiteral("made.xltx") << false;
        QTest::newRow("save a copy as a template") << QStringLiteral("made.xltx") << true;
    }
    void savingToATemplateNameDoesNotKeepItInRecent()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(QString, name);
        QFETCH(bool, asCopy);
        EditWindow e;
        // (a workbook made from a template is a template, and keeps that kind when saved as one)
        const QString made = makeTemplate(e, QStringLiteral("xltx"));
        QVERIFY(!made.isEmpty());
        QVERIFY(e.win.open(made));
        const QString path = e.folder.dir.filePath(name);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);   // (a copy of another kind does not say "saved": the window is not the file)
        QVERIFY(e.win.w.saveAs(path, asCopy));
        if (asCopy) QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 60000);
        else QVERIFY(savedOk(saved));
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path) && !e.win.w.isSaving(), 60000);
        QVERIFY(!Settings::get().recentFiles().contains(path));
    }

    // Save on a template that was opened for reading is not offered the template's own name: it starts on a new name.
    void saveOnATemplateOpenedForReadingOffersANewName()
    {
        jptest::RecentGuard recentGuard;
        EditWindow e;
        const QString path = makeTemplate(e, QStringLiteral("xltx"));
        QVERIFY(!path.isEmpty());
        const QByteArray before = fileBytes(path);
        QVERIFY(e.win.open(path, OpenHow::ReadOnly));
        QVERIFY(e.win.w.isReadOnly());
        QString offered;
        e.win.w.setSavePicker([&](const QString &start, const QString &) {
            offered = start;
            return QString();
        });
        e.win.w.save();
        e.win.w.setSavePicker({});
        QVERIFY(!offered.isEmpty());
        QVERIFY2(!sameFile(offered, path) && QFileInfo(offered).completeBaseName() != QFileInfo(path).completeBaseName(), qPrintable(offered));
        QVERIFY(fileBytes(path) == before);
    }

    // The helper run of the test below (it does nothing otherwise): opens the template, changes it, keeps the copy it makes of the unsaved workbook, and ends with no clean exit.
    void crashHelper()
    {
        if (!jptest::isCrashHelper()) QSKIP("started by the test that needs it");
        recovery::setRoot(jptest::crashEnv(jptest::kCrashRoot));
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        EditWindow e;
        QVERIFY(e.win.open(jptest::crashEnv(jptest::kCrashFile)));
        QVERIFY(e.win.w.filePath().isEmpty());   // (a new workbook made from the template: no file of its own)
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("42"));
        QVERIFY(e.settle());
        QSignalSpy written(&e.win.w, &CrunchWindow::recoveryWritten);
        e.win.w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
        jptest::endWithoutCleanExit();
    }
    // After a crash the copy kept of a workbook made from a template comes back as a new workbook, and Save never writes the template.
    void aWorkbookMadeFromATemplateIsRecoveredAfterACrashAndSaveNeverWritesTheTemplate_data()
    {
        QTest::addColumn<QString>("kind");
        for (const char *k : {"xltx", "xlt"}) QTest::newRow(k) << QString::fromLatin1(k);
    }
    void aWorkbookMadeFromATemplateIsRecoveredAfterACrashAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        QFETCH(QString, kind);
        EditWindow e;
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString templatePath = makeTemplate(e, kind);
        QVERIFY(!templatePath.isEmpty());
        const QByteArray before = fileBytes(templatePath);
        QString why;
        QVERIFY2(jptest::runCrashHelper({QStringLiteral("--class"), QStringLiteral("CrunchTemplateTests"), QStringLiteral("crashHelper")}, root.path(), templatePath, &why), qPrintable(why));
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        const auto restore = qScopeGuard([] {
            recovery::setRoot(QString());
            recovery::setCopySuffix(QStringLiteral(".jpub"));
        });
        const QVector<recovery::Recovered> orphans = recovery::orphans();
        QCOMPARE(orphans.size(), 1);
        Window host;
        QVERIFY(host.w.newBlank());
        QSignalSpy loaded(&host.w, &CrunchWindow::loadFinished);
        QString err;
        QVERIFY2(host.w.openRecovered(orphans.first(), &err), qPrintable(err));
        QTRY_VERIFY_WITH_TIMEOUT(loaded.count() > 0, 60000);
        QTRY_VERIFY_WITH_TIMEOUT(!host.w.isCalculating(), 60000);
        QVERIFY2(host.w.filePath().isEmpty(), qPrintable(host.w.filePath()));
        QString offered;
        const QString target = e.folder.dir.filePath(QStringLiteral("saved.xlsx"));
        host.w.setSavePicker([&](const QString &start, const QString &) {
            offered = start;
            return target;
        });
        QSignalSpy saved(&host.w, &CrunchWindow::saved);
        host.w.save();
        QVERIFY2(!offered.isEmpty(), "Save did not ask for a name");
        QVERIFY2(!isTemplateFileName(offered) && QFileInfo(offered).fileName() != QFileInfo(templatePath).fileName(), qPrintable(offered));
        QVERIFY(savedOk(saved));
        QTRY_VERIFY_WITH_TIMEOUT(!host.w.isSaving(), 60000);
        host.w.setSavePicker({});
        QVERIFY(fileBytes(templatePath) == before);
        recovery::discard(orphans.first());
    }

    // The older binary template (the kind that is never written) cannot be saved over by name either.
    void anOlderBinaryTemplateIsNotWrittenEvenByItsOwnName()
    {
        jptest::RecentGuard recentGuard;
        EditWindow e;
        const QString path = makeTemplate(e, QStringLiteral("xlt"));
        QVERIFY(!path.isEmpty());
        const QByteArray before = fileBytes(path);
        QVERIFY(e.win.open(path));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return path; });
        e.win.w.save();
        e.win.w.setSavePicker({});
        QVERIFY(fileBytes(path) == before);
        QVERIFY(!e.win.told.isEmpty());
    }
};

JP_TEST_CLASS(CrunchTemplateTests)
#include "tst_crunch_template.moc"
