// A test program that does not end, for the test of the guard every test program has at its end (tests/endguard.h, tests/shell/tst_shell_endguard.cpp). It starts with QTEST_MAIN, as
// most test programs do. JP_ENDGUARD_MODE: "after" sleeps for ever once its tests have ended (in the destructor of a static, where a program stuck at its end waits); "during" sleeps
// for ever in its first test; anything else ends as usual.
#include "isolatesettings.h"

#include <QThread>
#include <QtTest>

namespace {

void sleepForever()
{
    for (;;) QThread::sleep(3600);
}

struct SleepsAtTheEnd {
    ~SleepsAtTheEnd()
    {
        if (qgetenv("JP_ENDGUARD_MODE") == "after") sleepForever();
    }
};
const SleepsAtTheEnd sleepsAtTheEnd;

} // namespace

class EndGuardProbe : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void first()
    {
        if (qgetenv("JP_ENDGUARD_MODE") == "during") sleepForever();
        QVERIFY(true);
    }
    void second() { QVERIFY(true); }
};

QTEST_MAIN(EndGuardProbe)
#include "endguardprobe.moc"
