// The Inspect row that lists the parts a file keeps without using (shell/keptpartsrow.h): shown only when there are some, with the number, and the list under it; no button that removes.
#include "app/keptpartsrow.h"
#include "../testrunner.h"

#include <QLabel>
#include <QPushButton>
#include <QtTest>

using namespace jp;

class ShellKeptPartsTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void noRowWhenNothingIsKept()
    {
        QVERIFY(keptPartsInspectRows([] { return QVector<office::KeptPartInfo>(); }).isEmpty());
        // (a part a program uses is not kept unused)
        QVERIFY(keptPartsInspectRows([] { return QVector<office::KeptPartInfo>{{QStringLiteral("/word/media/image1.png"), QStringLiteral("image/png"), 10, QString()}}; }).isEmpty());
        QVERIFY(keptPartsInspectRows({}).isEmpty());
    }

    void oneRowListsThePartsAndRemovesNothing()
    {
        const QVector<InspectItem> rows = keptPartsInspectRows([] {
            return QVector<office::KeptPartInfo>{{QStringLiteral("/xl/vbaProject.bin"), QString(), 2048, QString()}, {QStringLiteral("/xl/printerSettings/printerSettings1.bin"), QString(), 1024, QString()}};
        });
        QCOMPARE(rows.size(), 1);
        QVERIFY(!rows[0].removable);
        QCOMPARE(rows[0].count(), 2);
        const QString text = rows[0].listing();
        QVERIFY2(text.contains(QLatin1String("Macro project: /xl/vbaProject.bin")), qPrintable(text));
        QVERIFY2(text.contains(QLatin1String("Printer settings: /xl/printerSettings/printerSettings1.bin")), qPrintable(text));
        InspectDialog dialog(QStringLiteral("Inspect"), rows, nullptr);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QCOMPARE(dialog.summaries().first(), QStringLiteral("Parts kept that are not used: 2 found"));
        auto *shown = dialog.findChild<QLabel *>(QStringLiteral("inspectListing0"));
        QVERIFY(shown);
        QVERIFY(shown->isVisible());
        QCOMPARE(shown->text(), text);
        auto *button = dialog.findChild<QPushButton *>(QStringLiteral("inspectRemove0"));
        QVERIFY(button);
        QVERIFY(!button->isVisible());
        dialog.removeRow(0);   // (nothing happens: there is no way to remove)
        QCOMPARE(rows[0].count(), 2);
    }

    // Another row's Remove All takes parts out: the box looks again and the row shows what is left, and says none found when nothing is.
    void theRowShowsWhatIsLeftAfterAnotherRowRemovesParts()
    {
        auto kept = std::make_shared<QVector<office::KeptPartInfo>>();
        *kept = {{QStringLiteral("/xl/vbaProject.bin"), QString(), 2048, QString()}, {QStringLiteral("/xl/printerSettings/printerSettings1.bin"), QString(), 1024, QString()}};
        auto asked = std::make_shared<int>(0);
        QVector<InspectItem> rows = keptPartsInspectRows([kept, asked] { ++*asked; return *kept; });
        QCOMPARE(rows.size(), 1);
        InspectItem other;
        other.title = QStringLiteral("Other row");
        other.count = [] { return 1; };
        other.remove = [kept] { if (!kept->isEmpty()) kept->removeFirst(); return 1; };
        rows.push_front(other);
        InspectDialog dialog(QStringLiteral("Inspect"), rows, nullptr);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        auto *shown = dialog.findChild<QLabel *>(QStringLiteral("inspectListing1"));
        QVERIFY(shown);
        QVERIFY(shown->text().contains(QLatin1String("Macro project")));
        QCOMPARE(dialog.summaries().last(), QStringLiteral("Parts kept that are not used: 2 found"));
        const int before = *asked;
        dialog.removeRow(0);
        QCOMPARE(dialog.summaries().last(), QStringLiteral("Parts kept that are not used: 1 found"));
        QVERIFY2(!shown->text().contains(QLatin1String("Macro project")), qPrintable(shown->text()));
        QVERIFY(shown->text().contains(QLatin1String("Printer settings")));
        QCOMPARE(*asked, before + 1);   // (one look, one ask)
        kept->clear();
        dialog.removeRow(0);
        QCOMPARE(dialog.summaries().last(), QStringLiteral("Parts kept that are not used: None found"));
        QVERIFY(!shown->isVisible());
        QVERIFY(shown->text().isEmpty());
    }
};

JP_TEST_CLASS(ShellKeptPartsTests)
#include "tst_shell_keptparts.moc"
