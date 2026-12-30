#include "sheet/blankbook.h"

#include "office/package.h"
#include "office/theme.h"

#include <QRegularExpression>

namespace jp::office::sheet {

QByteArray minimalStylesXml(const BlankDefaults &defaults)
{
    const QString main = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QByteArray head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    const bool plainName = !defaults.font.trimmed().isEmpty() && defaults.font.size() <= 31 && !defaults.font.contains(QRegularExpression(QStringLiteral("[<>&\"'\\x00-\\x1f]")));
    const QString font = plainName ? defaults.font.trimmed() : QStringLiteral("Calibri");
    const double size = defaults.size >= 1 && defaults.size <= 409 ? defaults.size : 11;
    return head + "<styleSheet xmlns=\"" + main.toUtf8() + "\"><fonts count=\"1\"><font><sz val=\"" + QByteArray::number(size) + "\"/><name val=\"" + font.toUtf8() + "\"/><family val=\"2\"/></font></fonts>"
                     "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                     "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                     "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
                     "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
                     "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
}

QByteArray emptyStylesXml()
{
    const QString main = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QByteArray head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    return head + "<styleSheet xmlns=\"" + main.toUtf8() + "\"><fonts count=\"1\"><font><sz val=\"11\"/></font></fonts>"
                  "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                  "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                  "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
                  "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
                  "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
}

QByteArray blankWorkbookBytes(const BlankDefaults &defaults)
{
    using office::PackageWriter;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString main = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QByteArray head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    PackageWriter w;
    w.addPart(QStringLiteral("/xl/workbook.xml"), QByteArray(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
    const int sheets = defaults.sheets >= 1 && defaults.sheets <= 255 ? defaults.sheets : 1;
    QString sheetList;
    // (A4 is said in each sheet; Letter is what a sheet without one prints on)
    const QByteArray paper = defaults.paperSize == 9 ? QByteArray("<pageSetup paperSize=\"9\"/>") : QByteArray();
    const int zoom = defaults.zoom >= 10 && defaults.zoom <= 400 ? defaults.zoom : 100;
    const QByteArray zoomAttrs = zoom == 100 ? QByteArray() : " zoomScale=\"" + QByteArray::number(zoom) + "\" zoomScaleNormal=\"" + QByteArray::number(zoom) + "\"";
    for (int i = 1; i <= sheets; ++i) {
        const QString part = QStringLiteral("/xl/worksheets/sheet%1.xml").arg(i);
        w.addPart(part,
                  head + "<worksheet xmlns=\"" + main.toUtf8() + "\"><sheetViews><sheetView" + zoomAttrs + " workbookViewId=\"0\"/></sheetViews><sheetFormatPr defaultRowHeight=\"15\"/><sheetData/>" + paper + "</worksheet>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
        const QString id = w.addRelationship(QStringLiteral("/xl/workbook.xml"), rel + QStringLiteral("worksheet"), part);
        sheetList += QStringLiteral("<sheet name=\"Sheet%1\" sheetId=\"%1\" r:id=\"%2\"/>").arg(i).arg(id);
    }
    w.addPart(QStringLiteral("/xl/styles.xml"), minimalStylesXml(defaults), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"));
    w.addRelationship(QStringLiteral("/xl/workbook.xml"), rel + QStringLiteral("styles"), QStringLiteral("/xl/styles.xml"));
    // (a workbook starts with the default theme: its colors and fonts, as a file keeps them, section 20.1.6 of the first part of the standard)
    w.addPart(QStringLiteral("/xl/theme/theme1.xml"), office::writeTheme(office::defaultTheme()), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));
    w.addRelationship(QStringLiteral("/xl/workbook.xml"), rel + QStringLiteral("theme"), QStringLiteral("/xl/theme/theme1.xml"));
    w.addPart(QStringLiteral("/xl/workbook.xml"),
              head + "<workbook xmlns=\"" + main.toUtf8() + "\" xmlns:r=\"" + rel.chopped(1).toUtf8() + "\">" + (defaults.date1904 ? "<workbookPr date1904=\"1\"/>" : "") + "<bookViews><workbookView/></bookViews><sheets>"
                     + sheetList.toUtf8() + "</sheets><calcPr calcId=\"191029\"/>" + (defaults.visibleRef.isEmpty() ? QByteArray() : "<oleSize ref=\"" + defaults.visibleRef.toUtf8() + "\"/>") + "</workbook>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
    return w.finish();
}

} // namespace jp::office::sheet
