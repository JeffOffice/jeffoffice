#pragma once
// Dialog boxes.

#include "app/proofingdialogs.h"
#include "app/textdialogs.h"
#include "app/barcodeinsert.h"
#include "core/barcodeitem.h"
#include "core/document.h"
#include "core/style.h"

#include <QPainterPath>

#include <QPair>
#include <QString>
#include <QVector>

class QWidget;

namespace jp {

class Editor;
class MainWindow;

void pageSetupDialog(QWidget *p, Editor *ed);
// Ruler Guides: the page's horizontal and vertical guides by position;
// add one or a series, move, remove.
void rulerGuidesDialog(QWidget *p, Editor *ed);
// Page sizes the user created (name and whole setup), and their dialogs.
QVector<QPair<QString, PageSetup>> customPageSizes();
// With apply false the new size is only saved (for a new publication).
bool createPageSizeDialog(QWidget *p, Editor *ed, int editIndex = -1, bool apply = true);
void customPageSizesDialog(QWidget *p, Editor *ed);
void applyPageSetup(Editor *ed, const PageSetup &setup, const QString &sizeName, const QString &undoName);
// The Size gallery's standard sizes: the page keeps its orientation.
void applyPageSize(Editor *ed, const QSizeF &size, const QString &sizeName);
// The sizes the page size lists show as their own (the preset sizes and the person's custom ones): the selected printer's sizes are those that are none of these.
QList<QSizeF> standardPageSizes();
void dropCapDialog(QWidget *p, Editor *ed);
void textGradientDialog(QWidget *p, Editor *ed);   // Text Fill > Gradient
void formatObjectDialog(QWidget *p, Editor *ed, int tab = 0);
void insertPageDialog(QWidget *p, Editor *ed);
void bookmarkDialog(QWidget *p, Editor *ed);
void businessInfoDialog(QWidget *p, Editor *ed);
// Change Template, after a design is chosen: 1 to apply it to the current
// publication, 2 to make a new publication with this one's text and graphics
// in it, 0 when cancelled.
int changeTemplateDialog(QWidget *p);
void colorSchemeDialog(QWidget *p, Editor *ed);
void fontSchemeDialog(QWidget *p, Editor *ed);
void shadowDialog(QWidget *p, Editor *ed);
void calendarDialog(QWidget *p, Editor *ed);
void styleDialog(QWidget *p, Editor *ed, const QString &styleName = QString());
void optionsDialog(QWidget *p, Editor *ed);
void pageNumberDialog(QWidget *p, Editor *ed);
// Format Page Numbers: the numbers' style and the first page's number.
void pageNumberFormatDialog(QWidget *p, Editor *ed);
// Insert Section: the current page starts a section whose page numbers begin again, in a format of its own.
void sectionDialog(QWidget *p, Editor *ed);
void documentPropertiesDialog(QWidget *p, Editor *ed, int tab = 0);   // 1 = Commercial Print
void measurementWindow(QWidget *p, Editor *ed);
void hyphenationDialog(QWidget *p, Editor *ed);
QString askTextFile(QWidget *p);   // Insert File's chooser; empty when cancelled
// Insert File of one file: the text where the cursor is, or in a new text box the size of the page's margins. Empty when done, else the sentence that says why nothing was inserted.
QString insertTextFile(QWidget *p, Editor *ed, const QString &path, QString *note = nullptr);   // `note`: what came in as plain text or was left out (see loadTextFileInto)
int autoflowText(Editor *ed, const QString &boxId);   // new pages and linked boxes until the story fits; returns pages added
void recipientsDialog(QWidget *p, Editor *ed, bool typeNew);
void mergeFieldDialog(QWidget *p, Editor *ed, int kind);   // 0 address block, 1 greeting line

} // namespace jp
