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
};

JP_TEST_CLASS(ShellKeptPartsTests)
#include "tst_shell_keptparts.moc"
