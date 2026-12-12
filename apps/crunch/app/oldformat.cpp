#include "app/oldformat.h"

#include "sheet/trackedchanges.h"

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

// The macros of an old workbook, which a copy saved as .xls or .xlsm keeps, apart from the rest of what is not read.
static void splitCarried(const QStringList &notRead, QStringList *rest, bool *macros)
{
    for (const QString &item : notRead) {
        if (item == QCoreApplication::translate("Sheet", "macros")) *macros = true;
        else *rest << item;
    }
}

static QString carriedSentence()
{
    return QCoreApplication::translate("jp::crunch::OldFormat", "The macros are kept in a copy saved as .xls or .xlsm, without being run or shown. A copy saved as .xlsx or .ods will not have them.");
}

QString saveAsExplanation(const QString &fileName, const QStringList &notRead, bool surfaceCharts)
{
    QString text = QCoreApplication::translate("jp::crunch::OldFormat", "\"%1\" is in an older file format (.xls), and this program saves workbooks as .xlsx (or, if you choose that kind of file, as an .xls or .ods copy). It will ask you for a new name to save a copy under. "
                      "The original file will not be changed.").arg(fileName);
    QStringList rest;
    bool macros = false;
    splitCarried(notRead, &rest, &macros);
    if (!rest.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OldFormat", "These parts of the file will not be in the copy: %1.").arg(rest.join(QStringLiteral(", ")));
    if (macros) text += QLatin1Char(' ') + carriedSentence();
    if (surfaceCharts) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OldFormat", "Surface charts are saved as column charts in the copy.");
    return text;
}

QString originalNotWrittenNotice(const QString &fileName)
{
    return QCoreApplication::translate("jp::crunch::OldFormat", "\"%1\" is the file this workbook was opened from, and it is not written to. Give the copy another name.").arg(fileName);
}

QString notReadNotice(const QStringList &notRead, const QStringList &changed, bool oldBinary, bool surfaceCharts)
{
    QString text;
    QStringList rest;
    bool macros = false;
    if (oldBinary) splitCarried(notRead, &rest, &macros);
    else rest = notRead;
    // (the history of tracked changes is kept in a copy of the same kind, an .xls or an .ods again, so it is told apart from what a copy lacks)
    const QString tracked = office::sheet::trackedChangesNotKeptText();
    const bool history = notRead.contains(tracked);
    rest.removeAll(tracked);
    if (!notRead.isEmpty() && !macros && !history) {
        text = QCoreApplication::translate("jp::crunch::OldFormat", "This workbook has parts this program doesn't read yet: %1. They are not shown, and a copy saved from here will not have them.").arg(notRead.join(QStringLiteral(", ")));
    } else if (!notRead.isEmpty()) {
        // (an old binary workbook with a macro project: a copy saved as .xls or .xlsm keeps it, so what a copy lacks is told apart)
        text = QCoreApplication::translate("jp::crunch::OldFormat", "This workbook has parts this program doesn't read yet: %1. They are not shown.").arg(notRead.join(QStringLiteral(", ")));
        if (!rest.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OldFormat", "A copy saved from here will not have these: %1.").arg(rest.join(QStringLiteral(", ")));
        if (macros) text += QLatin1Char(' ') + carriedSentence();
        if (history) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OldFormat", "The tracked changes are kept in a copy saved as the same kind of file (%1), without being shown or used. A copy saved as another kind will not have them.").arg(oldBinary ? QStringLiteral(".xls") : QStringLiteral(".ods"));
    }
    // (a surface chart is read and shown, as columns: it is not among the parts left out, and has its own sentence)
    if (surfaceCharts) text += (text.isEmpty() ? QString() : QStringLiteral(" ")) + QCoreApplication::translate("jp::crunch::OldFormat", "Surface charts are shown as column charts, because this program does not draw surface charts yet.");
    if (!changed.isEmpty()) text += (text.isEmpty() ? QString() : QStringLiteral(" ")) + QCoreApplication::translate("jp::crunch::OldFormat", "These had to be changed to open this workbook, and are changed in a copy saved from here: %1.").arg(changed.join(QStringLiteral(", ")));
    return text;
}

} // namespace jp::crunch
