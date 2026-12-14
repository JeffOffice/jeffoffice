// JeffWrite: a template file opens as a new document that has no file of its own, never as the template: Save asks for a name, and the template on disk is never written.
// Every template is made here by the program's own writer.
#include "../isolatesettings.h"
#include "app/settings.h"
#include "../restorerecent.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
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
        Settings::get().removeRecentFile(templatePath);   // (the program that made it listed it: this test is about opening)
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
        QVERIFY(w.isReadOnly());
    }
};

QTEST_MAIN(WriteTemplateOpenTests)
#include "tst_write_templateopen.moc"
