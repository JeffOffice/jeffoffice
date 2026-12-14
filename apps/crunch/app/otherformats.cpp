#include "app/otherformats.h"

#include "app/filetasks.h"
#include "app/oldformat.h"
#include "sheet/sheetreader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace jp::crunch {

bool isCsvName(const QString &path)
{
    const QString ending = QFileInfo(path).suffix();
    return ending.compare(QLatin1String("csv"), Qt::CaseInsensitive) == 0 || ending.compare(QLatin1String("tsv"), Qt::CaseInsensitive) == 0 || ending.compare(QLatin1String("txt"), Qt::CaseInsensitive) == 0;
}

bool isCopyName(const QString &path)
{
    const QString ending = QFileInfo(path).suffix();
    return ending.compare(QLatin1String("xls"), Qt::CaseInsensitive) == 0 || ending.compare(QLatin1String("ods"), Qt::CaseInsensitive) == 0 || ending.compare(QLatin1String("ots"), Qt::CaseInsensitive) == 0;
}

QString copyKindOf(const QString &path) { return QFileInfo(path).suffix().toLower(); }

QString xlsFilter() { return QCoreApplication::translate("jp::crunch::OtherFormats", "Older workbooks (*.xls)"); }
QString odsFilter() { return QCoreApplication::translate("jp::crunch::OtherFormats", "OpenDocument spreadsheets (*.ods)"); }
QString otsFilter() { return QCoreApplication::translate("jp::crunch::OtherFormats", "OpenDocument spreadsheet templates (*.ots)"); }
QString copyFilters() { return xlsFilter() + QStringLiteral(";;") + odsFilter() + QStringLiteral(";;") + otsFilter(); }

QString copyWarning(const QString &ending, const QStringList &notKept, const QStringList &trimmed)
{
    if (notKept.isEmpty() && trimmed.isEmpty()) return QString();
    QString text = QCoreApplication::translate("jp::crunch::OtherFormats", "A .%1 file can't hold everything in this workbook.").arg(ending);
    if (!notKept.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "These will not be in the copy: %1.").arg(notKept.join(QStringLiteral(", ")));
    if (!trimmed.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "These are cut or changed to fit: %1.").arg(trimmed.join(QStringLiteral(", ")));
    text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "The workbook open here keeps all of it. You can also save it as .xlsx.");
    return text;
}

QString openFilter() { return QCoreApplication::translate("jp::crunch::OtherFormats", "Workbooks (*.xlsx *.xlsm *.xltx *.xltm *.xlt *.xlam *.xls *.ods *.ots *.fods *.csv *.tsv *.txt *.html *.htm)"); }

QString workbookKindOfType(const QString &mainContentType)
{
    const QString type = mainContentType.toLower();
    if (type.contains(QLatin1String("addin"))) return QStringLiteral("xlam");
    const bool macros = type.contains(QLatin1String("macroenabled"));
    if (type.contains(QLatin1String("template"))) return macros ? QStringLiteral("xltm") : QStringLiteral("xltx");
    return macros ? QStringLiteral("xlsm") : QStringLiteral("xlsx");
}

