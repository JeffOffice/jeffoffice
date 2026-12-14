// JeffPub: a template (a publication kept in My Templates) opens as a new publication that has no file of its own, never as the template: Save asks for a name, and the template on disk
// is never written. The template is made here by the program's own Save As.
#include "pubhelpers.h"

#include "../isolatesettings.h"
#include "app/filedialogs.h"
#include "app/mainwindow.h"
#include "app/settings.h"
#include "../restorerecent.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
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
