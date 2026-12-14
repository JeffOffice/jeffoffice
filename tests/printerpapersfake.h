#pragma once
// A printer that is not there: the sizes a test says it has, for the Size menus and Page Setup lists (libs/shell/app/printerpapers.h). The computer's own printers never take part.

#include "app/printerpapers.h"

#include <QCoreApplication>
#include <QList>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QString>
#include <QTest>
#include <QWaitCondition>
#include <atomic>

namespace jptest {

class FakePaperSource : public jp::PrinterPaperSource {
public:
    // The program asks a source on a thread of its own: a test changes `list` and the others only while no answer is on its way (settle first), and holds the source back with hold()
    // to see that nothing waits for it. A test that holds it lets it go (release) before its scope ends.
    void hold()
    {
        const QMutexLocker lock(&m_gate);
        m_held = true;
    }
    void release()
    {
        const QMutexLocker lock(&m_gate);
        m_held = false;
        m_open.wakeAll();
    }
    // How many answers are being waited for while the source is held.
    int waiting() const { return m_waiting.load(); }

    QString printer = QStringLiteral("Test printer");   // the default one: empty for a computer with none
    QList<jp::PrinterPaper> list;                       // what any printer the program asks about reports, unless it is in `byPrinter`
    QMap<QString, QList<jp::PrinterPaper>> byPrinter;
    mutable std::atomic<int> asked{0};
    QList<jp::PrinterPaper> papers(const QString &name) const override
    {
        ++asked;
        wait();
        if (name.isEmpty()) return {};
        return byPrinter.contains(name) ? byPrinter.value(name) : list;
    }
    QString defaultPrinter() const override
    {
        wait();
        return printer;
    }
    QStringList printers() const override
    {
        wait();
        QStringList out = byPrinter.keys();
        if (!printer.isEmpty() && !out.contains(printer)) out << printer;
        return out;
    }

private:
    void wait() const
    {
        QMutexLocker lock(&m_gate);
        ++m_waiting;
        while (m_held) m_open.wait(&m_gate);
        --m_waiting;
    }
    mutable QMutex m_gate;
    mutable QWaitCondition m_open;
    mutable std::atomic<int> m_waiting{0};
    bool m_held = false;
};

// Waits until no answer is on its way: what the printer said has been taken in and every menu and list made again from it.
#define SETTLE_PRINTERS() QTRY_VERIFY_WITH_TIMEOUT(jp::printerPapersSettled(), 30000)
// A menu that is about to show, and the answer to the question that asks.
#define SHOW_MENU(menu) \
    do { \
        Q_EMIT (menu)->aboutToShow(); \
        SETTLE_PRINTERS(); \
    } while (false)

// What the selected printer offers beyond `standard`, once it has been asked (the program's own lists read the last answer).
inline QList<jp::PrinterPaper> settledExtras(const QList<QSizeF> &standard, double mostSide = jp::kMostPaperSide)
{
    jp::askPrinterPapers();
    QTest::qWaitFor([] { return jp::printerPapersSettled(); }, 30000);
    return jp::extraPrinterPapers(standard, mostSide);
}

// The sizes of a label printer, a photo printer, and a large-format one, with some a standard list has (letter and A4, turned and not, a little off), a size that is absurd, and
// one that is nothing.
inline QList<jp::PrinterPaper> mixedSizes()
{
    return {
        {QStringLiteral("Label 2 x 4 in"), QSizeF(144, 288)},
        {QStringLiteral("Photo 4 x 6 in"), QSizeF(432, 288)},   // (reported wider than high)
        {QStringLiteral("Wide 20 x 22 in"), QSizeF(1440, 1584)},
        {QStringLiteral("Printer letter"), QSizeF(612.4, 792.3)},   // (a standard size, a little off)
        {QStringLiteral("Printer A4 turned"), QSizeF(841.89, 595.28)},   // (a standard size, turned)
        {QStringLiteral("Nothing at all"), QSizeF(0, 0)},
        {QStringLiteral("Too large"), QSizeF(1e9, 1e9)},
    };
}

inline QList<jp::PrinterPaper> hundreds(int n)
{
    QList<jp::PrinterPaper> out;
    for (int i = 0; i < n; ++i) out.push_back({QStringLiteral("Roll %1").arg(i), QSizeF(100 + i * 3, 700 + i * 2)});
    return out;
}

} // namespace jptest
