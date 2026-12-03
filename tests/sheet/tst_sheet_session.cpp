// The sheet editing session as a library (libs/shell/sheetedit): a program with no window builds one from workbook bytes, edits through its public calls, and saves to bytes.
// Every workbook is built in memory.
#include "sessionhost.h"
#include "sheethelpers.h"

#include <QtTest>

#include <map>

using namespace sessiontest;
using jp::crunch::EditSession;

namespace {

// What the cells A1:E20 show, as text.
QStringList shown(Host &h)
{
    QStringList out;
    for (quint32 r = 0; r < 20; ++r)
        for (quint32 c = 0; c < 5; ++c) out << h.session->valueAt(0, r, c).debug();
    return out;
}

} // namespace

class SheetSessionTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // A program with no window builds a session from workbook bytes, makes three edits and an Undo through its public calls, saves to bytes, and reads them again: the cells hold what the
    // edits left (the last one undone), and the formula that depends on an edit has its new result.
    void aProgramWithNoWindowCanOpenEditSaveAndReopen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Host first;
        QVERIFY(first.open(smallBook(), dir.path()));
        QVERIFY(first.session->canEdit());
        QVERIFY(first.session->type(0, 0, 0, QStringLiteral("100")).ok);   // A1
        QVERIFY(first.session->type(0, 20, 0, QStringLiteral("=A1+1")).ok);   // A21
        QVERIFY(first.session->type(0, 0, 1, QStringLiteral("5")).ok);   // B1
        first.session->undoStack()->undo();   // B1 is as it was
        QVERIFY2(first.settle(), qPrintable(first.error));
        QCOMPARE(first.session->valueAt(0, 20, 0).number(), 101.0);
        QCOMPARE(first.session->valueAt(0, 0, 1).number(), 2.0);
        QCOMPARE(first.session->valueAt(0, 0, 2).number(), 102.0);   // C1 = A1 + B1
        QCOMPARE(first.session->valueAt(0, 0, 3).number(), 204.0);   // D1 = C1 * 2
        QCOMPARE(first.session->undoStack()->count(), 3);
        const QByteArray saved = first.save();
        QVERIFY(!saved.isEmpty());
        Host second;
        QVERIFY2(second.open(saved, dir.path(), QStringLiteral("again.xlsx")), qPrintable(second.error));
        QCOMPARE(shown(second), shown(first));
        QCOMPARE(second.session->valueAt(0, 20, 0).number(), 101.0);
        QCOMPARE(second.session->valueAt(0, 0, 3).number(), 204.0);
        QVERIFY(!second.session->isModified());
    }
};

JP_TEST_CLASS(SheetSessionTests)
#include "tst_sheet_session.moc"
