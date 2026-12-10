// Tests of what marks a workbook as changed when it holds functions that give a new answer at every working-out (NOW, TODAY, RAND): opening it and working it out do not; only what the
// person does does. Every workbook is built here.
#include "../sheet/odshelpers.h"
#include "../sheet/xlshelpers.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/recovery.h"
#include "app/settings.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "sheetedit/editsession.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "../localepin.h"

#include <QAction>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUndoStack>

using namespace jp;
using namespace crunchtest;

namespace {

// One sheet: A1 holds `formula`, with the stored result `stored` (none when empty), and A2 is a plain number.
QByteArray xlsxBook(const QString &formula, const QString &stored)
{
    const QString value = stored.isEmpty() ? QString() : QStringLiteral("<v>%1</v>").arg(stored);
    return buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>%1</f>%2</c></row><row r=\"2\"><c r=\"A2\"><v>5</v></c></row>").arg(formula, value))});
}

QByteArray odsBook(const QString &formula, const QString &stored)
{
    using namespace odstest;
    const QString attrs = QStringLiteral("table:formula=\"of:=%1\" office:value-type=\"float\" office:value=\"%2\"").arg(formula, stored.isEmpty() ? QStringLiteral("0") : stored);
    return buildOds(contentXml(table(QStringLiteral("Sheet1"), row(cell(attrs)) + row(floatCell(5)))));
}

QByteArray xlsBook(int function)
{
    xlstest::Book b;
    b.sheet(QStringLiteral("Data"), xlstest::formulaNumber(0, 0, xlstest::tFunc(function), 1) + xlstest::number(1, 0, 5));
    return b.file();
}

bool calculate(CrunchWindow &w)
{
    QSignalSpy done(&w, &CrunchWindow::calculationFinished);
    w.act(QStringLiteral("formulas.calculate"))->trigger();
    return done.count() > 0 || done.wait(20000);
}

QStringList copiesUnder(const QString &root)
{
    QStringList found;
    QDirIterator it(root, {QStringLiteral("*.xlsx")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) found << it.next();
    return found;
}

} // namespace

class CrunchVolatileTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
    }

    // ---- opening and working out do not mark the workbook (items 1 and 2)
    void openingAndWorkingOutDoNotMarkChanged_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("formula");
        for (const char *kind : {"xlsx-stored", "xlsx-nostored", "ods", "xls"})
            for (const char *f : {"TODAY()", "NOW()", "RAND()", "RANDBETWEEN(1,9)", "OFFSET(A2,0,0)", "INDIRECT(\"A2\")"}) {
                const QString k = QString::fromLatin1(kind), fn = QString::fromLatin1(f);
                if (k == QLatin1String("xls") && fn != QLatin1String("TODAY()") && fn != QLatin1String("NOW()") && fn != QLatin1String("RAND()")) continue;
                QTest::newRow(qPrintable(k + QLatin1Char(' ') + fn)) << k << fn;
            }
    }
    void openingAndWorkingOutDoNotMarkChanged()
    {
        QFETCH(QString, kind);
        QFETCH(QString, formula);
        QTemporaryDir root;
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        EditWindow e;
        QByteArray bytes;
        QString name = QStringLiteral("book.xlsx");
        if (kind == QLatin1String("xlsx-stored")) bytes = xlsxBook(formula, QStringLiteral("1"));
        else if (kind == QLatin1String("xlsx-nostored")) bytes = xlsxBook(formula, QString());
        else if (kind == QLatin1String("ods")) { bytes = odsBook(formula, QStringLiteral("1")); name = QStringLiteral("book.ods"); }
        else {
            name = QStringLiteral("book.xls");
            bytes = xlsBook(formula == QLatin1String("TODAY()") ? 221 : formula == QLatin1String("NOW()") ? 74 : 63);
        }
        QVERIFY(e.open(bytes, name));
        QVERIFY(e.settle());
        QVERIFY(!e.win.w.isModified());
        QVERIFY(!e.win.w.isWindowModified());
        e.win.w.autoRecover();
        QVERIFY(e.win.w.recoveryCopy().isEmpty());
        QVERIFY(copiesUnder(root.path()).isEmpty());
        // work out now, twice, with nothing typed
        QVERIFY(calculate(e.win.w));
        QVERIFY(calculate(e.win.w));
        QVERIFY(e.settle());
        QVERIFY(!e.win.w.isModified());
        QVERIFY(!e.win.w.isWindowModified());
        e.win.w.autoRecover();
        QVERIFY(e.win.w.recoveryCopy().isEmpty());
        QVERIFY(copiesUnder(root.path()).isEmpty());
        // closing asks nothing
        QVERIFY(e.win.w.close());
    }

    // An edit anywhere marks it, even when the cell ends with the value it had; and then a recovery copy is kept.
    void anEditMarksItEvenWithTheSameValue()
    {
        QTemporaryDir root;
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        EditWindow e;
        QVERIFY(e.open(xlsxBook(QStringLiteral("NOW()"), QStringLiteral("1"))));
        QVERIFY(e.settle());
        QVERIFY(!e.win.w.isModified());
        e.select(QStringLiteral("A2"));
        e.enter(QStringLiteral("=5"));   // (a formula that gives the number the cell had)
        QVERIFY(e.settle());
        QVERIFY(e.win.w.isModified());
        QVERIFY(e.win.w.isWindowModified());
        QSignalSpy written(&e.win.w, &CrunchWindow::recoveryWritten);
        e.win.w.autoRecover();
        QVERIFY(written.count() > 0 || written.wait(20000));
        QVERIFY(!e.win.w.recoveryCopy().isEmpty());
        QCOMPARE(copiesUnder(root.path()).size(), 1);
    }

    // ---- the stored results (item 3)
    // A file whose stored result is old shows a fresh one at open, and a save writes the one shown at that moment.
    void staleStoredResultsAreFreshAtOpenAndSavedAsShown()
    {
        EditWindow e;
        QVERIFY(e.open(xlsxBook(QStringLiteral("TODAY()"), QStringLiteral("1"))));
        QVERIFY(e.settle());
        const QString shown = e.valueAt(QStringLiteral("A1"));
        qInfo().noquote() << "SHOWN" << shown;
        QVERIFY2(shown != QStringLiteral("n:1"), qPrintable(shown));
        e.select(QStringLiteral("A2"));
        e.enter(QStringLiteral("6"));
        QVERIFY(e.settle());
        const QString target = e.folder.dir.filePath(QStringLiteral("saved.xlsx"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(target));
        QVERIFY(saved.count() > 0 || saved.wait(20000));
        const QString inFile = savedCell(target, QStringLiteral("A1"));
        qInfo().noquote() << "SAVED" << inFile;
        QCOMPARE(inFile, QStringLiteral("n:") + shown.mid(shown.indexOf(QLatin1Char(':')) + 1));
    }
};

JP_TEST_CLASS(CrunchVolatileTests)
#include "tst_crunch_volatile.moc"
