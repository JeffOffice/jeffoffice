#pragma once
// The package of a new, empty workbook, as JeffCrunch starts one and as a chart made in a document is given its small workbook (chartbook.h).

#include <QByteArray>
#include <QString>

namespace jp::office::sheet {

// The package of a new, empty workbook: one worksheet named "Sheet1" and the styles a workbook starts with. It is read as a file is (WorkbookLoader::startBlank).
struct BlankDefaults {
    QString font = QStringLiteral("Calibri");   // the font of every cell until styled
    double size = 11;
    int sheets = 1;                              // how many sheets: "Sheet1", "Sheet2", ...
    int paperSize = 1;                           // what each sheet prints on: 1 (Letter, as a file with none says) or 9 (A4)
    int zoom = 100;                              // the zoom each sheet is shown at, in percent (10 to 400)
    bool date1904 = false;                       // dates are counted from 1904 (a chart whose dates are is given a workbook that does the same)
    QString visibleRef;                          // the cells a frame shows of the first sheet (the workbook's oleSize), "A1:G10"; empty for none: JeffCrunch's own files have none
};
// (a font name with a character a name can't have, a size outside 1 to 409, or a count outside 1 to 255 is the usual one)
QByteArray blankWorkbookBytes(const BlankDefaults &defaults = BlankDefaults());
// The styles part of that package alone.
QByteArray minimalStylesXml(const BlankDefaults &defaults = BlankDefaults());
// A styles part that holds only the first of each list a format goes into (a font with no name, as a workbook with no styles is drawn; the two fills every reader reserves; a border, a
// cell format, and the Normal style with nothing in them): what a save writes for a workbook that came with none, when a format is first added, so that the formats have a place to go.
QByteArray emptyStylesXml();

} // namespace jp::office::sheet
