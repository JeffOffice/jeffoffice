// JeffDeck: a template file opens as a new presentation that has no file of its own, never as the template: Save asks for a name, and the template on disk is never written.
// Every template is made here by the program's own writer.
#include "deckhelpers.h"
#include "app/filetasks.h"
#include "app/settings.h"
#include "../restorerecent.h"

#include <QDateTime>
#include <QFileInfo>
#include <QTemporaryDir>

class DeckTemplateOpenTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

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
