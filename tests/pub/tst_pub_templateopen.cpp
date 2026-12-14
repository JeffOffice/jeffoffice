// JeffPub: a template (a publication kept in My Templates) opens as a new publication that has no file of its own, never as the template: Save asks for a name, and the template on disk
// is never written. The template is made here by the program's own Save As.
#include "../crashhelper.h"
#include "pubhelpers.h"

#include "../isolatesettings.h"
#include "app/filedialogs.h"
#include "app/mainwindow.h"
#include "app/recovery.h"
#include "app/settings.h"
#include "../restorerecent.h"

#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QPointer>
#include <QFileInfo>
#include <QMessageBox>
#include <QTimer>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace {

QByteArray bytesOf(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class PubTemplateOpenTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }

    void aTemplateOpensAsANewPublicationAndTheTemplateIsNeverWritten()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Templates");
        QDir(tdir).removeRecursively();
        const auto cleanTemplates = qScopeGuard([&] { QDir(tdir).removeRecursively(); });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            jp::MainWindow maker;
            maker.setNotifier([](const QString &, const QString &) {});
            maker.editor()->doc()->props.title = QStringLiteral("Club flyer");
            jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
                *selected = QCoreApplication::translate("jp::MainWindow", "JeffPub Template (*.jpub)");
                return dir.filePath(QStringLiteral("flyer.jpub"));
            });
            const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
            QVERIFY(maker.saveAs());
            maker.editor()->markSaved();
        }
        const QString templatePath = tdir + QStringLiteral("/flyer.jpub");
        QVERIFY(QFileInfo::exists(templatePath));
        {
            QFile stamped(templatePath);
            QVERIFY(stamped.open(QIODevice::ReadWrite) && stamped.setFileTime(QDateTime(QDate(2001, 2, 3), QTime(4, 5, 6), QTimeZone::UTC), QFileDevice::FileModificationTime));
        }
        const QStringList recentBefore = jp::Settings::get().recentFiles();
        const QByteArray before = bytesOf(templatePath);
        const QDateTime stamp = QFileInfo(templatePath).lastModified();
        {
            jp::MainWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            QVERIFY(w.openFile(templatePath));
            QVERIFY2(w.editor()->filePath().isEmpty(), qPrintable(w.editor()->filePath()));
            QVERIFY(!w.isReadOnly());
            QVERIFY(w.editor()->isModified());
            QVERIFY2(!w.windowTitle().contains(QLatin1String("flyer.jpub")), qPrintable(w.windowTitle()));
            QVERIFY(jp::Settings::get().recentFiles() == recentBefore);
            // Save asks for a name, and starts on a publication, not on the template
            QString selectedFilter;
            const QString target = dir.filePath(QStringLiteral("mine.jpub"));
            jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
                selectedFilter = *selected;
                return target;
            });
            const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
            QVERIFY(w.save());
            QVERIFY2(!selectedFilter.isEmpty() && !selectedFilter.contains(QLatin1String("Template")), qPrintable(selectedFilter));
            QVERIFY(QFileInfo::exists(target));
            QCOMPARE(w.editor()->filePath(), target);
        }
        QVERIFY(bytesOf(templatePath) == before);
        QCOMPARE(QFileInfo(templatePath).lastModified(), stamp);
        QVERIFY(!jp::Settings::get().recentFiles().contains(templatePath));
    }

    // New Window on a template that is open for reading shows the template itself, for reading, in the other window: not a copy.
    void newWindowOnATemplateOpenForReadingShowsTheTemplateForReading()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Templates");
        QDir(tdir).removeRecursively();
        const auto cleanTemplates = qScopeGuard([&] { QDir(tdir).removeRecursively(); });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            jp::MainWindow maker;
            maker.setNotifier([](const QString &, const QString &) {});
            jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
                *selected = QCoreApplication::translate("jp::MainWindow", "JeffPub Template (*.jpub)");
                return dir.filePath(QStringLiteral("flyer.jpub"));
            });
            const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
            QVERIFY(maker.saveAs());
            maker.editor()->markSaved();
        }
        const QString templatePath = tdir + QStringLiteral("/flyer.jpub");
        const QByteArray before = bytesOf(templatePath);
        jp::MainWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(templatePath, OpenHow::ReadOnly));
        QCOMPARE(w.editor()->filePath(), templatePath);
        QList<QPointer<jp::MainWindow>> before_windows;
        for (QWidget *t : QApplication::topLevelWidgets())
            if (auto *m = qobject_cast<jp::MainWindow *>(t)) before_windows << m;
        w.act(QStringLiteral("win.new"))->trigger();
        jp::MainWindow *other = nullptr;
        for (QWidget *t : QApplication::topLevelWidgets())
            if (auto *m = qobject_cast<jp::MainWindow *>(t); m && m != &w && !before_windows.contains(m)) other = m;
        QVERIFY(other);
        const QPointer<jp::MainWindow> guard(other);
        other->setNotifier([](const QString &, const QString &) {});
        qInfo() << "NEWWINDOW filePath" << other->editor()->filePath() << "readOnly" << other->isReadOnly();
        QCOMPARE(other->editor()->filePath(), templatePath);
        QVERIFY(other->isReadOnly());
        other->editor()->markSaved();
        other->close();
        QVERIFY(bytesOf(templatePath) == before);
    }

    // A link is a template when the file it comes to is one: Save can never write the template through it.
    void aLinkToATemplateOpensAsANewPublicationAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Templates");
        QDir(tdir).removeRecursively();
        const auto cleanTemplates = qScopeGuard([&] { QDir(tdir).removeRecursively(); });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            jp::MainWindow maker;
            maker.setNotifier([](const QString &, const QString &) {});
            jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
                *selected = QCoreApplication::translate("jp::MainWindow", "JeffPub Template (*.jpub)");
                return dir.filePath(QStringLiteral("flyer.jpub"));
            });
            const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
            QVERIFY(maker.saveAs());
            maker.editor()->markSaved();
        }
        const QString templatePath = tdir + QStringLiteral("/flyer.jpub");
        QVERIFY(QFileInfo::exists(templatePath));
        const QString linkPath = dir.filePath(QStringLiteral("view.jpub"));
        if (!QFile::link(templatePath, linkPath) || !QFileInfo(linkPath).isSymLink()) QSKIP("this system makes no symbolic link here");   // (on Windows QFile::link makes a shortcut, which is not one)
        const QByteArray before = bytesOf(templatePath);
        {
            jp::MainWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            QVERIFY(w.openFile(linkPath));
            QVERIFY2(w.editor()->filePath().isEmpty(), qPrintable(w.editor()->filePath()));
            QVERIFY(!jp::Settings::get().recentFiles().contains(linkPath));
            w.editor()->doc()->props.title = QStringLiteral("changed");
            w.editor()->markUnsaved();
            const QString target = dir.filePath(QStringLiteral("mine.jpub"));
            bool asked = false;
            jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *) {
                asked = true;
                return target;
            });
            const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
            QVERIFY(w.save());
            QVERIFY(asked);
            QCOMPARE(w.editor()->filePath(), target);
        }
        QVERIFY(bytesOf(templatePath) == before);
    }

    // Saving a publication to a file in My Templates (where JeffPub keeps its templates) does not put it in Recent, as opening it does not.
    void savingToAFileInMyTemplatesDoesNotKeepItInRecent()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Templates");
        QDir(tdir).removeRecursively();
        const auto cleanTemplates = qScopeGuard([&] { QDir(tdir).removeRecursively(); });
        QVERIFY(QDir().mkpath(tdir));
        const QString path = tdir + QStringLiteral("/direct.jpub");
        jp::MainWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.saveTo(path));
        w.editor()->markSaved();
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!jp::Settings::get().recentFiles().contains(path));
    }

    // Saving as a template over one of the same name asks first, and nothing is written on No (never silently).
    void aTemplateIsOnlyReplacedWhenThePersonSaysSo_data()
    {
        QTest::addColumn<bool>("replace");
        QTest::newRow("No") << false;
        QTest::newRow("Yes") << true;
    }
    void aTemplateIsOnlyReplacedWhenThePersonSaysSo()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        QFETCH(bool, replace);
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Templates");
        QDir(tdir).removeRecursively();
        const auto cleanTemplates = qScopeGuard([&] { QDir(tdir).removeRecursively(); });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.editor()->doc()->props.title = QStringLiteral("First");
        jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
            *selected = QCoreApplication::translate("jp::MainWindow", "JeffPub Template (*.jpub)");
            return dir.filePath(QStringLiteral("flyer.jpub"));
        });
        const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
        QVERIFY(w.saveAs());
        const QString templatePath = tdir + QStringLiteral("/flyer.jpub");
        QVERIFY(QFileInfo::exists(templatePath));
        const QByteArray before = bytesOf(templatePath);
        w.editor()->doc()->props.title = QStringLiteral("Second, quite different");
        w.editor()->markUnsaved();
        int asked = 0;
        QTimer answer;
        answer.setInterval(20);
        QObject::connect(&answer, &QTimer::timeout, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                ++asked;
                box->done(replace ? QMessageBox::Yes : QMessageBox::No);
            }
        });
        answer.start();
        w.saveAs();
        answer.stop();
        QCOMPARE(asked, 1);
        QCOMPARE(bytesOf(templatePath) != before, replace);
        w.editor()->markSaved();
    }

    // The helper run of the test below (it does nothing otherwise): opens the template, keeps the copy it makes of the unsaved publication, and ends with no clean exit.
    void crashHelper()
    {
        if (!jptest::isCrashHelper()) QSKIP("started by the test that needs it");
        QStandardPaths::setTestModeEnabled(true);   // (the folders of the test that started this run: My Templates is where its template is)
        QCoreApplication::setApplicationName(jptest::crashEnv(jptest::kCrashApp));
        jp::recovery::setRoot(jptest::crashEnv(jptest::kCrashRoot));
        jp::recovery::setCopySuffix(QStringLiteral(".jpub"));
        jp::MainWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(jptest::crashEnv(jptest::kCrashFile)));
        QVERIFY(w.editor()->filePath().isEmpty());
        w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty(), 60000);
        jptest::endWithoutCleanExit();
    }
    // After a crash the copy kept of a publication made from a template comes back as a new publication, and Save never writes the template.
    void aPublicationMadeFromATemplateIsRecoveredAfterACrashAndSaveNeverWritesTheTemplate()
    {
        jptest::RecentGuard recentGuard;
        jptest::TestModeGuard testMode;
        const QString tdir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Templates");
        QDir(tdir).removeRecursively();
        const auto cleanTemplates = qScopeGuard([&] { QDir(tdir).removeRecursively(); });
        QTemporaryDir dir, root;
        QVERIFY(dir.isValid() && root.isValid());
        {
            jp::MainWindow maker;
            maker.setNotifier([](const QString &, const QString &) {});
            jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
                *selected = QCoreApplication::translate("jp::MainWindow", "JeffPub Template (*.jpub)");
                return dir.filePath(QStringLiteral("flyer.jpub"));
            });
            const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
            QVERIFY(maker.saveAs());
            maker.editor()->markSaved();
        }
        const QString templatePath = tdir + QStringLiteral("/flyer.jpub");
        QVERIFY(QFileInfo::exists(templatePath));
        const QByteArray before = bytesOf(templatePath);
        QString why;
        QVERIFY2(jptest::runCrashHelper({QStringLiteral("--class"), QStringLiteral("PubTemplateOpenTests"), QStringLiteral("crashHelper")}, root.path(), templatePath, &why), qPrintable(why));
        jp::recovery::setRoot(root.path());
        jp::recovery::setCopySuffix(QStringLiteral(".jpub"));
        const auto restore = qScopeGuard([] { jp::recovery::setRoot(QString()); });
        const QVector<jp::recovery::Recovered> orphans = jp::recovery::orphans();
        QCOMPARE(orphans.size(), 1);
        jp::MainWindow host;
        host.setNotifier([](const QString &, const QString &) {});
        jp::MainWindow *recovered = host.openRecovered(orphans.first());
        QVERIFY(recovered);
        recovered->setNotifier([](const QString &, const QString &) {});
        QVERIFY2(recovered->editor()->filePath().isEmpty(), qPrintable(recovered->editor()->filePath()));
        const QString target = dir.filePath(QStringLiteral("saved.jpub"));
        QString selectedFilter;
        jp::setSavePathStandIn([&](const QString &, const QString &, const QString &, QString *selected) {
            selectedFilter = *selected;
            return target;
        });
        const auto reset = qScopeGuard([] { jp::setSavePathStandIn({}); });
        QVERIFY(recovered->save());
        QVERIFY2(!selectedFilter.contains(QLatin1String("Template")), qPrintable(selectedFilter));
        QCOMPARE(recovered->editor()->filePath(), target);
        recovered->editor()->markSaved();
        QVERIFY(bytesOf(templatePath) == before);
        jp::recovery::discard(orphans.first());
    }

    // A .jpub outside My Templates is a publication, and opens as one.
    void aPublicationOutsideMyTemplatesOpensAsItself()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("plain.jpub"));
        {
            jp::MainWindow maker;
            maker.setNotifier([](const QString &, const QString &) {});
            QVERIFY(maker.saveTo(path));
            maker.editor()->markSaved();
        }
        jp::MainWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(path));
        QCOMPARE(w.editor()->filePath(), path);
    }
};

JP_TEST_CLASS(PubTemplateOpenTests)
#include "tst_pub_templateopen.moc"
