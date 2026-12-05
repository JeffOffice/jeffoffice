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
};
// (a font name with a character a name can't have, a size outside 1 to 409, or a count outside 1 to 255 is the usual one)
QByteArray blankWorkbookBytes(const BlankDefaults &defaults = BlankDefaults());
// The styles part of that package alone: what a workbook that came with none is read as having, so that a format added to it has a place to go (the part is made when it is saved).
QByteArray minimalStylesXml(const BlankDefaults &defaults = BlankDefaults());

} // namespace jp::office::sheet
