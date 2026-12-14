#pragma once
// A printer that is not there: the sizes a test says it has, for the Size menus and Page Setup lists (libs/shell/app/printerpapers.h). The computer's own printers never take part.

#include "app/printerpapers.h"

#include <QList>
#include <QMap>
#include <QString>

namespace jptest {

class FakePaperSource : public jp::PrinterPaperSource {
public:
    QString printer = QStringLiteral("Test printer");   // the default one: empty for a computer with none
    QList<jp::PrinterPaper> list;                       // what any printer the program asks about reports, unless it is in `byPrinter`
    QMap<QString, QList<jp::PrinterPaper>> byPrinter;
    mutable int asked = 0;
    QList<jp::PrinterPaper> papers(const QString &name) const override
    {
        ++asked;
        if (name.isEmpty()) return {};
        return byPrinter.contains(name) ? byPrinter.value(name) : list;
    }
    QString defaultPrinter() const override { return printer; }
};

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
