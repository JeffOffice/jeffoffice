#pragma once
// The form controls of an OpenDocument sheet (the standard's 13.2 to 13.5 and the draw:control shape of 10.3.13): the sheet's `office:forms` describes each control (its kind, label, linked
// cell, list range, and state, by an id), and a `draw:control` shape of the sheet names the id and gives the place and size. The two are joined into the controls of the model
// (Sheet::importedControls, formcontrol.h). A control is only a place on the sheet, a look, and the cell it sets: the event listeners and macros a control names are never read, kept, or run (the
// notice names macros).
//
// Bounded as the control reader of the .xlsx form is: at most kMaxFormControls controls to a sheet, labels cut and counted in all, forms nested no deeper than kMaxFormNesting. What is past a limit, a control with
// no shape (or a shape with no description or no size), a shape that names a control another shape has, and a link or a range that is not a cell address are left out and told.

#include "sheet/formcontrol.h"
#include "sheet/odsdraw.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QVector>

namespace jp::office::sheet {

// Forms inside forms: real files have one form, or a form in a form.
constexpr int kMaxFormNesting = 32;
// The words of a label (real ones are a few words) and all the labels of a sheet.
constexpr int kMaxControlLabel = 10000;
// The words of a control's name (real ones are a few words; the name is not on the sheet).
constexpr int kMaxControlName = 1000;
constexpr qint64 kMaxControlLabelTotal = 1000000;
// The controls and shapes of a document that are counted to check that each shape has its description.
constexpr qint64 kMaxControlIdsCounted = 100000;

// One control as its element says it, before its shape has placed it.
struct OdsControl {
    ControlKind kind = ControlKind::Button;
    QString name, label, link, range;
    int checked = 0;
    int val = 0, min = 0, max = 30000, inc = 1, page = 10;
    QString selType;
    bool horizontal = false;
    bool prints = true;
};

// Whether the model holds a control of the kind `element` (the element's name without its prefix) is; and, for one it does not, a word for the kind ("text box"; empty for an element that is no
// control a person sees).
bool odsControlHeld(QStringView element);
QString odsControlKindName(QStringView element);
// The control `element` describes, from its form attributes (their names without the prefix); false if the model has no kind for it. `renames` are the sheet names made valid for the .xlsx form.
// `unread` counts a link or range that is no cell address, `cut` a label cut to the limit, `nameCut` a name cut to its limit; `labelChars` counts the labels and names of the sheet so far.
bool odsControlOf(QStringView element, const QHash<QString, QString> &a, const QHash<QString, QString> &renames, OdsControl *out, qint64 *unread, qint64 *cut, qint64 *nameCut, qint64 *labelChars);

// A cell address of the standard ("$Sheet1.$A$1", "'My Sheet'.B2", ".C3") or a range of two as the .xlsx form writes it ("Sheet1!$A$1"); empty for one that is not an address or is outside the sheet.
QString odsControlRef(const QString &address, bool range, const QHash<QString, QString> &renames);

// The address a cell or range of the .xlsx form's text ("Sheet1!$A$1", "'Bob''s data'!$A$1:$A$3", "$A$1") is in the standard ("$Sheet1.$A$1", "$'Bob''s data'.$A$1:.$A$3", ".$A$1"); empty for text that is
// not one. The sheet is not looked for: a name the workbook lacks is written as it is.
QString odsControlAddress(const QString &ref);

// The elements that write `controls` to a sheet: `forms` is the office:forms element (empty for none) and `shapes` the draw:control shapes for the sheet's table:shapes, the shape of the control at
// `i` naming "control<firstNumber + i>" (the ids of a document are its own). A control with no place has no shape and is not written: how many that are is given back. Nothing here writes a macro or a
// listener. `esc` makes text fit an attribute.
void odsControlsXml(const QVector<FormControl> &controls, qint64 firstNumber, QString (*esc)(const QString &), QString *forms, QString *shapes, qint64 *unplaced);

// The controls the shapes place: each `draw:control` shape that names a described control, once, with a size, in the order of the shapes. `forms` are the controls of the sheet by id.
// `notKept` gets what was left out, in words.
QVector<FormControl> odsPlaceControls(const QVector<odsdraw::SheetShape> &shapes, const QHash<QString, OdsControl> &forms, const odsdraw::Grid &grid, QStringList *notKept);

} // namespace jp::office::sheet
