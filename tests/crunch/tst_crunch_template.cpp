// A template file opens as a new workbook with no file of its own, never as the template: Save asks for a name, and the template on disk is never written. Every template is
// made here (by the program's own writers, or by changing the type of a workbook made here), in a temporary folder.
#include "app/crunchwindow.h"
#include "app/filetasks.h"
#include "app/otherformats.h"
#include "app/settings.h"
#include "../restorerecent.h"
#include "editwindow.h"
#include "io/zip.h"
#include "savedok.h"
#include "testrunner.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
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
        for (const char *kind : {"*.xlt", "*.xltx", "*.xltm", "*.ots"}) QVERIFY2(crunch::openFilter().contains(QLatin1String(kind)), kind);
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
