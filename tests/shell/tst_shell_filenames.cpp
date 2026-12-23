// The names the File screens work out: a Save As name from a document's own words, what Recent keeps and shows of a file.
#include "app/filetasks.h"
#include "app/recovery.h"
#include "../testrunner.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using namespace jp;

class ShellFileNameTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void aNameIsTheFirstLineWithSomethingInIt_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << QStringLiteral("Quarterly Report") << QStringLiteral("Quarterly Report");
        QTest::newRow("trimmed") << QStringLiteral("   Budget Plan 2027  ") << QStringLiteral("Budget Plan 2027");
        QTest::newRow("empty lines first") << QStringLiteral("\n \r\n\t\nSecond") << QStringLiteral("Second");
        QTest::newRow("only the first line") << QStringLiteral("One\nTwo") << QStringLiteral("One");
        QTest::newRow("line separator") << QStringLiteral("One Two") << QStringLiteral("One");
        QTest::newRow("illegal characters") << QStringLiteral("Q1: plan/draft <v2> \"final\"? *|\\") << QStringLiteral("Q1 plan draft v2 final");
        QTest::newRow("controls and runs of spaces") << QStringLiteral("a\tb\u0001   c") << QStringLiteral("a b c");
        QTest::newRow("trailing dots") << QStringLiteral("Notes . . .") << QStringLiteral("Notes");
        QTest::newRow("leading dots") << QStringLiteral("..hidden") << QStringLiteral("hidden");
        QTest::newRow("picture mark") << QStringLiteral("￼Hello") << QStringLiteral("Hello");
        QTest::newRow("direction marks") << (QStringLiteral("Plan") + QChar(0x202e) + QStringLiteral("txt.") + QChar(0x2066) + QStringLiteral("x") + QChar(0x2069) + QChar(0x202c)) << QStringLiteral("Plantxt.x");
        QTest::newRow("only illegal") << QStringLiteral("***") << QString();
        QTest::newRow("nothing") << QStringLiteral("  \n ") << QString();
        QTest::newRow("reserved") << QStringLiteral("CON") << QString();
        QTest::newRow("reserved lower") << QStringLiteral("nul") << QString();
        QTest::newRow("reserved with ending") << QStringLiteral("aux.txt") << QString();
        QTest::newRow("reserved port") << QStringLiteral("COM1") << QString();
        QTest::newRow("reserved printer") << QStringLiteral("lpt9") << QString();
        QTest::newRow("not reserved") << QStringLiteral("Console") << QStringLiteral("Console");
        QTest::newRow("not reserved number") << QStringLiteral("COM10") << QStringLiteral("COM10");
    }
    void aNameIsTheFirstLineWithSomethingInIt()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        QCOMPARE(fileNameFromText(text, QStringLiteral("Fallback")), expected.isEmpty() ? QStringLiteral("Fallback") : expected);
        QCOMPARE(fileNameFromText(text), expected);
    }

    void aLongNameIsCutAndLeavesNoSpaceOrDotAtTheEnd()
    {
        const QString words = QStringLiteral("word ").repeated(kMostSuggestedNameLength);
        const QString name = fileNameFromText(words);
        QVERIFY(name.size() <= kMostSuggestedNameLength);
        QVERIFY(!name.isEmpty() && !name.endsWith(QLatin1Char(' ')));
        const QString cutAtDot = QString(kMostSuggestedNameLength - 1, QLatin1Char('a')) + QStringLiteral("...more");
        QCOMPARE(fileNameFromText(cutAtDot), QString(kMostSuggestedNameLength - 1, QLatin1Char('a')));
        // not in the middle of a character made of two units
        const QString emoji = QString(kMostSuggestedNameLength - 1, QLatin1Char('a')) + QStringLiteral("\U0001F600");
        const QString cut = fileNameFromText(emoji);
        QVERIFY(!cut.isEmpty() && !cut.back().isHighSurrogate());
    }

    void aRecoveryCopyIsNotKeptInRecent()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        const QString copy = root.filePath(QStringLiteral("abc123/Book1 1a2b3c.xlsx"));
        QVERIFY(recovery::isInsideRoot(copy));
        QVERIFY(!keepInRecent(copy));
        QTemporaryDir elsewhere;
        QVERIFY(elsewhere.isValid());
        const QString mine = elsewhere.filePath(QStringLiteral("Book1.xlsx"));
        QVERIFY(!recovery::isInsideRoot(mine));
        QVERIFY(keepInRecent(mine));
        // a folder that only starts with the same letters is not inside it
        QVERIFY(!recovery::isInsideRoot(root.path() + QStringLiteral("-other/Book1.xlsx")));
        recovery::setRoot(QString());
    }

    void recentShowsTheFolderInTheSystemsSeparators()
    {
        const QString path = QDir::cleanPath(QDir::tempPath()) + QStringLiteral("/work/jwux/ddocs/Plan.xlsx");
        const QStringList lines = recentEntryText(path).split(QLatin1Char('\n'));
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0], QStringLiteral("Plan.xlsx"));
        QCOMPARE(lines[1], QDir::toNativeSeparators(QFileInfo(path).absolutePath()));
    }
};

JP_TEST_CLASS(ShellFileNameTests)
#include "tst_shell_filenames.moc"