QString workbookKindFilter(const QString &kind)
{
    if (kind == QLatin1String("xltm"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "Macro-enabled templates (*.xltm)") + QStringLiteral(";;") + QCoreApplication::translate("jp::crunch::OtherFormats", "Macro-enabled workbooks (*.xlsm)") + QStringLiteral(";;")
               + QCoreApplication::translate("jp::crunch::OtherFormats", "Workbooks (*.xlsx)");
    if (kind == QLatin1String("xlam"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "Macro-enabled add-ins (*.xlam)") + QStringLiteral(";;") + QCoreApplication::translate("jp::crunch::OtherFormats", "Macro-enabled workbooks (*.xlsm)");
    if (kind == QLatin1String("xltx"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "Templates (*.xltx)") + QStringLiteral(";;") + QCoreApplication::translate("jp::crunch::OtherFormats", "Workbooks (*.xlsx)");
    if (kind == QLatin1String("xlsm"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "Macro-enabled workbooks (*.xlsm)") + QStringLiteral(";;") + QCoreApplication::translate("jp::crunch::OtherFormats", "Workbooks (*.xlsx)");
    return QCoreApplication::translate("jp::crunch::OtherFormats", "Workbooks (*.xlsx)") + QStringLiteral(";;") + QCoreApplication::translate("jp::crunch::OtherFormats", "Templates (*.xltx)");
}

QStringList workbookKindsSavedAs(const QString &kind)
{
    if (kind == QLatin1String("xlsm")) return {QStringLiteral("xlsm"), QStringLiteral("xlsx")};
    if (kind == QLatin1String("xltx")) return {QStringLiteral("xltx"), QStringLiteral("xlsx")};
    if (kind == QLatin1String("xltm")) return {QStringLiteral("xltm"), QStringLiteral("xlsm"), QStringLiteral("xlsx")};
    if (kind == QLatin1String("xlam")) return {QStringLiteral("xlam"), QStringLiteral("xlsm")};
    return {QStringLiteral("xlsx"), QStringLiteral("xltx")};
}

bool workbookKindHoldsMacros(const QString &kind) { return kind == QLatin1String("xlsm") || kind == QLatin1String("xltm") || kind == QLatin1String("xlam"); }

QString workbookKindNotice(const QString &kind, const QString &programName)
{
    QStringList endings;
    for (const QString &k : workbookKindsSavedAs(kind)) endings << QLatin1Char('.') + k;
    const QString list = QLocale().createSeparatedList(endings);
    if (kind == QLatin1String("xlsm"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "This workbook has macros in it. It can be saved as %1. Give the file a name that ends in one of them.").arg(list);
    if (kind == QLatin1String("xltx"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "This workbook is a template. It can be saved as %1. Give the file a name that ends in one of them.").arg(list);
    if (kind == QLatin1String("xltm"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "This workbook is a template with macros in it. It can be saved as %1. Give the file a name that ends in one of them.").arg(list);
    if (kind == QLatin1String("xlam"))
        return QCoreApplication::translate("jp::crunch::OtherFormats", "This workbook is an add-in with macros in it. It can be saved as %1. Give the file a name that ends in one of them.").arg(list);
    return QCoreApplication::translate("jp::crunch::OtherFormats", "%1 saves workbooks as .xlsx files, or as .xltx templates. Give the file a name that ends in one of them.").arg(programName);
}

QString csvFilter() { return QCoreApplication::translate("jp::crunch::OtherFormats", "Text files of values (*.csv)"); }
QString tabFilter() { return QCoreApplication::translate("jp::crunch::OtherFormats", "Text files, tab-separated (*.tsv *.txt)"); }

namespace {

// The list separator the system keeps for the person, where the system keeps one (Windows has it among the settings of the region; the other systems keep none), or a null character.
QChar systemListSeparator(const QLocale &locale)
{
#ifdef Q_OS_WIN
    wchar_t buffer[16] = {};
    const QString name = locale.name().replace(QLatin1Char('_'), QLatin1Char('-'));
    const bool theirs = locale == QLocale::system();
    const int n = theirs ? GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SLIST, buffer, 16)
                         : GetLocaleInfoEx(reinterpret_cast<LPCWSTR>(name.utf16()), LOCALE_SLIST, buffer, 16);
    // (the sign alone: a separator of more than one character is no separator of a file of values)
    if (n == 2 && (buffer[0] == L',' || buffer[0] == L';')) return QChar(ushort(buffer[0]));
    if (n == 2 && buffer[0] == L'\t') return QLatin1Char('\t');
#else
    Q_UNUSED(locale)
#endif
    return QChar();
}

} // namespace

QChar csvSeparatorFor(const QLocale &locale)
{
    const QChar system = systemListSeparator(locale);
    if (!system.isNull()) return system;
    return locale.decimalPoint() == QLatin1String(",") ? QLatin1Char(';') : QLatin1Char(',');
}

QString saveAsExplanation(const QString &fileName, const QString &kind, const QStringList &notRead, const QStringList &changed, bool surfaceCharts)
{
    const QString k = kind.toLower();
    if (k == QLatin1String(".xls") || k.isEmpty()) return saveAsExplanation(fileName, notRead, surfaceCharts);
    QString text;
    if (k == QLatin1String(".ods") || k == QLatin1String(".fods")) {
        text = QCoreApplication::translate("jp::crunch::OtherFormats", "\"%1\" is an OpenDocument spreadsheet (%2), and this program saves workbooks as .xlsx (or, if you choose that kind of file, as an .xls or .ods copy). It will ask you for a new name to save a copy under. "
                  "The original file will not be changed.")
                   .arg(fileName, k);
    } else {
        text = QCoreApplication::translate("jp::crunch::OtherFormats", "\"%1\" is a text file of values (%2), and this program saves workbooks as .xlsx, which keeps the formulas, the formats, and more than one sheet. It will ask you for a "
                  "new name to save a copy under. The original file will not be changed. To write only the values of this sheet as a .csv file, choose that kind of file where you give the name.")
                   .arg(fileName, k);
    }
    if (!notRead.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "These parts of the file will not be in the copy: %1.").arg(notRead.join(QStringLiteral(", ")));
    if (!changed.isEmpty()) text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "These are changed in the copy: %1.").arg(changed.join(QStringLiteral(", ")));
    return text;
}

QString csvExportNote(const QString &sheetName, QChar separator, bool partial)
{
    QString text = QCoreApplication::translate("jp::crunch::OtherFormats",
                                               "Only the values of the sheet \"%1\" are saved in a .csv file, as the cells show them, with \"%2\" between them. The other sheets, the formulas, the formats, and the settings are not. "
                                               "Save the workbook as .xlsx to keep them.")
                       .arg(sheetName, QString(separator));
    if (partial)
        text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "This sheet was read only in part, so the file has only the part that was read.");
    return text;
}

QStringList leftOutOfCsv(const jp::office::sheet::Workbook &book, qint64 formulas)
{
    using jp::office::sheet::SheetState;
    QStringList out;
    int others = 0, hidden = 0;   // the other sheets that show, and those that are hidden or very hidden (the sheet in view is one of the shown)
    bool seenView = false;
    for (const auto &sheet : book.info().sheets) {
        if (sheet.deleted) continue;
        if (sheet.state != SheetState::Visible) ++hidden;
        else if (seenView) ++others;
        else seenView = true;
    }
    if (others == 1) out << QCoreApplication::translate("jp::crunch::OtherFormats", "1 other sheet");
    else if (others > 1) out << QCoreApplication::translate("jp::crunch::OtherFormats", "%1 other sheets").arg(others);
    if (hidden == 1) out << QCoreApplication::translate("jp::crunch::OtherFormats", "1 hidden sheet");
    else if (hidden > 1) out << QCoreApplication::translate("jp::crunch::OtherFormats", "%1 hidden sheets").arg(hidden);
    if (formulas > 0) out << QCoreApplication::translate("jp::crunch::OtherFormats", "formulas (the file has their results)");
    // what the parts show, found by one look at each sheet's relationships (their types end in these words), and the kinds already found are not looked for again
    struct Kind {
        const char *type;
        QString what;
    };
    const Kind kinds[] = {{"/drawing", QCoreApplication::translate("jp::crunch::OtherFormats", "pictures and charts")}, {"/image", QCoreApplication::translate("jp::crunch::OtherFormats", "pictures and charts")},
                          {"/comments", QCoreApplication::translate("jp::crunch::OtherFormats", "notes")}, {"/threadedComment", QCoreApplication::translate("jp::crunch::OtherFormats", "notes")},
                          {"/pivotTable", QCoreApplication::translate("jp::crunch::OtherFormats", "pivot tables")},
                          {"/queryTable", QCoreApplication::translate("jp::crunch::OtherFormats", "connections to outside data")},
                          {"/ctrlProp", QCoreApplication::translate("jp::crunch::OtherFormats", "form controls")}, {"/control", QCoreApplication::translate("jp::crunch::OtherFormats", "form controls")},
                          {"/oleObject", QCoreApplication::translate("jp::crunch::OtherFormats", "embedded objects")}, {"/package", QCoreApplication::translate("jp::crunch::OtherFormats", "embedded objects")},
                          {"/slicer", QCoreApplication::translate("jp::crunch::OtherFormats", "slicers")}, {"/timeline", QCoreApplication::translate("jp::crunch::OtherFormats", "slicers")}};
    constexpr int kKinds = int(sizeof(kinds) / sizeof(kinds[0]));
    // (a workbook read from another kind of file has no parts of its own to look in)
    if (!book.isConverted() && book.package().isLazy()) {
        const jp::office::Package &package = book.package();
        QStringList found;
        for (const auto &sheet : book.info().sheets) {
            if (sheet.deleted || sheet.part.isEmpty()) continue;
            for (const jp::office::Relationship &r : package.relationships(sheet.part)) {
                for (int i = 0; i < kKinds; ++i)
                    if (r.type.endsWith(QLatin1String(kinds[i].type)) && !found.contains(kinds[i].what)) found << kinds[i].what;
            }
            if (found.size() == 7) break;   // (every kind there is)
        }
        out << found;
        const QString main = book.mainPart();
        if (!package.relationshipsOfType(main, QStringLiteral("/externalLink")).isEmpty()) out << QCoreApplication::translate("jp::crunch::OtherFormats", "links to other workbooks");
        if (!package.relationshipsOfType(main, QStringLiteral("/vbaProject")).isEmpty()) out << QCoreApplication::translate("jp::crunch::OtherFormats", "macros");
    }
    // (a pivot table made in this session has no part in the package yet: the model says)
    if (book.pivots().tableCount() > 0 && !out.contains(QCoreApplication::translate("jp::crunch::OtherFormats", "pivot tables"))) out << QCoreApplication::translate("jp::crunch::OtherFormats", "pivot tables");
    // (defined names and tables are in the workbook's own list; the rest, which is in each sheet, is named as examples, since a file of values holds none of it)
    int names = 0;
    for (const auto &name : book.info().definedNames)
        if (!name.hidden && !name.name.startsWith(QLatin1String("_xlnm."))) ++names;
    if (names > 0) out << QCoreApplication::translate("jp::crunch::OtherFormats", "defined names");
    if (!book.tables().isEmpty()) out << QCoreApplication::translate("jp::crunch::OtherFormats", "tables");
    out << QCoreApplication::translate("jp::crunch::OtherFormats", "everything that is not a value, such as number formats, fonts, colors, borders, column widths, merged cells, frozen panes, filters, conditional formatting, data validation, links, and print settings");
    return out;
}

QString csvExportWarning(const QString &sheetName, QChar separator, bool partial, const QStringList &leftOut)
{
    QString text = csvExportNote(sheetName, separator, partial);
    if (!leftOut.isEmpty())
        text += QLatin1Char(' ') + QCoreApplication::translate("jp::crunch::OtherFormats", "In this workbook, that leaves out: %1.").arg(QLocale().createSeparatedList(leftOut));
    return text;
}

bool sameFile(const QString &a, const QString &b) { return jp::sameFile(a, b); }

QString withPickedEnding(const QString &chosen, const QString &pickedFilter)
{
    if (chosen.isEmpty() || (pickedFilter != csvFilter() && pickedFilter != tabFilter() && pickedFilter != xlsFilter() && pickedFilter != odsFilter())) return chosen;
    const QLatin1String ending = pickedFilter == csvFilter() ? QLatin1String(".csv") : pickedFilter == tabFilter() ? QLatin1String(".tsv") : pickedFilter == xlsFilter() ? QLatin1String(".xls") : QLatin1String(".ods");
    return QFileInfo(chosen).suffix().isEmpty() ? chosen + ending : chosen;
}

} // namespace jp::crunch
