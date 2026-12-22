#pragma once
// The header and footer of the printed notes pages and handouts (Print > Header & Footer): the date, a header text, a footer text, and the page number. They are the presentation's,
// kept in its appData "printHeaderFooter" and saved in the file the way .pptx has them: the hf element of the notes master and of the handout master, and the text in the master's
// header, footer, and date places.

#include "core/document.h"

#include <QJsonObject>
#include <QSizeF>
#include <QString>

namespace jp::deck {

enum class PrintedPages { Notes, Handouts };

struct PrintHeaderFooter {
    bool date = false;
    QString dateText;   // a date typed in; empty with `date` on: today's
    bool header = false;
    QString headerText;
    bool footer = false;
    QString footerText;
    bool pageNumber = true;
    bool operator==(const PrintHeaderFooter &o) const
    {
        return date == o.date && dateText == o.dateText && header == o.header && headerText == o.headerText && footer == o.footer && footerText == o.footerText && pageNumber == o.pageNumber;
    }
};

// What the presentation has for its notes pages (or handouts): the choice made, or else what printing always showed: a handout's date, the presentation's title as its header, and the page
// number; a notes page's number alone.
PrintHeaderFooter printHeaderFooter(const Document &d, PrintedPages pages);
// Whether the presentation has a choice of its own for them.
bool hasPrintHeaderFooter(const Document &d, PrintedPages pages);
// Keeps the choice (no step of its own: the caller records one).
void setPrintHeaderFooter(Document &d, PrintedPages pages, const PrintHeaderFooter &hf);
// The header, footer, and date typed in a notes master that has no hf element: no choice to print them, but words of the file. With no choice made, printHeaderFooter() has them for the
// notes pages with each turned off, so they are written back, and are there when one is turned on.
void keepNotesMasterTexts(Document &d, const PrintHeaderFooter &texts);

// The notes master or handout master a file had, kept to be written back as it was (its places, background, and the rest), with the choice it held when it was read. The choice is not
// there when the master has no hf element. Only what the person changed is changed in it: the hf element, and the texts of its header, footer, and date places.
void keepMaster(Document &d, PrintedPages pages, const QByteArray &xml, const PrintHeaderFooter *read);
QByteArray keptMaster(const Document &d, PrintedPages pages);
// The links of the kept master ("links": each {id, type, target, external}) and the parts they lead to, with the parts those lead to ("parts": name to {type, data (base64), rels}).
// "deckTheme" is true when the theme among them was the presentation's own: the master then goes on having the theme of the presentation.
void keepMasterParts(Document &d, PrintedPages pages, const QJsonObject &linksAndParts);
QJsonObject keptMasterParts(const Document &d, PrintedPages pages);
// The layout the kept master had when it was read (notesMasterJson() or handoutMasterJson()), with the page ("page") and the slide ("slide") it was for, each [width, height] in points.
void keepMasterLayout(Document &d, PrintedPages pages, QJsonObject layout, const QSizeF &page, const QSizeF &slide);
QJsonObject keptMasterLayout(const Document &d, PrintedPages pages);
// Whether the choice now is not the one the kept master held (or the master held none and one was made).
bool masterEdited(const Document &d, PrintedPages pages);
// What the master held when it was read.
PrintHeaderFooter masterRead(const Document &d, PrintedPages pages);
// Lets go of all that is kept of the master (it is written new then).
void forgetMaster(Document &d, PrintedPages pages);

} // namespace jp::deck
