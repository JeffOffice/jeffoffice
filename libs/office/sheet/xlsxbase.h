#pragma once
// The file a workbook read from the older binary form is saved as. Such a workbook has no package of XML parts to put changes in, so the first save writes one from what was read
// (every sheet with its cells, formulas, and results, the strings, the styles, the names, the widths, merged ranges, and panes), with the cell formats, the strings, and the sheets in
// the places the workbook has them, and then puts the changes in that file as it does in any other (see xlsxsave.h). Nothing here changes the workbook.

#include "sheet/notesave.h"
#include "sheet/sheetreader.h"

#include <QByteArray>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>

namespace jp::office::sheet {

// The names of the parts the file is written with. A workbook of the older form has them from the start (its sheets, strings, and styles are said to be there), so that the changes of
// the window find their places; they become real parts when the file is written.
QString baseMainPart();
QString baseSharedStringsPart();
QString baseStylesPart();
QString baseSheetPart(int index);

// The package, as the bytes of its ZIP, for a workbook that was read from the older binary form. Each sheet is read again from the workbook's records and written as it is read, one at
// a time. False, with a message, if a sheet cannot be read whole or `cancel` is set (looked at as the cells are written).
// A formula that reads another workbook ("[1]Sheet1!A1") is written as a formula when the workbook has that link (the file's own, which are written here, or `extraLinks` more that the save adds after them),
// and as its value when it has none (or `dropLinks` says the links are left out).
// An embedded object an OpenDocument file held that is not one of ours is written as its picture only, and `notes` (if given) says so; a file that is written only to be saved on as an OpenDocument one (`keepOdfObjects`) keeps them whole; `keepOdfNotes` carries the date of a note, and that it has no box, as SaveChanges says.
// `oldKept` says what the workbook's old storages (Workbook::oldKept) go into the file as, any of: kBaseKeepProject, the macro project as the project part of a macro-enabled workbook (the main part is given that
// kind's type); kBaseKeepStorages, all of them as the part of our own a copy in the older form is made through. A file that is only to be an .xlsx has neither.
// `threadOps`, if given, is told each conversation of comments an OpenDocument note stands for (by the sheet's place): the note is written as the words it shows, and the save puts the conversation in its place (a file made to be saved on as an OpenDocument one has none).
constexpr int kBaseKeepProject = 1, kBaseKeepStorages = 2;
bool writeBaseXlsx(const Workbook &book, QByteArray *out, QString *error = nullptr, const std::atomic<bool> *cancel = nullptr, QStringList *notes = nullptr, bool keepOdfObjects = false, int extraLinks = 0, bool dropLinks = false, bool keepOdfNotes = false, int oldKept = 0,
                   std::vector<std::pair<int, NoteOp>> *threadOps = nullptr);

// For a workbook read from an OpenDocument spreadsheet: a package with the drawing parts, relationships, and pictures of the sheets that have drawing objects (each sheet's part is a stand-in), named as
// writeBaseXlsx names them. Null if the workbook has none. The sheets that may have objects are read whole to find them.
// The embedded objects the OpenDocument file held (sheet/drawing.h, HeldObject) are not in the package's drawings: they are given in `held` (if given; null if there are none), which the
// workbook is then given (Workbook::setHeldObjects), so that the .xlsx a save writes does not have them in its drawings either: a window puts them in the sheets as objects.
std::shared_ptr<const Package> makeObjectPackage(const Workbook &book, std::shared_ptr<const std::vector<std::vector<HeldObject>>> *held = nullptr);

// The XML of one font, fill, border, cell format (`xfId` is the style format it follows; `cellFormat` writes the apply attributes of a cell format) as the styles part has it, without a
// prefix, for putting in a styles part that is changed (see xlsxsave.h); and the alignment element of a format, empty if it has none.
QByteArray fontXml(const FontSpec &font);
QByteArray fillXml(const FillSpec &fill);
// The `scenarios` element of a sheet's scenarios (empty for none).
QByteArray scenariosXml(const ScenarioList &list);
// The inside of a string with runs of formatting (a run with its properties for each).
QByteArray richRunsXml(const QString &text, const RichRuns &runs, const QVector<FontSpec> &fonts);
QByteArray borderXml(const BorderSpec &border);
QByteArray xfXml(const CellFormat &format, int xfId, bool cellFormat);
// A color as an element of the given name ("tabColor"): rgb, theme, indexed, or auto; empty for none.
QByteArray colorXml(const char *name, const ColorSpec &color);
// The XML a sheet that a person added begins as: its view, default sizes, and tab color, an empty sheetData, and the rules of conditional formatting and validation it has (its cells, rows,
// columns, and merged ranges are put in by the changes: see SheetChanges::skeleton).
// `dxfOf`: the place in the file of a differential format, by its place in the model (empty: the same place).
QByteArray newSheetSkeleton(const Sheet &sheet, const std::function<qint32(qint32)> &dxfOf = std::function<qint32(qint32)>());
// The conditionalFormatting and dataValidations elements of the rules, as the file writes them. With `extensions`, the data bars that look other than the plain one are written with their
// extension too: the list of extensions (which ends the sheet) is put there, empty if there is none.
// With `extensions`, the 2010 entries the data bars need go there (an extension list); their ids are numbered from `idBase` + 1.
QByteArray conditionalFormatsXml(const QVector<CondRule> &rules, QByteArray *extensions = nullptr, int idBase = 0, const std::function<qint32(qint32)> &dxfOf = std::function<qint32(qint32)>());
// The rules the main list can hold, as the `dataValidations` element; and the rest (those that read another sheet) as an entry of the extension list (an `ext` element, for inside `extLst`). Empty for none.
QByteArray validationsXml(const QVector<Validation> &rules);
QByteArray validationsExtensionXml(const QVector<Validation> &rules);
// A differential format (a look a conditional format applies) as a `dxf` element; its number format, if it has one, is written with the place `numberFormatId`.
QByteArray differentialFormatXml(const DifferentialFormat &format, int numberFormatId);

} // namespace jp::office::sheet
