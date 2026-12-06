#include "app/oldformat.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace jp::crunch {

bool isOlderFormatName(const QString &path) { return QFileInfo(path).suffix().compare(QLatin1String("xls"), Qt::CaseInsensitive) == 0; }

QString suggestedSaveName(const QString &openedPath)
{
    const QFileInfo info(openedPath);
    const QString folder = info.absolutePath();
    const QString base = info.completeBaseName();
    QString name = QDir(folder).filePath(base + QLatin1String(".xlsx"));
    for (int n = 2; n < 1000 && (QFileInfo::exists(name) || QDir::cleanPath(name) == QDir::cleanPath(info.absoluteFilePath())); ++n)
        name = QDir(folder).filePath(QStringLiteral("%1 (%2).xlsx").arg(base).arg(n));
    return name;
}

QString withWorkbookEnding(const QString &chosen, bool macros)
{
    if (chosen.isEmpty()) return chosen;
    const QFileInfo info(chosen);
    const QString suffix = info.suffix().toLower();
    if (suffix == QLatin1String("xlsx")) return chosen;
    if (suffix == QLatin1String("xls")) return chosen + QLatin1Char('x');
    if (suffix == QLatin1String("xlsm") && macros) return chosen;   // (a workbook with a macro project kept from the older form may be saved with it)
    if (suffix == QLatin1String("xlsm")) return chosen.left(chosen.size() - 1) + QLatin1Char('x');
    return chosen + QLatin1String(".xlsx");
}

// What an old workbook has that a copy in the old form (or, for the macros, a macro-enabled one) keeps as it was, and the rest of what is not read.
static void splitCarried(const QStringList &notRead, QStringList *rest, bool *macros, bool *objects)
{
    for (const QString &item : notRead) {
        if (item == QCoreApplication::translate("Sheet", "macros")) *macros = true;
        else if (item == QCoreApplication::translate("Sheet", "embedded objects")) *objects = true;
        else *rest << item;
    }
}

static QString carriedSentence(bool macros, bool objects)
{
    if (macros && objects) return QCoreApplication::translate("jp::crunch::OldFormat", "The macros and the embedded objects are kept as they are in a copy saved as .xls, and the macros in a copy saved as .xlsm, without being run or shown. A copy saved as .xlsx or .ods will not have them.");
    if (macros) return QCoreApplication::translate("jp::crunch::OldFormat", "The macros are kept as they are in a copy saved as .xls or .xlsm, without being run. A copy saved as .xlsx or .ods will not have them.");
    return QCoreApplication::translate("jp::crunch::OldFormat", "The embedded objects are kept as they are in a copy saved as .xls, without being shown. A copy saved in any other kind of file will not have them.");
}

QString saveAsExplanation(const QString &fileName, const QStringList &notRead)
{
    QString text = QCoreApplication::translate("jp::crunch::OldFormat", "\"%1\" is in an older file format (.xls), and this program saves workbooks as .xlsx (or, if you choose that kind of file, as an .xls or .ods copy). It will ask you for a new name to save a copy under. "
                      "The original file will not be changed.").arg(fileName);
    QStringList rest;
    bool macros = false, objects = false;
    splitCarried(notRead, &rest, &macros, &objects);
    if (!rest.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OldFormat", "These parts of the file will not be in the copy: %1.").arg(rest.join(QStringLiteral(", ")));
    if (macros || objects) text += QLatin1Char(' ') + carriedSentence(macros, objects);
    return text;
}

QString originalNotWrittenNotice(const QString &fileName)
{
    return QCoreApplication::translate("jp::crunch::OldFormat", "\"%1\" is the file this workbook was opened from, and it is not written to. Give the copy another name.").arg(fileName);
}

QString notReadNotice(const QStringList &notRead, const QStringList &changed, bool oldBinary)
{
    QString text;
    QStringList rest;
    bool macros = false, objects = false;
    if (oldBinary) splitCarried(notRead, &rest, &macros, &objects);
    if (!notRead.isEmpty() && !macros && !objects) {
        text = QCoreApplication::translate("jp::crunch::OldFormat", "This workbook has parts this program doesn't read yet: %1. They are not shown, and a copy saved from here will not have them.").arg(notRead.join(QStringLiteral(", ")));
    } else if (!notRead.isEmpty()) {
        // (an old binary workbook with a macro project or embedded objects: a copy saved as .xls keeps them, so what a copy lacks is told apart)
        text = QCoreApplication::translate("jp::crunch::OldFormat", "This workbook has parts this program doesn't read yet: %1. They are not shown.").arg(notRead.join(QStringLiteral(", ")));
        if (!rest.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OldFormat", "A copy saved from here will not have these: %1.").arg(rest.join(QStringLiteral(", ")));
        text += QLatin1Char(' ') + carriedSentence(macros, objects);
    }
    if (!changed.isEmpty()) text += (text.isEmpty() ? QString() : QStringLiteral(" ")) + QCoreApplication::translate("jp::crunch::OldFormat", "These had to be changed to open this workbook, and are changed in a copy saved from here: %1.").arg(changed.join(QStringLiteral(", ")));
    return text;
}

} // namespace jp::crunch
